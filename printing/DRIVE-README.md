# BinBright drum drive: what to print next

All parts are PETG. Made by `make_drive.py` (run `python3 make_drive.py <folder>`; needs `pip install manifold3d numpy`).
Previews are in `preview/`.

## Print order

| # | File | Qty | How to lay it on the bed | Rough time* |
|---|------|-----|--------------------------|-------------|
| 1 | `pinion-gear20-5mmD.stl` | 1 | gear teeth down | 30-45 min |
| 2 | `drive-plate-axle-motor-100mm.stl` | 1 | flat back down (the small raised ring faces up) | 1.5-2.5 h |
| 3 | `tilt-bracket-50deg.stl` | 2 | on its side, solid web face down (as exported) | 1.5-3 h each, both fit on one plate |

\*Estimated from part volume at 0.2 mm layers, 4 walls, 30% infill. The low end is a fast printer (Bambu/MK4 class), the high end a standard one (Ender/MK3 class). Your slicer's number wins.

Slicer notes: the plate has a 43 mm bridge over the motor pocket. PETG bridges that fine, but if your slicer flags it, use "supports on build plate only". The brackets need no supports.

## The idea in one sentence (for Thursday)

One printed plate holds the drum's axle and the motor exactly 100 mm apart. The gears are module 2, so they are 2 x 80 = 160 mm and 2 x 20 = 40 mm across, and half of each added together is 80 + 20 = **100 mm**. If the plate holds that distance, the teeth mesh by themselves.

- The cup spins on two 608 skateboard bearings sitting on an M8 bolt. The bolt is the axle and doesn't turn.
- The motor's 20-tooth pinion turns the cup's 80-tooth ring: 4 motor turns = 1 drum turn, so the motor gets 4 times the torque.
- The brackets are triangles, which don't fold, so the panel stays leaning back at the same angle.

## Hardware

- M8 bolt (the axle), 1 M8 nut, 1 M8 washer. Bolt length = panel thickness + 21 to 29 mm. For 12 mm plywood use M8x35 or M8x40; for 3/4 in (18 mm) use M8x40 or M8x45. The tip must end inside the top bearing and must **not** stick up through the cup floor into the jar.
- 4 M3x8 screws for the motor. Flat-head (countersunk) is best; they sit flush under the spinning cup.
- 4 flat-head wood screws, #8 x 3/4 in (or 4 mm x 20), for the plate.
- 8 wood screws, #8 x 5/8 in, for the brackets.
- M3 set screw for the pinion (already have).

## Wood (plywood, 12 mm or 3/4 in)

- Panel: 300 wide x 270 tall.
- Base: 300 wide x 330 deep.

## Assembly

1. **Mark the panel.** Lay the plate on the front of the panel, centred left-right, with the axle hole 120 mm up from the bottom edge and the motor hole straight above it. The notches on the plate edges mark the axle and motor centres.
2. **Cut the panel.** Drill an 8.5 mm hole at the axle mark. At the motor mark cut a 64 mm (2-1/2 in) hole-saw hole so the motor body passes through.
3. **Motor.** Push the motor into the back of the plate's square pocket and fix it with the 4 M3 screws from the front. The slots let the motor slide about 0.8 mm closer to or further from the axle: start in the middle.
4. **Axle.** Drop the M8 nut into the hex pocket on the back of the plate. Screw the plate to the panel front with the 4 wood screws. From behind the panel push the bolt (with its washer) through the panel and into the nut, and tighten. The bolt now sticks straight out of the front of the panel.
5. **Pinion.** Slide the pinion on the motor shaft with the **teeth toward the plate**, leaving a 1 mm gap (a fold of thin card works as a feeler). Line the set screw up with the shaft's flat side and tighten.
6. **Cup.** Press the two 608 bearings into the bottom of the cup, then drop the cup onto the bolt. It rests on the raised ring and its teeth line up with the pinion. Turn it by hand: it should spin smoothly with a tiny bit of wiggle between the teeth. If it binds, loosen the motor screws and slide the motor slightly away from the axle. If it skips, slide it closer.
7. **Stand.** Screw the two brackets behind the panel at its left and right edges (screws from inside the triangle), then to the base, with the panel's bottom edge about 150 mm back from the base's front edge.

## Angle

The brackets hold the panel at 50° from the base, leaning back. That puts the jar's axis 40° above horizontal, like a cement mixer. If the team wants a different angle, change `PANEL_ANG` in `make_drive.py` and re-run (jar angle above horizontal = 90 - PANEL_ANG).

## Checked in the model

- Cup gear sits 11.5-21.5 mm above the plate; pinion teeth sit 9-21 mm. The pinion overhangs only **below** the cup's teeth, because above them the cup's wall is exactly where the pinion's tooth tips would reach.
- No overlap between cup, pinion and plate at any pinion rotation.
- Motor screw heads and plate screw heads sit flush, under the spinning cup.

Not designed yet: hall magnet and sensor spot, the hood, the electronics mount behind the panel.

---

# Dec 16 update: flat demo base for Thursday (no plywood)

`demo-base-flat.stl` (made by `make_demo_base.py`, which imports `make_stand.py`). The drum stands upright on a table, the motor hangs underneath, and four 62 mm legs keep a 48 mm NEMA17 about 10 mm off the table. 236 x 205 mm, about 217 cm³ solid. On the H2S (340 x 320 bed) that's roughly 2.5-3.5 h at 0.2 mm, 3 walls, 15% infill.

- Print it **cup face down**, legs pointing up, as exported. No supports.
- Same 100 mm gear spacing, slotted countersunk M3 motor holes, and 1 mm pinion gap as the plate above.
- The axle bolt goes in from the leg side: its head sits on the round boss, and the M8 nut slides into the side slot in the boss. Use an **M8x40** (shorter won't reach the top bearing; longer pokes into the jar). Tighten so the bolt can't turn.
- Print `stand-axle-spacer.stl` (tiny washer, 3.5 mm) and drop it on the bolt before the cup. It lifts the cup so the pinion's teeth line up under the cup's teeth.
- The rectangular slots in the arms are for zip ties (motor cable, board wires).

The tilted stand (`stand-drive-frame.stl`, `stand-side-frame.stl` x2, `stand-tie-bar.stl`) is designed but parked until after Thursday.
