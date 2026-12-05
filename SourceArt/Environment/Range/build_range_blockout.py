# 射撃試験場(ステージ1)の背景の小物を仮組みするスクリプト(設計書 10章・14章「見た目と音の方向」・17章の小物)。
# Blender のテキストエディタか MCP から実行する。何度実行しても同じ結果になる。
# 単位はメートル。原点は各部品の床に接する面の中心(天井の梁は上面の中心)。FBX は部品ごとに Export に書き出す
import bpy, bmesh, math, os
from mathutils import Vector, Matrix

HERE = "D:/Projects/ProvingNight/SourceArt/Environment/Range"

for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
for m in list(bpy.data.meshes):
    bpy.data.meshes.remove(m)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0


def mat(name, color, emit=None, rough=0.5, metal=0.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = (*emit, 1)
        b.inputs["Emission Strength"].default_value = 4.0
    return m


# スロット 0: 金属、1: 発光(UE で色違いの材質を当てる)、2: パネル(つやのある暗い板)
M_METAL = mat("M_Range_Metal", (0.05, 0.055, 0.065), rough=0.45, metal=0.7)
M_GLOW = mat("M_Range_Glow", (0.0, 0.7, 1.0), emit=(0.0, 0.8, 1.0))
M_PANEL = mat("M_Range_Panel", (0.02, 0.025, 0.035), rough=0.15, metal=0.2)
MATS = [M_METAL, M_GLOW, M_PANEL]


def add_box(bm, mn, mx, mi=0):
    mn, mx = Vector(mn), Vector(mx)
    vs = bmesh.ops.create_cube(bm, size=1.0)["verts"]
    M = Matrix.Translation((mn + mx) / 2) @ Matrix.Diagonal((*(mx - mn), 1))
    bmesh.ops.transform(bm, matrix=M, verts=vs)
    for f in {f for v in vs for f in v.link_faces}:
        f.material_index = mi


def add_cyl(bm, start, end, r, mi=0, seg=16):
    start, end = Vector(start), Vector(end)
    d = end - start
    vs = bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r, radius2=r, depth=d.length)["verts"]
    rot = d.normalized().to_track_quat('Z', 'Y').to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation((start + end) / 2) @ rot, verts=vs)
    for f in {f for v in vs for f in v.link_faces}:
        f.material_index = mi


def add_slab(bm, w, depth, h, tilt_deg, base, mi=0):
    """幅 w(Y)、奥行き depth、厚み h の板を、手前の下端を軸に tilt_deg 起こして置く"""
    vs = bmesh.ops.create_cube(bm, size=1.0)["verts"]
    M = Matrix.Translation(Vector(base)) @ Matrix.Rotation(math.radians(-tilt_deg), 4, 'Y') @ \
        Matrix.Translation(Vector((depth / 2, 0, h / 2))) @ Matrix.Diagonal((depth, w, h, 1))
    bmesh.ops.transform(bm, matrix=M, verts=vs)
    for f in {f for v in vs for f in v.link_faces}:
        f.material_index = mi


def make(name, build, x_offset=0.0):
    bm = bmesh.new()
    build(bm)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for m in MATS:
        me.materials.append(m)
    o = bpy.data.objects.new(name, me)
    o.location = (x_offset, 0, 0)
    scene.collection.objects.link(o)
    bev = o.modifiers.new("Bevel", 'BEVEL')
    bev.width = 0.006
    bev.segments = 1
    bev.limit_method = 'ANGLE'
    return o


# ---- 射撃ブースの仕切り: 長さ 2.2m(X)、高さ 2.4m。金属の枠、暗い板、上端と前端の発光ライン ----
def partition(bm):
    L, H, T = 2.2, 2.4, 0.08
    add_box(bm, (-L / 2, -T / 2, 0), (-L / 2 + 0.08, T / 2, H))             # 後ろの柱
    add_box(bm, (L / 2 - 0.08, -T / 2, 0), (L / 2, T / 2, H))               # 前の柱
    add_box(bm, (-L / 2, -T / 2, H - 0.08), (L / 2, T / 2, H))              # 上の枠
    add_box(bm, (-L / 2, -T / 2, 0), (L / 2, T / 2, 0.12))                  # 下の枠(幅木)
    add_box(bm, (-L / 2 + 0.08, -0.02, 0.12), (L / 2 - 0.08, 0.02, H - 0.08), mi=2)  # 板
    add_box(bm, (-L / 2, -T / 2 - 0.005, H - 0.05), (L / 2, T / 2 + 0.005, H - 0.03), mi=1)  # 上端の光
    add_box(bm, (L / 2 - 0.05, -T / 2 - 0.005, 0.12), (L / 2 - 0.03, T / 2 + 0.005, H - 0.08), mi=1)  # 前端の光


# ---- 正面のカウンター(腰の高さの遮蔽物を兼ねる): 幅 1.4m(Y)、奥行き 0.35m、高さ 1.0m ----
def counter(bm):
    W, D, H = 1.4, 0.35, 1.0
    add_box(bm, (-D / 2, -W / 2, 0), (D / 2, W / 2, H - 0.04), mi=2)
    add_box(bm, (-D / 2 - 0.04, -W / 2 - 0.03, H - 0.04), (D / 2 + 0.02, W / 2 + 0.03, H))   # 天板
    add_box(bm, (-D / 2 - 0.045, -W / 2, H - 0.09), (-D / 2 - 0.035, W / 2, H - 0.07), mi=1)  # 手前の光
    add_box(bm, (-D / 2 - 0.01, -W / 2, 0), (D / 2 + 0.01, W / 2, 0.08))                       # 幅木


# ---- 柱: 0.6m 角、高さ 12m。4面の中央に縦の発光ライン、足元と上に金具 ----
def pillar(bm):
    S, H = 0.6, 12.0
    add_box(bm, (-S / 2, -S / 2, 0), (S / 2, S / 2, H))
    add_box(bm, (-S / 2 - 0.06, -S / 2 - 0.06, 0), (S / 2 + 0.06, S / 2 + 0.06, 0.5))
    add_box(bm, (-S / 2 - 0.04, -S / 2 - 0.04, H - 0.4), (S / 2 + 0.04, S / 2 + 0.04, H))
    for sx, sy in [(1, 0), (-1, 0), (0, 1), (0, -1)]:
        c = Vector((sx * (S / 2 + 0.005), sy * (S / 2 + 0.005), 0))
        half = Vector((0.02 if sx else 0.025, 0.02 if sy else 0.025, 0))
        add_box(bm, (c.x - half.x, c.y - half.y, 0.7), (c.x + half.x, c.y + half.y, H - 0.6), mi=1)


# ---- 天井の梁: 長さ 50m(Y)、断面 0.4×0.6m のトラス風。下面に光の帯。原点は上面の中心 ----
def ceiling_beam(bm):
    L, W, H = 50.0, 0.4, 0.6
    add_box(bm, (-W / 2, -L / 2, -0.08), (W / 2, L / 2, 0))            # 上弦
    add_box(bm, (-W / 2, -L / 2, -H), (W / 2, L / 2, -H + 0.08))       # 下弦
    n = 40
    for i in range(n + 1):                                             # 斜材の代わりの縦材
        y = -L / 2 + L * i / n
        add_box(bm, (-0.03, y - 0.03, -H + 0.08), (0.03, y + 0.03, -0.08))
    add_box(bm, (-0.06, -L / 2, -H - 0.03), (0.06, L / 2, -H), mi=1)   # 光の帯


# ---- 配管: 長さ 10m(X)、太さの違う3本と留め具。壁に沿わせる。原点は壁側の下端 ----
def pipes(bm):
    L = 10.0
    for (y, z, r) in [(0.2, 0.2, 0.15), (0.2, 0.55, 0.1), (0.2, 0.85, 0.07)]:
        add_cyl(bm, (-L / 2, y, z), (L / 2, y, z), r)
    for x in [-4.5, -1.5, 1.5, 4.5]:
        add_box(bm, (x - 0.05, 0, 0), (x + 0.05, 0.4, 1.0))
    add_box(bm, (-L / 2, 0.36, 0.38), (L / 2, 0.38, 0.40), mi=1)       # 配管に沿う細い光


# ---- 弾止め(奥の壁の手前): 幅 10m(Y)の斜めの板を3段。原点は手前の下端の中心 ----
def backstop(bm):
    W = 10.0
    for i, (x, z, tilt) in enumerate([(0.0, 0.0, 35), (1.2, 1.6, 35), (2.4, 3.2, 35)]):
        add_slab(bm, W, 2.2, 0.15, tilt, (x, 0, z), mi=2)
        add_box(bm, (x + 1.6, -W / 2, 0), (x + 1.8, W / 2, z + 1.3))   # 支え
    add_box(bm, (-0.05, -W / 2, 0.02), (0.0, W / 2, 0.06), mi=1)       # 足元の光


PARTS = [
    ("SM_Range_Partition", partition),
    ("SM_Range_Counter", counter),
    ("SM_Range_Pillar", pillar),
    ("SM_Range_CeilingBeam", ceiling_beam),
    ("SM_Range_Pipes", pipes),
    ("SM_Range_Backstop", backstop),
]
objs = []
for i, (name, fn) in enumerate(PARTS):
    objs.append(make(name, fn, x_offset=i * 4.0))   # Blender 上で重ならないよう横に並べる(書き出し時は原点へ戻す)

os.makedirs(HERE + "/Export", exist_ok=True)
for o in objs:
    keep = o.location.copy()
    o.location = (0, 0, 0)
    for other in bpy.data.objects:
        other.select_set(other == o)
    with bpy.context.temp_override(selected_objects=[o], active_object=o):
        bpy.ops.export_scene.fbx(filepath=f"{HERE}/Export/{o.name}.fbx", use_selection=True,
                                 object_types={'MESH'}, use_mesh_modifiers=True, mesh_smooth_type='FACE',
                                 apply_scale_options='FBX_SCALE_UNITS', bake_anim=False, add_leaf_bones=False)
    o.location = keep
    print("exported", o.name, "dims(m)=", tuple(round(d, 2) for d in o.dimensions))

bpy.ops.wm.save_as_mainfile(filepath=HERE + "/Range_Blockout.blend")
print("saved")
