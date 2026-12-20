# Case

A 3D-printed case for the Waveshare ESP32-S3-Touch-LCD-3.5B with room for a
1200 mAh battery. It is one tray, 96.6 × 65.2 × 20.1 mm: the screen's glass
closes the top, and four screws from below hold everything together.

Only the **PWR** button can be reached from outside. OpenSlate does not use the
board's BOOT and RST buttons, so the wall covers them. If you ever need one, for
example to recover a board that no longer answers over USB, take out the four
screws and lift the board out.

## Choose a button style

The two cases are the same apart from the power button.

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

The design is made for an online print service. These settings, ordered from
JLC3DP, gave a good fit and a good button in both styles:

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
| Waveshare ESP32-S3-Touch-LCD-3.5B (SKU 31137) | 1 | The version **without** a case |
| 3.7 V LiPo battery, 603450, about 1200 mAh | 1 | 6 × 34 × 50 mm or smaller, with built-in protection and a 1.25 mm 2-pin plug |
| M2 × 10 mm screws, button or pan head | 4 | **Never longer than 10 mm**: they can reach the back of the screen |
| Double-sided foam tape, about 0.5 mm thick | 1 | Cut to 34 × 50 mm |

## Put it together

1. **Check the battery plug first.** Find the socket marked **BAT** on the back
   of the board, near the USB-C end and across from the buttons. Do not use
   RTC_BKP right beside it, whose "+" is on the other side, or SPK by the
   buttons. The battery's red wire must line up with the "+" at the BAT socket.
   Sellers do not all wire these plugs the same way, and **a reversed battery can
   damage the board**.
2. Lay the battery flat between the low ribs on the floor, with the wires
   leaving through a gap at one end. Put the foam tape on top of it.
3. Plunger case only: drop one pin into the hole from the inside, with its wide
   end toward the inside.
4. Plug the battery into the BAT socket. Lower the board in, screen up, with the
   USB-C port toward its opening, until the glass is flush with the rim. Make
   sure no wire is pinched.
5. Turn the case over and drive in the four screws, snug but not tight.

## Change the design

`openslate_case.scad` is an [OpenSCAD](https://openscad.org) file with every
size at the top. To open the wall for another button, add its position to
`btn_x`. Then export the parts again:

```sh
cd case
for p in case_flex case_plunger plunger_sprue; do
  openscad -o openslate_$p.stl --export-format binstl -D "part=\"$p\"" openslate_case.scad
done
```
