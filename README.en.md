# Using the Craft ROBO from macOS

*日本語版は [README.md](README.md) にあります。*

Tools for drawing and cutting on the Graphtec **Craft ROBO CC200-20** cutting machine from
macOS. They convert SVG to GP-GL, the machine's own plotter language, and send it.

![caciocavallo cut from vinyl and transferred onto an aluminium plate](docs/transferred.jpg)

`caciocavallo` in Arial Black, cut at 170mm wide, weeded and transferred onto an aluminium
plate.

There are two ways to use this.

**From the command line there is nothing to install.** It runs on Python 3, which ships with
macOS, and hands the sending off to the stock CUPS USB backend. No libusb, no Inkscape.

```bash
./craftrobo cut.svg              # convert and send
./craftrobo -o out.gpgl cut.svg  # convert only
./craftrobo --selftest           # self-check
```

**As a printer, you install the package.** Then you cut from the Print dialog of any app.
Installing puts it in the printer list, so there is nothing to configure
(see [Using it as a printer](#using-it-as-a-printer)).

## What was measured on the machine (2026-12-27, CC200-20, firmware V5.00)

A **STABILO bal 98 (fine 0.3)** was put in the pen holder, the machine drew on paper, and the
result was scanned and measured.

| | designed | measured |
|---|---|---|
| rectangle | 60 × 40mm | 60.2 × 40.7mm |
| gap between shapes 70mm apart | 70.0mm | 70.1mm |
| circle diameter | 20.0mm | 19.8mm |
| ellipse (cut in vinyl) | 40.0 × 24.0mm | 40.1 × 23.9mm |
| rounded rectangle (cut in vinyl) | 50.0 × 40.0mm | 50.00 × 40.01mm |
| corner radii | 2 / 5 / 10 / 14mm | 2.6 / 4.7 / 9.8 / 13.5mm |

The radii all come out 0.3–0.5mm small because of how they were measured: from the corner to
the *nearest* ink, which sits half a line width inside.

Three values were settled by measurement.

- **1 unit = 0.05mm** (20 units/mm)
- **GP-GL X = paper feed (SVG y), GP-GL Y = carriage (SVG x)**
- **`FC` (cutter offset) 1 unit = 0.025mm.** `FC18` (= 0.45mm) is sent by default

### A pen that fits the pen holder

**A STABILO bal 98 (fine 0.3) goes straight in.** Loosen the holder's thumbscrew, push the pen
in, done — no shims, no modification. The barrel is a slim hexagon, so the holder clamps it
directly.

![A STABILO bal 98 in the Craft ROBO pen holder](docs/pen-holder.jpg)

**Every pen measurement in this README was drawn with this pen** — the dimensions table above
and the start-point gap in the overcut section (0.7–1.0mm) alike. With a different pen the gap
figures will move, since they depend on how the ink flows.

When using the machine as a printer, pick `pen` under Media Type in the Print dialog (see
[Where blade force and speed are set](#where-blade-force-and-speed-are-set)). That stops the
blade force and the cutter offset from being sent.

### Cutter offset (`FC`)

The blade tip sits behind its axis of rotation, so without compensation corners come out
rounded and a whisker is left on the opposite corner. 10mm squares were cut in A4 label stock
with varying `FC`, and the corner rounding was measured (1200dpi scan, worst of the four
corners; the whole thing was cut again in reverse order to rule out ordering effects).

| `FC` | corner rounding | cut in reverse order |
|---|---|---|
| 0 | 0.53–0.74mm | 0.47–0.51mm |
| 9 | 0.06–0.13mm | 0.13–0.38mm |
| 14 | 0.04–0.08mm | 0.02–0.06mm |
| 18 | **0.00mm** | 0.00–0.06mm |
| 22 | 0.00–0.02mm | 0.00–0.02mm |
| 27 | 0.00–0.02mm | 0.00mm |

The 0.47mm at `FC0` matches the 0.45mm nominal offset of a 45° blade. 22 and 27 also remove the
rounding, but too much offset pushes the corners outward: the measured width of the square
grows from 10.02mm at `FC0` to 10.23mm at `FC27`. So the default is **18**.

With `--pen` it sends `FC0`, because a pen has no cutter offset.

### Speed

**Slower leaves more uncut material at corners.** A sharp star (36° points) cut at `!1` / `!3` /
`!6` / `!10` came out with **the points tearing at 1 and 3, and weeding cleanly at 6 and 10**.

That is the opposite of intuition, but it follows: on a drag knife the tip trails behind the
axis and **is turned by the resistance of being dragged**, so at low speed it enters the corner
before it has finished turning.

The shape of the cut itself does not differ between 1 and 10 — scans look identical at the
points and along the straights. **The only difference is what is left uncut**, which a scan
cannot show. You have to weed it by hand.

The default is **6**. Both 6 and 10 are clean, so the slower one was taken, since material is
less likely to shift on a long job. (3 and 6 were not bracketed, so the real boundary may be 4
or 5.)

### Overcut

At the start of a cut the blade comes down still pointing the way it last went, so the first
0.5mm or so is not cut in the intended direction. Coming back around at the end, that leaves an
uncut sliver that tears when you weed it (worst when a corner is the start point). So **closed
shapes go once around and then retrace 1mm**. The retrace runs over a line already cut, so
nothing is added visually.

**The same thing happens with a pen.** Direction does not matter, but **the tool starts moving
before it is fully down**, so the start point gets a gap with no ink. Drawing on the machine
gave one such gap per contour, **0.7–1.0mm** long (speed 6 = 60mm/s; lowering the tool is a
solenoid kick of 5ms at full drive, then 60ms reduced). So the pen retraces too.

![An o drawn without overcut and with a 2mm overcut; the left one is broken at the top of each ring](docs/overcut-pen.jpg)

Left is without overcut, right is with the pen retracing 2mm. Same `o` both times: **one gap in
the outer ring and one in the inner ring**, each at that contour's start-and-end junction.

**The pen uses 2mm** (`PEN_OVERCUT`). A blade cuts the moment it is down, but a ballpoint then
needs the ball to roll before ink starts coming out, which eats more distance. 1mm also closed
the gap, but that is exactly as long as the measured gap, leaving no margin. It is drawn over
itself, so a longer retrace adds nothing visually.

GP-GL **has no wait command**. Pausing the stream to wait is not an option either — it would
trigger the 100-second stall described in "Too little data stalls it mid-job" below. Dropping to
`!1` (10mm/s) for the start shrinks the gap to 0.2mm but does not close it. Retracing is the
reliable fix.

The length was settled on the machine. A ø30 circle cut at 0 / 1 / 2 / 3mm **tore at 0mm, and
showed no difference at 1mm or more**. Curves are already broken into straight segments of
`FLAT` (0.2mm), so the retrace has to **span several points to cover 1mm**, not just one
segment — covering one segment only advances 0.2mm, which is why circles alone were unaffected
at first.

Note that circles keep **a small burr at the start point that you can feel** even with overcut.
Making it longer does not change that, so it is taken to be something that happens as the blade
is lowered and raised. It does not show up in the dimensions (a ø40 circle measured 19.983mm in
radius, with contour deviation at most 0.21mm around the whole circle).

## Cutting raster images

Give it a PNG and it cuts **the outline of the black areas**. The filled area becomes the
sticker shape, and enclosed white areas (the inside of an `a` or an `o`) become separate
contours as holes. A line drawing would be cut along both sides of every line, so **fill your
shapes**.

```
./craftrobo --dpi 600 design.png
```

Resolution is read from the PNG's `pHYs` chunk (`--dpi` if absent). The threshold is `--thresh`
(default 128; pixels darker than this are kept). Contours follow pixel boundaries and are then
simplified to within 0.05mm.

**The difference against going through vectors was measured.** `caciocavallo` at 170mm wide,
straight from SVG versus rasterised to 600dpi and contour-traced:

| | from SVG | from a 600dpi image |
|---|---|---|
| contours | 18 | 18 |
| points | 2508 | 709 |
| contour deviation | — | mean 0.034mm / max 0.062mm |

The worst deviation is **about the machine's own unit (0.05mm)**, so 600dpi is good enough in
practice. Most of the deviation is the half pixel (0.021mm) of fattening you get from tracing
around the outside of the filled pixels.

No dependencies were added. PNG decompression uses `zlib`, and the contour tracing and
simplification (Douglas-Peucker) are plain Python. Interlaced PNG is the one thing not
supported.

## Cutting text

`craftrobo` does not handle fonts. Convert to outlines first with the bundled `ttf2svg.py`.

```
./ttf2svg.py "/System/Library/Fonts/Supplemental/Arial Black.ttf" caciocavallo 170 cacio.svg
./craftrobo cacio.svg
```

Give a width in mm and the whole string is scaled to it (height follows). Simple glyphs only —
composite glyphs (accented characters and the like) are not handled. No kerning table either, so
letter spacing is the font's plain advance widths.

`caciocavallo` cut in Arial Black at 170mm wide, weeded and transferred with application tape,
measured **170.3 × 18.5mm** (designed 170.0 × 18.0mm). The counters of `a` and `o` and the dot
of the `i` all survive.

### Transferring onto the surface

Getting it from the application tape onto the surface you actually want it on is where this
went wrong. **Stick it down and peel, and the vinyl stays on the application tape instead.**
The tape's adhesive is stronger than the vinyl's.

This is what worked for an aluminium plate:

1. **Before applying it, press the application tape onto cloth a few times** to take some of
   the tack off
2. Once it is down on the surface, **burnish it firmly**
3. **Warm it**, then peel the application tape away

The photo at the top was applied this way, onto a brushed aluminium plate.

## Using it as a printer

`craftrobopappl` is a PAPPL printer application. It lets you cut from the Print dialog of any
macOS app, and presents the machine as **roll media, 190mm wide, length per job**.

It has been run on the machine. With the package installed, a 190×297mm job sent from Preview's
print dialog **cut in 80 seconds with no mid-job stall**. Switching material in the dialog does
change the blade force. It also shows up as a printer from an iPhone.

It turns the raster it receives into 1bit, hands it to `craftrobo` as PBM, and leaves contour
tracing, blade force and sending on the Python side. **The device is opened by `craftrobo`, not
by PAPPL**, so the queue's device-uri can be `file:///dev/null`.

### Building the package

```
./build-pappl-deps.sh      # once. builds the universal dependencies (7 min measured)
./build-pkg.sh 1.0
```

Install the resulting pkg and **the printer simply appears in the printer list**. The
postinstall script runs `craftroboapp add` as root, so it runs as a LaunchDaemon, available to
every user and before anyone logs in.

What comes out is **universal (arm64 and x86_64)** and runs on **macOS 11 and later** (the
installer declares that as its requirement, so older Macs are refused). The floor can be changed
with `CRAFTROBO_DEPLOY`.

It is built with `productbuild`, so double-clicking it shows **title, introduction, license and
conclusion** screens. The wording lives in `pkg/`. Signed and notarized, it opens on other Macs
as it is (the ticket is stapled to the pkg, so Gatekeeper passes it offline too).

| what goes in | where |
|---|---|
| printer application | `/usr/local/libexec/craftrobo/craftrobopappl` |
| conversion and sending | `/usr/local/bin/craftrobo` |
| managing the daemon | `/usr/local/bin/craftroboapp` |
| text-to-outline tool | `/usr/local/bin/ttf2svg` |
| printer icons | `/usr/local/share/craftrobo/icons/` |

Signing and notarization are best-effort: with no certificate you get an unsigned pkg.

```
CRAFTROBO_NOTARY=<notarytool profile name> ./build-pkg.sh 1.0
```

### Running it by hand

```
./build-pappl.sh /path/to/pappl-1.4.12
./craftroboapp add
```

`craftroboapp` registers it with launchd, so **it starts on login**. The settings page is at
http://localhost:8633.

```
craftroboapp add [name] [--port 8633]    register and start
craftroboapp list                        show status
craftroboapp remove [name]               delete the queue (the server stays)
craftroboapp stop [--purge]              stop the server
```

With `sudo` it becomes a LaunchDaemon, available to every user without anyone logging in.
**That is what the pkg installs.**

**`sudo` changes what you are looking at.** `craftroboapp list` without `sudo` only sees your own
LaunchAgent, so it reports the pkg-installed daemon as "not registered". Use `sudo` when you
mean the one the pkg installed.

```
sudo craftroboapp list      # the daemon the pkg installed
craftroboapp list           # the one you added yourself
```

### Where blade force and speed are set

The macOS print dialog only looks at the fixed set of IPP Everywhere attributes, so **custom
options cannot be shown**. What it can show is paper size, source, color, quality and **media
type**. So the blade force — the thing worth changing per job — rides on **media type**, the
same way a standalone cutter thinks about it.

| "Media Type" in the print dialog | blade force | blade cap it assumes |
|---|---|---|
| self-adhesive film (default) | 22 | 0.1mm |
| labels | 10 | **0.2mm** |
| cardstock | 26 | 0.2mm or more (not measured) |
| pen | **not sent** | swap in a pen (not a blade; it still overcuts) |

> **Blade force alone will not switch materials.** If the blade cap does not expose enough
> blade, no amount of force makes the blade reach, so it will not cut. With the 0.1mm cap left
> on and "labels" selected, forces of 18, 22 and 26 all failed to cut on the machine, while
> self-adhesive film cuts at that same 0.1mm cap and force 22.
> **Adjust the cap first when you change material.** The table above assumes you have.

The numbers themselves can be changed on the **settings page** (http://localhost:8633). They are
per-machine calibration, so you set them once.

| setting | range | default |
|---|---|---|
| blade force (0 = follow the material) | 0–30 | 0 |
| speed | 1–10 | 6 |
| cutter offset | 0–40 | 18 |

**Materials use the PWG standard keywords** (`self-adhesive-film` / `labels` / `cardstock`),
because a custom keyword shows up untranslated in the macOS print dialog. macOS ships CUPS 2.3,
which does not use `printer-strings-uri` — the display-name file a printer serves — when it
generates the PPD. With a standard keyword, CUPS's own dictionary localizes it. The settings
page is a different matter: PAPPL reads the strings file there.

**`pen` is the one custom keyword, left in English deliberately.** There is no standard keyword
for a pen. The closest, `stationery`, is "notepaper" in CUPS's dictionary, and picking
"notepaper" when you mean a pen tells you nothing. The single word `pen` is understandable even
untranslated. (That CUPS passes keywords it cannot translate straight through is easy to
confirm: another printer on the same Mac shows `com.brother-hagaki-plain-comside` verbatim.)

### The macOS queue is made without TLS

macOS CUPS picks the **`_ipps` (TLS)** record it finds over Bonjour, does not trust PAPPL's
self-signed certificate, and stops the queue (`cups-pki-invalid`). Jobs sit on the CUPS side and
never reach PAPPL.

TLS buys nothing when the client is the same Mac, so `craftroboapp add` creates a queue pointing
straight at `ipp://localhost:<port>/ipp/print/<name>`.

**iPhone and iPad do not need this workaround.** AirPrint on iOS uses `_ipp` (no TLS), so what
Bonjour finds works as is.

### The queue is always recreated

A PPD is fixed by **what the server advertised at the moment the queue was created**. If a new
version adds options but the queue is skipped because it already exists, **the PPD stays old**
and the options never reach the print dialog. This actually happened here: per-material blade
force was missing from the dialog and went unnoticed. So `craftroboapp add` **re-runs `lpadmin`
even when the queue exists**.

To fix one by hand:

```bash
sudo lpadmin -p CraftROBO -E -v ipp://localhost:8633/ipp/print/CraftROBO -m everywhere
```

**The icon does not follow along, though.** macOS fetches `printer-icons`, converts them to an
`.icns`, and writes the path into the PPD as `*APPrinterIconPath`. Upgrading to a version that
added icons and re-running `lpadmin` did not add that line. **Deleting the queue and adding it
again does bring the icon in.**

`craftroboapp add` stops short of that. Deleting the queue also throws away any defaults set
with `lpoptions`, which is not worth paying every time for an icon. A fresh install gets the
icon from the start anyway.

### Decisions on the printer application side

- It takes 8bit gray and thresholds at 128 itself. Allowing 1bit lets the client halftone the
  image, which turns a fill into a field of dots and breaks contour tracing
- Margins are 0 (borderless). Put margins in your design. Creating them here shifts the position
  on the roll
- `d->format` is not set. Setting it makes PAPPL read it as "raw data accepted too", which
  requires a `printfile_cb` and leaves the queue uncreatable

## The machine cuts as it receives

### Too little data stalls it mid-job

The machine's buffer is about 5KB. **If the job is smaller than that it fits entirely, and the
input ends the moment sending does.** The machine then stops while still mid-cut, and resumes on
its own about 100 seconds later.

Measured with the same shape, the same cut length (793mm) and the same position, varying only
how finely the data was divided:

| data | segments | bytes | until the cut finished |
|---|---|---|---|
| from raster (as is) | 584 | 5873 | **157–170 s** |
| from raster (split at FLAT) | 2396 | 23620 | **68 s** |
| from vectors | 2539 | 24268 | 49 s |

So `to_gpgl` **splits straight lines at the same FLAT interval as curves**. The shape does not
change by a micron; it only gains points. The data grows fourfold, but sending overlaps with
cutting so nothing is lost, and removing the 100-second stall makes it more than three times
faster.

Contours from raster have coarse segments (median 0.94mm, against 0.21mm from vectors), so this
matters most for them. "It did not stall early on" turned out to mean that back then everything
was cut straight from SVG.

The hypotheses that turned out wrong on the way here, all ruled out by measurement:

| suspected | the measurement that ruled it out |
|---|---|
| closing the USB handle | appending 16KB of empty commands to keep it open still stalls |
| motor overheating | reversing the contour order stalls after the same amount |
| cut position (left edge) | neither to the right (x70–172) nor to the left (x10–112) stalls |
| sheer data volume | the vector job, four times the bytes, is faster |

### It does not wait for the cut to finish

It used to poll with `ESC ENQ` and wait for the cut to end. That was removed. **When USB is
busy, the query itself never returns** (because of `accessoryupdaterd`). When that happens,
killing `craftrobo` leaves the query's backend alive as an orphan **still holding the machine**.
The next job waits behind it forever, and unplugging the USB cable does not recover it. This
happened.

Nothing is lost by not waiting. Sending advances under flow control as the machine cuts, so if
you send two jobs the second blocks on writing until the first has finished cutting. The order
takes care of itself.

### "Sent" is not "finished cutting"

`craftrobo` **exits when it has finished sending**. It does not wait for the cut (see the
section above). The time it prints is the time sending took, so **the machine goes on cutting
afterwards**.

Not knowing this and weeding immediately **makes you look at a part that has not been cut yet
and conclude it did not cut**. That happened plenty of times during development. Judge the end
of the cut by the machine's power button: blinking = working, steady = idle.

You can also ask with `ESC ENQ` (`\x1b\x05`): `0` = ready, `1` = busy. The carriage does not
move, so it works as a connectivity check with no material loaded. **`craftrobo` does not use
it**, though.

## Reading registration marks

The machine has an **optical sensor** and can cut contours around a printed design by
reading registration marks. `craftrobo` **does not implement this**. What follows is what
was found, and how far the machine was taken (2026-12-29).

The firmware has the feature:

```
TB71 -> '    0,    0'   sensor-to-knife correction (factory value)
TB98 -> '     1'
```

### Try Silhouette Studio first

**[Silhouette Studio](https://www.silhouetteamerica.com/software) (free, macOS build
available) recognises the CC200-20 and reads registration marks successfully.** It treats
the machine as "Silhouette (original), firmware 5.00" — matching the `V5.00` that `FG`
returns.

**If you just want the feature, this is the shortest path today.** Silhouette Connect, the
paid Illustrator plugin, lists Silhouette-branded machines only; the Craft ROBO is not
among them.

### A dirty sensor reads nothing at all

**This cost more time than anything else.**

On the borrowed unit, **Silhouette Studio could not read its own marks** — it went to the
top-left mark and gave up there. Many software settings were tried first. **Cleaning the
carriage fixed it on the first attempt.**

The sensor sits about 15 mm from the knife. **When marks are not read, suspect this first.**
The machine is twenty years old.

### Mark dimensions (measured from Studio's own printout)

| | |
|---|---|
| Shape | **Three L marks** (top left, top right, bottom left). No dot, no filled square |
| Arm length | **20 mm** (measured 20.1–20.4) |
| Line width | **0.5 mm** |
| Margin from the paper edge | **15.88 mm on all four sides** (0.625 inch) |
| Distance between marks (A4) | **178.24 mm** across the carriage / **265.24 mm** along the feed |

**The clear zone is larger than expected.** Studio hatches a **band across the full width
of the top of the page**, plus a square around the bottom-left mark, as areas where nothing
may be placed.

The CC200 manual states that **"if registration marks are used, the allowable width is
190 mm"**.

### The machine's coordinate frame (measured)

Measured by drawing `M0,0 D1000,0` and `M0,0 D0,1000`.

- **The origin is at the far-side left of the paper.** **+carriage = page right, +feed =
  page away from you** — the same handedness as SVG
- The origin lands roughly **(5.5 mm, 27.5 mm)** from the page's top-left corner, but
  **it moves every time the paper is loaded**

### The paper matters

**Plain copier paper was not read; sticker (label) stock was.** Same marks, same machine,
same software. When marks are not read, suspect the paper too.

### Commands (confirmed by capturing the official software's USB traffic)

Captured with USBPcap from Silhouette Studio on Windows. This is **every byte of one
successful run**.

```
FN0 ⏎ TB50,0 ⏎ TB99 ⏎
TB52,2 ⏎ TB51,400 ⏎ TB53,10 ⏎ TB55,1 ⏎ TB123,<feed>,<carriage> ⏎ TB99 ⏎
                                          <- searches for about 23 seconds
            <- '    0⏎' means success ('    1⏎' means failure)
\0,0 ⏎ Z<feed+1>,<carriage> ⏎ FX7 ⏎
!5 ⏎ FC0 ⏎ FE0,0 ⏎ FF0,0,0 ⏎ FF0,0,0 ⏎ FX7 ⏎
FC0 ⏎
M3094,887 ⏎ E0,2084,-1218,0,0,-2084,1218,0 ⏎ M3412,1204 ⏎
TB0 ⏎ L0 ⏎
\0,0 ⏎ M0,0 ⏎ FN0 ⏎ TB50,0 ⏎
```

`⏎` is `\x03` (ETX). **No `\x1b\x04` (ESC EOT) prefix is sent.**

What must not be got wrong:

- **`TB123` takes two arguments: the feed distance first, the carriage distance second**
- **`TB99` is sent twice** — before the parameters, and **again right after `TB123`**
- **`TB52` is `2`.** Studio treats this machine as an original Silhouette, but the value is
  not `0`
- Once the search succeeds, **cut coordinates are simply sent in the frame the marks
  define**. The work area passed to `Z` is roughly the distance between the marks
- Turn the transform off with `TB0` when finished

The four-argument `TB123` found in `inkscape-silhouette` is not what this machine is sent.

Other commands:

```
TB0        transform off        TB99       transform on
TB51,<n>   mark length          TB52,<n>   mark type
TB53,<n>   mark line width      TB55,<n>   scale
TB23,...   manual search        TB123,...  automatic search
TB71       read sensor offset   TB72,x,y   write it (+/-40, units of 0.05 mm)
```

### Notes for anyone verifying this

- **Polling with `ESC ENQ` is fine.** Studio polls once a second throughout the search.
  **Status replies are 2 bytes (`0⏎`, `1⏎`); the search result is 6 bytes (`    0⏎`,
  `    1⏎`)** — tell them apart by length
- A search takes **over twenty seconds**. Do not send anything else before its reply
- Judge it on paper. The most reliable test is to **draw the same figure before and after
  `TB0` on one sheet**: if the transform engaged, the origin moves between them
- A failed search **feeds the paper out**. Running attempts back to back will leave you
  testing with no paper in the machine

### The sequence has been reproduced on the machine

The sequence above was sent from macOS as-is, and **both the successful search (`    0`)
and drawing in the marks' frame were confirmed**. The search replied after 18 seconds.

It was checked by drawing a rectangle, in mark-relative coordinates, onto a sheet with
marks printed on it.

| | Commanded | Predicted on the page | Measured |
|---|---|---|---|
| Left | carriage 44.35 mm | 60.23 mm | **59.91 mm** |
| Right | 148.55 mm | 164.43 mm | **164.31 mm** |
| Top | feed 93.80 mm | 109.68 mm | **109.82 mm** |
| Bottom | 154.70 mm | 170.58 mm | **170.65 mm** |

**Agreement within 0.3 mm.** The transformed origin coincides with the reference mark's
corner.

**Taking the sheet out, reloading it and running the same job again drew in the same
place.** The two passes did not show up as separate lines; they fell inside the pen's own
0.15 mm stroke, the largest difference across the four edges being 0.40 mm. **Loading
error is absorbed** — which is the whole point of using marks.

### Deliberately not implemented, but kept implementable

**`craftrobo` will not get a registration-mark feature.** While
[Silhouette Studio](https://www.silhouetteamerica.com/software) is free, runs on macOS and
reads this machine's marks, there is no reason to build the same thing twice.

**It gets built when that stops being true.** Silhouette's own documentation already
contradicts itself — its supported-machine table lists the Craft ROBO while the same page
says Studio is not compatible with any other brand. This is a 2005 OEM machine. Support
will lapse. When it does, ordinary cutting still works through `craftrobo`, and **marks are
the only thing that disappears**.

This section is the insurance. **Once the official software is gone the capture can never
be taken again**, so it was taken while it could be.

The shape it would take is probably a pair of CLI subcommands. If one tool emits both the
printable file and the cut, **the two share a coordinate system by construction**.

```
craftrobo marks design.svg -o print.pdf   # design plus marks; print this
craftrobo cut --regmarks design.svg       # search, then cut in the marks' frame
```

The mark margin is the fixed 15.88 mm, so **both steps derive everything from the page
size**. No new file format, no metadata handed between steps.

```
TB123 arguments = (page height - 2*15.88, page width - 2*15.88) * 20
cut coordinates = design coordinates - (15.88, 15.88)
```

**Do not put this in the printer queue.** What reaches the queue is a converted page, with
no record of where the marks were printed; printing goes to a different printer entirely,
so nothing guarantees the two paths agree on a coordinate system. The twenty-second wait
and reporting a failed search both sit badly in a queue as well.

## Not verified yet

- **Blade force for any other material.** Only these were measured. Expect to measure again per
  material

| material | blade cap | force that cuts |
|---|---|---|
| 0.08mm self-adhesive vinyl | 0.1mm | **16–26** (default **22**) |
| A4 label stock | 0.2mm | 8–11 (12 and up goes through the backing) |
| A4 label stock | **0.1mm** | **no force cuts it** (18, 22 and 26 all score only) |

  The default sits above the middle of the range (21) because **small and large designs need
  different force**. A 10mm square cuts from 16, but 170mm-wide text **left material uncut twice
  in a row at 20**, and 22 fixed it (reproducible with the same image at the same coordinates;
  it does not reproduce on a short two-line job). Leave more margin for larger designs.

  **Blade force assumes a given blade cap setting.** If the cap exposes too little blade, no
  force cuts at all (the third row above). Conversely, if the cap is about as thick as the
  material, depth cannot be limited mechanically and you enter **the unstable region where force
  decides depth**. Cutting A4 label stock at cap 0.2mm and force 10 gave "scored only", "sticker
  only" and "through the backing" all within the same job. **Adjust the cap first when you
  change material.**

  Other conditions it was measured under. Different conditions mean measuring again.

  - The holder is in the "**not using a cutting mat**" position (lug toward you; see the label on
    the machine)
  - The blade is borrowed and its wear is unknown. It has not been re-verified with a fresh blade

  The machine **remembers the last blade force and speed it was given**, so `craftrobo` sends
  `FX` and `!` every time even when `--force` and `--speed` are omitted. That way a previous
  job's settings cannot carry over and cause an accident

- **That 2mm beats 1mm.** At 2mm, all 12 letters on both lines came out with zero gaps — but
  **1mm also gave zero everywhere once ink was flowing** (only the first line at 1mm kept
  0.68–0.89mm; the second line at the same setting closed completely). 2mm and the ink flow
  changed at the same time, so the two are not separated. **The main culprit behind the pen gap
  is ink flow**, and 2mm is margin for the fact that the measured gap reached 1.00mm
- **Top speed on long jobs or heavy material.** Speed was only compared on designs that fit in a
  50mm square
- Ellipses (`rx≠ry`) and rotated arcs
- Machines other than the CC200-20

## What was learned

- **This machine is USB printer class** (class 7 / protocol 2). libusb was prepared on the
  assumption it was vendor-specific; it was not needed
- **macOS has dropped raw queues** (`lpadmin -m raw` is refused as "not supported"). Instead you
  can call `/usr/libexec/cups/backend/usb` directly and send without creating a queue at all
- `lpinfo -v` **sometimes does not list this machine** (right after sending, for instance). So it
  retries a few times and remembers the URI that worked in `~/.cache/craftrobo-uri`
- Queries do not move the carriage, so you can check connectivity with no material loaded

```
ESC ENQ → '0'      status (ready)
FG      → 'V5.00'  firmware
```

## License

MIT
