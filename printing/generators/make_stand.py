# BinBright all-printed stand (no plywood): drive frame (axle + NEMA17 + arms), 2 side frames, tie bar, axle spacer.
# Usage: python3 make_stand.py OUTDIR      (needs: pip install manifold3d numpy)
import math, sys, numpy as np
from manifold3d import Manifold, CrossSection
OUT = sys.argv[1]
FN = 96
CD = 100.0           # gear centre distance, m2 x (80 + 20) / 2
PLATE_T = 8.0        # drive frame thickness
BOSS_H = 16.0        # axle boss behind the plate (bolt head bears on its end)
JAR_UP = 40.0        # jar axis angle above horizontal; plate leans back 90 - JAR_UP from vertical
FRAME_Y = 90.0       # side frames sit at y = +/-90 under the drive frame's arms
ARM_A, ARM_B = -23.0, 53.0   # arm centre lines (mm along the plate from the axle)

def cyl(h, r, z0=0, fn=FN): return Manifold.cylinder(h, r, r, fn).translate((0, 0, z0))
def box(x0, x1, y0, y1, z0, z1): return Manifold.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))
def rrect(x0, x1, y0, y1, r):
    pts = [(x0 + r, y0 + r), (x1 - r, y0 + r), (x1 - r, y1 - r), (x0 + r, y1 - r)]
    return CrossSection.hull_points([(px + r*math.cos(a*math.pi/16), py + r*math.sin(a*math.pi/16)) for px, py in pts for a in range(32)])
def csk_down(x, y, r_hole=2.3, r_head=4.6):
    # countersunk hole whose head is flush with z=0 (the face that goes on the bed and faces the cup)
    return cyl(40, r_hole, -1, 32).translate((x, y, 0)) + Manifold.cylinder(r_head - r_hole, r_head, r_hole, 32).translate((x, y, -0.01))

# ---------------- drive frame ----------------
# Printed FRONT face down (z=0 is the face toward the cup). Axle at (0,0), motor shaft at (CD,0).
df = Manifold.extrude(rrect(-34, CD + 30, -30, 30, 10), PLATE_T)
df = df - Manifold.extrude(rrect(24, CD - 32, -16, 16, 6), PLATE_T + 2).translate((0, 0, -1))   # lightening window
for xa in (ARM_A, ARM_B):                                                                      # arms out to the side frames
    df = df + Manifold.extrude(rrect(xa - 11, xa + 11, -FRAME_Y - 10, FRAME_Y + 10, 6), PLATE_T)
# axle boss on the back with a side-entry M8 nut trap
df = df + cyl(BOSS_H, 13, PLATE_T)
df = df - cyl(PLATE_T + BOSS_H + 2, 8.4/2, -1)
hexr = 13.4/2/math.cos(math.pi/6)
nz = PLATE_T + 4
nut = Manifold.cylinder(6.9, hexr, hexr, 6).translate((0, 0, nz))
df = df - Manifold.hull(nut + nut.translate((-20, 0, 0)))
# NEMA17: seat pocket from the back (3.5 mm face left), 22 mm boss hole, M3 slots +/-0.8 mm with countersinks on the front
df = df - box(CD - 21.6, CD + 21.6, -21.6, 21.6, 3.5, PLATE_T + 1)
df = df - cyl(PLATE_T + 2, 23.0/2, -1).translate((CD, 0, 0))
for sx in (-1, 1):
    for sy in (-1, 1):
        x0, x1, y = CD + sx*15.5 - 0.8, CD + sx*15.5 + 0.8, sy*15.5
        df = df - Manifold.hull(cyl(PLATE_T + 2, 1.7, -1, 24).translate((x0, y, 0)) + cyl(PLATE_T + 2, 1.7, -1, 24).translate((x1, y, 0)))
        df = df - Manifold.hull(Manifold.cylinder(1.8, 3.5, 1.7, 24).translate((x0, y, -0.01)) + Manifold.cylinder(1.8, 3.5, 1.7, 24).translate((x1, y, -0.01)))
# M4 screw holes where the arms sit on the side frames
for xa in (ARM_A, ARM_B):
    for sy in (-1, 1):
        df = df - csk_down(xa, sy*FRAME_Y)
# notch on each side marking the axle line
for sy in (-1, 1):
    df = df - cyl(PLATE_T + 2, 1.2, -1, 16).translate((0, sy*30, 0))

# ---------------- axle spacer ----------------
# Sits on the bolt between the drive frame and the lower bearing's inner race; lifts the cup 3.5 mm so the
# 12 mm pinion overhangs BELOW the 10 mm cup gear (above it, the cup wall is where the pinion tips reach).
spacer = cyl(3.5, 11.4/2) - cyl(5, 8.4/2, -1)

# ---------------- side frame (print 2, identical) ----------------
# 2D side view: X forward, Y up. The drive frame's back face rests on the slope leg's top edge.
a = math.radians(JAR_UP)
n = (math.cos(a), math.sin(a))          # plate normal = jar axis direction (forward and up)
u = (-math.sin(a), math.cos(a))         # up the plate (leans back)
P0 = (0.0, 80.0)                        # axle centre on the plate's back face: 80 mm above the floor
W_BEAM, T_FRAME, GROUND_H = 14.0, 10.0, 14.0
def strip(p, d, L, w, side):
    # rectangle starting at p, running L along unit d, w wide toward unit 'side'
    q = [p, (p[0] + d[0]*L, p[1] + d[1]*L), (p[0] + d[0]*L + side[0]*w, p[1] + d[1]*L + side[1]*w), (p[0] + side[0]*w, p[1] + side[1]*w)]
    return CrossSection([q])
s_foot = -P0[1]/u[1]                    # where the slope line meets the floor (negative: below the axle)
S_TOP = 70.0
foot = (P0[0] + u[0]*s_foot, 0.0)
top = (P0[0] + u[0]*S_TOP, P0[1] + u[1]*S_TOP)
back_n = (-n[0], -n[1])
slope = strip(foot, u, S_TOP - s_foot, W_BEAM, back_n)
x_strut = top[0] - W_BEAM*n[0]          # back edge of the slope leg at its top
strut = CrossSection.square((W_BEAM, top[1] + 4)).translate((x_strut - W_BEAM, 0))
TOE = 140.0
ground = CrossSection.square((TOE - (x_strut - W_BEAM), GROUND_H)).translate((x_strut - W_BEAM, 0))
prof = slope + strut + ground
prof = prof ^ CrossSection.square((400, 400)).translate((-200, 0))                               # flat floor
# trim the strut's top above the slope line
cut_pts = [(top[0] + u[0]*200, top[1] + u[1]*200), (top[0] - u[0]*400, top[1] - u[1]*400),
           (top[0] - u[0]*400 + n[0]*300, top[1] - u[1]*400 + n[1]*300), (top[0] + u[0]*200 + n[0]*300, top[1] + u[1]*200 + n[1]*300)]
prof = prof - CrossSection([cut_pts])
frame = Manifold.extrude(prof, T_FRAME)
# pilot holes (3.3 mm for M4 self-tapping) into the slope leg's top edge, under each arm
for s in (ARM_A, ARM_B):
    p = (P0[0] + u[0]*s, P0[1] + u[1]*s)
    h = Manifold.cylinder(12.5, 1.65, 1.65, 24).rotate((0, 90, 0))      # along +X
    ang = math.degrees(math.atan2(back_n[1], back_n[0]))
    frame = frame - h.rotate((0, 0, ang)).translate((p[0] - back_n[0]*0.5, p[1] - back_n[1]*0.5, T_FRAME/2))
# pilot hole down into the floor leg for the tie bar
TIE_X = x_strut + 12.0
frame = frame - Manifold.cylinder(12.5, 1.65, 1.65, 24).rotate((90, 0, 0)).translate((TIE_X, GROUND_H + 0.5, T_FRAME/2))

# ---------------- tie bar ----------------
# Lies across the two floor legs just in front of the back struts. Frames sit at y=+/-90, so holes at +/-90.
tie = Manifold.extrude(rrect(-FRAME_Y - 10, FRAME_Y + 10, -10, 10, 5), 10.0)
for sy in (-1, 1):
    tie = tie - csk_down(sy*FRAME_Y, 0).rotate((180, 0, 0)).translate((0, 0, 10))

def save(man, path):
    mesh = man.to_mesh()
    v = np.array(mesh.vert_properties)[:, :3]; t = np.array(mesh.tri_verts)
    with open(path, 'wb') as f:
        f.write(b'\0'*80); f.write(np.uint32(len(t)).tobytes())
        for tri in t:
            a_, b_, c_ = v[tri]
            nn = np.cross(b_ - a_, c_ - a_); l = np.linalg.norm(nn) or 1
            f.write(np.array(list(nn/l) + list(a_) + list(b_) + list(c_), dtype=np.float32).tobytes()); f.write(b'\0\0')
    bb = man.bounding_box()
    print(path.split('/')[-1], 'vol cm3 %.1f' % (man.volume()/1000), 'bbox', [round(x, 1) for x in bb], 'genus', man.genus())

if __name__ == '__main__':
    print('slope foot x=%.1f, strut x=%.1f..%.1f, top=(%.1f,%.1f)' % (foot[0], x_strut - W_BEAM, x_strut, *top))
    save(df, OUT + '/stand-drive-frame.stl')
    save(frame, OUT + '/stand-side-frame.stl')
    save(tie, OUT + '/stand-tie-bar.stl')
    save(spacer, OUT + '/stand-axle-spacer.stl')
