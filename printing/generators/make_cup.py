import math, sys, numpy as np
from manifold3d import Manifold, CrossSection
OUT = sys.argv[1]
FN = 180

def gear_profile(m, z, backlash=0.15, pa=20):
    pa = math.radians(pa)
    rp = m*z/2; rb = rp*math.cos(pa); ra = rp + m; rf = rp - 1.25*m
    inv = lambda a: math.tan(a) - a
    # half tooth angle at pitch circle, minus backlash
    half = (math.pi/(2*z)) - (backlash/2)/rp
    pts = []
    for i in range(z):
        c = 2*math.pi*i/z
        flank = []
        for k in range(12):
            r = max(rb, rf) + (ra - max(rb, rf))*k/11
            a = math.acos(min(1, rb/r))
            th = half + inv(pa) - inv(a)
            flank.append((r, th))
        left = [(r, c - th) for r, th in flank]
        right = [(r, c + th) for r, th in reversed(flank)]
        # root points
        ang_gap = math.pi/z
        th0 = flank[0][1]
        if rf < flank[0][0]: pts.append((rf, c - th0))
        for r, a in left + right: pts.append((r, a))
        if rf < flank[0][0]: pts.append((rf, c + th0))
    xy = [(r*math.cos(a), r*math.sin(a)) for r, a in pts]
    return CrossSection([xy])

def cyl(h, r, z0=0):
    return Manifold.cylinder(h, r, r, FN).translate((0, 0, z0))

# ---------------- cup ----------------
POCKET_D = 149.0
WALL = 3.5
OD = POCKET_D + 2*WALL          # 156
FLOOR_Z = 14.0                  # hub/bearing space below floor
FLOOR_T = 3.0
POCKET_H = 46.0                 # band 32 + ridge + screw zone
TOP = FLOOR_Z + FLOOR_T + POCKET_H
SCREW_Z = FLOOR_Z + FLOOR_T + 40.0

body = cyl(TOP, OD/2)
gear = Manifold.extrude(gear_profile(2, 80), 10.0)          # m2 z80, pitch 160
cup = body + gear
# screw bosses
for i in range(3):
    a = 2*math.pi*i/3 + math.pi/6
    boss = Manifold.cylinder(8, 6, 6, 48).rotate((0, 90, 0)).translate((OD/2 - 2, 0, SCREW_Z)).rotate((0, 0, math.degrees(a)))
    cup = cup + boss
# hollow under the floor (skirt), keep hub
cup = cup - cyl(FLOOR_Z, OD/2 - WALL - 0.0) + cyl(FLOOR_Z, 17)
# ribs under floor
for i in range(6):
    rib = Manifold.cube((OD/2 - WALL - 16, 3, FLOOR_Z), False).translate((16, -1.5, 0)).rotate((0, 0, 60*i))
    cup = cup + rib
# pocket
cup = cup - cyl(POCKET_H + 1, POCKET_D/2, FLOOR_Z + FLOOR_T)
# two 608 bearings (22 x 7) stacked, pressed from below, 8 mm axle through
cup = cup - cyl(14.0, 22.15/2, -0.01) - cyl(FLOOR_Z + FLOOR_T + 1, 8.6/2, -0.5)
# M4 screw holes (3.3 mm to self-tap PETG)
for i in range(3):
    a = 2*math.pi*i/3 + math.pi/6
    hole = Manifold.cylinder(20, 1.65, 1.65, 24).rotate((0, 90, 0)).translate((OD/2 - 8, 0, SCREW_Z)).rotate((0, 0, math.degrees(a)))
    cup = cup - hole
# drain/air holes in the floor so trapped water can't sit under the jar
for i in range(6):
    a = 2*math.pi*(i + 0.5)/6
    cup = cup - cyl(FLOOR_Z + FLOOR_T + 2, 3, -0.5).translate((45*math.cos(a), 45*math.sin(a), 0))

# ---------------- pinion ----------------
pin = Manifold.extrude(gear_profile(2, 20), 12.0) + cyl(22, 9)
d = CrossSection.circle(2.6, 48) - CrossSection.square((10, 10)).translate((2.6 - 0.5, -5))   # 5 mm D-shaft
pin = pin - Manifold.extrude(d, 30).translate((0, 0, -1))
pin = pin - Manifold.cylinder(12, 1.4, 1.4, 24).rotate((0, 90, 0)).translate((0, 0, 17))     # M3 set screw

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

save(cup, OUT + '/cup-149mm-gear80.stl')
save(pin, OUT + '/pinion-gear20-5mmD.stl')
