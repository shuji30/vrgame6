# PROVING NIGHT: Blender で作ったハンドガン(SourceArt/Weapons/Handgun/Export)を取り込み、BP_Handgun に付ける。
# 弾の軌跡の材質 M_Tracer もここで作る。build_prototype_content.py のあとに実行する。何度実行しても同じ結果になる。
# 実行: UnrealEditor.exe ProvingNight.uproject -ExecutePythonScript="D:/Projects/ProvingNight/Scripts/import_handgun_model.py"
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
log = unreal.log

SRC = "D:/Projects/ProvingNight/SourceArt/Weapons/Handgun/Export"
MESH_DIR = "/Game/Weapons/Handgun"
MAT_DIR = "/Game/Weapons/Materials"
PARTS = ["SM_Handgun_Frame", "SM_Handgun_Slide", "SM_Handgun_Trigger", "SM_Handgun_Magazine"]


def ensure_material(name, build):
    path = f"{MAT_DIR}/{name}"
    if eal.does_asset_exist(path):
        # 既にあれば作り直さない。M_Tracer は C++(敵の爆発)が起動時に読み込んで使っているため、
        # 中身を消すとエディタが落ちる。作り直したいときは材質を消してから実行する
        return eal.load_asset(path)
    mat = asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    build(mat)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def color_param(mat, default, x=-400, y=0):
    p = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    p.set_editor_property("parameter_name", "Color")
    p.set_editor_property("default_value", default)
    return p


def build_body(mat):
    # ポリマーの黒: 少しだけ金属感のあるつや消し
    c = color_param(mat, unreal.LinearColor(0.035, 0.037, 0.042, 1))
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 200)
    r.set_editor_property("r", 0.55)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    m = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 300)
    m.set_editor_property("r", 0.2)
    mel.connect_material_property(m, "", unreal.MaterialProperty.MP_METALLIC)


def build_emissive(strength):
    def build(mat):
        # 光らない環境でも見えるよう、ライティングを受けない発光だけの材質
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        c = color_param(mat, unreal.LinearColor(0.0, 0.8, 1.0, 1))
        k = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 200)
        k.set_editor_property("r", strength)
        mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 0)
        mel.connect_material_expressions(c, "", mul, "A")
        mel.connect_material_expressions(k, "", mul, "B")
        mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return build


m_body = ensure_material("M_Handgun_Body", build_body)
m_glow = ensure_material("M_Handgun_Glow", build_emissive(4.0))
m_tracer = ensure_material("M_Tracer", build_emissive(8.0))

# ---------- FBX の取り込み ----------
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
        unreal.log_error(f"import failed or not a static mesh: {part} -> {mesh}")
        continue
    # 材質は FBX のものを使わず、スロット名で自作の材質を当てる
    for i, slot in enumerate(mesh.get_editor_property("static_materials")):
        name = str(slot.get_editor_property("material_slot_name"))
        mesh.set_material(i, m_glow if "Glow" in name else m_body)
    # 小さな部品なので Nanite は使わない(VR の Forward + MSAA で扱いやすくする)
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    mesh.set_editor_property("nanite_settings", nanite)
    eal.save_loaded_asset(mesh)
    meshes[part] = mesh
    bounds = mesh.get_bounding_box()
    sockets = [n for n in ["Muzzle", "MagazineWell", "EjectPort", "ForeGrip", "AmmoDisplay"] if mesh.find_socket(n)]
    log(f"[PN] {part}: bounds min={bounds.min} max={bounds.max} sockets={sockets}")

# 取り込みで材質アセットが作られていたら消す(自作の材質に置き換えたため)
for leftover in eal.list_assets(MESH_DIR, recursive=False):
    obj = eal.load_asset(leftover)
    if isinstance(obj, unreal.MaterialInterface):
        eal.delete_asset(leftover)


# ---------- Blueprint に付ける ----------
def ensure_blueprint(name, folder, parent):
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent)
    return asset_tools.create_asset(name, folder, unreal.Blueprint, factory)


def bp_class(bp):
    return eal.load_blueprint_class(bp.get_path_name().split(".")[0])


def set_cdo(bp, props):
    cdo = unreal.get_default_object(bp_class(bp))
    for key, value in props.items():
        cdo.set_editor_property(key, value)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp)


bp_mag = ensure_blueprint("BP_HandgunMagazine", "/Game/Weapons", unreal.Magazine)
if "SM_Handgun_Magazine" in meshes:
    set_cdo(bp_mag, {"mesh_asset": meshes["SM_Handgun_Magazine"]})

bp_handgun = eal.load_asset("/Game/Weapons/BP_Handgun")
props = {
    "tracer_material": m_tracer,
    "magazine_class": bp_class(bp_mag),
    # 握る位置: 箱の仮モデルのときと手の中の位置が同じになるよう、モデルの高さの差(約4cm)だけ上げた値。実機で合わせる
    "hand_grip_location": unreal.Vector(-0.8, 0.0, 1.3),
}
if "SM_Handgun_Frame" in meshes:
    props["frame_mesh_asset"] = meshes["SM_Handgun_Frame"]
    props["slide_mesh_asset"] = meshes.get("SM_Handgun_Slide")
    props["trigger_mesh_asset"] = meshes.get("SM_Handgun_Trigger")
set_cdo(bp_handgun, props)
log("[PN] import_handgun_model done")
