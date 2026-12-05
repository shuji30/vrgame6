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
    attack_interval=2.5, attack_interval_random=1.0, attack_warning_time=1.5,
    projectile_speed=750.0, projectile_damage=10.0))
eal.save_loaded_asset(da_drone)

bp_target = ensure_blueprint("BP_TargetEnemy", "/Game/Enemies", unreal.TargetEnemy)
set_cdo(bp_target, {"enemy_data": da_target})
bp_drone = ensure_blueprint("BP_DroneEnemy", "/Game/Enemies", unreal.DroneEnemy)
set_cdo(bp_drone, {"enemy_data": da_drone})

target_cls = bp_class(bp_target)
drone_cls = bp_class(bp_drone)

# ボス(15章)。値は C++ の初期値(体力1000、得点5000)。光る部品の材質は弾の軌跡の材質(import_handgun_model.py が作る)
bp_boss = ensure_blueprint("BP_BossDrone", "/Game/Enemies", unreal.BossDrone)
boss_props = {"escort_class": drone_cls}
if eal.does_asset_exist("/Game/Weapons/Materials/M_Tracer"):
    boss_props["glow_material"] = eal.load_asset("/Game/Weapons/Materials/M_Tracer")
set_cdo(bp_boss, boss_props)
boss_cls = bp_class(bp_boss)

# アルファの敵(4章): 青い標的、武器箱、タレット。値は C++ の初期値
bp_blue = ensure_blueprint("BP_BlueTarget", "/Game/Enemies", unreal.BlueTargetEnemy)
bp_crate = ensure_blueprint("BP_WeaponCrate", "/Game/Enemies", unreal.WeaponCrateEnemy)
bp_turret = ensure_blueprint("BP_Turret", "/Game/Enemies", unreal.TurretEnemy)
set_cdo(bp_blue, {})
set_cdo(bp_crate, {})
turret_props = {}
if eal.does_asset_exist("/Game/Weapons/Materials/M_Tracer"):
    turret_props["glow_material"] = eal.load_asset("/Game/Weapons/Materials/M_Tracer")
set_cdo(bp_turret, turret_props)
blue_cls = bp_class(bp_blue)
crate_cls = bp_class(bp_crate)
turret_cls = bp_class(bp_turret)

# ---------- ステージ1(11章): 3シーンとボス戦 ----------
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

T, D, B, C, U = target_cls, drone_cls, blue_cls, crate_cls, turret_cls


def build_entries(seed, delay_range, targets, drones, blues=0, crates=0, turrets=0):
    """敵を混ぜて並べる。乱数の種を固定して、何度作っても同じ配置にする(設計書 11章の範囲内)"""
    import random
    rnd = random.Random(seed)
    kinds = [T] * targets + [D] * drones + [B] * blues + [U] * turrets
    rnd.shuffle(kinds)
    # 武器箱は序盤の終わり(3分の1あたり)に出し、特殊武器を使う時間を残す
    for k in range(crates):
        kinds.insert(len(kinds) // 3 + k * 4, C)
    out = []
    for i, cls in enumerate(kinds):
        angle = rnd.uniform(-75, 75)
        delay = 0.3 if i == 0 else rnd.uniform(*delay_range)
        if cls in (T, B):
            out.append(entry(cls, angle, rnd.uniform(700, 1500), rnd.uniform(120, 320), delay))
        elif cls == D:
            out.append(entry(D, angle, 2000, rnd.uniform(180, 400), delay, hold=rnd.uniform(600, 1000)))
        elif cls == U:
            # タレットは床に据える(12〜18m、正面寄り)
            out.append(entry(U, rnd.uniform(-50, 50), rnd.uniform(1200, 1800), 0, delay))
        else:
            # 武器箱は手前の見やすい高さに浮かべる
            out.append(entry(C, rnd.uniform(-40, 40), rnd.uniform(600, 900), rnd.uniform(130, 220), delay))
    return out


# 2026-12-06: 「攻撃が薄い」「うじゃうじゃ出てきて緊張感がほしい」との指摘で、数と同時出現の上限を増やし、間隔を詰めた
# アルファ(11章の表): シーン2から青い標的と武器箱、シーン3からタレット
scene1 = scene("SCENE 1", 5, build_entries(1, (0.3, 0.7), 12, 3))
scene2 = scene("SCENE 2", 7, build_entries(2, (0.25, 0.6), 10, 8, blues=2, crates=1))
scene3 = scene("SCENE 3", 9, build_entries(3, (0.2, 0.5), 8, 12, blues=1, crates=1, turrets=2))
da_stage = ensure_data_asset("DA_Stage1", "/Game/Data", unreal.StageDataAsset)
da_stage.set_editor_property("stage_name", "STAGE 1")
# ボス戦(15章): 24m 奥から降りてきて 15m 先の高さ3.5m で止まる。護衛のドローンはボスが段階2と3で呼ぶ
scene_boss = scene("BOSS", 3, [entry(boss_cls, 0, 2400, 350, 1.0, hold=1500)])
scene_boss.set_editor_property("boss_scene", True)
da_stage.set_editor_property("scenes", [scene1, scene2, scene3, scene_boss])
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
    "IA_Menu": ("menu_action", ["P"], False, True),
    # 各手のメニューボタン: 短く押すとミサイル、長押しでポーズ(ポーズ中も受けて再開に使う)
    "IA_Menu_Left": ("menu_left_action", ["Vive_Left_Menu_Click"], False, True),
    "IA_Menu_Right": ("menu_right_action", ["Vive_Right_Menu_Click"], False, True),
    "IA_DesktopMissile": ("desktop_missile_action", ["M"], False, False),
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

# 背景(柱、ブース、天井など)を置き直す。マップを作り直すと消えるため、ここから続けて実行する
exec(open("D:/Projects/ProvingNight/Scripts/build_range_dressing.py", encoding="utf-8").read())
