# ハンドガンの仮組み(設計書 10章「ハンドガンの形」)を Blender で作り直すスクリプト。
# Blender のテキストエディタか MCP から実行する。何度実行しても同じ結果になる。
# 単位はメートル、+X が銃口、原点は握る位置(グリップ中央)。FBX にすると UE の +X が銃口になる。
import bpy, bmesh, math, os
from mathutils import Vector, Matrix

HERE = "D:/Projects/ProvingNight/SourceArt/Weapons/Handgun"

for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
for m in list(bpy.data.meshes):
    bpy.data.meshes.remove(m)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0

CM = 0.01
OFF = Vector((0.7, 0.0, 6.5))   # グリップ中央を原点へ寄せるずらし(cm)
GA = 20.0                        # グリップの後ろへの傾き(度。Blender の Y 回転は正で下端が後ろへ行く)
GP = (-1.3, 0, -8.1)             # グリップを傾ける中心(cm)


def mat(name, color, emit=None, rough=0.5, metal=0.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = (*emit, 1)
        b.inputs["Emission Strength"].default_value = 5.0
    return m


M_BODY = mat("M_Handgun_Body", (0.035, 0.037, 0.042), rough=0.55, metal=0.2)
M_GLOW = mat("M_Handgun_Glow", (0.0, 0.6, 0.8), emit=(0.0, 0.8, 1.0), rough=0.3)


def add_part(bm, xmin, xmax, ymin, ymax, zmin, zmax, mi=0, rot_y=0.0, pivot=GP, cyl_r=None):
    """cm 指定の箱(cyl_r があれば X 向きの円柱)を bm に足す"""
    c = Vector(((xmin + xmax) / 2, (ymin + ymax) / 2, (zmin + zmax) / 2))
    if cyl_r:
        vs = bmesh.ops.create_cone(bm, cap_ends=True, segments=20, radius1=cyl_r * CM,
                                   radius2=cyl_r * CM, depth=(xmax - xmin) * CM)["verts"]
        M = Matrix.Translation((c + OFF) * CM) @ Matrix.Rotation(math.radians(90), 4, 'Y')
    else:
        vs = bmesh.ops.create_cube(bm, size=1.0)["verts"]
        M = Matrix.Translation((c + OFF) * CM) @ Matrix.Diagonal(
            ((xmax - xmin) * CM, (ymax - ymin) * CM, (zmax - zmin) * CM, 1))
    if rot_y:
        p = (Vector(pivot) + OFF) * CM
        M = Matrix.Translation(p) @ Matrix.Rotation(math.radians(rot_y), 4, 'Y') @ Matrix.Translation(-p) @ M
    bmesh.ops.transform(bm, matrix=M, verts=vs)
    for f in {f for v in vs for f in v.link_faces}:
        f.material_index = mi


def make(name, parts, origin_cm=None, parent=None):
    bm = bmesh.new()
    for args, kw in parts:
        add_part(bm, *args, **kw)
    org = (Vector(origin_cm) + OFF) * CM if origin_cm else Vector()
    bmesh.ops.translate(bm, vec=-org, verts=bm.verts)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(M_BODY)
    me.materials.append(M_GLOW)
    o = bpy.data.objects.new(name, me)
    o.location = org
    scene.collection.objects.link(o)
    bev = o.modifiers.new("Bevel", 'BEVEL')
    bev.width = 0.0012
    bev.segments = 2
    bev.limit_method = 'ANGLE'
    o.modifiers.new("WeightedNormal", 'WEIGHTED_NORMAL').keep_sharp = True
    return o


P = lambda *a, **k: (a, k)
G = dict(rot_y=GA)

# フレーム: 本体、グリップ、ビーバーテイル、四角いトリガーガード、グリップ背面の発光ライン
frame = make("SM_Handgun_Frame", [
    P(-2.0, 16.0, -1.45, 1.45, -3.2, -1.2),
    P(-1.3 - 2.5, -1.3 + 2.5, -1.45, 1.45, -8.1 - 5.25, -8.1 + 5.25, **G),
    P(-3.4, -1.5, -1.2, 1.2, -3.2, -2.3),
    # グリップ上端の前側が傾きで本体から離れ、くさび形の切れ目に見えるのを埋める(前端はグリップの前面の内側に収める)
    P(-2.0, 2.6, -1.45, 1.45, -4.4, -3.0),
    P(6.4, 7.2, -0.5, 0.5, -6.0, -3.2),
    P(0.4, 7.2, -0.5, 0.5, -6.0, -5.3),
    P(-3.95, -3.75, -0.35, 0.35, -11.0, -5.5, mi=1, **G),
])
# スライド: 角ばった箱形、後端にハンマーなし、照準、両側面の発光ライン、銃身の先
slide = make("SM_Handgun_Slide", [
    P(-2.6, 16.6, -1.3, 1.3, -1.2, 2.0),
    P(15.2, 15.8, -0.2, 0.2, 2.0, 2.5),
    P(-1.9, -1.1, 0.35, 1.0, 2.0, 2.6),
    P(-1.9, -1.1, -1.0, -0.35, 2.0, 2.6),
    P(2.0, 14.0, 1.3, 1.36, 0.5, 0.75, mi=1),
    P(2.0, 14.0, -1.36, -1.3, 0.5, 0.75, mi=1),
    P(16.6, 16.9, 0, 0, 0.4, 0.4, cyl_r=0.55),
])
# 引き金: トリガーガードの中ほどに置き、指を掛ける前面がへこむ弧にする(弧の中心は前側)。
# 弧に沿ってひと続きの板を作る(箱をつなぐと継ぎ目の段が見えるため)
TRIG_C = (6.5, -4.3)   # 弧の中心 (x, z) cm(2026-12-06 ユーザーの指摘で 0.6cm 前へ)
TRIG_R = 2.0           # 前面(指が当たる面)の半径 cm
TRIG_T = 0.55          # 厚み cm
TRIG_W = 0.35          # 幅の半分 cm
TRIG_SEG = 12


def add_trigger_arc(bm):
    # 上端 z=-3.2 から下端 z=-4.85 まで。下端はトリガーガードの底(z=-5.3)から離す
    a0, a1 = math.asin(1.1 / TRIG_R), -math.asin(0.55 / TRIG_R)
    rings = []
    for i in range(TRIG_SEG + 1):
        t = a0 + (a1 - a0) * i / TRIG_SEG
        ring = []
        for r in (TRIG_R, TRIG_R + TRIG_T):
            x, z = TRIG_C[0] - r * math.cos(t), TRIG_C[1] + r * math.sin(t)
            for y in (-TRIG_W, TRIG_W):
                ring.append(bm.verts.new((Vector((x, y, z)) + OFF) * CM))
        rings.append(ring)   # 並び: 前面-左, 前面-右, 背面-左, 背面-右
    quads = [(0, 1), (1, 3), (3, 2), (2, 0)]
    for a, b in zip(rings, rings[1:]):
        for i, j in quads:
            bm.faces.new((a[i], a[j], b[j], b[i]))
    bm.faces.new((rings[0][0], rings[0][2], rings[0][3], rings[0][1]))
    bm.faces.new((rings[-1][0], rings[-1][1], rings[-1][3], rings[-1][2]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)


trigger = make("SM_Handgun_Trigger", [])
_bm = bmesh.new()
add_trigger_arc(_bm)
_bm.to_mesh(trigger.data)
_bm.free()

# マガジン: 原点は差し込み口(グリップ上端の中央)。UE では MagazineWell ソケットに原点を合わせる
s, c = math.sin(math.radians(GA)), math.cos(math.radians(GA))
MAG_TOP = (-1.3 + 5.25 * s, 0, -8.1 + 5.25 * c)
mag = make("SM_Handgun_Magazine", [
    P(-1.3 - 1.6, -1.3 + 1.6, -1.1, 1.1, -8.1 - 5.25, -8.1 + 5.25, **G),
    # 底のフタ: グリップの下端にすき間なく付け、グリップと同じ大きさで少しだけ張り出す
    P(-1.3 - 2.6, -1.3 + 2.55, -1.5, 1.5, -8.1 - 5.85, -8.1 - 5.25, **G),
], origin_cm=MAG_TOP)
mag.rotation_euler = (0, 0, 0)

# ソケット(フレームの子の空オブジェクト。FBX では SOCKET_ 接頭辞でソケットになる)
SOCKETS = {
    "SOCKET_Muzzle": ((16.9, 0, 0.4), (0, 0, 0)),
    "SOCKET_MagazineWell": (MAG_TOP, (0, 0, 0)),
    "SOCKET_EjectPort": ((8.0, -1.3, 1.6), (0, 0, 0)),   # Blender の -Y が UE の右
    "SOCKET_ForeGrip": ((-0.5, 0, -11.5), (0, 0, 0)),    # 両手持ちで反対の手を添える位置
    "SOCKET_AmmoDisplay": ((-2.7, 0, 1.0), (0, 0, 0)),   # スライド後端の残弾表示
}
for name, (pos, rot) in SOCKETS.items():
    e = bpy.data.objects.new(name, None)
    e.empty_display_type = 'ARROWS'
    e.empty_display_size = 0.02
    scene.collection.objects.link(e)
    e.parent = frame
    e.location = (Vector(pos) + OFF) * CM
    e.rotation_euler = [math.radians(a) for a in rot]

for o in [frame, slide, trigger, mag]:
    bb = [o.matrix_world @ Vector(v) for v in o.bound_box]
    mn = [round(min(p[i] for p in bb) * 100, 1) for i in range(3)]
    mx = [round(max(p[i] for p in bb) * 100, 1) for i in range(3)]
    print(o.name, "min(cm)", mn, "max(cm)", mx)

os.makedirs(HERE + "/Export", exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=HERE + "/Handgun_Blockout.blend")
print("saved", HERE + "/Handgun_Blockout.blend")
