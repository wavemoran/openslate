# Case

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/assembly/dark/D-finished-dark.png">
  <img src="../docs/images/assembly/light/D-finished-light.png" width="700" height="525" alt="Finished OpenSlate with the four-player counter on its screen, the USB-C opening on a short end and the power button, which is also the back button, on a long side">
</picture>

A 3D-printed case for the Waveshare ESP32-S3-Touch-LCD-3.5B with room for a
1200 mAh battery. It is one tray, 96.6 × 65.2 × 20.1 mm, about the size of a
deck of cards. The screen's glass closes the top, and four screws from below hold
everything together.

Only the **PWR** button can be reached from outside. It turns OpenSlate on, a short
press goes back, and holding it for 2 seconds turns OpenSlate off. The board's
BOOT and RST buttons are not used, so the wall covers them. If you ever need one,
for example to recover a board that no longer answers over USB, take out the four
screws and lift the board out.

## Choose a button style

The two cases are the same apart from the power button.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/assembly/dark/E-choose-your-button-dark.png">
  <img src="../docs/images/assembly/light/E-choose-your-button-light.png" width="700" height="394" alt="The two cases side by side. Flex: a springy tab, built in, fewest parts, print in nylon. Plunger: a separate pin that sticks out, easy to feel, works in resin.">
</picture>

| | Flex | Plunger |
|---|---|---|
| What it is | A thin, springy tab cut into the wall | A round hole with a small separate pin |
| Files | `openslate_case_flex.stl` | `openslate_case_plunger.stl` and `openslate_plunger_sprue.stl` |
| Parts to print | 1 | 2 (the pins come on a snap-off bar) |
| Assembly | Nothing to add | Drop the pin into its hole from the inside before the board goes in |
| Looks | Almost flat, with a U-shaped gap around the tab | A small round button that sticks out about 1 or 1.5 mm |
| Material | Needs one that bends without breaking, such as MJF nylon | Also works in stiff materials, such as resin |
| Watch out for | The tab is only 0.8 mm thick, and bends with every press | The pin is tiny and easy to lose, and may rattle a little |

**Choose flex** if you order the case in nylon and want the fewest parts. It is
the simplest build, and the one to pick if you are not sure.

**Choose plunger** if you print in resin or another stiff material, if you want a
button you can find by touch, or if you would rather replace a small pin than a
whole case should the button ever wear out.

The pins come in two lengths, two of each, so you can pick the one that feels
better and keep a spare.

## Print it

The design is made for an online print service. I printed mine
at [JLC3DP](https://jlc3dp.com/). These settings gave a good fit and a good button
in both styles:

| File | Process | Material | Color | Finish |
|---|---|---|---|---|
| `openslate_case_flex.stl` | MJF | PA11-HP nylon | Black | None |
| `openslate_case_plunger.stl` | SLA (resin) | JLC Black Resin | Black | General sanding |
| `openslate_plunger_sprue.stl` | MJF | PA11-HP nylon | Black | None |

Those prints had openings for all three buttons. The files here only close the
BOOT and RST openings and change nothing else in the case. PA12 nylon should
also work for the flex case, but it bends less.

- The files are in millimeters. Check that the shop's preview shows
  96.6 × 65.2 × 20.1 mm.
- The shop may warn about a thin wall on the flex case. That is the button tab,
  and it is meant to be thin.
- For resin, ask the shop to keep supports off the recess for the glass, the
  ledge under it and the inside walls. Resin can soften in a hot car.
- Home (FDM) printing is untested. A flex tab printed upright bends across its
  layers and is likely to snap, so the plunger case is the better one to try.

## Other parts

| Part | Quantity | Notes |
|---|---|---|
| [Waveshare ESP32-S3-Touch-LCD-3.5B](https://www.waveshare.com/esp32-s3-touch-lcd-3.5b.htm?sku=31137) (SKU 31137) | 1 | The version **without** a case |
| 3.7 V LiPo battery, 603450, about 1200 mAh | 1 | 6 × 34 × 50 mm or smaller, with built-in protection and a 1.25 mm 2-pin plug. [This is the one I used](https://www.ebay.com/itm/287483623286) |
| M2 × 10 mm screws, button or pan head | 4 | **Never longer than 10 mm**: they can reach the back of the screen. Try your local hardware or craft store |
| Double-sided foam tape, about 0.5 mm thick | 1 | Cut to 34 × 50 mm. Try your local hardware or craft store |

The links are the parts I used, not the only ones that work. Listings change, so
compare the size and plug before you buy, and check the plug's wiring when the
battery arrives (step 1 below).

## Put it together

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/assembly/dark/A-exploded-dark.png">
  <img src="../docs/images/assembly/light/A-exploded-light.png" width="700" height="525" alt="Exploded view, top to bottom: screen and board, foam tape, battery with its red and black wires, the case, and four M2 x 10 mm screws that go in from below">
</picture>

You need a small screwdriver. If OpenSlate is already installed, turn the board
off first: hold PWR for 2 seconds, then unplug USB-C.

### 1. Check the battery plug

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/assembly/dark/B1-check-the-plug-dark.png">
  <img src="../docs/images/assembly/light/B1-check-the-plug-light.png" width="700" height="525" alt="Back of the board with the BAT socket highlighted near the USB-C end, across from the buttons. RTC_BKP and SPK are crossed out. Right: the red wire is on the plus side, away from the USB-C end. Wrong: the red wire is on minus. Warning: Red must meet +. Reversed wires can damage the board.">
</picture>

Find the socket marked **BAT** on the back of the board, near the USB-C end and
across from the buttons. Do not use RTC_BKP right beside it, whose "+" is on the
other side, or SPK by the buttons.

The battery's red wire must line up with the "+" at the BAT socket. Sellers do
not all wire these plugs the same way, and **a reversed battery can damage the
board**. If red is on the wrong side, do not plug it in.

### Plunger case only: add the pin

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/assembly/dark/F-plunger-pin-dark.png">
  <img src="../docs/images/assembly/light/F-plunger-pin-light.png" width="700" height="525" alt="Plunger case only, before step 2: the pin goes into its hole from inside the case. The wide end stays inside, between the wall and the PWR button, and the other end sticks out.">
</picture>

Push one pin into the hole from the inside, with its wide end toward the inside.
Do this before the battery goes in. With the flex case, skip this step.

### 2. Lay in the battery and foam tape

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/assembly/dark/B2-battery-and-foam-dark.png">
  <img src="../docs/images/assembly/light/B2-battery-and-foam-light.png" width="700" height="525" alt="The battery goes down between the ribs on the floor of the case with its wires toward the USB-C end, and the foam tape goes on top of it">
</picture>

Lay the battery flat between the low ribs on the floor, with the wires leaving
through the gap at the USB-C end. Stick the foam tape on top of it.

### 3. Plug in the battery

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/assembly/dark/B3-connect-the-plug-dark.png">
  <img src="../docs/images/assembly/light/B3-connect-the-plug-light.png" width="700" height="525" alt="The board is held just above the case, screen up, while the battery plug is pushed into the BAT socket with the red wire on plus">
</picture>

Hold the board just above the case, screen up, and push the plug into the BAT
socket. Red goes on "+", as in step 1.

### 4. Lower the board

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/assembly/dark/B4-lower-the-board-dark.png">
  <img src="../docs/images/assembly/light/B4-lower-the-board-light.png" width="700" height="525" alt="The board is lowered into the case, screen up, with USB-C toward its opening, until the glass is flush with the rim. Warning: Don't pinch the wires.">
</picture>

Lower the board in, screen up, with the USB-C port toward its opening, until the
glass is flush with the rim. **Don't pinch the wires.**

### 5. Add the screws

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/assembly/dark/B5-screws-dark.png">
  <img src="../docs/images/assembly/light/B5-screws-light.png" width="700" height="525" alt="The case from below, with four M2 x 10 mm screws going into its corners, snug but not tight. Warning: Never use screws longer than 10 mm. They can reach the screen.">
</picture>

Turn the case over and drive in the four M2 × 10 mm screws, snug but not tight.
**Never use screws longer than 10 mm**: they can reach the back of the screen.

## Change the design

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/images/assembly/dark/C-cross-section-dark.png">
  <img src="../docs/images/assembly/light/C-cross-section-light.png" width="700" height="503" alt="Cross-section: each screw goes up through the floor and a post into a standoff on the board and pulls the board down, so the glass presses onto the 2 mm ledge. The battery and foam tape lie between the floor and the board.">
</picture>

There is no lid. The screws pull the board down, so the glass presses onto the
ledge and closes the case. Keep that in mind if you change the height of the
posts, the ledge or the floor: they decide how far the screws reach.

`openslate_case.scad` is an [OpenSCAD](https://openscad.org) file with every
size at the top. To open the wall for another button, add its position to
`btn_x`. Then export the parts again:

```sh
cd case
for p in case_flex case_plunger plunger_sprue; do
  openscad -o openslate_$p.stl --export-format binstl -D "part=\"$p\"" openslate_case.scad
done
```
