# Builds the radar-style housing, checks it, and saves the print files.
#   /Applications/Blender.app/Contents/MacOS/Blender -b -P housing/make_housing.py
# Add  -- --render SCREEN.png  to make the pictures too.
# Add  -- --only checks  for just the checks and print files, or  -- --only pictures SCREEN.png  for just the
# pictures and housing.blend. The two can run at the same time.
#
# All sizes are millimetres. Seen from the front: X right, Y up, Z towards you.
# "d" below means depth behind the inside of the front lip, so Z = -d.
import bpy, bmesh, math, os, sys
from mathutils import Matrix, Vector

# ---- Numbers to change if the fit is wrong -----------------------------------
GLASS_R      = 23.0    # the board's glass is 46.00 across
GAP          = 0.35    # space around the glass. Raise it if the board is tight
OPENING_R    = 19.2    # front window. The lit area is 18.4, the rest is black border
WIDEST       = 33.8    # radius of the case at its fattest, around the battery
WIDEST_D     = 15.5    # how deep that is
CAVITY_R     = 31.3    # inside of the case around the battery
LIP          = 1.8     # thickness of the front ring in front of the glass
BATTERY      = (34.5, 51.0, 6.3)   # EEMB LP603449: width, length, thickness
SWELL        = 0.8     # spare thickness, because these batteries swell a little with age
TRAY         = 2.4     # thickness of the inner tray between the board and the battery
COVER        = 3.2     # back cover thickness
USB_W, USB_H = 14.5, 8.4   # opening for the cable's plastic plug. The standard allows plugs up to 12.35 x 6.5
ENGRAVE      = 0.5     # depth of the compass marks
SCREW_HOLE   = 2.4     # loose hole for an M2 screw
SCREW_BITE   = 1.7     # tight hole that an M2 screw cuts its own thread in
HEAD_HOLE    = 4.5     # for an M2 screw head
BUTTON_GAP   = 0.25    # space between each button and its switch. Raise it if a button is always
                       # pressed, lower it if pressing does nothing
SPRING       = 1.3     # thickness of the buttons' bendy part. Thinner is softer
# ---- The board, from Waveshare's drawing -------------------------------------
PLAY         = 0.2     # front-to-back slack, so the glass is never squeezed
PCB_BACK     = 6.2 + PLAY
STANDOFF_END = PCB_BACK + 4.0
USB_D        = PCB_BACK + 1.75
TRAY_BACK    = STANDOFF_END + TRAY
SEAT         = TRAY_BACK + BATTERY[2] + SWELL      # depth where the back cover starts
END          = SEAT + COVER                        # depth of the very back
SCREWS       = [(27.3, 33), (27.3, -33), (27.3, 180)]   # long screws: distance from the middle, degrees
MOUNTS       = [(-15.75, 11.6), (15.75, 11.6), (-15.75, -11.5), (15.75, -11.5)]
RST_ANGLE    = 152.1                   # reset switch, degrees around from 3 o'clock
BOOT_ANGLE   = 205.9                   # boot switch
RST_TIP, BOOT_TIP = 21.6, 21.35        # how far each switch's tip is from the middle
STEM_D       = 5.2                     # depth of the knob on top
LOOP_HOLE    = 3.4                     # hole through the knob for string or a key ring
LOOP_H       = 40.2                    # its height above the middle of the case
SEG = 192
HERE = os.path.dirname(os.path.abspath(__file__))

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
only = args[1] if args[:1] == ['--only'] else ''

def obj(name, bm):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); scene.collection.objects.link(o)
    return o

def lathe(name, pts, seg=SEG):
    """Spins a closed outline of (radius, depth) points around the middle."""
    bm = bmesh.new(); rings = []
    for r, d in pts:
        if r < 1e-6: rings.append([bm.verts.new((0, 0, -d))])
        else: rings.append([bm.verts.new((r*math.cos(2*math.pi*(i+.5)/seg), r*math.sin(2*math.pi*(i+.5)/seg), -d)) for i in range(seg)])
    for a, b in zip(rings, rings[1:] + rings[:1]):
        for i in range(seg):
            j = (i + 1) % seg
            f = [a[i % len(a)], a[j % len(a)], b[j % len(b)], b[i % len(b)]]
            f = list(dict.fromkeys(f))
            if len(f) > 2: bm.faces.new(f)
    return obj(name, bm)

def rod(r, d0, d1, x=0, y=0, seg=48):
    o = lathe('rod', [(0, d0), (r, d0), (r, d1), (0, d1)], seg)
    o.data.transform(Matrix.Translation((x, y, 0))); return o

def sideways(o, angle, depth):
    """Turns something built along the depth axis so it points out of the side."""
    # depth axis (-Z) -> +X, then around to the angle
    o.data.transform(Matrix.Translation((0, 0, -depth)) @ Matrix.Rotation(math.radians(angle), 4, 'Z') @ Matrix.Rotation(math.radians(-90), 4, 'Y'))
    return o

def box(x0, x1, y0, y1, d0, d1):
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1)
    for v in bm.verts:
        v.co = Vector((x0 if v.co.x < 0 else x1, y0 if v.co.y < 0 else y1, -d0 if v.co.z > 0 else -d1))
    return obj('box', bm)

def pill(w, h, r0, r1, depth, angle):
    """A rounded slot through the side wall; w runs around the case, h front to back."""
    bm = bmesh.new(); pts = []
    for s, a0 in ((1, -90), (-1, 90)):
        for k in range(25):
            a = math.radians(a0 + 180*k/24)
            pts.append((s*(w-h)/2 + h/2*math.cos(a), h/2*math.sin(a)))
    A = [bm.verts.new((r0, x, z)) for x, z in pts]; B = [bm.verts.new((r1, x, z)) for x, z in pts]
    bm.faces.new(A); bm.faces.new(B)
    for i in range(len(pts)):
        j = (i+1) % len(pts); bm.faces.new((A[i], A[j], B[j], B[i]))
    o = obj('pill', bm)
    o.data.transform(Matrix.Translation((0, 0, -depth)) @ Matrix.Rotation(math.radians(angle), 4, 'Z'))
    return o

def tidy(o):
    """Closes the hairline cracks that cutting leaves behind."""
    bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-3)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-3)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(o.data); bm.free()

def combine(a, b, how, keep=False):
    m = a.modifiers.new('b', 'BOOLEAN'); m.object = b; m.operation = how; m.solver = 'EXACT'
    me = bpy.data.meshes.new_from_object(a.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    a.modifiers.clear(); a.data = me; tidy(a)
    if not keep: bpy.data.objects.remove(b)
    return a
def add(a, *bs):
    for b in bs: combine(a, b, 'UNION')
    return a
def cut(a, *bs):
    for b in bs: combine(a, b, 'DIFFERENCE')
    return a
def slab(pts, width, angle):
    """A flat outline of (radius, depth) points, given a width and turned to an angle."""
    bm = bmesh.new()
    A, B = ([bm.verts.new((r, s*width/2, -d)) for r, d in pts] for s in (-1, 1))
    bm.faces.new(A); bm.faces.new(B)
    for i in range(len(pts)):
        j = (i+1) % len(pts); bm.faces.new((A[i], A[j], B[j], B[i]))
    o = obj('slab', bm); o.data.transform(Matrix.Rotation(math.radians(angle), 4, 'Z')); return o
def arc(r, d, rad, a0, a1, n=10):
    return [(r + rad*math.cos(math.radians(a0+(a1-a0)*i/n)), d + rad*math.sin(math.radians(a0+(a1-a0)*i/n))) for i in range(n+1)]

def sector(r0, r1, a0, a1, d0, d1, n=24):
    """A piece of a flat ring between two angles."""
    a0, a1 = sorted((a0, a1)); bm = bmesh.new()
    ang = [math.radians(a0 + (a1-a0)*i/n) for i in range(n+1)]
    pts = [(r1*math.cos(a), r1*math.sin(a)) for a in ang] + [(r0*math.cos(a), r0*math.sin(a)) for a in reversed(ang)]
    A, B = ([bm.verts.new((x, y, -d)) for x, y in pts] for d in (d0, d1))
    bm.faces.new(A); bm.faces.new(B)
    for i in range(len(pts)):
        k = (i+1) % len(pts); bm.faces.new((A[i], A[k], B[k], B[i]))
    return obj('sector', bm)
def many(objs):
    """Joins shapes that do not touch, so they can be cut in one go."""
    bm = bmesh.new()
    for o in objs: bm.from_mesh(o.data); bpy.data.objects.remove(o)
    return obj('many', bm)
def polar(r, a): return r*math.cos(math.radians(a)), r*math.sin(math.radians(a))

# ---- The pebble shape --------------------------------------------------------------
# An oval outline, narrow at the front and back. Where it would lean out more than 45 degrees it
# carries on at 45 instead, so it prints without supports.
def outline():
    base, table = 24.4, {}
    for end, power in ((-LIP, 2.0), (END, 2.6)):
        d, r_, step = WIDEST_D, WIDEST, .25 if end > WIDEST_D else -.25
        table[round(d, 3)] = r_
        while abs(end - d) > 1e-6:
            nd = d + step if abs(end - d) > .25 else end
            f = min(1, abs(nd - WIDEST_D) / abs(end - WIDEST_D))
            nr = base + (WIDEST - base) * (1 - f**power)**(1/power)
            r_ = max(nr, r_ - abs(nd - d)); d = nd; table[round(d, 3)] = r_
    return sorted(table.items())
OUTLINE = outline()
def R(d):
    for (d0, r0), (d1, r1) in zip(OUTLINE, OUTLINE[1:]):
        if d0 <= d <= d1: return r0 + (r1-r0)*(d-d0)/(d1-d0)
def skin(d0, d1): return [(R(d0), d0)] + [(r_, d) for d, r_ in OUTLINE if d0 + .01 < d < d1 - .01] + [(R(d1), d1)]
def solid(d0, d1): return lathe('solid', [(0, d0)] + skin(d0, d1) + [(0, d1)])
print('CHECK front face %.1f mm across, widest %.1f, depth %.1f' % (2*R(-LIP), 2*WIDEST, END + LIP))

# ---- 1. Shell: front ring and sides -------------------------------------------------
# Narrow inside around the board, then a step (which the tray rests on), then wide for the battery.
inner = GLASS_R + GAP
shell = lathe('shell', [(OPENING_R, 0), (OPENING_R, -LIP + 1.2), (OPENING_R + 1.2, -LIP)] + skin(-LIP, SEAT)
              + [(CAVITY_R, SEAT), (CAVITY_R, STANDOFF_END + 2), (CAVITY_R - 1.5, STANDOFF_END), (inner, STANDOFF_END), (inner, 0)])
add(shell, combine(box(-13.5, 13.5, -40, -26.2, STANDOFF_END - .5, SEAT), solid(5, SEAT), 'INTERSECT'))   # closes the battery off from the USB dip
dip = lathe('dip', [(0, -1)] + [(math.sin(math.pi*i/24), -math.cos(math.pi*i/24)) for i in range(1, 24)] + [(0, 1)], 64)
dip.data.transform(Matrix.Translation((0, -36.5, -USB_D)) @ Matrix.Diagonal((13.5, 9, 7.4, 1)))
cut(shell, dip)                                                                 # dip, so the cable reaches the port
cut(shell, pill(USB_W, USB_H, 22, 40, USB_D, 270))
cut(shell, box(-5.2, 5.2, -24.0, -20, 5.6, STANDOFF_END + 1))                   # the port's metal corners stick out past the glass
for a in (RST_ANGLE, BOOT_ANGLE):
    cut(shell, slab([(22, 6.0), (45, 6.0), (45, 30), (22, 30)], 6.2, a))        # slots for the buttons
for rr, a in SCREWS: cut(shell, rod(SCREW_BITE/2, 4.8, STANDOFF_END + 1, *polar(rr, a)))
# The knob goes in from the inside. Its wide foot stops it pulling out, whatever hangs from it.
foot = lathe('foot', [(0, 20), (6.0, 20), (6.0, 23.7), (4.4, 25.3), (4.4, 45), (0, 45)], 96)
sideways(foot, 90, STEM_D); cut(foot, box(-20, 20, 0, 60, -20, 0), box(-20, 20, 0, 60, STANDOFF_END, 40)); cut(shell, foot)

# Compass styling: a coin edge, and marks and letters pressed into the front ring.
def bar(x0, y0, x1, y1, w):
    """One stroke of a letter or mark on the front ring."""
    o = box(-w/2, math.hypot(x1-x0, y1-y0) + w/2, -w/2, w/2, -LIP - 1, -LIP + ENGRAVE)
    o.data.transform(Matrix.Translation((x0, y0, 0)) @ Matrix.Rotation(math.atan2(y1-y0, x1-x0), 4, 'Z')); return o
GROOVES = 90
def edge():                                      # fades out by itself where the pebble curves away
    return many([rod(.75, 0, 40, *polar(WIDEST + .25, 360*(i+.5)/GROOVES), 16) for i in range(GROOVES)])
cut(shell, edge())
marks = []
for i in range(36):
    if i % 9 in (0, 1, 8): continue            # room for the letters
    a = math.radians(i*10); r0 = 21.6 if i % 3 == 0 else 23.6
    marks.append(bar(r0*math.cos(a), r0*math.sin(a), 25.6*math.cos(a), 25.6*math.sin(a), .7))
cut(shell, many(marks))
w, h = 1.35, 1.6                                # half the width and height of a letter
LETTERS = {'N': (90, [(-w,-h,-w,h), (-w,h,w,-h), (w,-h,w,h)]),
           'E': (0, [(-w,-h,-w,h), (-w,h,w,h), (-w,0,w*.7,0), (-w,-h,w,-h)]),
           'S': (270, [(-w,h,w,h), (-w,0,-w,h), (-w,0,w,0), (w,-h,w,0), (-w,-h,w,-h)]),
           'W': (180, [(-w*1.2,h,-w*.6,-h), (-w*.6,-h,0,h*.5), (0,h*.5,w*.6,-h), (w*.6,-h,w*1.2,h)])}
for a, strokes in LETTERS.values():
    x, y = 23.6*math.cos(math.radians(a)), 23.6*math.sin(math.radians(a))
    for s in strokes: cut(shell, bar(x+s[0], y+s[1], x+s[2], y+s[3], .8))

# ---- 2. Tray: holds the board, carries the buttons and keeps the battery away from the electronics -------
tray = lathe('tray', [(0, STANDOFF_END + .5), (21.5, STANDOFF_END + .5), (21.5, STANDOFF_END), (29.6, STANDOFF_END), (29.6, TRAY_BACK), (0, TRAY_BACK)])
for x, y in MOUNTS: add(tray, rod(2.6, STANDOFF_END, TRAY_BACK - .5, x, y))
for s in (-1, 1): cut(tray, box(s*16.25 - 2.4, s*16.25 + 2.4, -5.2, 6.0, 5, STANDOFF_END + 1.35))     # hollows for the pin headers
for x, y in MOUNTS:                                                               # countersunk screw holes
    c = lathe('c', [(0, 5), (SCREW_HOLE/2, 5), (SCREW_HOLE/2, TRAY_BACK - 1.3), (2.2, TRAY_BACK - .3), (2.2, 30), (0, 30)], 48)
    c.data.transform(Matrix.Translation((x, y, 0))); cut(tray, c)
for rr, a in SCREWS: cut(tray, rod(SCREW_HOLE/2 + .1, 5, 30, *polar(rr, a)))
cut(tray, box(18.9, 23.2, 4.4, 11.8, 5, 30))                                       # the battery wires come through here
cut(tray, box(-13.9, 13.9, -40, -26.0, 5, 30), box(-7.8, 7.8, -40, -22.6, 5, TRAY_BACK - .4))   # room for the USB dip and plug
# The buttons: each is a block on a thin curved arm, so it moves in and out but always springs back.
# RST barely sticks out, so it is hard to press by accident.
for a, s, tip, out in ((RST_ANGLE, -1, RST_TIP, .2), (BOOT_ANGLE, 1, BOOT_TIP, 1.0)):
    cut(tray, sector(27.0, 31, a, a + s*26, 5, 30), slab([(23.1, 5), (31, 5), (31, 30), (23.1, 30)], 6.4, a))
    n = tip + BUTTON_GAP
    face = [(R(6.6 + i*.5) + out, 6.6 + i*.5) for i in range(12)] + [(R(TRAY_BACK) + out, TRAY_BACK)]
    block = slab([(23.9, TRAY_BACK), (23.9, 6.6)] + face, 5.0, a)
    add(block, slab([(24.1, 6.7), (n, 6.7), (n, 8.7), (24.1, 8.7 + 24.1 - n)], 2.4, a))
    add(block, sector(28.6 - SPRING/2, 28.6 + SPRING/2, a, a + s*27.5, STANDOFF_END + .3, TRAY_BACK))
    add(tray, block)

# ---- 3. Back cover ----------------------------------------------------------------------
cover = lathe('cover', [(0, SEAT)] + skin(SEAT, END) + [(0, END)])
cut(cover, edge())
spig = CAVITY_R - .2
ring = lathe('ring', [(spig - 1.3, SEAT - 3), (spig - .3, SEAT - 3), (spig, SEAT - 2.6), (spig, SEAT + .5), (spig - 1.3, SEAT + .5)])
cut(ring, box(-18, 18, -40, 40, 5, SEAT)); add(cover, ring)                        # open where the battery's corners go
for rr, a in SCREWS: add(cover, rod(2.6, TRAY_BACK + .1, SEAT + .5, *polar(rr, a)))   # posts that press the tray home
for s in (-1, 1): add(cover, box(*sorted((s*17.9, s*19.1)), -9, 9, SEAT - 3, SEAT + .5))   # rails beside the battery
for a in (RST_ANGLE, BOOT_ANGLE):                                                 # fingers that close the slots behind the buttons
    add(cover, combine(slab([(29.9, TRAY_BACK + .3), (45, TRAY_BACK + .3), (45, SEAT + .5), (29.9, SEAT + .5)], 5.6, a), solid(5, END), 'INTERSECT'))
for rr, a in SCREWS:
    x, y = polar(rr, a); cut(cover, rod(SCREW_HOLE/2 + .1, 5, 30, x, y), rod(HEAD_HOLE/2, END - 1.8, 30, x, y))

# ---- 4. Knob on top, with a hole for string or a key ring -----------------------------
# Drawn as (radius, height above the middle of the case)
knob = lathe('knob', [(0, 22), (5.8, 22), (5.8, 23.6), (4.2, 25.2), (4.2, 34.4), (3.6, 35), (3.0, 35), (3.0, 35.9), (4.2, 37.1), (4.2, 43.4), (3.4, 44.2), (0, 44.2)], 96)
cut(knob, many([rod(.45, 36.3, 46, 4.35*math.cos(2*math.pi*(i+.5)/16), 4.35*math.sin(2*math.pi*(i+.5)/16), 12) for i in range(16)]))
hole = lathe('hole', [(0, -9), (LOOP_HOLE/2 + 1.3, -5), (LOOP_HOLE/2, -3.4), (LOOP_HOLE/2, 3.4), (LOOP_HOLE/2 + 1.3, 5), (0, 9)], 48)
hole.data.transform(Matrix.Translation((0, 0, -LOOP_H)) @ Matrix.Rotation(math.pi/2, 4, 'X')); cut(knob, hole)
sideways(knob, 90, STEM_D)
cut(knob, lathe('b', [(0, -20), (inner + .1, -20), (inner + .1, 40), (0, 40)]), box(-20, 20, 0, 30, -20, .2), box(-20, 20, 0, 30, STANDOFF_END - .2, 40))

# ---- 5. Bow: the pocket-watch ring. It springs into the knob's hole, and is optional ------
def bow_shape():
    bm = bmesh.new(); R, c = 9.0, LOOP_H + 7.2; path = []
    a0 = math.degrees(math.asin(-7.2/R)) + 2
    n = 72; prev = None
    for i in range(n+1):
        a = math.radians(a0 + (180 - 2*a0)*i/n); u = Vector((math.cos(a), math.sin(a), 0)); m = Vector((0, c, -STEM_D)) + u*R
        ring = [bm.verts.new(m + u*x + Vector((0, 0, z))) for x, z in ((-1.4,-.8),(-.8,-1.4),(.8,-1.4),(1.4,-.8),(1.4,.8),(.8,1.4),(-.8,1.4),(-1.4,.8))]
        if prev:
            for k in range(8): bm.faces.new((prev[k], prev[(k+1)%8], ring[(k+1)%8], ring[k]))
        else: bm.faces.new(ring)
        prev = ring
    bm.faces.new(prev[::-1]); return obj('bow', bm)
bow = bow_shape()
for s in (-1, 1):
    pin = rod(1.3, 0, 4.6, seg=24)                  # from 2.4 to 7.0 mm out from the middle
    pin.data.transform(Matrix.Translation((s*2.4, LOOP_H, -STEM_D)) @ Matrix.Rotation(-s*math.pi/2, 4, 'Y')); add(bow, pin)
parts = [shell, tray, cover, knob, bow]

# ---- Stand-in board, for checking the fit and for the pictures -----------------------
P = PLAY
def board_parts():
    b = {'glass': rod(GLASS_R, P, 1.1 + P, seg=SEG), 'frame': rod(22.0, 1.1 + P, 5 + P, seg=SEG), 'pcb': rod(22.3, 5 + P, PCB_BACK, seg=SEG)}
    b['usb'] = box(-4.5, 4.5, -23.05, -15.7, PCB_BACK, PCB_BACK + 3.5)
    for i, (x, y) in enumerate(MOUNTS): b['mount%d' % i] = rod(1.75, PCB_BACK, STANDOFF_END - .01, x, y)
    for s in (-1, 1): b['header%d' % s] = box(s*16.25 - 2, s*16.25 + 2, -4.8, 5.6, PCB_BACK, PCB_BACK + 5)
    b['bat'] = box(5.5, 12.5, 9, 14, PCB_BACK, PCB_BACK + 3.8)
    for k, a, tip in (('boot', BOOT_ANGLE, BOOT_TIP), ('rst', RST_ANGLE, RST_TIP)):
        b[k] = slab([(17.5, PCB_BACK + .01), (tip, PCB_BACK + .01), (tip, PCB_BACK + 2), (17.5, PCB_BACK + 2)], 2.2, a)
    bw, bl, bt = BATTERY
    b['battery'] = box(-bw/2, bw/2, -bl/2, bl/2, SEAT - .02 - bt - SWELL + .04, SEAT - .02)      # drawn already swollen
    return b
board = board_parts()

# ---- Checks ----------------------------------------------------------------------
def volume(o):
    bm = bmesh.new(); bm.from_mesh(o.data); v = bm.calc_volume(); bm.free(); return v
def clash(a, b):
    t = a.copy(); t.data = a.data.copy(); scene.collection.objects.link(t)
    combine(t, b, 'INTERSECT', keep=True); v = abs(volume(t)) if len(t.data.polygons) else 0
    bpy.data.objects.remove(t); return v
def check_and_save():
    global ok
    for o in parts:
        bm = bmesh.new(); bm.from_mesh(o.data)
        bad = sum(not e.is_manifold for e in bm.edges)
        todo, islands = set(bm.verts), 0
        while todo:
            islands += 1; stack = [todo.pop()]
            while stack:
                for e in stack.pop().link_edges:
                    for v in e.verts:
                        if v in todo: todo.remove(v); stack.append(v)
        size = [max(v.co[i] for v in bm.verts) - min(v.co[i] for v in bm.verts) for i in range(3)]
        print('CHECK %-6s open edges %d, pieces %d, volume %.0f mm3, size %.1f x %.1f x %.1f' % (o.name, bad, islands, bm.calc_volume(), *size))
        ok &= bad == 0 and islands == 1 and bm.calc_volume() > 0; bm.free()
    for i, a in enumerate(parts):
        for b in parts[i+1:] + list(board.values()):
            v = clash(a, b)
            if v > 0.02: ok = False; print('CHECK CLASH', a.name, [k for k in board if board[k] is b] or b.name, round(v, 3))
    plug = pill(12.35, 6.5, 23.1, 60, USB_D, 270)      # largest plug body the USB-C standard allows
    for o in parts:
        v = clash(o, plug)
        if v > 0.02: ok = False; print('CHECK CLASH plug', o.name, round(v, 3))
    bpy.data.objects.remove(plug)
    names = list(board)
    for k in names:                                    # the battery must not touch anything on the board
        if k != 'battery' and clash(board['battery'], board[k]) > .02: ok = False; print('CHECK CLASH battery', k)
    def moved(o, v):
        t = o.copy(); t.data = o.data.copy(); scene.collection.objects.link(t); t.data.transform(Matrix.Translation(v)); return t
    for step in (2, 5, 9, 13, 18, 23):                 # can the shell slide on over the board and cover?
        t = moved(shell, (0, 0, step))
        for o in [cover, tray, *board.values()]:
            v = clash(t, o)
            if v > .02: ok = False; print('CHECK CLASH sliding on', step, o.name, round(v, 2))
        bpy.data.objects.remove(t)
    for step in (1, 3, 8, 14, 20):                          # can the knob go in from the inside?
        t = moved(knob, (0, -step, 0)); v = clash(t, shell); bpy.data.objects.remove(t)
        if v > .02: ok = False; print('CHECK CLASH knob going in', step, round(v, 2))
    for step in (1, 3, 6, 9):                          # can the board drop onto the tray, past the buttons?
        for k, o in board.items():
            if k == 'battery': continue
            t = moved(o, (0, 0, step)); v = clash(t, tray); bpy.data.objects.remove(t)
            if v > .02: ok = False; print('CHECK CLASH board onto tray', step, k, round(v, 2))
    print('CHECK RESULT', 'all good' if ok else 'PROBLEMS')

    # ---- Print files, each turned the way it should sit on the printer ------------------
    flip = Matrix.Rotation(math.pi, 4, 'X')
    turn = {'shell': flip, 'cover': Matrix(), 'tray': Matrix(), 'knob': Matrix.Rotation(-math.pi/2, 4, 'X'), 'bow': Matrix()}
    for o in parts:
        t = o.copy(); t.data = o.data.copy(); scene.collection.objects.link(t); t.data.transform(turn[o.name])
        c = [v.co for v in t.data.vertices]
        t.data.transform(Matrix.Translation((-(min(v.x for v in c)+max(v.x for v in c))/2, -(min(v.y for v in c)+max(v.y for v in c))/2, -min(v.z for v in c))))
        for x in scene.objects: x.select_set(x is t)
        bpy.context.view_layer.objects.active = t
        bpy.ops.export_mesh.stl(filepath=os.path.join(HERE, o.name + '.stl'), use_selection=True)
        bpy.data.objects.remove(t)
ok = True
if only != 'pictures': check_and_save()

# ---- Colours, lights and camera -------------------------------------------------------
def material(name, rgb, rough=.4, metal=0, image=None):
    m = bpy.data.materials.new(name); m.use_nodes = True; n = m.node_tree.nodes; p = n['Principled BSDF']
    p.inputs['Base Color'].default_value = (*rgb, 1); p.inputs['Roughness'].default_value = rough; p.inputs['Metallic'].default_value = metal
    if image:
        t = n.new('ShaderNodeTexImage'); t.image = bpy.data.images.load(image); t.interpolation = 'Closest'; t.image.pack()
        p.inputs['Base Color'].default_value = (0, 0, 0, 1); p.inputs['Emission Strength'].default_value = 1.1
        m.node_tree.links.new(t.outputs['Color'], p.inputs['Emission'])
    return m
if only == 'checks': sys.exit(0 if ok else 1)
picture = os.path.abspath(args[-1]) if args[:1] == ['--render'] or only == 'pictures' else None
silver = material('battery', (.55, .57, .6), .35, .6)
white, dark = material('white plastic', (.8, .8, .79), .35), material('black glass', (.004, .004, .005), .12)
blue, brass, steel = material('board', (.01, .06, .18), .5), material('brass', (.8, .5, .15), .3, 1), material('steel', (.6, .6, .6), .3, 1)
for o in parts:
    o.data.materials.clear(); o.data.materials.append(white); o.data.use_auto_smooth = True; o.data.auto_smooth_angle = math.radians(30)
    for f in o.data.polygons: f.use_smooth = True; f.material_index = 0
shell.data.materials.append(material('paint in the marks', (.02, .02, .025), .5))
for f in shell.data.polygons:
    if abs(f.center.z - (LIP - ENGRAVE)) < .02 and f.normal.z > .95: f.material_index = 1
for k, o in board.items():
    o.name = 'board ' + k; o.data.materials.clear()
    o.data.materials.append(dark if k in ('glass', 'frame') or 'header' in k else silver if k == 'battery' else blue if k == 'pcb' else brass if 'mount' in k else white if k == 'bat' else steel)
if picture:
    bm = bmesh.new(); c = [bm.verts.new((18.375*math.cos(2*math.pi*i/128), 18.375*math.sin(2*math.pi*i/128), -P + .01)) for i in range(128)]
    f = bm.faces.new(c); uv = bm.loops.layers.uv.new()
    for l in f.loops: l[uv].uv = (.5 + l.vert.co.x/36.75, .5 + l.vert.co.y/36.75)
    me = bpy.data.meshes.new('screen'); bm.to_mesh(me); bm.free()
    s = bpy.data.objects.new('board screen', me); scene.collection.objects.link(s); me.materials.append(material('screen', (0, 0, 0), .2, 0, picture)); board['screen'] = s
scene.unit_settings.system = 'METRIC'; scene.unit_settings.scale_length = .001; scene.unit_settings.length_unit = 'MILLIMETERS'
world = bpy.data.worlds.new('w'); scene.world = world; world.use_nodes = True
world.node_tree.nodes['Background'].inputs[0].default_value = (.5, .53, .56, 1); world.node_tree.nodes['Background'].inputs[1].default_value = .55
target = bpy.data.objects.new('look here', None); scene.collection.objects.link(target)
def aim(o):
    c = o.constraints.new('TRACK_TO'); c.target = target; c.track_axis = 'TRACK_NEGATIVE_Z'; c.up_axis = 'UP_Y'
def lamp(loc, size, power):
    l = bpy.data.lights.new('light', 'AREA'); l.size = size; l.energy = power
    o = bpy.data.objects.new('light', l); o.location = loc; scene.collection.objects.link(o); aim(o)
for side in (1, -1):
    lamp((-90, 110, side*120), 70, 260000); lamp((120, 20, side*90), 50, 60000)
cam = bpy.data.objects.new('camera', bpy.data.cameras.new('camera')); scene.collection.objects.link(cam); scene.camera = cam; aim(cam)
cam.data.lens = 80; cam.data.clip_end = 2000; cam.location = (0, 6, 215)
scene.render.engine = 'CYCLES'; scene.cycles.samples = 32; scene.cycles.use_denoising = True
scene.view_settings.view_transform = 'Standard'
scene.render.resolution_x = scene.render.resolution_y = 800

def shot(name, loc, look=(0, 2, -8)):
    cam.location = loc; target.location = look
    scene.render.filepath = os.path.join(HERE, name + '.png'); bpy.ops.render.render(write_still=True)
if picture:
    shot('front', (0, 7, 250), (0, 7, -10))
    shot('below', (-125, -135, 145), (0, 2, -11))
    shot('buttons', (-240, 20, 70), (0, 6, -11))
    shot('back', (90, 70, -225), (0, 6, -11))
    cover.location.z = -62; board['battery'].location.z = -42; tray.location.z = -17; shell.location.z = 24; knob.location = bow.location = (0, 12, 24)
    shot('apart', (290, 100, 170), (0, 6, -30)); board['battery'].location.z = 0
    for o in parts: o.location = (0, 0, 0)
    cam.location = (0, 7, 250); target.location = (0, 7, -10)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'housing.blend'))
