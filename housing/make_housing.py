# Builds the radar-style housing, checks it, and saves the print files.
#   /Applications/Blender.app/Contents/MacOS/Blender -b -P housing/make_housing.py
# Add  -- --render SCREEN.png  to make the pictures too.
#
# All sizes are millimetres. Seen from the front: X right, Y up, Z towards you.
# "d" below means depth behind the inside of the front lip, so Z = -d.
import bpy, bmesh, math, os, sys
from mathutils import Matrix, Vector

# ---- Numbers to change if the fit is wrong -----------------------------------
GLASS_R      = 23.0    # the board's glass is 46.00 across
GAP          = 0.35    # space around the glass. Raise it if the board is tight
OPENING_R    = 19.2    # front window. The lit area is 18.4, the rest is black border
BODY_R       = 26.0    # outside of the case
BEZEL_R      = 26.8    # the fatter front ring
LIP          = 1.8     # thickness of the front ring in front of the glass
SEAT         = 15.0    # depth where the back cover starts. Raise for more room inside
COVER        = 2.0     # back cover thickness
USB_W, USB_H = 12.9, 7.1   # opening for the cable's plastic plug
SCREW_HOLE   = 2.4     # loose hole for an M2 screw
SCREW_BITE   = 1.7     # tight hole that an M2 screw cuts its own thread in
HEAD_HOLE    = 4.4     # for an M2 screw head
BOOT_GAP     = 0.25    # space between the BOOT button and its switch. Raise it if BOOT is always
                       # pressed, lower it if pressing does nothing
BOOT_SPRING  = 1.0     # thickness of the BOOT button's bendy part. Thinner is softer
# ---- The board, from Waveshare's drawing -------------------------------------
PLAY         = 0.2     # front-to-back slack, so the glass is never squeezed
PCB_BACK     = 6.2 + PLAY
STANDOFF_END = PCB_BACK + 4.0
USB_D        = PCB_BACK + 1.6
MOUNTS       = [(-15.75, 11.6), (15.75, 11.6), (-15.75, -11.5), (15.75, -11.5)]
RST_ANGLE    = 152.1                   # reset switch, degrees around from 3 o'clock
BOOT_ANGLE   = 205.9                   # boot switch
BOOT_TIP     = 21.35                   # how far the boot switch's tip is from the middle
SIDE_D       = 12.4                    # depth of the two side screws
STEM_D       = 8.6                     # depth of the knob on top
SEG = 192
HERE = os.path.dirname(os.path.abspath(__file__))

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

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

# ---- 1. Shell: front ring and side wall ---------------------------------------
inner = GLASS_R + GAP
shell = lathe('shell', [(OPENING_R, 0), (OPENING_R, -LIP + 1.2), (OPENING_R + 1.2, -LIP)]
              + arc(BEZEL_R - 2.6, -LIP + 2.6, 2.6, -90, 0)
              + arc(BEZEL_R - .8, 3.4, .8, 0, 90, 5)
              + [(BODY_R, 4.2), (BODY_R, SEAT), (inner, SEAT), (inner, 0)])
cut(shell, pill(USB_W, USB_H, 22, 30, USB_D, 270))
cut(shell, sideways(rod(1.3, 22, 30), RST_ANGLE, PCB_BACK + 1.0))       # pinhole for reset
cut(shell, slab([(22, 5.3), (30, 5.3), (30, 20), (22, 20)], 6.2, BOOT_ANGLE))   # slot for the BOOT button
for a in (0, 180):
    cut(shell, sideways(rod(SCREW_HOLE/2, 22, 30), a, SIDE_D))
    cut(shell, sideways(rod(HEAD_HOLE/2, BODY_R - 1.3, 30), a, SIDE_D))
cut(shell, sideways(rod(2.1, 22, 30), 90, STEM_D))

# ---- 2. Back cover: posts reach the board's four brass mounts ----------------------
spig = inner - 0.2
cover = lathe('cover', [(0, SEAT), (BODY_R, SEAT)] + arc(BODY_R - 1.4, SEAT + COVER - 1.4, 1.4, 0, 90, 8) + [(0, SEAT + COVER)])
ring = lathe('ring', [(21.6, 10.9), (spig - .3, 10.9), (spig, 11.3), (spig, SEAT + .5), (21.6, SEAT + .5)])
cut(ring, box(-7.6, 7.6, -30, -15, 5, SEAT))       # leaves room for the USB plug
add(cover, ring)
disc = lathe('disc', [(0, 5), (spig, 5), (spig, 30), (0, 30)])
blocks = add(box(19.5, 24, -3.2, 3.2, 10.9, SEAT + .5), box(-24, -19.5, -3.2, 3.2, 10.9, SEAT + .5))
add(cover, combine(blocks, disc, 'INTERSECT'))
for x, y in MOUNTS: add(cover, rod(2.4, STANDOFF_END, SEAT + .5, x, y))
for x, y in MOUNTS:
    cut(cover, rod(SCREW_HOLE/2, 5, 30, x, y), rod(HEAD_HOLE/2, SEAT + COVER - 1.8, 30, x, y))
for a in (0, 180): cut(cover, sideways(rod(SCREW_BITE/2, 18, 30), a, SIDE_D))

# The BOOT button: a springy tab that fills the slot in the shell, with a nub that reaches the switch.
s, n = 24.0 + BOOT_SPRING, BOOT_TIP + BOOT_GAP
add(cover, slab([(24, SEAT + .5), (24, 5.9), (26.2, 5.9), (26.9, 6.6), (26.9, 9.8), (s, 11.7), (s, 14.2), (s + .5, 14.7), (s + .5, SEAT + .5)], 5.0, BOOT_ANGLE),
    slab([(24.2, 6.7), (n, 6.7), (n, 8.7), (24.2, 8.7 + 24.2 - n)], 2.4, BOOT_ANGLE))

# ---- 3. Knob on top, glued in ---------------------------------------------------
# Drawn as (radius, height above the middle of the case)
knob = lathe('knob', [(0, 25), (3.5, 25), (3.5, 28.6), (3.0, 29.1), (2.2, 29.1), (2.2, 30.5), (3.9, 32.0), (3.9, 34.5), (3.4, 35.0), (0, 35.0)], 96)
sideways(knob, 90, STEM_D)
cut(knob, lathe('b', [(0, 0), (BODY_R + .05, 0), (BODY_R + .05, 20), (0, 20)]))
add(knob, sideways(rod(1.95, BODY_R - 2.3, BODY_R + 1), 90, STEM_D))
parts = [shell, cover, knob]

# ---- Stand-in board, for checking the fit and for the pictures -----------------------
P = PLAY
def board_parts():
    b = {'glass': rod(GLASS_R, P, 1.1 + P, seg=SEG), 'frame': rod(22.0, 1.1 + P, 5 + P, seg=SEG), 'pcb': rod(22.3, 5 + P, PCB_BACK, seg=SEG)}
    b['usb'] = box(-4.5, 4.5, -23.05, -15.7, PCB_BACK, PCB_BACK + 3.2)
    for i, (x, y) in enumerate(MOUNTS): b['mount%d' % i] = rod(1.75, PCB_BACK, STANDOFF_END - .01, x, y)
    for s in (-1, 1): b['header%d' % s] = box(s*16.25 - 2, s*16.25 + 2, -4.8, 5.6, PCB_BACK, PCB_BACK + 5)
    b['bat'] = box(5.5, 12.5, 9, 14, PCB_BACK, PCB_BACK + 3.8)
    b['boot'] = slab([(17.5, PCB_BACK + .01), (BOOT_TIP, PCB_BACK + .01), (BOOT_TIP, PCB_BACK + 2), (17.5, PCB_BACK + 2)], 2.2, BOOT_ANGLE)
    return b
board = board_parts()

# ---- Checks ----------------------------------------------------------------------
def volume(o):
    bm = bmesh.new(); bm.from_mesh(o.data); v = bm.calc_volume(); bm.free(); return v
def clash(a, b):
    t = a.copy(); t.data = a.data.copy(); scene.collection.objects.link(t)
    combine(t, b, 'INTERSECT', keep=True); v = abs(volume(t)) if len(t.data.polygons) else 0
    bpy.data.objects.remove(t); return v
ok = True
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
plug = pill(12.35, 6.5, 23.1, 45, USB_D, 270)      # largest plug body the USB-C standard allows
for o in parts:
    v = clash(o, plug)
    if v > 0.02: ok = False; print('CHECK CLASH plug', o.name, round(v, 3))
bpy.data.objects.remove(plug)
print('CHECK RESULT', 'all good' if ok else 'PROBLEMS')

# ---- Print files, each turned the way it should sit on the printer ------------------
flip = Matrix.Rotation(math.pi, 4, 'X')
turn = {'shell': flip, 'cover': Matrix(), 'knob': Matrix.Rotation(-math.pi/2, 4, 'X')}
for o in parts:
    t = o.copy(); t.data = o.data.copy(); scene.collection.objects.link(t); t.data.transform(turn[o.name])
    c = [v.co for v in t.data.vertices]
    t.data.transform(Matrix.Translation((-(min(v.x for v in c)+max(v.x for v in c))/2, -(min(v.y for v in c)+max(v.y for v in c))/2, -min(v.z for v in c))))
    for x in scene.objects: x.select_set(x is t)
    bpy.context.view_layer.objects.active = t
    bpy.ops.export_mesh.stl(filepath=os.path.join(HERE, o.name + '.stl'), use_selection=True)
    bpy.data.objects.remove(t)

# ---- Colours, lights and camera -------------------------------------------------------
def material(name, rgb, rough=.4, metal=0, image=None):
    m = bpy.data.materials.new(name); m.use_nodes = True; n = m.node_tree.nodes; p = n['Principled BSDF']
    p.inputs['Base Color'].default_value = (*rgb, 1); p.inputs['Roughness'].default_value = rough; p.inputs['Metallic'].default_value = metal
    if image:
        t = n.new('ShaderNodeTexImage'); t.image = bpy.data.images.load(image); t.interpolation = 'Closest'; t.image.pack()
        p.inputs['Base Color'].default_value = (0, 0, 0, 1); p.inputs['Emission Strength'].default_value = 1.1
        m.node_tree.links.new(t.outputs['Color'], p.inputs['Emission'])
    return m
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
picture = os.path.abspath(args[1]) if args[:1] == ['--render'] else None
white, dark = material('white plastic', (.8, .8, .79), .35), material('black glass', (.004, .004, .005), .12)
blue, brass, steel = material('board', (.01, .06, .18), .5), material('brass', (.8, .5, .15), .3, 1), material('steel', (.6, .6, .6), .3, 1)
for o in parts:
    o.data.materials.append(white); o.data.use_auto_smooth = True; o.data.auto_smooth_angle = math.radians(30)
    for f in o.data.polygons: f.use_smooth = True
for k, o in board.items():
    o.name = 'board ' + k; o.data.materials.clear()
    o.data.materials.append(dark if k in ('glass', 'frame') or 'header' in k else blue if k == 'pcb' else brass if 'mount' in k else white if k == 'bat' else steel)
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
cam.data.lens = 80; cam.data.clip_end = 2000; cam.location = (0, 0, 190)
scene.render.engine = 'CYCLES'; scene.cycles.samples = 48; scene.cycles.use_denoising = True
scene.view_settings.view_transform = 'Standard'
scene.render.resolution_x = scene.render.resolution_y = 800

def shot(name, loc, look=(0, 2, -8)):
    cam.location = loc; target.location = look
    scene.render.filepath = os.path.join(HERE, name + '.png'); bpy.ops.render.render(write_still=True)
if picture:
    shot('front', (0, 2, 190))
    shot('below', (-95, -105, 110))
    shot('back', (75, 50, -175))
    cover.location.z = -38; shell.location.z = 22; knob.location = (0, 12, 22)
    shot('apart', (170, 60, 130), (0, 3, -14))
    for o in parts: o.location = (0, 0, 0)
    cam.location = (0, 2, 190); target.location = (0, 2, -8)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'housing.blend'))
