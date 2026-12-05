# PROVING NIGHT: テストステージ「追跡戦」(設計書 23章)のアセットとマップ L_ChaseTest を作る。
# ワゴン車の荷台に後ろ向きに乗り、流れる夜の高速道路で追ってくる追跡車とドローンを撃つ。
# build_prototype_content.py と import_placeholder_sounds.py のあとに実行する。何度実行しても同じ結果になる。
# 実行: UnrealEditor.exe ProvingNight.uproject -ExecutePythonScript="D:/Projects/ProvingNight/Scripts/build_chase_stage.py"
#
# 酔い対策(設計書 23章): カメラとワゴン車は動かさず、景色(AScrollingScenery)だけを一定の速さで流す
import random
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
log = unreal.log

SRC = "D:/Projects/ProvingNight/SourceArt/Environment/Chase/Export"
MESH_DIR = "/Game/Art/Environment/Chase"
MAT_DIR = "/Game/Art/Environment/Materials"
MAP = "/Game/Maps/L_ChaseTest"
PARTS = ["SM_Chase_VanCargo", "SM_Chase_StreetLight", "SM_Chase_Gantry", "SM_Chase_Building", "SM_Chase_PursuitCar"]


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
    return eal.load_blueprint_class(bp.get_path_name().split(".")[0])


def set_cdo(bp, props):
    cdo = unreal.get_default_object(bp_class(bp))
    for key, value in props.items():
        cdo.set_editor_property(key, value)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp)


def load(path):
    a = eal.load_asset(path)
    if not a:
        unreal.log_error(f"[PN] missing asset: {path}(先に build_prototype_content.py と import_placeholder_sounds.py を実行する)")
    return a


# ---------- 材質: 射撃場のものを使い回し、道路用だけ足す ----------
m_metal = load(f"{MAT_DIR}/M_Range_Metal")
m_panel = load(f"{MAT_DIR}/M_Range_Panel")
m_floor = load(f"{MAT_DIR}/M_Range_Floor")
m_glow = load(f"{MAT_DIR}/M_Range_Glow")
glow_cyan = load(f"{MAT_DIR}/MI_Range_Glow_Cyan")
glow_magenta = load(f"{MAT_DIR}/MI_Range_Glow_Magenta")
glow_amber = load(f"{MAT_DIR}/MI_Range_Glow_Amber")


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


def ensure_lit_instance(name, parent, color):
    path = f"{MAT_DIR}/{name}"
    if eal.does_asset_exist(path):
        mi = eal.load_asset(path)
    else:
        mi = asset_tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", parent)
    mel.set_material_instance_vector_parameter_value(mi, "Color", color)
    eal.save_loaded_asset(mi)
    return mi


# 赤い発光(敵の印)。明るさは控えめ(白く飛ばさない、8章)
glow_red = ensure_glow_instance("MI_Range_Glow_Red", unreal.LinearColor(1.0, 0.04, 0.03, 1))
# 車線の線は弱い白(青み)、路肩の線は琥珀色
glow_lane = ensure_glow_instance("MI_Chase_Glow_Lane", unreal.LinearColor(0.25, 0.3, 0.38, 1))
# 路面は濡れたアスファルト(暗く、つやあり)、ガードレールは暗い金属
m_road = ensure_lit_instance("MI_Chase_Road", m_floor, unreal.LinearColor(0.018, 0.02, 0.025, 1))
m_rail = ensure_lit_instance("MI_Chase_Rail", m_metal, unreal.LinearColor(0.12, 0.13, 0.15, 1))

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
        if "RedGlow" in name:
            m = glow_red
        elif "Glow" in name:
            m = glow_cyan
        elif "Panel" in name:
            m = m_panel
        else:
            m = m_metal
        mesh.set_material(i, m)
    if part == "SM_Chase_PursuitCar":
        # 車体は弾を受ける。形どおりの当たり判定にする
        body_setup = mesh.get_editor_property("body_setup")
        if body_setup:
            body_setup.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    eal.save_loaded_asset(mesh)
    meshes[part] = mesh
    b = mesh.get_bounding_box()
    log(f"[PN] {part}: size(cm)=({b.max.x - b.min.x:.0f}, {b.max.y - b.min.y:.0f}, {b.max.z - b.min.z:.0f})")

for leftover in eal.list_assets(MESH_DIR, recursive=False):
    if isinstance(eal.load_asset(leftover), unreal.MaterialInterface):
        eal.delete_asset(leftover)

# ---------- 敵: 追跡車(23章) ----------
def enemy_stats(**kw):
    s = unreal.EnemyStats()
    for k, v in kw.items():
        s.set_editor_property(k, v)
    return s


da_car = ensure_data_asset("DA_Enemy_Car", "/Game/Data", unreal.EnemyDataAsset)
da_car.set_editor_property("stats", enemy_stats(
    max_health=100.0, base_score=400, move_speed=2500.0, life_time=0.0,
    attack_interval=2.5, attack_interval_random=1.0, attack_warning_time=1.5,
    projectile_speed=800.0, projectile_damage=10.0))
eal.save_loaded_asset(da_car)

bp_car = ensure_blueprint("BP_CarEnemy", "/Game/Enemies", unreal.CarEnemy)
set_cdo(bp_car, {
    "enemy_data": da_car,
    "body_mesh_asset": meshes.get("SM_Chase_PursuitCar"),
    "hit_sound": load("/Game/Audio/SW_Hit"),
    "weakpoint_hit_sound": load("/Game/Audio/SW_HitWeakpoint"),
    "defeat_sound": load("/Game/Audio/SW_EnemyDefeat"),
    "warning_sound": load("/Game/Audio/SW_Warning"),
    "hit_sound_volume": 0.7,
    "defeat_sound_volume": 1.0,
    "warning_sound_volume": 0.6,
    "explosion_color": unreal.LinearColor(0.2, 0.21, 0.24, 1),
    "explosion_scale": 2.0,
    # 黒い路面に溶けないよう、明るめの銀色にする
    "body_color": unreal.LinearColor(0.32, 0.34, 0.38, 1),
})
car_cls = bp_class(bp_car)
drone_cls = eal.load_blueprint_class("/Game/Enemies/BP_DroneEnemy")

# ---------- ステージの中身(23章の表) ----------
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


ROAD_Z = -60.0
# 露出(EV100)。大きいほど暗く写る。実機で調整する
EXPOSURE_EV100 = 1.5


def build_entries(seed, cars, drones, delay_range):
    """追跡車は道路の上(正面±15°)、ドローンは空(正面±25°)。乱数の種を固定して毎回同じ配置にする"""
    rnd = random.Random(seed)
    kinds = ["car"] * cars + ["drone"] * drones
    rnd.shuffle(kinds)
    out = []
    for i, kind in enumerate(kinds):
        delay = 0.5 if i == 0 else rnd.uniform(*delay_range)
        if kind == "car":
            out.append(entry(car_cls, rnd.uniform(-10, 10), 4000, ROAD_Z, delay, hold=rnd.uniform(1400, 2000)))
        else:
            out.append(entry(drone_cls, rnd.uniform(-25, 25), 2500, rnd.uniform(200, 450), delay, hold=rnd.uniform(1000, 1600)))
    return out


da_stage = ensure_data_asset("DA_ChaseTest", "/Game/Data", unreal.StageDataAsset)
da_stage.set_editor_property("stage_name", "CHASE TEST")
da_stage.set_editor_property("scenes", [
    scene("SCENE 1", 4, build_entries(11, 0, 8, (0.4, 0.9))),
    scene("SCENE 2", 5, build_entries(12, 3, 7, (0.4, 0.8))),
    scene("SCENE 3", 7, build_entries(13, 5, 9, (0.3, 0.7))),
])
eal.save_loaded_asset(da_stage)

# ---------- 流れる景色 ----------
bp_scenery = ensure_blueprint("BP_ScrollingScenery", "/Game/Core", unreal.ScrollingScenery)
set_cdo(bp_scenery, {
    "street_light_mesh": meshes.get("SM_Chase_StreetLight"),
    "gantry_mesh": meshes.get("SM_Chase_Gantry"),
    "building_mesh": meshes.get("SM_Chase_Building"),
    "road_material": m_road,
    "rail_material": m_rail,
    "lane_line_material": glow_lane,
    "edge_line_material": glow_amber,
    "signal_material": glow_red,
    "window_materials": [glow_cyan, glow_magenta, glow_amber, glow_cyan],
    "road_loop_sound": load("/Game/Audio/SW_Road_Loop"),
    "road_loop_volume": 0.45,
})

# ---------- GameMode ----------
bp_gm = ensure_blueprint("BP_ChaseGameMode", "/Game/Core", unreal.ShooterGameMode)
set_cdo(bp_gm, {
    "stage_data": da_stage,
    "music": load("/Game/Audio/BGM_Chase_Loop"),
    "music_volume": 0.55,
    "gun_stand_class": eal.load_blueprint_class("/Game/Weapons/BP_GunStand"),
    "default_pawn_class": eal.load_blueprint_class("/Game/Core/BP_VRShooterPawn"),
    # スコア板は道路の上、少し高めに(荷台の開口部から見える高さ)
    # 道路の真ん中をふさいで追跡車を隠さないよう、高めに上げる(設計書 23章)
    "score_board_offset": unreal.Transform(unreal.Vector(2500, 0, 800), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), unreal.Vector(1, 1, 1)),
    "retry_target_offset": unreal.Transform(unreal.Vector(500, 0, 120), unreal.Rotator(roll=0.0, pitch=0.0, yaw=180.0), unreal.Vector(1, 1, 1)),
})

# ---------- マップ ----------
if eal.does_asset_exist(MAP):
    les.load_level(MAP)
    for a in actors.get_all_level_actors():
        if a.get_actor_label().startswith("PN_") or isinstance(a, unreal.PlayerStart):
            actors.destroy_actor(a)
else:
    les.new_level(MAP)

cube = eal.load_asset("/Engine/BasicShapes/Cube")


def spawn(cls, label, loc, rot=(0, 0, 0)):
    # rot は (pitch, yaw, roll)。unreal.Rotator の位置引数は (roll, pitch, yaw) の順なので名前で渡す
    a = actors.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=float(rot[2]), pitch=float(rot[0]), yaw=float(rot[1])))
    a.set_actor_label(label)
    return a


# ワゴン車の荷台: 後ろの開口部が x=80。プレイヤー(原点)は開口部から 80cm 内側に立つ
van = spawn(unreal.StaticMeshActor, "PN_Van", (80, 0, 0))
van.static_mesh_component.set_static_mesh(meshes.get("SM_Chase_VanCargo"))
van.static_mesh_component.set_collision_profile_name("NoCollision")
van.static_mesh_component.set_editor_property("cast_shadow", False)
# 荷台は銃口の光(チャンネル 0)を受けない: 近い壁が撃つたびに明るく点滅するのを防ぐ(8章)。月明かりと室内灯はチャンネル 1 でも照らす
van_channels = unreal.LightingChannels()
van_channels.set_editor_property("channel0", False)
van_channels.set_editor_property("channel1", True)
van.static_mesh_component.set_editor_property("lighting_channels", van_channels)


def invisible_box(label, loc, size_cm):
    """見えない当たり判定(薬莢が床で止まるように。弾は止めない)"""
    a = spawn(unreal.StaticMeshActor, label, loc)
    smc = a.static_mesh_component
    smc.set_static_mesh(cube)
    a.set_actor_scale3d(unreal.Vector(size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0))
    smc.set_collision_profile_name("BlockAll")
    smc.set_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY, unreal.CollisionResponseType.ECR_IGNORE)
    smc.set_visibility(False)
    a.set_actor_hidden_in_game(True)
    return a


invisible_box("PN_VanFloorCollision", (-80, 0, -5), (330, 190, 10))

# 夜の光: 弱い月明かり(プレイヤーの後ろから正面へ。影なし)と、暗い空の光
moon = spawn(unreal.DirectionalLight, "PN_MoonLight", (0, 0, 1000), (-30, 0, 0))
moon.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
moon.light_component.set_intensity(2.0)
moon.light_component.set_cast_shadows(False)
moon.light_component.set_light_color(unreal.LinearColor(0.55, 0.65, 1.0, 1.0))
moon.light_component.set_lighting_channels(True, True, False)

sky = spawn(unreal.SkyLight, "PN_SkyLight", (0, 0, 800))
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_intensity(0.8)

# 荷台の室内灯(暖色、弱め)
room = spawn(unreal.PointLight, "PN_VanLight", (-80, 0, 180))
room.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
room.light_component.set_intensity(8.0)
room.light_component.set_attenuation_radius(300.0)
room.light_component.set_light_color(unreal.LinearColor(1.0, 0.75, 0.5, 1.0))
room.light_component.set_cast_shadows(False)
room.light_component.set_lighting_channels(True, True, False)

# 尾灯の赤い光は荷台の中まで赤く染めるので置かない(敵は月明かりで照らす)

# 遠くを隠す霧(景色の端と、区画の付け替えを見えなくする)
fog = spawn(unreal.ExponentialHeightFog, "PN_Fog", (0, 0, -100))
fc = fog.get_editor_property("component")
fc.set_editor_property("fog_density", 0.035)
fc.set_editor_property("fog_height_falloff", 0.05)
fc.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.02, 0.025, 0.05, 1))
fc.set_editor_property("start_distance", 1500.0)

# 明るさを固定する(自動露出だと暗い夜道に合わせて荷台が白く飛ぶ。白い広い面は 8章で避ける)
ppv = spawn(unreal.PostProcessVolume, "PN_PostProcess", (0, 0, 0))
ppv.set_editor_property("unbound", True)
pps = ppv.get_editor_property("settings")
pps.set_editor_property("override_auto_exposure_min_brightness", True)
pps.set_editor_property("override_auto_exposure_max_brightness", True)
pps.set_editor_property("auto_exposure_min_brightness", EXPOSURE_EV100)
pps.set_editor_property("auto_exposure_max_brightness", EXPOSURE_EV100)
ppv.set_editor_property("settings", pps)

# 流れる景色
spawn(bp_class(bp_scenery), "PN_Scenery", (0, 0, 0))

# 射撃場へ戻る的(カウントダウン中とリザルトのときだけ出る)。荷台の開口部の外、右寄り
back = spawn(unreal.LevelTravelTarget, "PN_TravelToRange", (450, 160, 120), (0, 195, 0))
back.set_editor_property("level_name", "/Game/Maps/L_ProvingRange")
back.set_editor_property("label_text", "BACK TO RANGE")
back.set_editor_property("disc_color", unreal.LinearColor(0.05, 0.6, 1.0, 1))

spawn(unreal.PlayerStart, "PN_PlayerStart", (0, 0, 0))

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property("default_game_mode", bp_class(bp_gm))

les.save_current_level()
log("[PN] build_chase_stage done")
