# PROVING NIGHT: 合成した仮の効果音と BGM(SourceArt/Audio/Export)を取り込み、銃・敵・ゲームモードに割り当てる。
# build_prototype_content.py のあとに実行する。何度実行しても同じ結果になる。
# 実行: UnrealEditor.exe ProvingNight.uproject -ExecutePythonScript="D:/Projects/ProvingNight/Scripts/import_placeholder_sounds.py"
import unreal

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
log = unreal.log

SRC = "D:/Projects/ProvingNight/SourceArt/Audio/Export"
DST = "/Game/Audio"
NAMES = ["SW_Gun_Fire", "SW_Gun_DryFire", "SW_Gun_Reload", "SW_Hit", "SW_HitWeakpoint", "SW_EnemyDefeat", "SW_Warning", "BGM_Stage1_Loop",
         "SW_Road_Loop", "BGM_Chase_Loop", "SW_Missile_Launch", "BGM_Boss_Loop",
         "SW_SMG_Fire", "SW_Shotgun_Fire", "SW_Penalty", "SW_SpecialAppear"]

sounds = {}
for name in NAMES:
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", f"{SRC}/{name}.wav")
    task.set_editor_property("destination_path", DST)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    asset_tools.import_asset_tasks([task])
    wave = eal.load_asset(f"{DST}/{name}")
    if not isinstance(wave, unreal.SoundWave):
        unreal.log_error(f"[PN] import failed: {name} -> {wave}")
        continue
    wave.set_editor_property("looping", name.endswith("_Loop"))
    eal.save_loaded_asset(wave)
    sounds[name] = wave
    log(f"[PN] sound {name}: {wave.get_editor_property('duration'):.2f}s")


def bp_class(path):
    return eal.load_blueprint_class(path)


def set_cdo(path, props):
    bp = eal.load_asset(path)
    cdo = unreal.get_default_object(bp_class(path))
    for key, value in props.items():
        cdo.set_editor_property(key, value)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp)


# 銃
da = eal.load_asset("/Game/Data/DA_Handgun")
da.set_editor_property("fire_sound", sounds["SW_Gun_Fire"])
da.set_editor_property("dry_fire_sound", sounds["SW_Gun_DryFire"])
da.set_editor_property("dry_fire_volume", 1.0)
da.set_editor_property("dry_fire_pitch", 1.0)
da.set_editor_property("reload_sound", sounds["SW_Gun_Reload"])
# 当たりやすさ(設計書 7章): 拡散を小さく、弾に太さを持たせる
da.set_editor_property("spread_degrees", 0.2)
da.set_editor_property("bullet_radius", 1.5)
eal.save_loaded_asset(da)

# 敵(音ごとに専用の素材にしたので、音の高さの補正は 1 に戻す)
enemy_props = {
    "hit_sound": sounds["SW_Hit"],
    "weakpoint_hit_sound": sounds["SW_HitWeakpoint"],
    "defeat_sound": sounds["SW_EnemyDefeat"],
    "warning_sound": sounds["SW_Warning"],
    "hit_sound_pitch": 1.0,
    "weakpoint_hit_sound_pitch": 1.0,
    "defeat_sound_pitch": 1.0,
    "warning_sound_pitch": 1.0,
    "hit_sound_volume": 0.7,
    "defeat_sound_volume": 1.0,
    "warning_sound_volume": 0.6,
}
for path in ["/Game/Enemies/BP_TargetEnemy", "/Game/Enemies/BP_DroneEnemy", "/Game/Enemies/BP_BossDrone",
             "/Game/Enemies/BP_BlueTarget", "/Game/Enemies/BP_WeaponCrate", "/Game/Enemies/BP_Turret"]:
    set_cdo(path, enemy_props)

# 破壊演出の破片の色と大きさ(標的は赤、ドローンは暗い金属色で少し大きく)
set_cdo("/Game/Enemies/BP_TargetEnemy", {"explosion_color": unreal.LinearColor(0.9, 0.05, 0.1, 1), "explosion_scale": 1.0})
set_cdo("/Game/Enemies/BP_DroneEnemy", {"explosion_color": unreal.LinearColor(0.25, 0.27, 0.3, 1), "explosion_scale": 1.3})

# ミサイル(設計書 3章): 発射音と爆発音を両方の銃に。発射器は各モデルの上面に載せる
for path, pod_z in [("/Game/Weapons/BP_Handgun", 10.5), ("/Game/Weapons/BP_Handgun_XR", 14.5)]:
    if eal.does_asset_exist(path):
        set_cdo(path, {"missile_launch_sound": sounds["SW_Missile_Launch"], "missile_pod_location": unreal.Vector(-1.0, 0.0, pod_z)})

# 青い標的を撃ったらブザー(誤射)。特殊武器が台に出たら合図の音
set_cdo("/Game/Enemies/BP_BlueTarget", {"defeat_sound": sounds["SW_Penalty"], "defeat_sound_volume": 1.0})
set_cdo("/Game/Weapons/BP_GunStand", {"special_appear_sound": sounds["SW_SpecialAppear"]})

# BGM
set_cdo("/Game/Core/BP_ShooterGameMode", {"music": sounds["BGM_Stage1_Loop"], "boss_music": sounds["BGM_Boss_Loop"], "music_volume": 0.6})
log("[PN] import_placeholder_sounds done")
