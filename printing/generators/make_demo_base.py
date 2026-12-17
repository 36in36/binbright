# BinBright flat demo base: the drum stands upright on a table, motor hangs underneath, 4 legs.
# Same axle boss, nut trap, motor pocket and 100 mm centre distance as the stand's drive frame.
# Usage: python3 make_demo_base.py OUTDIR      (needs: pip install manifold3d numpy)
import math, sys
from manifold3d import Manifold
sys.argv = sys.argv[:2]
import make_stand as ms   # reuses helpers and constants; builds the stand parts in memory too

CD, PT = ms.CD, ms.PLATE_T
ARMS = (-62.0, 62.0)      # arm centre lines (mm along the plate from the axle)
SPAN = 105.0              # legs at y = +/-SPAN
LEG_H = 62.0              # below the plate's back face; a 48 mm NEMA17 still clears the table by ~10 mm

b = Manifold.extrude(ms.rrect(-75, CD + 30, -30, 30, 10), PT)   # strip runs out to the left arm (v1 stopped at -34 and left that arm loose)
b = b - Manifold.extrude(ms.rrect(24, CD - 32, -16, 16, 6), PT + 2).translate((0, 0, -1))
for xa in ARMS:
    b = b + Manifold.extrude(ms.rrect(xa - 11, xa + 11, -SPAN - 12, SPAN + 12, 8), PT)
# legs (printed pointing up: z=0 is the face toward the cup, which goes on the bed)
for xa in ARMS:
    for sy in (-1, 1):
        leg = ms.cyl(LEG_H, 10, PT) + Manifold.cylinder(6, 10, 13, 48).translate((0, 0, PT + LEG_H - 6))
        b = b + leg.translate((xa, sy*SPAN, 0))
# axle boss + side-entry nut trap
b = b + ms.cyl(ms.BOSS_H, 13, PT)
b = b - ms.cyl(PT + ms.BOSS_H + 2, 8.4/2, -1)
hexr = 13.4/2/math.cos(math.pi/6)
nut = Manifold.cylinder(6.9, hexr, hexr, 6).translate((0, 0, PT + 4))
b = b - Manifold.hull(nut + nut.translate((-20, 0, 0)))
# NEMA17 pocket, boss hole, slotted countersunk M3 holes
b = b - ms.box(CD - 21.6, CD + 21.6, -21.6, 21.6, 3.5, PT + 1)
b = b - ms.cyl(PT + 2, 23.0/2, -1).translate((CD, 0, 0))
for sx in (-1, 1):
    for sy in (-1, 1):
        x0, x1, y = CD + sx*15.5 - 0.8, CD + sx*15.5 + 0.8, sy*15.5
        b = b - Manifold.hull(ms.cyl(PT + 2, 1.7, -1, 24).translate((x0, y, 0)) + ms.cyl(PT + 2, 1.7, -1, 24).translate((x1, y, 0)))
        b = b - Manifold.hull(Manifold.cylinder(1.8, 3.5, 1.7, 24).translate((x0, y, -0.01)) + Manifold.cylinder(1.8, 3.5, 1.7, 24).translate((x1, y, -0.01)))
# zip-tie slots in the arms for tidying the motor cable and the board's wires
for xa in ARMS:
    for yy in (-60, 60):
        b = b - ms.box(xa - 2, xa + 2, yy - 5, yy + 5, -1, PT + 1)

if __name__ == '__main__':
    ms.save(b, sys.argv[1] + '/demo-base-flat.stl')
