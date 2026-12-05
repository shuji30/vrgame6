# PROVING NIGHT: 設定とハイスコアの板、チュートリアル、被弾の赤い縁、効果音の音量、シーンごとの色合いを組み込む
# (設計書 2章・3章・8章・12章・14章・16章)。
# build_prototype_content.py、import_handgun_model.py、import_placeholder_sounds.py、setup_dual_pistols.py、
# setup_special_weapons.py のあとに実行する(build_chase_stage.py を使うなら、それより後)。何度実行しても同じ結果になる。
# 実行: UnrealEditor.exe ProvingNight.uproject -ExecutePythonScript="D:/Projects/ProvingNight/Scripts/setup_menus_and_effects.py"
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
log = unreal.log


def ensure_blueprint(name, folder, parent):
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent)
    return asset_tools.create_asset(name, folder, unreal.Blueprint, factory)


def set_cdo(path, props):
    bp = eal.load_asset(path)
    if not bp:
        unreal.log_warning(f"[PN] {path} がない")
        return
    cdo = unreal.get_default_object(eal.load_blueprint_class(path))
    for key, value in props.items():
        cdo.set_editor_property(key, value)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_loaded_asset(bp)


def load(path):
    return eal.load_asset(path) if eal.does_asset_exist(path) else None


def bp_class(path):
    return eal.load_blueprint_class(path)


# ---------- 被弾で視界の縁を赤くするポストプロセス(3章・8章) ----------
# 中心からの距離で縁だけを赤に寄せる。Intensity(0〜1)は Pawn が被弾のたびに上げて、0.6秒で 0 に戻す。点滅はさせない
def ensure_vignette():
    folder, name = "/Game/UI", "M_DamageVignette"
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        mat = eal.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = asset_tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)

    def expr(cls, x, y):
        return mel.create_material_expression(mat, cls, x, y)

    def const(v, x, y):
        c = expr(unreal.MaterialExpressionConstant, x, y)
        c.set_editor_property("r", v)
        return c

    scene = expr(unreal.MaterialExpressionSceneTexture, -900, -300)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    rgb = expr(unreal.MaterialExpressionComponentMask, -650, -300)
    for ch, on in (("r", True), ("g", True), ("b", True), ("a", False)):
        rgb.set_editor_property(ch, on)
    mel.connect_material_expressions(scene, "Color", rgb, "")

    uv = expr(unreal.MaterialExpressionScreenPosition, -1200, 100)
    center = expr(unreal.MaterialExpressionConstant2Vector, -1200, 250)
    center.set_editor_property("r", 0.5)
    center.set_editor_property("g", 0.5)
    dist = expr(unreal.MaterialExpressionDistance, -1000, 150)
    mel.connect_material_expressions(uv, "", dist, "A")
    mel.connect_material_expressions(center, "", dist, "B")
    twice = expr(unreal.MaterialExpressionMultiply, -850, 150)
    mel.connect_material_expressions(dist, "", twice, "A")
    mel.connect_material_expressions(const(2.0, -1000, 300), "", twice, "B")
    # Inner より内側は変えない(視界の中心は見えるまま)
    inner = expr(unreal.MaterialExpressionScalarParameter, -1000, 400)
    inner.set_editor_property("parameter_name", "Inner")
    inner.set_editor_property("default_value", 0.7)
    sub = expr(unreal.MaterialExpressionSubtract, -700, 200)
    mel.connect_material_expressions(twice, "", sub, "A")
    mel.connect_material_expressions(inner, "", sub, "B")
    one_minus = expr(unreal.MaterialExpressionOneMinus, -800, 450)
    mel.connect_material_expressions(inner, "", one_minus, "")
    div = expr(unreal.MaterialExpressionDivide, -550, 250)
    mel.connect_material_expressions(sub, "", div, "A")
    mel.connect_material_expressions(one_minus, "", div, "B")
    sat = expr(unreal.MaterialExpressionSaturate, -420, 250)
    mel.connect_material_expressions(div, "", sat, "")
    sq = expr(unreal.MaterialExpressionMultiply, -300, 250)
    mel.connect_material_expressions(sat, "", sq, "A")
    mel.connect_material_expressions(sat, "", sq, "B")
    intensity = expr(unreal.MaterialExpressionScalarParameter, -450, 420)
    intensity.set_editor_property("parameter_name", "Intensity")
    intensity.set_editor_property("default_value", 0.0)
    amount = expr(unreal.MaterialExpressionMultiply, -200, 300)
    mel.connect_material_expressions(sq, "", amount, "A")
    mel.connect_material_expressions(intensity, "", amount, "B")
    max_alpha = expr(unreal.MaterialExpressionScalarParameter, -450, 520)
    max_alpha.set_editor_property("parameter_name", "MaxAlpha")
    max_alpha.set_editor_property("default_value", 0.75)
    alpha = expr(unreal.MaterialExpressionMultiply, -80, 350)
    mel.connect_material_expressions(amount, "", alpha, "A")
    mel.connect_material_expressions(max_alpha, "", alpha, "B")
    # 暗い赤(明るい赤の広い面は 60Hz でちらついて見えるので避ける)
    red = expr(unreal.MaterialExpressionVectorParameter, -450, -100)
    red.set_editor_property("parameter_name", "Color")
    red.set_editor_property("default_value", unreal.LinearColor(0.45, 0.0, 0.0, 1))
    lerp = expr(unreal.MaterialExpressionLinearInterpolate, 50, -100)
    mel.connect_material_expressions(rgb, "", lerp, "A")
    mel.connect_material_expressions(red, "", lerp, "B")
    mel.connect_material_expressions(alpha, "", lerp, "Alpha")
    mel.connect_material_property(lerp, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


m_vignette = ensure_vignette()

# ---------- 効果音の音量(12章)。効果音だけを SC_Effects に入れ、SM_Volume で音量を変える。BGM は入れない ----------
def ensure_asset(name, folder, cls, factory):
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    return asset_tools.create_asset(name, folder, cls, factory)


sc_effects = ensure_asset("SC_Effects", "/Game/Audio", unreal.SoundClass, unreal.SoundClassFactory())
sm_volume = ensure_asset("SM_Volume", "/Game/Audio", unreal.SoundMix, unreal.SoundMixFactory())
eal.save_loaded_asset(sc_effects)
eal.save_loaded_asset(sm_volume)
for path in eal.list_assets("/Game/Audio", recursive=False):
    asset = eal.load_asset(path)
    if isinstance(asset, unreal.SoundWave) and asset.get_name().startswith("SW_"):
        asset.set_editor_property("sound_class_object", sc_effects)
        eal.save_loaded_asset(asset)

# ---------- 設定とハイスコアの板、チュートリアルの進行役 ----------
bp_menu = ensure_blueprint("BP_MenuBoard", "/Game/UI", unreal.MenuBoard)
set_cdo("/Game/UI/BP_MenuBoard", {"click_sound": load("/Game/Audio/SW_Gun_Reload")})
bp_tutorial = ensure_blueprint("BP_TutorialDirector", "/Game/Core", unreal.TutorialDirector)
set_cdo("/Game/Core/BP_TutorialDirector", {
    "target_class": bp_class("/Game/Enemies/BP_TargetEnemy"),
    "blue_target_class": bp_class("/Game/Enemies/BP_BlueTarget"),
    "drone_class": bp_class("/Game/Enemies/BP_DroneEnemy"),
    "step_sound": load("/Game/Audio/SW_SpecialAppear"),
})

common_gm = {
    "menu_board_class": bp_class("/Game/UI/BP_MenuBoard"),
    "effects_sound_class": sc_effects,
    "volume_sound_mix": sm_volume,
}
gm_props = dict(common_gm)
gm_props.update({
    "tutorial_class": bp_class("/Game/Core/BP_TutorialDirector"),
    "boss_alarm_sound": load("/Game/Audio/SW_Warning"),
    "range_parameters": load("/Game/Art/Environment/Materials/MPC_Range"),
})
set_cdo("/Game/Core/BP_ShooterGameMode", gm_props)
if eal.does_asset_exist("/Game/Core/BP_ChaseGameMode"):
    chase_props = dict(common_gm)
    # 追跡戦は荷台の中なので、板と2つ目の的を手前に寄せる
    chase_props["menu_board_offset"] = unreal.Transform(unreal.Vector(280, -170, 160), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-30.0), unreal.Vector(1, 1, 1))
    chase_props["second_target_offset"] = unreal.Transform(unreal.Vector(500, 170, 120), unreal.Rotator(roll=0.0, pitch=0.0, yaw=195.0), unreal.Vector(1, 1, 1))
    set_cdo("/Game/Core/BP_ChaseGameMode", chase_props)

set_cdo("/Game/Core/BP_VRShooterPawn", {"damage_vignette_material": m_vignette})

# ---------- ステージ1: 状況説明(14章)と、シーンごとの発光の色合い(2章) ----------
# シーン1は通常の試験(シアンとマゼンタのまま)、シーン2は紫寄り、シーン3は警戒の琥珀、ボス戦は暴走の赤。4つ目は寄せる強さ
TINTS = [(1.0, 1.0, 1.0, 0.0), (0.55, 0.15, 1.0, 0.5), (1.0, 0.45, 0.05, 0.6), (1.0, 0.03, 0.02, 0.8)]
da = load("/Game/Data/DA_Stage1")
if da:
    da.set_editor_property("briefing", "ORBITAL SECURITY  LIVE FIRE EVALUATION  -  DESTROY EVERY TEST UNIT")
    # 配列の要素は写しで返るので、書き換えた写しを並べ直して入れる
    new_scenes = []
    for i, scene in enumerate(list(da.get_editor_property("scenes"))):
        t = TINTS[min(i, len(TINTS) - 1)]
        if scene.get_editor_property("boss_scene"):
            t = TINTS[-1]
        scene.set_editor_property("glow_tint", unreal.LinearColor(t[0], t[1], t[2], t[3]))
        new_scenes.append(scene)
    da.set_editor_property("scenes", new_scenes)
    eal.save_loaded_asset(da)
    for scene in da.get_editor_property("scenes"):
        log(f"[PN] scene {scene.get_editor_property('display_name')}: tint {scene.get_editor_property('glow_tint')}")

log("[PN] setup_menus_and_effects done")
