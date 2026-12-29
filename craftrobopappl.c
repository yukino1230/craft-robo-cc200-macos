/*
 * Graphtec Craft ROBO CC200-20 用のプリンタアプリ(PAPPL)。
 *
 * 受け取ったラスタを 1bit にして PBM で craftrobo に渡し、輪郭追跡から送信までを
 * 任せる。幾何の処理(輪郭追跡・間引き・オーバーカット・刃圧/速度/オフセット)は
 * 実機で詰めた Python 側にあるので、こちらには持たない。
 *
 * デバイスは PAPPL ではなく craftrobo が開く(macOS の CUPS USB バックエンド経由)。
 * なのでキューの device-uri は file:///dev/null でよい。
 *
 *   ./build-pappl.sh
 *   ./craftrobopappl server -o server-port=8633 &
 *   ./craftrobopappl add -d robo -v file:///dev/null -m craftrobo
 */
#include <pappl/pappl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define FOOTER "Craft ROBO CC200-20 プリンタアプリ"
#define CUT_WIDTH 19000                 /* 切断幅 190mm (1/100mm 単位) */

typedef struct
{
  unsigned       width, height, stride, dpi;
  unsigned char *bits;                  /* 1=切る中身。MSB が左 */
} ctx_t;


static const char *
helper(void)
{
  const char *p = getenv("CRAFTROBO");
  return (p && *p ? p : "/usr/local/bin/craftrobo");
}


/* プリンタのアイコン(48/128/512 の PNG)。PAPPL が printer-icons として配り、
   Mac と iPhone のプリンタ一覧に出る。無ければ PAPPL の既定の絵になるだけ。
   リポジトリから動かすときは CRAFTROBO_ICONS に icons/ を指す */
static void
find_icons(pappl_pr_driver_data_t *d)
{
  static const int sizes[3] = { 48, 128, 512 };
  const char      *env = getenv("CRAFTROBO_ICONS");
  char             dir[512];
  int              i;

  papplCopyString(dir, env && *env ? env : "/usr/local/share/craftrobo/icons", sizeof(dir));
  for (i = 0; i < 3; i ++)
  {
    char path[640];
    snprintf(path, sizeof(path), "%s/icon-%d.png", dir, sizes[i]);
    if (!access(path, R_OK))
      papplCopyString(d->icons[i].filename, path, sizeof(d->icons[i].filename));
  }
}


static bool
cr_rstartjob(pappl_job_t *job, pappl_pr_options_t *options, pappl_device_t *device)
{
  ctx_t *ctx;

  (void)options; (void)device;
  if ((ctx = (ctx_t *)calloc(1, sizeof(ctx_t))) == NULL)
    return (false);
  papplJobSetData(job, ctx);
  return (true);
}


static bool
cr_rstartpage(pappl_job_t *job, pappl_pr_options_t *options, pappl_device_t *device, unsigned page)
{
  ctx_t *ctx = (ctx_t *)papplJobGetData(job);

  (void)device; (void)page;
  if (!ctx)
    return (false);

  ctx->width  = options->header.cupsWidth;
  ctx->height = options->header.cupsHeight;
  ctx->stride = (ctx->width + 7) / 8;
  ctx->dpi    = options->header.HWResolution[0];
  free(ctx->bits);
  if ((ctx->bits = (unsigned char *)calloc(ctx->stride, ctx->height)) == NULL)
  {
    papplLogJob(job, PAPPL_LOGLEVEL_ERROR, "メモリが足りません");
    return (false);
  }
  papplLogJob(job, PAPPL_LOGLEVEL_DEBUG, "%ux%u ドット %udpi", ctx->width, ctx->height, ctx->dpi);
  return (true);
}


static bool
cr_rwriteline(pappl_job_t *job, pappl_pr_options_t *options, pappl_device_t *device,
              unsigned y, const unsigned char *line)
{
  ctx_t         *ctx = (ctx_t *)papplJobGetData(job);
  unsigned char *dst;
  unsigned       x;

  (void)device;
  if (!ctx || !ctx->bits || y >= ctx->height)
    return (true);

  dst = ctx->bits + (size_t)y * ctx->stride;

  if (options->header.cupsBitsPerPixel == 1)
    memcpy(dst, line, ctx->stride);                     /* black_1: 1=黒 */
  else if (options->header.cupsBitsPerPixel == 8)
  {
    /* sgray_8。カッターに網点は無意味なので、素直に半分で切る */
    for (x = 0; x < ctx->width; x ++)
      if (line[x] < 128)
        dst[x >> 3] |= (unsigned char)(0x80u >> (x & 7));
  }
  else
  {
    papplLogJob(job, PAPPL_LOGLEVEL_ERROR, "%ubit は扱えません", options->header.cupsBitsPerPixel);
    return (false);
  }
  return (true);
}


/* 材料ごとの刃圧。印刷ダイアログで選べるのはここだけなので、ジョブごとに
   変えたいもの(＝材料)をここに置く。数値そのものは設定画面で上書きできる。
   刃圧は刃先調整キャップの出し量でも変わるので、あくまで目安 */
static const struct { const char *type; int force; } MATERIAL[] =
{
  { "self-adhesive-film",  22 },   /* カッティングシート 0.08mm。実測で確認した値 */
  { "labels",              10 },   /* ラベル紙。0.2mm キャップでの実測。12 で台紙まで切れた */
  { "cardstock",           26 },
  { "pen",                  0 }    /* 刃ではなくペン。刃圧も刃先補正も送らない */
};


static int                              /* O - 刃圧 */
material_force(const char *type)        /* I - media-type */
{
  size_t i;

  for (i = 0; i < sizeof(MATERIAL) / sizeof(MATERIAL[0]); i ++)
    if (type && !strcmp(type, MATERIAL[i].type))
      return (MATERIAL[i].force);

  return (MATERIAL[0].force);
}


static bool
cr_rendpage(pappl_job_t *job, pappl_pr_options_t *options, pappl_device_t *device, unsigned page)
{
  ctx_t *ctx = (ctx_t *)papplJobGetData(job);
  char       path[256], cmd[1024], line[512];
  int        fd, status, force, speed, offset;
  const char *val, *pen;
  FILE      *fp;
  bool       ok = false;

  (void)device; (void)page;
  if (!ctx || !ctx->bits)
    return (false);

  papplCopyString(path, "/tmp/craftroboXXXXXX", sizeof(path));
  if ((fd = mkstemp(path)) < 0 || (fp = fdopen(fd, "wb")) == NULL)
  {
    papplLogJob(job, PAPPL_LOGLEVEL_ERROR, "一時ファイルを作れません");
    goto done;
  }
  fprintf(fp, "P4\n%u %u\n", ctx->width, ctx->height);
  fwrite(ctx->bits, ctx->stride, ctx->height, fp);
  fclose(fp);

  force  = material_force(options->media.type);
  /* ペンは刃圧を送らない。craftrobo 側も --pen のときは FX を出さないので、
     設定画面の刃圧が残っていても二重には効かない */
  pen    = !strcmp(options->media.type, "pen") ? " --pen" : "";
  speed  = 6;
  offset = 18;
  if ((val = cupsGetOption("blade-force", options->num_vendor, options->vendor)) != NULL &&
      atoi(val) > 0)
    force = atoi(val);                  /* 0 は「材料まかせ」 */
  if ((val = cupsGetOption("cut-speed", options->num_vendor, options->vendor)) != NULL)
    speed = atoi(val);
  if ((val = cupsGetOption("blade-offset", options->num_vendor, options->vendor)) != NULL)
    offset = atoi(val);

  papplLogJob(job, PAPPL_LOGLEVEL_INFO, "材料 %s: 刃圧 %d, 速度 %d, オフセット %d",
              options->media.type, force, speed, offset);
  snprintf(cmd, sizeof(cmd), "'%s' --dpi %u --force %d --speed %d --offset %d%s '%s' 2>&1",
           helper(), ctx->dpi, force, speed, offset, pen, path);
  if ((fp = popen(cmd, "r")) == NULL)
  {
    papplLogJob(job, PAPPL_LOGLEVEL_ERROR, "craftrobo を起動できません: %s", helper());
    goto done;
  }
  while (fgets(line, sizeof(line), fp))
  {
    line[strcspn(line, "\n")] = '\0';
    papplLogJob(job, PAPPL_LOGLEVEL_INFO, "%s", line);
  }
  status = pclose(fp);
  if (status != 0)
    papplLogJob(job, PAPPL_LOGLEVEL_ERROR, "craftrobo が失敗しました(終了コード %d)", status);
  else
    ok = true;

done:
  unlink(path);
  free(ctx->bits);
  ctx->bits = NULL;
  return (ok);
}


static bool
cr_rendjob(pappl_job_t *job, pappl_pr_options_t *options, pappl_device_t *device)
{
  ctx_t *ctx = (ctx_t *)papplJobGetData(job);

  (void)options; (void)device;
  if (!ctx)
    return (false);
  free(ctx->bits);
  free(ctx);
  papplJobSetData(job, NULL);
  return (true);
}


/* ロール紙。長さはジョブごとに決まるので、最小と最大だけ渡して
   あいだは PAPPL にカスタムサイズとして扱わせる */
static const char * const MEDIA[] =
{
  "custom_190x100_190x100mm",
  "custom_190x297_190x297mm",
  "roll_min_10x10mm",
  "roll_max_190x3000mm"
};

/* PAPPL の設定画面は素のキーで引く。CUPS が PPD を作るときは PWG の決まりに
   従って「属性名.値」で引くので、両方書いておく(片方だけだと英語のまま出る) */
static const char STRINGS_JA[] =
  "\"custom_190x100_190x100mm\" = \"ロール 190×100mm\";\n"
  "\"custom_190x297_190x297mm\" = \"ロール 190×297mm\";\n"
  "\"main-roll\" = \"ロール\";\n"
  "\"self-adhesive-film\" = \"カッティングシート\";\n"
  "\"labels\" = \"ラベル紙\";\n"
  "\"cardstock\" = \"厚手のシート\";\n"
  "\"pen\" = \"ペンで描く\";\n"
  "\"blade-force\" = \"刃圧(0=材料まかせ)\";\n"
  "\"cut-speed\" = \"速度\";\n"
  "\"blade-offset\" = \"刃先オフセット\";\n"
  "\"media\" = \"用紙\";\n"
  "\"media.custom_190x100_190x100mm\" = \"ロール 190×100mm\";\n"
  "\"media.custom_190x297_190x297mm\" = \"ロール 190×297mm\";\n"
  "\"media-source\" = \"給紙\";\n"
  "\"media-source.main-roll\" = \"ロール\";\n"
  "\"media-type\" = \"材料\";\n"
  "\"media-type.self-adhesive-film\" = \"カッティングシート\";\n"
  "\"media-type.labels\" = \"ラベル紙\";\n"
  "\"media-type.cardstock\" = \"厚手のシート\";\n"
  "\"media-type.pen\" = \"ペンで描く\";\n";


static bool
cr_driver(pappl_system_t *system, const char *driver_name, const char *device_uri,
          const char *device_id, pappl_pr_driver_data_t *d, ipp_t **attrs, void *data)
{
  int i;

  (void)system; (void)driver_name; (void)device_uri; (void)device_id; (void)data;

  papplCopyString(d->make_and_model, "Graphtec Craft ROBO CC200-20", sizeof(d->make_and_model));
  d->kind            = PAPPL_KIND_ROLL;
  d->ppm             = 1;
  /* format は設定しない。設定すると PAPPL は「生データも受ける」と解釈して
     printfile_cb を要求する。ここはラスタしか受けない */
  /* 8bit で受けて自分で半分に割る。1bit を許すとクライアントが網点にしてしまい、
     塗りつぶしが点の集まりになって輪郭追跡が壊れる */
  d->raster_types      = PAPPL_PWG_RASTER_TYPE_SGRAY_8;
  d->force_raster_type = PAPPL_PWG_RASTER_TYPE_SGRAY_8;
  d->color_supported = PAPPL_COLOR_MODE_MONOCHROME;
  d->color_default   = PAPPL_COLOR_MODE_MONOCHROME;
  d->orient_default  = IPP_ORIENT_NONE;
  d->quality_default = IPP_QUALITY_NORMAL;

  /* 600dpi。1画素 0.042mm で機械の1単位 0.05mm より細かい */
  d->num_resolution  = 1;
  d->x_resolution[0] = d->y_resolution[0] = 600;
  d->x_default       = d->y_default       = 600;

  d->num_media = (int)(sizeof(MEDIA) / sizeof(MEDIA[0]));
  for (i = 0; i < d->num_media; i ++)
    d->media[i] = MEDIA[i];

  d->num_source = 1;
  d->source[0]  = "main-roll";
  papplCopyString(d->media_default.type, MATERIAL[0].type, sizeof(d->media_default.type));
  d->num_type   = (int)(sizeof(MATERIAL) / sizeof(MATERIAL[0]));
  for (i = 0; i < d->num_type; i ++)
    d->type[i] = MATERIAL[i].type;

  /* 余白はデザイン側の余白で取る。ここで余白を作るとロール上の位置がずれる */
  d->borderless = true;
  d->left_right = 0;
  d->bottom_top = 0;

  papplCopyString(d->media_ready[0].size_name, MEDIA[1], sizeof(d->media_ready[0].size_name));
  papplCopyString(d->media_ready[0].source, "main-roll", sizeof(d->media_ready[0].source));
  papplCopyString(d->media_ready[0].type, MATERIAL[0].type, sizeof(d->media_ready[0].type));
  d->media_ready[0].size_width  = CUT_WIDTH;
  d->media_ready[0].size_length = 29700;
  d->media_default = d->media_ready[0];

  find_icons(d);

  d->rstartjob_cb  = cr_rstartjob;
  d->rstartpage_cb = cr_rstartpage;
  d->rwriteline_cb = cr_rwriteline;
  /* 印刷ダイアログには出ない(macOS は IPP Everywhere の決まった項目しか見ない)。
     設定画面 http://localhost:<ポート>/ から機械ごとの校正値として決める */
  d->vendor[d->num_vendor ++] = "blade-force";
  d->vendor[d->num_vendor ++] = "cut-speed";
  d->vendor[d->num_vendor ++] = "blade-offset";

  *attrs = ippNew();
  ippAddInteger(*attrs, IPP_TAG_PRINTER, IPP_TAG_INTEGER, "blade-force-default", 0);
  ippAddRange(*attrs, IPP_TAG_PRINTER, "blade-force-supported", 0, 30);
  ippAddInteger(*attrs, IPP_TAG_PRINTER, IPP_TAG_INTEGER, "cut-speed-default", 6);
  ippAddRange(*attrs, IPP_TAG_PRINTER, "cut-speed-supported", 1, 10);
  ippAddInteger(*attrs, IPP_TAG_PRINTER, IPP_TAG_INTEGER, "blade-offset-default", 18);
  ippAddRange(*attrs, IPP_TAG_PRINTER, "blade-offset-supported", 0, 40);

  d->rendpage_cb   = cr_rendpage;
  d->rendjob_cb    = cr_rendjob;
  return (true);
}


static pappl_pr_driver_t cr_drivers[] =
{
  { "craftrobo", "Graphtec Craft ROBO CC200-20", NULL, NULL }
};


static pappl_system_t *
cr_system(int num_options, cups_option_t *options, void *data)
{
  pappl_system_t *system;

  (void)data;
  system = papplSystemCreate(PAPPL_SOPTIONS_MULTI_QUEUE | PAPPL_SOPTIONS_WEB_INTERFACE |
                             PAPPL_SOPTIONS_WEB_LOG | PAPPL_SOPTIONS_WEB_NETWORK,
                             "Craft ROBO",
                             (int)cupsGetIntegerOption("server-port", num_options, options),
                             "_print,_universal",
                             cupsGetOption("spool-directory", num_options, options),
                             cupsGetOption("log-file", num_options, options),
                             PAPPL_LOGLEVEL_INFO,
                             cupsGetOption("auth-service", num_options, options),
                             /*tls_only*/false);
  if (!system)
    return (NULL);

  papplSystemSetPrinterDrivers(system, (int)(sizeof(cr_drivers) / sizeof(cr_drivers[0])),
                               cr_drivers, NULL, NULL, cr_driver, NULL);
  papplSystemAddStringsData(system, "/ja.strings", "ja", STRINGS_JA);
  /* 自前の初期化では TCP の待ち受けを自分で開く必要がある */
  papplSystemAddListeners(system, cupsGetOption("listen-hostname", num_options, options));
  return (system);
}


int
main(int argc, char *argv[])
{
  /* フッタを必ず渡すこと。PAPPL 1.4.12 は footer_html が NULL のまま
     papplClientGetLocString(client, NULL) を呼び、strcmp(NULL) で落ちる */
  return (papplMainloop(argc, argv, "1.0", FOOTER,
                        (int)(sizeof(cr_drivers) / sizeof(cr_drivers[0])), cr_drivers,
                        NULL, cr_driver, NULL, NULL, cr_system, NULL, NULL));
}
