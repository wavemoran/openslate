# OpenSlate UI spec

OpenSlate is open-source firmware for a 1–4 player touch-screen **damage counter for Star Wars: Unlimited**. It runs on a Waveshare ESP32-S3-Touch-LCD-3.5B (320 × 480 IPS, capacitive touch) in a printed case, lying flat on the table between the players. It is the rectangular sibling of OpenPuck (a round 1–2 player counter) and shares its look and habits.

This spec describes the screens as the firmware draws them. The folder also holds the original v0.1 design:

- `screens/*.png`: every screen at exact device pixels (1:1). They are the source of truth for layout **except where an owner decision below says otherwise**; the decisions are newer, and the pictures were not redrawn. `tools/golden.py` lists the scenes that differ and why.
- `html/*.html`: the same screens as plain HTML/CSS. Open one in a browser, or read it for exact positions, sizes and colors.
- `icons/*.png`: the six aspect icons (vigilance, command, aggression, cunning, villainy, heroism). `tools/gen_images.py` converts them to small bitmaps for the firmware.

---

## 1. Hardware constraints

| Topic | Fact | Consequence |
| --- | --- | --- |
| Screen | 3.5" IPS, 320 × 480 native (portrait), ~165 ppi | 1 px ≈ 0.15 mm. Touch targets ≥ 44 × 44 px (~7 mm). |
| Color | RGB565 | No alpha blending in the design: every tint is a solid, pre-blended color. No gradients (they band). |
| Display bus | QSPI, ~40 MHz, **no hardware rotation** | Sending a full frame takes about 19 ms, plus drawing. Redraw only what changed (one panel's number, the hub's time). No full-screen animated transitions. |
| Touch | Capacitive, polled over I2C | Generous targets. Multi-touch: two fingers are supported (the controller reports two with stable ids), so two players can tap at the same moment and both count; three or more are not tested. |
| Buttons | Power (hold 0.5 s shows the power-off screen, hold 2 s = off, short press = **back**), BOOT, reset, all on one long edge | Every screen still needs an on-screen way back. |
| Fonts | One family, Atkinson Hyperlegible Next **Bold**, pre-rendered at fixed sizes | Eight sizes (below). The 236, 200 and 88 px sizes only need digits and `+ −`. |

Panels face different players, so text is drawn at 0° or 180°. The display has no hardware rotation, so this is done in software, and only what changed is redrawn (see `docs/hardware.md`).

## 2. Tokens

| Token | Hex | Use |
| --- | --- | --- |
| BG | `#000000` | Screen background |
| PANEL | `#171724` | Neutral button fill, list row fill |
| LINE | `#262636` | Row borders, idle tracks |
| LINE_STRONG | `#3A3A52` | Dividers, unselected borders |
| BONE | `#ECEBF5` | Primary text, the mark's outline, hub outline |
| MUTED | `#9A98B3` | Secondary text, −/+ hints, value lines |
| VIOLET | `#A08CFF` | The only action color: primary buttons, selection |
| VIOLET_INK | `#0E0820` | Text on violet |
| VIOLET_LINE | `#605499` | Outlines of interactive pills |
| VIOLET_PRESSED | `#13111F` | Pressed band in menus, selected tile fill |
| AMBER | `#FFB547` | **Only** the seams between players and the running change |
| OVERTIME | `#FF7A59` | Timer overtime |
| DIM_SEAM | `#3A2A10` | Seams on the board dimmed behind the ring menu |
| DIM_NUMBER | `#1B1B26` | Damage numbers dimmed behind the ring menu |

**Player color presets** (same as OpenPuck). Each player has a background and a text color.

| Preset | Background | Text |
| --- | --- | --- |
| Default | `#000000` | `#FFFFFF` on cards, `#ECEBF5` on the counter |
| Blue / Green / Red / Yellow background | `#3B8FC9` / `#22A05A` / `#C8372D` / `#E0B43C` | `#FFFFFF` (Yellow: `#000000`) |
| Blue / Green / Red / Yellow text | `#000000` | `#4FA8E0` / `#3FC07A` / `#E5534B` / `#E8C04A` |
| Custom | any swatch | any swatch |

On a panel that isn't the default, all of that panel's chrome (name, −/+ hints, running change) uses the panel's text color. On default panels the hints are MUTED and the running change is AMBER.

**Type scale** (Atkinson Hyperlegible Next Bold): 236 (damage, 1P), 200 (damage, 2P), 88 (damage in small frames), 64 (big card numbers, e.g. timer), 28 (running change, −/+ hints, card headings, the 1P name), 22 (the 2P name; the second 1P name size), 17 (other names, labels, buttons), 13 (secondary text).

## 3. Seating and panel geometry

Seams are 2 px AMBER. Seat order: see the owner decision below. Each panel is laid out in **its player's own frame** (as if upright for them), then rotated into place.

| Players | Board | Panels (screen coords) | Player frame |
| --- | --- | --- | --- |
| 1 | Landscape 480 × 320 | One panel, upright | 480 × 320 |
| 2 | Portrait 320 × 480 | P1 near (bottom) `0,241 320×239` upright; P2 far (top) `0,0 320×239` at 180° | 320 × 239 |
| 3 | Landscape, the 4P board with one empty seat | P1 near-left and P2 near-right upright, P3 far-left at 180°; the far-right seat is empty (black, not a counting target) | 239 × 159 |
| 4 | Landscape 2 × 2 | P1 near-left upright, P2 near-right upright, P3 far-left 180°, P4 far-right 180°; each 239 × 159 | 239 × 159 |

**Owner decision (2026-11-21):** the T-shaped 3P layout and its 90° end seat were dropped. Three players use the 4P board with one seat empty, so no panel, card or menu is ever drawn at 90°. The `07` ring and the "3P end seat" setting in the pictures no longer apply. The firmware uses LVGL 9.6, like OpenPuck.

**Owner decision (2026-11-30): seat order.** The seats are numbered from the near side (the bottom half, rotation 0) and then the far side (the top half, rotation 180), left to right as seen from the near side. 4P: P1 near-left, P2 near-right, P3 far-left, P4 far-right. 3P: the same board with the far-right seat empty. 2P: P1 near (bottom, upright), P2 far (top, 180°). 1P is unchanged. This replaces the clockwise order shown in the reference PNGs (`03`, `04`, `05`, `06`, `07` and anything else that shows a board), and the default names and colors below (§7) replace theirs too: the PNGs in `docs/design/screens` predate these decisions and still show the old order. `tools/golden.py` lists the scenes that deviate for this reason.

## 4. Counter panel

Coordinates are in the player's frame. "Small" = 239 × 159, "big" = 320 × 239 (2P).

| Element | Small frame | Big frame |
| --- | --- | --- |
| Aspect icons | Up to 3, 16 × 18 each, **stacked vertically**, gap 3, top 10 / left 10 | 28 × 32, gap 3, top 12 / left 6 (1P: 40 × 45, gap 4, top 14 / left 16) |
| Name | 17 px, centered horizontally, top 10 | 2P: 22 px, right 12, top 12. 1P: 28 px, centered, top 22 |
| Running change | 28 px, centered, top 30 | 28 px, centered, top 52 (1P: top 62) |
| −/+ hints | 28 px, left 12 / right 12, vertically centered in the area below `top 30` | left/right 16, area below `top 65` |
| Damage | 88 px, centered in the area below `top 30` | 2P: 200 px, centered in the area below `top 65`. 1P: 236 px, centered in the area below `top 37` |

Placement rules (these came out of review, so follow them):

1. **Icons sit top left.** They move to the **top right** only where the center hub would cover them. Today that's P2 (near-right) and P3 (far-left), the same in 3P and 4P. Compute it from the hub's rectangle, don't hard-code it.
2. **The name is centered at the top** in 1P, 3P and 4P, clear of the hub.
3. **In 2P the names sit top right** (right 12), because the hub sits on the seam at the center of both frames' top edges.
4. **2P battery** (when enabled) sits on the seam at the far right: right 6, vertically centered on the seam, BG behind it, 13 px MUTED "80%" plus a battery glyph.

5. **Long names (owner decision 2026-12-19; up to 16 characters).** The name takes the largest size that fits, then the next: in 1P 28 px first, then 22, 17 and 13 px, then 13 px cut with "…"; in 2P 22 px first, then 17 and 13 px, then 13 px cut; 3P and 4P 17 px first. 1P, 3P and 4P (centered): the room is the widest span symmetric around the panel's center that stays 8 px from the icons, the hub, the panel edge and, in 1P, the battery. 2P (right aligned, ending at right 12): 22 px beside the hub if it fits with 8 px to spare (98 px); otherwise the name moves down to 8 px below the hub's edge (frame y 29, clear of the icons; the running change starts at 52) and keeps 22 px there if it fits (266 px), moving down is preferred over shrinking beside the hub; only then 17 px, 13 px and "…". The name's touch target follows the text (8 px past it on each side, at least 44 wide) and is 44 px tall. The same fallbacks apply wherever a name is shown: History (the name stops 8 px short of the change column), the player card's name row, the keyboard field (a long name shows its end, with "…" at the start), and the custom color preview (the number after the name stays whole). The decisions are `slate_layout_name_fit` / `slate_name_size` / `slate_name_keep`; `main/ui_text.c` measures and cuts.

**Bigger numbers (owner decisions 2026-12-19, three times).** 2P went from 128 to 188 and then 200 px (200 is the largest that lets the number sit 6 px or more higher than at 188 with 8 px clear of the running change; 204 would have allowed only 5), 1P from 128 to 236 px. The running change in 2P sits at top 52 (it clears a 22 px name below the hub by 8 px with a descender, 13 without) and the damage areas start at top 65 (2P) and top 37 (1P). In the 2P near seat the number's center is 6.5 px higher than at 188. Measured with 88, 99 and 20, 1 to 3 icons and a +20 running change: 1P keeps 12 px from the running change above and 13 px from the pill below; 2P keeps 8 px from the running change, 17 px from the panel edge, 10 px from the 28 × 32 icons (third icon included) and 12 px from the − hint; the name keeps 8 px or more from the hub (2P, below it), the icons, the battery and the running change (22 px in 1P). The −/+ hints stay on the number's middle line. 3P and 4P keep 88 px.

**2P facing (owner decision 2026-12-19).** Setting "2P facing" (in the Game setup card, see card 09/10): **Opposite** (default; P2's panel is turned 180 toward the far player, exactly as before) or **Same way** (both panels upright for P1). Same way changes only how P2's panel is drawn and read: P2 stays the far panel with its own seat, colors, score, history and timer; its minus is on P1's left and its plus on P1's right, and the tap and hold areas are the halves of what is drawn. In the upright far panel the frame's top is the panel's far edge and the hub and the seam battery are at its **bottom**, so the layout is its own: aspect icons 28 × 32 top left (top 12, left 6), the name right aligned in the top row (22 px if it fits in the 266 px between the icons and the right margin; the name never moves below the hub there), the running change at top 37, and the damage area from top 60 down to the hub's top (frame y 218), the 200 px number centered in it. Measured (88/99, +3/+20, 1 to 3 icons): the 200 px numbers and 22 px names of the other seat fit unchanged. The name ends 13 px (10 with a descender) above the running change, the number keeps 10 px from the running change above and 10 px from the hub below (the seam battery sits lower), 44 px from the left and right edges (10 px from the icons) and 12 px from the −/+ hints. Everything opened from P2's panel (player card, color, keyboard, ring menu, hints, History) faces P1, because it follows the panel's rotation; names off and the hold on the name's spot work the same (the spot is at the top right of the screen). The hub opens the ring for P1 as always. 1P, 3P and 4P are unaffected. The choice is saved the moment it is tapped and the board uses it when the card closes (Back or Start); changing only the facing never starts a game and changes no score, timer or history.

**Underline on 6 and 9 (owner decision 2026-12-19, as OpenPuck does).** A damage number that reads as a different number turned 180 degrees (6, 9, 66, 68, 86, 89, 98, 99 and so on; not 0, 8, 60, 69, 88, 90 or any number with another digit; the rule is `slate_number_rotation_ambiguous`) has a line under it, so the player across the table can tell 6 from 9. The line is a plain rounded bar in the number's color (no alpha), 70 % of the text's width, centered, on the number's own below side: under the digits as that player sees them, so on the far side of the screen for a turned panel (the top for the far seats in 2P, 3P and 4P). It starts a gap below the digits' ink (the font's baseline plus the overshoot of the digits shown, since 6 and 8 round below it): thickness 7 and gap 4 at 236 px (1P), 6 and 5 at 200 px (2P), 4 and 4 at 88 px (3P and 4P). It stays 3 px clear of what lies below it (the 1P pill at top 272, the hub in the upright P2 frame at 218) and 8 px from the screen edge; if that room is short the gap shrinks to 3 and then the thickness to 4 (`slate_underline_place`; never needed at these sizes). The running change sits on the other side of the number (above it in the player's frame), so the line never meets it; the hints, name, icons, hub and seams are likewise out of its way. Measured: 1P gap 4 to the digits and 4 px to the pill; 2P gap 5 to the digits and 8 px to the screen edge (3 px to the hub in P2 upright); 3P and 4P gap 4. The line follows the number on every change (hidden for 10, back for 9), the player's text color and the dimming behind the ring menu (it goes DIM_NUMBER with the number); only a change of the number or the seat moves or hides it.

Behavior:

- **Damage** starts at 0, + adds and − takes away. It stays between 0 and 99, so it's never more than two digits.
- **Counting:** tap the + half = +1, the − half = −1. **Press and hold** a half (about 450 ms) = one jump of 5, +5 on the + half and −5 on the − half; nothing more happens while the finger stays down (no repeat), and holding again gives another 5. Dragging or swiping changes nothing. Both a tap and a hold count on the half where the finger went down, even if it moved: a short press that drifts or slides is still one tap, and a hold that drifts is still one ±5. A tap flash confirms each tap and each hold. **Owner decision (2026-11-30, after trying the board):** this replaces hold-to-repeat, the Hold step setting and drag counting. Counting mode per player count: left/right halves (default) or bottom/top halves.
- **Running change:** shows "+3" / "−2" (the net of the current burst of taps) and fades out shortly after the burst ends.
- **Hold the name** to open that player's card.
- There is no defeated state yet (base HP isn't tracked).

### 1 player (`02-counter-1p`)

Landscape, black. Aspect icons stack down the top left (**40 × 45**, owner decisions 2026-12-19, twice; gap 4, top 14, left 16, generated from the same art; three icons end at y 157, 20 px above the − hint). The name is centered at top 22 in **28 px** (owner decision 2026-12-19, then 22, 17 and 13 px if it does not fit; the 2P name is 22 px, 3P and 4P keep 17 px), the battery top right (13 px, can be hidden in Settings). The running change is centered at top 62 and the damage at 236 px, centered in the area below `top 37` (about 18 px lower than the screen's center, so a two-digit number keeps 12 px from the running change and 13 px from the pill). The timer is a pill at `186,272 108×32` (solid BG fill, 2 px VIOLET_LINE border, radius 16, a pause glyph plus "41:08" in BONE, OVERTIME red when over). The **menu button is the OpenSlate mark**, 44 px, inside a 52 × 52 target at the lower right (right 8, bottom 8), on a solid BG rounded rectangle (the mark's outline plus 4 px all round: 52 × 41, radius 11). Owner decision 2026-12-19: both stay readable on light backgrounds (white, yellow); on the default black they are invisible against the board. The battery keeps the player's text color, which the color presets already make readable on every background.

## 5. Hub (2–4 players)

A slate-shaped button, **84 × 44**, 2 px BONE border, radius 8, BG fill, with the time left as `mm:ss` (17 px, BONE). There's no progress bar. With the timer off, it shows the mark instead. It's **centered on the seams**: on the middle seam in 2P (`118,218`), on the T junction in 3P (`198,138`), on the seam crossing in 4P (`198,138`). The hub is **never a counting target**. **Hold it** to open the ring menu. In overtime the time counts up as `+03:12` and turns OVERTIME.

**Battery in the hub (3P and 4P; owner decision 2026-12-19).** The Battery setting (Off / Icon / Icon + %) shows in the hub. Timer and battery: the time moves up (top of the 80 × 40 inside) and the battery sits under it, centered: 13 px MUTED "80%" and an 18 × 9 glyph. Timer off and battery (owner decision 2026-12-19, replacing the large centered battery): the OpenSlate mark, scaled to 28 px wide (21 px tall), where the time would be, and the battery under it exactly as with the timer on (same size, color and place; Icon: the glyph alone). Nothing touches the border (at least 6 px in every state, also for "100%" and `+03:12`). Battery off, or no known percent: exactly as before (time centered, or the mark). 2P keeps its seam battery, 1P its top right one. Only a change of state, percent or setting touches the hub's objects.

Rejected alternatives (pictures included for context only): B, lower-right corner (can't tell who opened it); C, a tab on the seam at the right edge.

## 6. Ring menu (`06`, `07`)

The board dims (numbers DIM_NUMBER, seams DIM_SEAM). A 300 px ring opens centered on the screen (`90,10`), with 6 sectors separated by LINE_STRONG lines and a 46 px-radius center. **Facing:** the ring and every card face the player whose panel the finger was in when the hold started: 0° or 180°. **Hub hold (owner decision 2026-11-30):** the hub always opens the ring facing the near seats. Left or right of the hub's center picks P1 or P2 (2P: always P1). On the first board, holds from the near side landed anywhere from the hub's top edge to its middle (touch scatters about 10 px), so no split of the 44 px hub could tell the sides apart. Far players open their own card by holding their name; the far-facing ring is kept behind `ui_open_ring` for later (`slate_layout_hub_opener`). The center shows the mark (32 px) and "Close", and closes the ring. A pressed sector fills with VIOLET_PRESSED.

Sectors, clockwise from the top. Each has a 17 px label and a 13 px MUTED value line.

| Position | Sector | Value line | Opens |
| --- | --- | --- | --- |
| Top | History | "18 changes" | History card |
| Upper right | Timer | "41:08 left" | Timer card |
| Lower right | Game setup | "4 players" | Game setup card |
| Bottom | Settings | "battery 80%" | Settings card |
| Lower left | Players | "names · icons" | The opener's own player card (see §10) |
| Upper left | Reset | "start over" | Reset card |

**Back:** a short press of power always goes back one step. Every card also has an on-screen back: a VIOLET chevron plus the title, 44 px tall, top left. From a card opened in the ring menu, both go back to the ring menu, and from there to the counter (owner, 2026-12-19, after trying the board). A card opened by holding a name goes back to the counter. Finishing a card (Done on the player card, Start, Reset game) goes straight to the counter.

## 7. Cards

Cards fill the screen and face their opener. **Cards facing a 2P player are portrait (320 × 480 in the player's frame).** Only Game setup has a portrait picture (`10`); the others stack their columns the same way.

Common: padding 12/16, gaps 12, buttons ≥ 44 px tall. Primary button VIOLET with VIOLET_INK text; secondary PANEL with a LINE_STRONG border; selected tile VIOLET_PRESSED with a 2 px VIOLET border.

- **08 Reset:** "Start this game over?" (28 px). It lists what resets (damage to 0 for all players, history cleared) and what stays: the timer (owner decision 2026-12-19, a match is several games: "Timer keeps running" when it runs, overtime included, "Timer stays paused" when it is paused or not started, no line when the timer is off) and the players, names, icons and colors. Reset game does not touch the timer at all: nothing lost or added, running, paused, overtime or not started stay as they are; the Timer card's Reset button is the way to restart the clock. Match times in History keep counting from the timer, so entries after a reset continue at the timer's elapsed time (not 0:00); with the timer off they read 0:00 as before. Game setup's Start still starts the timer over, for the same player count too. Buttons: Cancel, and **Reset game** (primary, 2:1 width).
- **09/10 Game setup:** Start button (top right, "Start · 4 players"). Player count 1–4 as tiles, each with a small seating diagram (AMBER seams). Counting mode: "− left · right +" / "− bottom · top +". Footnote: damage starts at 0, up to 99; saved as that player count's default. **2P facing (owner decision 2026-12-19):** while 2 players are selected on the card (the tile selection, not only the running game), a row "2P facing" shows with "Opposite" / "Same way" (44 px targets; landscape: under "Tap to count" and the note shortens to one line; portrait: under the counting mode). It is saved at once (global setting, no Start needed) so it can change mid-match: no new game, no score, timer or history change, and the board shows it when the card closes by Back or Start. With 1, 3 or 4 selected the row is hidden and the card looks as before.
- **11 Player card:** back ("Player N", N the seat number; `11` shows Bix as "Player 4", Bix is now P2) and Done. A name row (current icons + name in the player's text color, "Edit name" opens the keyboard). Six aspect tiles: **pick up to 3**; a numbered VIOLET badge shows the pick order, and the panel shows them in that order. Then a row of 10 color circles (40 px drawn, 44 px targets): default, 4 backgrounds, 4 text colors, and + (custom). The selected one gets a VIOLET ring. Default players (owner decision 2026-11-30, in seat order): **Rey** (blue background; vigilance, heroism), **Kylo Ren** (black with green text; command, villainy), **Osha** (black with yellow text; cunning, heroism), **Darth Sidious** (red background; aggression, villainy) for P1–P4.
- **12 Timer:** counts down. The big time (64 px, "41:08", "left of 55 min"), length stepper −5 / value / +5 (5–90 min in steps of 5, **default 55**; owner decision 2026-12-19: it rolls over both ways, + at 90 gives 5 and − at 5 gives 90; a saved 95 loads as 90, and a saved timer state keeps its elapsed time with the new length, in overtime if that is already past), then two quick length buttons, **55** and **75** (owner decision 2026-12-19, the most common game lengths): 44 px tall, under the stepper, the one equal to the current length in the selected (VIOLET) style; each does exactly what stepping to that value does, also while the timer runs. In portrait the footnote loses "and the hub turns OVERTIME red" to make room. Then Pause/Start (primary), Reset and Timer off. Overtime counts up in OVERTIME.
- **13 History:** up to 200 changes, newest first. Rows (40 px, LINE bottom border): first aspect icon + name · change ("+3") · new total ("→ 7", MUTED) · game time (13 px, MUTED, right aligned). **Touch-scroll** the list; a thin LINE track with a VIOLET_LINE thumb at the right edge. No filters, no page buttons.
- **14 Settings:** one card, no scrolling, a 2 × 3 grid. Brightness (−/value/+), Auto-off (−/value/+, with an Off value), Battery (Off / Icon / Icon + %), About (mark + "OpenSlate v0.1.0"). **Owner decision (2026-11-30):** the design's Hold step (±1 / ±5) cell is gone (a hold is always 5) and so is 3P end seat (see the T layout); the grid keeps its shape and the two freed cells stayed empty for later settings. **Names (owner decision 2026-12-19):** On / Off, default On, global, in the cell right of Battery. Off hides the names on the counter boards (1P to 4P) and nothing else moves; the player card, History and the keyboard keep names. Far players can only open their card by holding their name, so with names off a **hold on the name's spot** (the touch target the name would have: its text plus 8 px, 44 px tall) still opens the card, while a short tap there counts +/-1 like the rest of the panel (no hint). In portrait the Settings column (five cells) is about 430 px tall and fits 480 without scrolling. (The 2P facing choice moved to Game setup, owner decision 2026-12-19, so the fifth landscape cell is free again.) The 14 reference PNG still draws both.
- **15 Name keyboard:** a header with back, the name field (VIOLET_LINE border, a "3/16" count) and Done. **QWERTY** keys, 44 × 52, on a 20-column half-key grid: `QWERTYUIOP` / `ASDFGHJKL` (offset half a key) / Shift + `ZXCVBNM` + delete / 123 + Space + `- . '`. **123 page (owner decision 2026-12-19):** `1234567890` / `/:;()$&@"` / `#` + `,?!%+*=` + delete / ABC + Space + `- . '`. Max 16 printable ASCII characters. **Portrait (2P) owner decision:** the same QWERTY layout with narrower keys (about 30 × 52 px) to fit 320 px; this is the one place a target may be under 44 px wide.
- **16 Custom color** (from the player card's +): header with back, live preview chip (player's icon + name + number in the chosen colors) and Use. A **Background | Text** toggle picks what you're editing (each shows its current color dot). Then a 9 × 3 grid of solid swatches: a neutrals column (black, gray `#5A5A6E`, white) plus 8 hues × 3 tints (deep/mid/light), snapped to RGB565. The exact swatch values are in `html/16-custom-color.html`.
- **17 Hold to power off:** a ring around the mark fills while power is held. Only the ring, mark and text show, on black: no dim seams (owner decision 2026-12-19; the reference PNG still shows them). "Keep holding to turn off" / "Let go to cancel". It faces the power-button edge. It appears after 0.5 s of holding; the ring fills from 0.5 s to 2 s. Letting go before 2 s cancels (and is not a "back"). At 2 s the game is saved and the screen goes dark; power cuts when the key is released. With USB plugged in the board does not go dark for good: it restarts into card 18 (owner decision 2026-12-19).
- **18 Charging** (off and plugged in): a battery outline with 5 segments (VIOLET filled, VIOLET_PRESSED empty) and "62%" (64 px) with "charging". Dim (~10%). Only the next segment blinks once a second.

  **When it shows (owner decision 2026-12-19):** plugging USB into a switched-off board powers it on by itself; the app then shows this screen instead of the boot screen and the game. It shows only after a power-on of that kind (not after flashing, a crash or a restart, and not if anything about the power chip or battery is unclear). The screen stays dark until it is drawn, then dims to 10 %. Touch does nothing. Percent and charging refresh every 10 s. A press of PWR starts the game normally (boot screen first); that press is not "back" and holding it does not switch off. Unplugging USB switches the board off. Switching off with a hold of PWR, or by auto-off, while USB is plugged in ends on this screen too (owner decision 2026-12-19; tried on the board): the game is saved as for any power-off, the screen goes dark, and the board restarts into this screen at 10 %. It stays until PWR (starts the game) or unplugging (off). On battery the board switches off for real.

  **Wording that is not in the pictures:** at 100 % and not charging the word is "charged" (all 5 segments lit, no blink). Plugged in but not charging below 100 % it is "plugged in" (percent kept, no blink).

## 8. Persistence and defaults

Saved across power cycles:

- **Per player count:** counting mode, and each seat's name, icons (ordered, up to 3) and colors.
- **Settings:** brightness, auto-off, battery display, names on/off, timer length and on/off, and the 2P facing (set in Game setup). The saved format is version 4 (version 4 adds the 2P facing byte; versions 3 and 2 still load with every name, color and setting kept, facing Opposite and, for version 2, names On; a saved timer length of 95, the old longest, loads as 90).
- **Auto-off (owner decision 2026-12-19):** when on, the board saves and switches itself off after the set time with no touch and no press of PWR. The choices are Off, 5, 15 (default), 30, 60 and 90 minutes, and the − and + buttons roll over in both directions: 90 + gives Off, Off + gives 5, 5 − gives Off, Off − gives 90. (Brightness stops at its ends.) A value an older firmware saved (1, 2, 10, 20 or 45 minutes) still loads and works as saved, and + or − moves from it to the next choice in that direction (45 + gives 60, 45 − gives 30, 1 − gives Off). Until then the screen stays at the set brightness: no dimming, no dark idle state, and every touch counts as normal. A running game timer, overtime included, keeps the board on until it is paused, reset or turned off; then the full idle time starts again. Changing the setting also starts the idle time again. It works the same on USB power and on battery, except that with USB plugged in it ends on the charging screen (card 18), where auto-off does not run. PWR switches the board on again.
- **Timer length:** default 55 min.
- **Player count:** the last one used; a fresh install starts with 1 player (owner decision 2026-12-19).

Reset keeps everything above, including the timer, and clears damage and history; the saved timer is refreshed with the zeros, so a power cycle right after a reset restores both (the timer comes back paused with its time).

## 9. Not in scope

Life totals, poison, commander damage and damage mode. There's also no low-battery screen and no identity stripes. Nothing is taken from any other product's firmware (code, art, screens or names).

## 10. Other decisions (owner, 2026-11-21)

1. **Players sector** opens the opener's own card directly. Other seats' cards open by holding their name. A seat picker can come later behind the same hook.
2. **Base HP:** not tracked. No defeated state.
3. **Star Wars: Unlimited extras:** no initiative marker, and no round counter for now.
4. **Reset** keeps the confirm card (`08`).
5. **Discovering the holds:** both of these are in the firmware, but not in the pictures:
   - A tap on the hub or on a name shows a short hint facing that player ("Hold for menu" / "Hold to edit"), which fades after about 1.5 s.
   - While the hub is pressed, its outline fills with VIOLET over the hold time, like the power-off ring.
   - The text style and placement still need a quick design pass.
