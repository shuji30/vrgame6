# PROVING NIGHT: 射撃試験場(ステージ1)の背景を置く(設計書 14章「見た目と音の方向」、17章の小物)。
# Blender の仮組み(SourceArt/Environment/Range/Export)を取り込み、L_ProvingRange に並べる。
# build_prototype_content.py の最後から呼ばれる。単独でも実行できる。何度実行しても同じ結果になる。
# 実行: UnrealEditor.exe ProvingNight.uproject -ExecutePythonScript="D:/Projects/ProvingNight/Scripts/build_range_dressing.py"
#
# 置き方の決まり:
# - 敵は正面から左右80度、7〜20m に出るので、その視線をふさぐ位置には置かない(ブースの仕切りはプレイヤーの横と後ろだけ)
# - 背景はすべて当たり判定なし。遮蔽物の当たり判定は PN_Cover(箱)が受け持ち、見た目だけカウンターに替える
# - 光るものは点滅させない(60Hz のちらつき対策、8章)
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
log = unreal.log

SRC = "D:/Projects/ProvingNight/SourceArt/Environment/Range/Export"
MESH_DIR = "/Game/Art/Environment/Range"
MAT_DIR = "/Game/Art/Environment/Materials"
MAP = "/Game/Maps/L_ProvingRange"
PARTS = ["SM_Range_Partition", "SM_Range_Counter", "SM_Range_Pillar", "SM_Range_CeilingBeam", "SM_Range_Pipes", "SM_Range_Backstop"]
CYAN = unreal.LinearColor(0.0, 0.75, 1.0, 1)
MAGENTA = unreal.LinearColor(1.0, 0.08, 0.6, 1)
AMBER = unreal.LinearColor(1.0, 0.5, 0.05, 1)


# ---------- 材質 ----------
def ensure_material(name, build):
    path = f"{MAT_DIR}/{name}"
    if eal.does_asset_exist(path):
        mat = eal.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    build(mat)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def const(mat, v, x, y):
    c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
    c.set_editor_property("r", v)
    return c


def color_param(mat, default, x=-400, y=0):
    p = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    p.set_editor_property("parameter_name", "Color")
    p.set_editor_property("default_value", default)
    return p


def lit(color, rough, metal):
    def build(mat):
        mel.connect_material_property(color_param(mat, color), "", unreal.MaterialProperty.MP_BASE_COLOR)
        mel.connect_material_property(const(mat, rough, -400, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
        mel.connect_material_property(const(mat, metal, -400, 300), "", unreal.MaterialProperty.MP_METALLIC)
    return build


def ensure_range_parameters():
    """シーンごとに発光の色合いを替えるパラメータコレクション(設計書 2章「周囲の景色が切り替わる」)。SceneTint を発光色に掛ける"""
    path = f"{MAT_DIR}/MPC_Range"
    if eal.does_asset_exist(path):
        mpc = eal.load_asset(path)
    else:
        mpc = asset_tools.create_asset("MPC_Range", MAT_DIR, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    p = unreal.CollectionVectorParameter()
    p.set_editor_property("parameter_name", "SceneTint")
    # RGB が寄せる色、A が寄せる強さ(0 なら元の色のまま)
    p.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 0))
    mpc.set_editor_property("vector_parameters", [p])
    eal.save_loaded_asset(mpc)
    return mpc


mpc_range = ensure_range_parameters()


def glow(mat):
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    c = color_param(mat, CYAN)
    # シーンの色(ゲームモードが暗転中に替える): 元の色から SceneTint の RGB へ、A の強さで寄せる
    tint = mel.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -700, 250)
    tint.set_editor_property("collection", mpc_range)
    tint.set_editor_property("parameter_name", "SceneTint")
    rgb = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -500, 250)
    alpha = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -500, 400)
    for ch, on in (("r", True), ("g", True), ("b", True), ("a", False)):
        rgb.set_editor_property(ch, on)
    for ch, on in (("r", False), ("g", False), ("b", False), ("a", True)):
        alpha.set_editor_property(ch, on)
    mel.connect_material_expressions(tint, "", rgb, "")
    mel.connect_material_expressions(tint, "", alpha, "")
    lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -300, 100)
    mel.connect_material_expressions(c, "", lerp, "A")
    mel.connect_material_expressions(rgb, "", lerp, "B")
    mel.connect_material_expressions(alpha, "", lerp, "Alpha")
    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -100, 100)
    mel.connect_material_expressions(lerp, "", mul, "A")
    mel.connect_material_expressions(const(mat, 3.0, -300, 300), "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)


m_metal = ensure_material("M_Range_Metal", lit(unreal.LinearColor(0.05, 0.055, 0.065, 1), 0.45, 0.7))
m_panel = ensure_material("M_Range_Panel", lit(unreal.LinearColor(0.02, 0.025, 0.035, 1), 0.15, 0.2))
# 濡れたような床: 暗く、つやを強く(14章「濡れた床、金属、ガラス」)
m_floor = ensure_material("M_Range_Floor", lit(unreal.LinearColor(0.03, 0.035, 0.045, 1), 0.12, 0.35))
m_ceiling = ensure_material("M_Range_Ceiling", lit(unreal.LinearColor(0.015, 0.015, 0.02, 1), 0.8, 0.0))
m_glow = ensure_material("M_Range_Glow", glow)


def ensure_glow_instance(name, color):
    path = f"{MAT_DIR}/{name}"
    if eal.does_asset_exist(path):
        mi = eal.load_asset(path)
    else:
        mi = asset_tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", m_glow)
    mel.set_material_instance_vector_parameter_value(mi, "Color", color)
    eal.save_loaded_asset(mi)
    return mi


glow_cyan = ensure_glow_instance("MI_Range_Glow_Cyan", CYAN)
glow_magenta = ensure_glow_instance("MI_Range_Glow_Magenta", MAGENTA)
glow_amber = ensure_glow_instance("MI_Range_Glow_Amber", AMBER)

# ---------- メッシュの取り込み ----------
meshes = {}
for part in PARTS:
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", f"{SRC}/{part}.fbx")
    task.set_editor_property("destination_path", MESH_DIR)
    task.set_editor_property("destination_name", part)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    asset_tools.import_asset_tasks([task])
    mesh = eal.load_asset(f"{MESH_DIR}/{part}")
    if not isinstance(mesh, unreal.StaticMesh):
        unreal.log_error(f"[PN] import failed: {part}")
        continue
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    mesh.set_editor_property("nanite_settings", nanite)
    for i, slot in enumerate(mesh.get_editor_property("static_materials")):
        name = str(slot.get_editor_property("material_slot_name"))
        mesh.set_material(i, glow_cyan if "Glow" in name else (m_panel if "Panel" in name else m_metal))
    eal.save_loaded_asset(mesh)
    meshes[part] = mesh
    b = mesh.get_bounding_box()
    log(f"[PN] {part}: size(cm)=({b.max.x - b.min.x:.0f}, {b.max.y - b.min.y:.0f}, {b.max.z - b.min.z:.0f})")

for leftover in eal.list_assets(MESH_DIR, recursive=False):
    if isinstance(eal.load_asset(leftover), unreal.MaterialInterface):
        eal.delete_asset(leftover)


def glow_slot(mesh):
    for i, slot in enumerate(mesh.get_editor_property("static_materials")):
        if "Glow" in str(slot.get_editor_property("material_slot_name")):
            return i
    return -1


# ---------- 並べる ----------
les.load_level(MAP)
for a in actors.get_all_level_actors():
    if a.get_actor_label().startswith("PN_Dress_"):
        actors.destroy_actor(a)

count = 0


def place(part, loc, yaw=0.0, glow_mi=None, scale=(1, 1, 1)):
    global count
    mesh = meshes.get(part)
    if not mesh:
        return None
    a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    count += 1
    a.set_actor_label(f"PN_Dress_{part[9:]}_{count:02d}")
    a.set_actor_scale3d(unreal.Vector(*scale))
    smc = a.static_mesh_component
    smc.set_static_mesh(mesh)
    smc.set_collision_profile_name("NoCollision")
    smc.set_editor_property("cast_shadow", False)
    if glow_mi:
        i = glow_slot(mesh)
        if i >= 0:
            smc.set_material(i, glow_mi)
    return a


def box(label, loc, size_cm, mat):
    cube = eal.load_asset("/Engine/BasicShapes/Cube")
    a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), unreal.Rotator(0, 0, 0))
    a.set_actor_label(label)
    smc = a.static_mesh_component
    smc.set_static_mesh(cube)
    smc.set_material(0, mat)
    smc.set_collision_profile_name("NoCollision")
    smc.set_editor_property("cast_shadow", False)
    a.set_actor_scale3d(unreal.Vector(size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0))
    return a


# 射撃ブース: 横に並んだレーン(幅 2.2m)。仕切りはプレイヤーの横から後ろだけ(X -220〜0)
for i, y in enumerate([-770, -550, -330, -110, 110, 330, 550, 770]):
    place("SM_Range_Partition", (-110, y, 0), glow_mi=glow_cyan if abs(y) == 110 else glow_magenta)
# 正面のカウンター: 自分のレーンと、隣のレーン(無人)
for y in [-660, -440, -220, 0, 220, 440, 660]:
    place("SM_Range_Counter", (160, y, 0), glow_mi=glow_amber if y == 0 else glow_cyan)
# 遮蔽物の箱は当たり判定だけ残して見えなくする(見た目はカウンター)
for a in actors.get_all_level_actors():
    if a.get_actor_label() == "PN_Cover":
        a.set_actor_hidden_in_game(True)
        a.static_mesh_component.set_visibility(False)

# 両側の壁沿いの柱(シアンとマゼンタを交互に)
for i, x in enumerate([200, 900, 1600, 2300]):
    for side, y in enumerate([-2300, 2300]):
        place("SM_Range_Pillar", (x, y, 0), glow_mi=glow_cyan if (i + side) % 2 == 0 else glow_magenta)

# 天井と梁
box("PN_Dress_Ceiling", (1100, 0, 1205), (3100, 5000, 10), m_ceiling)
for x in [300, 900, 1500, 2100]:
    place("SM_Range_CeilingBeam", (x, 0, 1195), glow_mi=glow_cyan)

# 壁沿いの配管(左の壁は +Y 向き、右の壁は向きを反転)
for x in [100, 1100, 2100]:
    place("SM_Range_Pipes", (x, -2475, 850), glow_mi=glow_magenta)
    place("SM_Range_Pipes", (x, 2475, 850), yaw=180, glow_mi=glow_magenta)

# 奥の弾止め(敵が出る 20m より奥)
for y in [-2000, -1000, 0, 1000, 2000]:
    place("SM_Range_Backstop", (2145, y, 0), glow_mi=glow_amber)

# 床: 濡れたような材質に替え、5m ごとに距離の線を光らせる
for a in actors.get_all_level_actors():
    if a.get_actor_label() == "PN_Floor":
        a.static_mesh_component.set_material(0, m_floor)
    # 壁は照明で白く飛ばないよう、暗い板の材質にする(暗い背景に差し色、14章)
    if a.get_actor_label() in ("PN_BackWall", "PN_LeftWall", "PN_RightWall", "PN_RearWall"):
        a.static_mesh_component.set_material(0, m_panel)
for x in [500, 1000, 1500, 2000]:
    line = box(f"PN_Dress_FloorLine_{x}", (x, 0, 0.5), (4, 4800, 1), glow_cyan if x != 1000 else glow_magenta)

# 看板: 架空の企業名(14章)。スコア板(高さ 2〜8m)の上に置く
def sign(label, text, loc, size, color):
    a = actors.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(*loc), unreal.Rotator(0, 0, 180))
    a.set_actor_label(label)
    tc = a.text_render
    tc.set_text(text)
    tc.set_editor_property("world_size", size)
    tc.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
    tc.set_text_render_color(color)
    unlit = eal.load_asset("/Engine/EngineMaterials/UnlitText")
    if unlit:
        tc.set_text_material(unlit)
    return a


sign("PN_Dress_SignCompany", "ORBITAL SECURITY", (2560, 0, 1080), 110, unreal.Color(0, 200, 255, 255))
sign("PN_Dress_SignRange", "PROVING RANGE  B2  /  LIVE FIRE EVALUATION", (2560, 0, 960), 45, unreal.Color(255, 40, 170, 255))

# テストステージ「追跡戦」へ移る的(設計書 23章)。カウントダウン中とリザルトのときだけ出る。正面の左寄り
chase = actors.spawn_actor_from_class(unreal.LevelTravelTarget, unreal.Vector(500, -260, 150), unreal.Rotator(roll=0.0, pitch=0.0, yaw=165.0))
chase.set_actor_label("PN_Dress_TravelToChase")
chase.set_editor_property("level_name", "/Game/Maps/L_ChaseTest")
chase.set_editor_property("label_text", "CHASE TEST")

# 床と金属の映り込み用
cap = actors.spawn_actor_from_class(unreal.SphereReflectionCapture, unreal.Vector(1000, 0, 300), unreal.Rotator(0, 0, 0))
cap.set_actor_label("PN_Dress_ReflectionCapture")
try:
    cap.get_editor_property("capture_component").set_editor_property("influence_radius", 3500.0)
except Exception as e:
    unreal.log_warning(f"[PN] reflection capture radius not set: {e}")

les.save_current_level()
log(f"[PN] build_range_dressing done ({count} props)")
