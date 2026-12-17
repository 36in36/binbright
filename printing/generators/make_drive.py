# BinBright drum drive parts: drive plate (axle + NEMA17 at 100 mm), axle spacer, tilt brackets.
# Usage: python3 make_drive.py OUTDIR
import math, sys, numpy as np
from manifold3d import Manifold, CrossSection
OUT = sys.argv[1]
FN = 96

CD = 100.0          # gear centre distance: m2 x (80+20)/2
PLATE_T = 8.0       # plate thickness
RING_H = 3.5        # raised ring under the lower bearing's inner race; lifts the cup so the
                    # taller 12 mm pinion overhangs BELOW the 10 mm cup gear, never above it
MOTOR_SEAT = 4.5    # NEMA17 pocket depth from the back -> 3.5 mm face under the motor
NUT_AF, NUT_H = 13.0, 6.5   # M8 nut

def cyl(h, r, z0=0, fn=FN):
    return Manifold.cylinder(h, r, r, fn).translate((0, 0, z0))

def box(x0, x1, y0, y1, z0, z1):
    return Manifold.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))

def rrect(x0, x1, y0, y1, r):
    cs = CrossSection.circle(r, 32).translate((x0 + r, y0 + r))
    pts = [(x0 + r, y0 + r), (x1 - r, y0 + r), (x1 - r, y1 - r), (x0 + r, y1 - r)]
    return CrossSection.hull_points([(px + r*math.cos(a*2*math.pi/32), py + r*math.sin(a*2*math.pi/32)) for px, py in pts for a in range(32)])

def countersink(x, y, top):
    # M4 / #8 wood screw, flat head flush with the front (top) face
    return cyl(top + 2, 2.3, -1, 32).translate((x, y, 0)) + \
        Manifold.cylinder(2.3, 2.3, 4.6, 32).translate((x, y, top - 2.3)) + cyl(2, 4.6, top - 0.01, 32).translate((x, y, 0))

# ---------------- drive plate ----------------
# Axle at (0,0), motor shaft at (CD,0). Print BACK face down (flat on the bed); the front face (z = PLATE_T) faces the cup. Everything that faces the cup is flush or lower except the ring.
outline = rrect(-30, CD + 30, -30, 30, 10)
plate = Manifold.extrude(outline, PLATE_T)
# stiffening is the 8 mm thickness itself; lighten the middle with a window between axle and motor
plate = plate - Manifold.extrude(rrect(26, CD - 32, -16, 16, 6), PLATE_T + 2).translate((0, 0, -1))
# raised ring under the inner race (608 inner race OD ~12)
plate = plate + (cyl(RING_H, 11.4/2, PLATE_T) - cyl(RING_H + 2, 8.4/2, PLATE_T - 1))
# M8 axle hole and hex nut pocket opening on the back (nut clamps the bolt to the wooden panel)
plate = plate - cyl(PLATE_T + RING_H + 2, 8.4/2, -1)
hexr = (NUT_AF + 0.4)/2/math.cos(math.pi/6)
plate = plate - Manifold.cylinder(NUT_H + 0.5 + 0.01, hexr, hexr, 6).translate((0, 0, -0.01))
# NEMA17: seat pocket from the back, 22 mm boss hole, 31 mm M3 pattern (slotted +/-0.8 mm along the gear line)
plate = plate - box(CD - 21.6, CD + 21.6, -21.6, 21.6, -0.01, MOTOR_SEAT)
plate = plate - cyl(PLATE_T + 2, 23.0/2, -1).translate((CD, 0, 0))
slot_parts = []
for sx in (-1, 1):
    for sy in (-1, 1):
        for dx in (-0.8, 0.8):
            x = CD + sx*15.5 + dx
            slot_parts.append(cyl(PLATE_T + 2, 1.7, -1, 24).translate((x, sx*0 + sy*15.5, 0)))
            # 90 deg countersink in the 3.5 mm motor face so flat-head M3 screws sit flush under the cup
            slot_parts.append(Manifold.cylinder(1.8, 1.7, 3.5, 24).translate((x, sy*15.5, PLATE_T - 1.8 + 0.01)))
        plate = plate - Manifold.hull(slot_parts[-4] + slot_parts[-2]) - Manifold.hull(slot_parts[-3] + slot_parts[-1])
# 4 countersunk wood-screw holes to fix the plate to the panel
for x, y in ((-18, 18), (-18, -18), (CD - 38 + 2, 23), (CD - 38 + 2, -23)):
    plate = plate - countersink(x, y, PLATE_T)
# alignment marks: a notch on each long edge at the axle and at the motor centre (for marking the panel)
for x in (0, CD):
    for y in (-30, 30):
        plate = plate - cyl(PLATE_T + 2, 1.2, -1, 16).translate((x, y, 0))

# ---------------- tilt brackets ----------------
# Shelf-style bracket: base leg screws to the plywood base, panel leg screws to the back of the panel.
# PANEL_ANG is the angle between base and panel behind the panel. 50 deg = panel leans back 40 deg
# from vertical, so the jar axis points 40 deg above horizontal. Change it here and re-run if needed.
PANEL_ANG = 50.0
LB, LP, T, W = 118.0, 120.0, 7.0, 40.0
def bracket():
    a = math.radians(PANEL_ANG)
    base_leg = Manifold.extrude(CrossSection.square((LB, T)), W)
    panel_leg = Manifold.extrude(CrossSection.square((LP, T)).translate((0, -T)), W).rotate((0, 0, PANEL_ANG))
    # web (gusset) on the bed face, 6 mm thick, so the bracket prints on its side with no supports
    g = 70.0
    web = Manifold.extrude(CrossSection([[(0, 0), (g, 0), (g*math.cos(a), g*math.sin(a))]]), 6)
    br = base_leg + panel_leg + web
    br = br - Manifold.cube((400, 400, 400)).translate((-200, -400, -100))   # flat bottom of base leg
    for z in (17.0, 32.0):
        for x in (93.0, 110.0):            # base leg holes: driver comes straight down from inside the angle
            br = br - Manifold.cylinder(T + 4, 2.4, 2.4, 24).rotate((-90, 0, 0)).translate((x, -2, z))
            br = br - Manifold.cylinder(2.6, 2.4, 4.9, 24).rotate((-90, 0, 0)).translate((x, T - 2.6 + 0.01, z))
        for s in (85.0, 108.0):            # panel leg holes: driver line misses the short base leg
            h = Manifold.cylinder(T + 4, 2.4, 2.4, 24).rotate((90, 0, 0)).translate((s, 2, z))
            cs = Manifold.cylinder(2.6, 2.4, 4.9, 24).rotate((90, 0, 0)).translate((s, -T + 2.6 - 0.01, z))
            br = br - (h + cs).rotate((0, 0, PANEL_ANG))
    return br

def save(man, path):
    mesh = man.to_mesh()
    v = np.array(mesh.vert_properties)[:, :3]; t = np.array(mesh.tri_verts)
    with open(path, 'wb') as f:
        f.write(b'\0'*80); f.write(np.uint32(len(t)).tobytes())
        for tri in t:
            a, b, c = v[tri]
            n = np.cross(b - a, c - a); l = np.linalg.norm(n) or 1
            f.write(np.array(list(n/l) + list(a) + list(b) + list(c), dtype=np.float32).tobytes()); f.write(b'\0\0')
    bb = man.bounding_box()
    print(path, 'vol cm3 %.1f' % (man.volume()/1000), 'bbox', [round(x, 1) for x in bb], 'genus', man.genus())

save(plate, OUT + '/drive-plate-axle-motor-100mm.stl')
save(bracket(), OUT + '/tilt-bracket-50deg.stl')
