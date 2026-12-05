# PROVING NIGHT: 武器箱から出る特殊武器(設計書 4章)。サブマシンガンとショットガンを、XR テンプレートの銃のモデルで仮に作る。
#   サブマシンガン: SM_Rifle、ショットガン: SM_GrenadeLauncher(どちらも +Y が銃口、原点が握る位置。90° 回して +X を銃口にする)
# build_prototype_content.py、import_handgun_model.py、import_placeholder_sounds.py のあとに実行する。何度実行しても同じ結果になる。
# 実行: UnrealEditor.exe ProvingNight.uproject -ExecutePythonScript="D:/Projects/ProvingNight/Scripts/setup_special_weapons.py"
import unreal

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
log = unreal.log


def ensure_data_asset(name, folder, cls):
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return asset_tools.create_asset(name, folder, cls, factory)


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


def sound(name):
    path = f"/Game/Audio/{name}"
    return eal.load_asset(path) if eal.does_asset_exist(path) else None


def gun_data(name, **props):
    da = ensure_data_asset(name, "/Game/Data", unreal.GunDataAsset)
    for k, v in props.items():
        da.set_editor_property(k, v)
    eal.save_loaded_asset(da)
    return da


# ---------- 値(4章の表)。予備マガジンはないので、装弾数を撃ち切ると手から消えて拳銃に戻る ----------
da_smg = gun_data(
    "DA_SMG", damage=12.0, magazine_size=30, fire_interval=0.1, automatic=True,
    spread_degrees=1.2, bullet_radius=1.5, pellets_per_shot=1,
    recoil_pitch_degrees=2.5, recoil_kick_back_cm=0.8, recoil_recover_time=0.08,
    fire_haptic_amplitude=0.6, fire_haptic_duration=0.05,
    fire_sound=sound("SW_SMG_Fire"), dry_fire_sound=sound("SW_Gun_DryFire"), reload_sound=sound("SW_Gun_Reload"))
da_shotgun = gun_data(
    "DA_Shotgun", damage=10.0, magazine_size=6, fire_interval=0.7, automatic=False,
    spread_degrees=5.0, bullet_radius=1.5, pellets_per_shot=8,
    recoil_pitch_degrees=16.0, recoil_kick_back_cm=4.0, recoil_recover_time=0.3,
    fire_haptic_amplitude=1.0, fire_haptic_duration=0.18,
    fire_sound=sound("SW_Shotgun_Fire"), dry_fire_sound=sound("SW_Gun_DryFire"), reload_sound=sound("SW_Gun_Reload"))

handgun = cdo_of("/Game/Weapons/BP_Handgun")
common = {
    "slide_mesh_asset": None,
    "trigger_mesh_asset": None,
    "frame_mesh_transform": unreal.Transform(unreal.Vector(0, 0, 0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0), unreal.Vector(1, 1, 1)),
    "use_manual_points": True,
    "hide_inserted_magazine": True,
    "magazine_class": handgun.get_editor_property("magazine_class"),
    "casing_class": handgun.get_editor_property("casing_class"),
    "tracer_material": handgun.get_editor_property("tracer_material"),
    "hand_grip_rotation": handgun.get_editor_property("hand_grip_rotation"),
    "hand_grip_location": unreal.Vector(-0.5, 0.0, -0.8),
    "special_weapon": True,
    "has_missiles": False,
}


def make_gun(name, data, mesh_path, muzzle, support, ammo):
    mesh = eal.load_asset(mesh_path)
    if not mesh:
        raise RuntimeError(f"{mesh_path} がない(XR テンプレートの銃)")
    bp = ensure_blueprint(name, "/Game/Weapons", unreal.GunBase)
    props = dict(common)
    props.update({
        "gun_data": data,
        "frame_mesh_asset": mesh,
        "manual_muzzle_location": muzzle,
        "manual_mag_well_location": unreal.Vector(6.0, 0.0, -4.0),
        "manual_support_grip_location": support,
        "manual_eject_port_location": unreal.Vector(8.0, 2.0, 8.0),
        "manual_ammo_display_location": ammo,
    })
    set_cdo(bp, props)
    return bp


# SM_Rifle: 長さ 78cm(銃口は +Y 51.5)。SM_GrenadeLauncher: 長さ 82cm(銃口は +Y 54.8)
bp_smg = make_gun("BP_SMG", da_smg, "/Game/Weapons/Rifle/Meshes/SM_Rifle",
                  unreal.Vector(51.5, 0.0, 6.0), unreal.Vector(22.0, 0.0, 0.0), unreal.Vector(-10.0, 0.0, 14.0))
bp_shotgun = make_gun("BP_Shotgun", da_shotgun, "/Game/Weapons/GrenadeLauncher/Meshes/SM_GrenadeLauncher",
                      unreal.Vector(54.8, 0.0, 8.0), unreal.Vector(25.0, 0.0, -2.0), unreal.Vector(-10.0, 0.0, 20.0))

# 武器箱を壊すと、このどちらかが台に出る
crate = eal.load_asset("/Game/Enemies/BP_WeaponCrate")
set_cdo(crate, {"reward_classes": [eal.load_blueprint_class("/Game/Weapons/BP_SMG"), eal.load_blueprint_class("/Game/Weapons/BP_Shotgun")]})
log("[PN] setup_special_weapons done")
