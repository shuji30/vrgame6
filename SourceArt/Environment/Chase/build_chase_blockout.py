# テストステージ「追跡戦」(設計書 23章)の仮組み: ワゴン車の荷室、街灯、標識の門、ビル、追跡車の車体。
# Blender のテキストエディタか MCP から実行する。何度実行しても同じ結果になる。単位はメートル。
# 向き: +X がワゴン車の後ろ(プレイヤーが向く方、追ってくる敵がいる方)。UE でもそのまま +X になる
import bpy, bmesh, math, os
from mathutils import Vector, Matrix

HERE = "D:/Projects/ProvingNight/SourceArt/Environment/Chase"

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


# スロット 0: 金属(車体・柱)、1: 発光、2: パネル(つやのある暗い面、窓)、3: 赤い発光(尾灯・敵の印)
MATS = [
    mat("M_Chase_Metal", (0.06, 0.065, 0.075), rough=0.4, metal=0.7),
    mat("M_Chase_Glow", (0.0, 0.7, 1.0), emit=(0.0, 0.8, 1.0)),
    mat("M_Chase_Panel", (0.02, 0.025, 0.035), rough=0.15, metal=0.2),
    mat("M_Chase_RedGlow", (1.0, 0.05, 0.05), emit=(1.0, 0.05, 0.05)),
]


def add_box(bm, mn, mx, mi=0, rot_z=0.0, pivot=(0, 0, 0)):
    mn, mx = Vector(mn), Vector(mx)
    vs = bmesh.ops.create_cube(bm, size=1.0)["verts"]
    M = Matrix.Translation((mn + mx) / 2) @ Matrix.Diagonal((*(mx - mn), 1))
    if rot_z:
        p = Vector(pivot)
        M = Matrix.Translation(p) @ Matrix.Rotation(math.radians(rot_z), 4, 'Z') @ Matrix.Translation(-p) @ M
    bmesh.ops.transform(bm, matrix=M, verts=vs)
    for f in {f for v in vs for f in v.link_faces}:
        f.material_index = mi


def add_cyl(bm, start, end, r, mi=0, seg=12):
    start, end = Vector(start), Vector(end)
    d = end - start
    vs = bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r, radius2=r, depth=d.length)["verts"]
    rot = d.normalized().to_track_quat('Z', 'Y').to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation((start + end) / 2) @ rot, verts=vs)
    for f in {f for v in vs for f in v.link_faces}:
        f.material_index = mi


def add_wedge(bm, x0, x1, y_half, z_bottom, z_top_back, z_top_front, mi=0):
    """前後で高さの違う箱(車の傾斜した屋根やボンネット)。x0 が後ろ、x1 が前"""
    v = [bm.verts.new(p) for p in [
        (x0, -y_half, z_bottom), (x1, -y_half, z_bottom), (x1, y_half, z_bottom), (x0, y_half, z_bottom),
        (x0, -y_half, z_top_back), (x1, -y_half, z_top_front), (x1, y_half, z_top_front), (x0, y_half, z_top_back)]]
    for idx in [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]:
        f = bm.faces.new([v[i] for i in idx])
        f.material_index = mi
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)


def make(name, build, x_offset):
    bm = bmesh.new()
    build(bm)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for m in MATS:
        me.materials.append(m)
    o = bpy.data.objects.new(name, me)
    o.location = (x_offset, 0, 0)
    scene.collection.objects.link(o)
    bev = o.modifiers.new("Bevel", 'BEVEL')
    bev.width = 0.008
    bev.segments = 1
    bev.limit_method = 'ANGLE'
    return o


# ---- ワゴン車の荷室: 後ろの開口部が x=0。荷室は x -3.2〜0、内幅 1.8m、床 z=0、天井 z=1.95 ----
def van(bm):
    L, W, H, T = 3.2, 0.9, 1.95, 0.06
    add_box(bm, (-L, -W - T, -0.08), (0.05, W + T, 0), mi=2)                  # 床
    add_box(bm, (-L, -W - T, -0.6), (0.1, W + T, -0.08))                       # 車体の下側
    add_box(bm, (0.05, -W - T, -0.45), (0.22, W + T, -0.2))                    # 後ろのバンパー
    add_box(bm, (-L, -W - T, 0), (0, -W, H))                                   # 左の壁
    add_box(bm, (-L, W, 0), (0, W + T, H))                                     # 右の壁
    add_box(bm, (-L, -W - T, H), (0.05, W + T, H + 0.08))                      # 天井
    add_box(bm, (-L - T, -W - T, 0), (-L, W + T, H + 0.08))                    # 運転席との仕切り
    add_box(bm, (-L - 0.005, -0.35, 1.2), (-L, 0.35, 1.6), mi=2)               # 仕切りの小窓
    # 後ろの開口部の枠(内側へ少し張り出す)
    add_box(bm, (-0.08, -W - T, 0), (0.05, -W + 0.1, H))
    add_box(bm, (-0.08, W - 0.1, 0), (0.05, W + T, H))
    add_box(bm, (-0.08, -W - T, H - 0.12), (0.05, W + T, H + 0.08))
    # 開いた後ろのドア: 車体の横に沿って開き切った板
    for s in (-1, 1):
        add_box(bm, (-0.95, s * (W + T) + (0 if s > 0 else -0.05), 0.0), (0.0, s * (W + T) + (0.05 if s > 0 else 0), H), mi=0)
        add_box(bm, (-0.8, s * (W + T + 0.051) - 0.002, 1.1), (-0.15, s * (W + T + 0.051) + 0.002, 1.7), mi=2)
    # 室内灯(天井の左右)と、床の手すり、尾灯
    add_box(bm, (-L + 0.2, -W + 0.05, H - 0.04), (-0.3, -W + 0.12, H), mi=1)
    add_box(bm, (-L + 0.2, W - 0.12, H - 0.04), (-0.3, W - 0.05, H), mi=1)
    for s in (-1, 1):
        add_cyl(bm, (-L + 0.3, s * (W - 0.05), 0.9), (-0.3, s * (W - 0.05), 0.9), 0.02)
        add_box(bm, (0.0, s * W - 0.1 * s - 0.1, 0.2), (0.06, s * W - 0.1 * s + 0.1, 0.55), mi=3)
    # 床のすべり止めの線(発光)
    for y in (-0.6, 0.0, 0.6):
        add_box(bm, (-L + 0.1, y - 0.01, 0.0), (-0.1, y + 0.01, 0.005), mi=1)


# ---- 街灯: 高さ 9m の柱と、道路側(+Y)へ伸びる腕と灯具。原点は柱の根元 ----
def street_light(bm):
    add_box(bm, (-0.15, -0.15, 0), (0.15, 0.15, 0.6))
    add_cyl(bm, (0, 0, 0.6), (0, 0, 9.0), 0.09)
    add_cyl(bm, (0, 0, 8.8), (0, 2.5, 9.1), 0.06)
    add_box(bm, (-0.2, 2.3, 8.95), (0.2, 3.3, 9.1))
    add_box(bm, (-0.15, 2.35, 8.92), (0.15, 3.25, 8.95), mi=1)


# ---- 標識の門: 幅 20m の道路をまたぐ。原点は道路の中心の路面 ----
def gantry(bm):
    for s in (-1, 1):
        add_box(bm, (-0.25, s * 10.5 - 0.25, 0), (0.25, s * 10.5 + 0.25, 7.5))
    add_box(bm, (-0.3, -10.8, 7.0), (0.3, 10.8, 7.6))
    for y0, y1 in [(-8.5, -2.5), (2.5, 8.5)]:
        add_box(bm, (-0.15, y0, 5.6), (0.0, y1, 7.0), mi=2)          # 標識板(-X 側を向く)
        add_box(bm, (-0.17, y0, 5.6), (-0.15, y1, 5.68), mi=1)        # 縁の光
        add_box(bm, (-0.17, y0, 6.92), (-0.15, y1, 7.0), mi=1)


# ---- ビル: 1m 角の箱。UE で伸ばして使う。窓の列の光(横の帯)を4面に ----
def building(bm):
    add_box(bm, (-0.5, -0.5, 0), (0.5, 0.5, 1.0), mi=2)
    for i in range(8):
        z = 0.08 + i * 0.115
        for (mn, mx) in [((-0.505, -0.45, z), (-0.5, 0.45, z + 0.02)), ((0.5, -0.45, z), (0.505, 0.45, z + 0.02)),
                         ((-0.45, -0.505, z), (0.45, -0.5, z + 0.02)), ((-0.45, 0.5, z), (0.45, 0.505, z + 0.02))]:
            add_box(bm, mn, mx, mi=1)
    add_box(bm, (-0.52, -0.52, 0.97), (0.52, 0.52, 1.0))


# ---- 追跡車の車体(無人の警備車両): 長さ 4.4m、幅 2.0m。前(-X)がワゴン車の方を向く。原点は路面 ----
def pursuit_car(bm):
    add_box(bm, (-2.2, -1.0, 0.35), (2.2, 1.0, 0.95))                                      # 下回り
    add_wedge(bm, 2.2, -2.2, 1.0, 0.95, 1.05, 0.9)                                           # ボンネットから後ろへの面
    add_wedge(bm, 1.6, -0.6, 0.85, 1.05, 1.55, 1.5, mi=2)                                    # 窓のある屋根(暗い)
    add_box(bm, (-2.25, -0.95, 0.55), (-2.2, -0.35, 0.68), mi=1)                             # 前照灯
    add_box(bm, (-2.25, 0.35, 0.55), (-2.2, 0.95, 0.68), mi=1)
    add_box(bm, (-2.26, -0.9, 0.42), (-2.21, 0.9, 0.47), mi=3)                               # 前の赤い帯(敵の印)
    for s in (-1, 1):
        add_box(bm, (-2.0, s * 1.0 - 0.01, 0.75), (2.0, s * 1.0 + 0.01, 0.8), mi=3)         # 側面の赤い帯
    add_box(bm, (-0.3, -0.45, 1.55), (0.6, 0.45, 1.75))                                       # 銃座の台(屋根の上)


PARTS = [
    ("SM_Chase_VanCargo", van),
    ("SM_Chase_StreetLight", street_light),
    ("SM_Chase_Gantry", gantry),
    ("SM_Chase_Building", building),
    ("SM_Chase_PursuitCar", pursuit_car),
]
objs = [make(name, fn, i * 25.0) for i, (name, fn) in enumerate(PARTS)]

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

bpy.ops.wm.save_as_mainfile(filepath=HERE + "/Chase_Blockout.blend")
print("saved")
