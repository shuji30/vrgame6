# PROVING NIGHT: 二丁拳銃(設計書 3章)。もう1丁を XR テンプレートの拳銃のモデル(SM_Pistol)で作り、手元の台に置く。
# build_prototype_content.py と import_handgun_model.py のあとに実行する。何度実行しても同じ結果になる。
# 実行: UnrealEditor.exe ProvingNight.uproject -ExecutePythonScript="D:/Projects/ProvingNight/Scripts/setup_dual_pistols.py"
import unreal

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
log = unreal.log


def ensure_blueprint(name, folder, parent):
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent)
    return asset_tools.create_asset(name, folder, unreal.Blueprint, factory)


def cdo_of(path):
    return unreal.get_default_object(eal.load_blueprint_class(path))


def set_cdo(bp, props):
    cdo = unreal.get_default_object(eal.load_blueprint_class(bp.get_path_name().split(".")[0]))
    for key, value in props.items():
        cdo.set_editor_property(key, value)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp)


handgun = cdo_of("/Game/Weapons/BP_Handgun")
mesh = eal.load_asset("/Game/Weapons/Pistol/Meshes/SM_Pistol")
if not mesh:
    raise RuntimeError("SM_Pistol がない(XR テンプレートの /Game/Weapons/Pistol)")

# SM_Pistol は +Y が銃口、原点が握る位置。銃口は (0, 19.2, 8.3)(テンプレートの BP_Pistol の MuzzleLocation)。
# 90° 回して +X を銃口にすると、銃口は (19.2, 0, 8.3) になる
bp = ensure_blueprint("BP_Handgun_XR", "/Game/Weapons", unreal.GunBase)
set_cdo(bp, {
    "gun_data": eal.load_asset("/Game/Data/DA_Handgun"),
    "frame_mesh_asset": mesh,
    "slide_mesh_asset": None,
    "trigger_mesh_asset": None,
    "frame_mesh_transform": unreal.Transform(unreal.Vector(0, 0, 0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0), unreal.Vector(1, 1, 1)),
    "use_manual_points": True,
    "manual_muzzle_location": unreal.Vector(19.2, 0.0, 8.3),
    "manual_mag_well_location": unreal.Vector(-1.0, 0.0, 0.0),
    "manual_support_grip_location": unreal.Vector(0.0, 0.0, -6.0),
    "manual_eject_port_location": unreal.Vector(4.0, 1.6, 10.0),
    "manual_ammo_display_location": unreal.Vector(-3.5, 0.0, 12.5),
    # マガジンはモデルに含まれているので、挿したものは隠す
    "hide_inserted_magazine": True,
    "magazine_class": handgun.get_editor_property("magazine_class"),
    "casing_class": handgun.get_editor_property("casing_class"),
    "tracer_material": handgun.get_editor_property("tracer_material"),
    "hand_grip_rotation": handgun.get_editor_property("hand_grip_rotation"),
    "hand_grip_location": unreal.Vector(-0.5, 0.0, -0.8),
})

stand = eal.load_asset("/Game/Weapons/BP_GunStand")
set_cdo(stand, {"second_gun_class": eal.load_blueprint_class("/Game/Weapons/BP_Handgun_XR")})
log("[PN] setup_dual_pistols done")

# 書いた向きを読み戻して確かめる(Yaw が -90 で、Roll と Pitch は 0 のはず)
_r = unreal.get_default_object(eal.load_blueprint_class("/Game/Weapons/BP_Handgun_XR")).get_editor_property("frame_mesh_transform").rotation.rotator()
log(f"[PN] BP_Handgun_XR frame rotation: roll={_r.roll:.1f} pitch={_r.pitch:.1f} yaw={_r.yaw:.1f}")
