# PROVING NIGHT: プロトタイプ用のアセットと射撃場マップを作る(設計書 4章・11章)
# エディタで実行する: UnrealEditor.exe ProvingNight.uproject -ExecutePythonScript="D:/Projects/ProvingNight/Scripts/build_prototype_content.py"
# 何度実行しても同じ結果になる(あるものは読み込んで値を上書きする)
import unreal

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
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


def bp_class(bp):
    return unreal.EditorAssetLibrary.load_blueprint_class(bp.get_path_name().split(".")[0])


def set_cdo(bp, props):
    cdo = unreal.get_default_object(bp_class(bp))
    for key, value in props.items():
        cdo.set_editor_property(key, value)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp)


# ---------- 銃(4章: ハンドガン) ----------
da_handgun = ensure_data_asset("DA_Handgun", "/Game/Data", unreal.GunDataAsset)
da_handgun.set_editor_property("damage", 25.0)
da_handgun.set_editor_property("magazine_size", 12)
eal.save_loaded_asset(da_handgun)

bp_handgun = ensure_blueprint("BP_Handgun", "/Game/Weapons", unreal.GunBase)
set_cdo(bp_handgun, {"gun_data": da_handgun})

bp_stand = ensure_blueprint("BP_GunStand", "/Game/Weapons", unreal.GunStand)
set_cdo(bp_stand, {"gun_class": bp_class(bp_handgun)})

# ---------- 敵(4章) ----------
def enemy_stats(**kw):
    s = unreal.EnemyStats()
    for k, v in kw.items():
        s.set_editor_property(k, v)
    return s

da_target = ensure_data_asset("DA_Enemy_Target", "/Game/Data", unreal.EnemyDataAsset)
da_target.set_editor_property("stats", enemy_stats(max_health=25.0, base_score=100, life_time=4.0, attack_interval=0.0))
eal.save_loaded_asset(da_target)

da_drone = ensure_data_asset("DA_Enemy_Drone", "/Game/Data", unreal.EnemyDataAsset)
da_drone.set_editor_property("stats", enemy_stats(
    max_health=50.0, base_score=200, move_speed=300.0, life_time=0.0,
    attack_interval=3.0, attack_interval_random=1.0, attack_warning_time=2.0,
    projectile_speed=650.0, projectile_damage=10.0))
eal.save_loaded_asset(da_drone)

bp_target = ensure_blueprint("BP_TargetEnemy", "/Game/Enemies", unreal.TargetEnemy)
set_cdo(bp_target, {"enemy_data": da_target})
bp_drone = ensure_blueprint("BP_DroneEnemy", "/Game/Enemies", unreal.DroneEnemy)
set_cdo(bp_drone, {"enemy_data": da_drone})

target_cls = bp_class(bp_target)
drone_cls = bp_class(bp_drone)

# ---------- ステージ1(11章。タレット・青い標的・武器箱・ボスはアルファで足す) ----------
def entry(cls, angle, dist, height, delay, hold=0.0):
    e = unreal.EnemySpawnEntry()
    e.set_editor_property("enemy_class", cls)
    e.set_editor_property("angle_degrees", float(angle))
    e.set_editor_property("spawn_distance", float(dist))
    e.set_editor_property("hold_distance", float(hold))
    e.set_editor_property("height", float(height))
    e.set_editor_property("delay", float(delay))
    return e


def scene(name, max_concurrent, entries):
    s = unreal.StageSceneDefinition()
    s.set_editor_property("display_name", name)
    s.set_editor_property("max_concurrent", max_concurrent)
    s.set_editor_property("entries", entries)
    return s

T, D = target_cls, drone_cls
scene1 = scene("SCENE 1", 3, [
    entry(T, 0, 800, 160, 0.5), entry(T, -25, 900, 200, 0.8), entry(T, 25, 1000, 140, 0.8),
    entry(T, -45, 1200, 250, 0.8), entry(T, 45, 1100, 180, 0.8), entry(T, -10, 1400, 300, 0.8),
    entry(T, 15, 700, 130, 0.8), entry(T, 60, 1300, 220, 0.8),
])
scene2 = scene("SCENE 2", 4, [
    entry(T, -20, 900, 170, 0.5), entry(D, 30, 2000, 250, 0.8, hold=900),
    entry(T, 40, 1100, 220, 0.8), entry(T, -50, 1000, 140, 0.8),
    entry(D, -35, 2000, 320, 1.0, hold=800), entry(T, 10, 1300, 260, 0.8),
    entry(D, 55, 2000, 200, 1.0, hold=1000), entry(T, -5, 750, 150, 0.8),
    entry(D, -60, 2000, 280, 1.0, hold=700), entry(T, 25, 1400, 300, 0.8),
])
scene3 = scene("SCENE 3", 5, [
    entry(D, 0, 2000, 300, 0.5, hold=900), entry(T, -30, 1000, 180, 0.6),
    entry(D, 40, 2000, 220, 0.8, hold=700), entry(D, -45, 2000, 350, 0.8, hold=800),
    entry(T, 20, 1200, 250, 0.6), entry(D, 65, 2000, 260, 1.0, hold=1000),
    entry(T, -60, 900, 150, 0.6), entry(D, -15, 2000, 180, 1.0, hold=600),
    entry(T, 50, 1100, 210, 0.6), entry(D, 25, 2000, 380, 1.0, hold=900),
])
da_stage = ensure_data_asset("DA_Stage1", "/Game/Data", unreal.StageDataAsset)
da_stage.set_editor_property("stage_name", "STAGE 1")
da_stage.set_editor_property("scenes", [scene1, scene2, scene3])
eal.save_loaded_asset(da_stage)

# ---------- 入力割り当て(3章)。VR(OpenXR)ではアセットを Default Mapping Contexts に登録しないと入力が届かない ----------
INPUT = "/Game/Core/Input"
ACTIONS = {
    # 名前: (Pawn のプロパティ名, キー, 2D 軸か, ポーズ中も受けるか)
    "IA_Grip_Left": ("grip_left_action", ["Vive_Left_Grip_Click"], False, False),
    "IA_Grip_Right": ("grip_right_action", ["Vive_Right_Grip_Click", "G", "RightMouseButton"], False, False),
    "IA_Trigger_Left": ("trigger_left_action", ["Vive_Left_Trigger_Click", "F"], False, False),
    "IA_Trigger_Right": ("trigger_right_action", ["Vive_Right_Trigger_Click", "LeftMouseButton", "SpaceBar"], False, False),
    "IA_Trackpad_Left": ("trackpad_left_action", ["Vive_Left_Trackpad_Click"], False, False),
    "IA_Trackpad_Right": ("trackpad_right_action", ["Vive_Right_Trackpad_Click", "E"], False, False),
    "IA_Menu": ("menu_action", ["Vive_Left_Menu_Click", "Vive_Right_Menu_Click", "P"], False, True),
    "IA_DesktopReload": ("desktop_reload_action", ["R"], False, False),
    "IA_DesktopLook": ("desktop_look_action", ["Mouse2D"], True, False),
}
def make_key(name):
    # FKey はコンストラクタで名前を渡せないので、文字列から読み込ませて有効か確かめる
    for text in (name, f'(KeyName="{name}")'):
        k = unreal.Key()
        k.import_text(text)
        if unreal.InputLibrary.key_is_valid(k):
            return k
    raise RuntimeError(f"invalid key: {name}")


imc = ensure_data_asset("IMC_ProvingNight", INPUT, unreal.InputMappingContext)
imc.unmap_all()
pawn_props = {"input_mapping": imc}
for name, (prop, keys, axis2d, when_paused) in ACTIONS.items():
    ia = ensure_data_asset(name, INPUT, unreal.InputAction)
    ia.set_editor_property("value_type", unreal.InputActionValueType.AXIS2D if axis2d else unreal.InputActionValueType.BOOLEAN)
    ia.set_editor_property("trigger_when_paused", when_paused)
    eal.save_loaded_asset(ia)
    for key in keys:
        imc.map_key(ia, make_key(key))
    pawn_props[prop] = ia
eal.save_loaded_asset(imc)

bp_pawn = ensure_blueprint("BP_VRShooterPawn", "/Game/Core", unreal.VRShooterPawn)
set_cdo(bp_pawn, pawn_props)

# ---------- GameMode ----------
bp_gm = ensure_blueprint("BP_ShooterGameMode", "/Game/Core", unreal.ShooterGameMode)
set_cdo(bp_gm, {"stage_data": da_stage, "gun_stand_class": bp_class(bp_stand), "default_pawn_class": bp_class(bp_pawn)})

# ---------- 射撃場マップ(11章: 正面に腰の高さの遮蔽物) ----------
MAP = "/Game/Maps/L_ProvingRange"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if eal.does_asset_exist(MAP):
    les.load_level(MAP)
    for a in actors.get_all_level_actors():
        if a.get_actor_label().startswith("PN_") or isinstance(a, unreal.PlayerStart):
            actors.destroy_actor(a)
else:
    les.new_level(MAP)

cube = eal.load_asset("/Engine/BasicShapes/Cube")
grid = eal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray")
grid_dark = eal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_TopDark")


def box(label, loc, size_cm, mat):
    a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), unreal.Rotator(0, 0, 0))
    a.set_actor_label(label)
    smc = a.static_mesh_component
    smc.set_static_mesh(cube)
    smc.set_material(0, mat)
    a.set_actor_scale3d(unreal.Vector(size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0))
    return a


# 床(上面が高さ0)、奥の壁、左右の壁
box("PN_Floor", (1000, 0, -5), (4000, 5000, 10), grid)
box("PN_BackWall", (2600, 0, 600), (50, 5000, 1200), grid_dark)
box("PN_LeftWall", (1000, -2500, 600), (4000, 50, 1200), grid_dark)
box("PN_RightWall", (1000, 2500, 600), (4000, 50, 1200), grid_dark)
box("PN_RearWall", (-400, 0, 600), (50, 5000, 1200), grid_dark)
# 腰の高さの遮蔽物(高さ1m)。しゃがむと敵弾を避けられる
box("PN_Cover", (160, 0, 50), (20, 140, 100), grid_dark)


def light(cls, label, loc, rot=(0, 0, 0)):
    a = actors.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(*rot))
    a.set_actor_label(label)
    return a

# 夜の試験場: 暗い環境光と、色付きの照明(すべて Movable。ライトのベイクは素材の段階で行う)
# プレイヤーの背後から正面へ当てて、こちらを向いた敵の正面を照らす
sun = light(unreal.DirectionalLight, "PN_MoonLight", (0, 0, 1000), (-25, 0, 0))
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_intensity(2.5)
# 背後の壁の影で正面が暗くならないよう、影は落とさない
sun.light_component.set_cast_shadows(False)
sun.light_component.set_light_color(unreal.LinearColor(0.6, 0.7, 1.0, 1.0))

sky = light(unreal.SkyLight, "PN_SkyLight", (0, 0, 800))
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_intensity(1.2)

# 壁が白く飛ばない明るさ(実機で調整する)
NEON_INTENSITY = 600.0
colors = [unreal.LinearColor(1.0, 0.1, 0.6, 1.0), unreal.LinearColor(0.1, 0.8, 1.0, 1.0)]
for i, x in enumerate([400, 1100, 1800]):
    for side, y in enumerate([-2300, 2300]):
        p = light(unreal.PointLight, f"PN_Neon_{i}_{side}", (x, y, 500))
        lc = p.light_component
        lc.set_mobility(unreal.ComponentMobility.MOVABLE)
        lc.set_intensity(NEON_INTENSITY)
        lc.set_attenuation_radius(2500.0)
        lc.set_light_color(colors[(i + side) % 2])
        lc.set_cast_shadows(False)

ps = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
ps.set_actor_label("PN_PlayerStart")

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property("default_game_mode", bp_class(bp_gm))

les.save_current_level()
log("PROVING NIGHT: prototype content built")
