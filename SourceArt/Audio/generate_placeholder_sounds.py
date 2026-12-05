# PROVING NIGHT: 仮の効果音と BGM をプログラムで合成して WAV に書き出す(設計書 5章。ベータで本番の素材に差し替える)
# 外部の素材を使わないので、ライセンスの心配がない。実行: python generate_placeholder_sounds.py
# 何度実行しても同じ結果になる(乱数の種を固定)
import os
import wave
import numpy as np

SR = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Export")
rng = np.random.default_rng(6)


def t_axis(sec):
    return np.arange(int(SR * sec)) / SR


def env_exp(sec, decay):
    return np.exp(-t_axis(sec) / decay)


def noise(sec):
    return rng.uniform(-1, 1, int(SR * sec))


def lowpass(x, cutoff):
    # 1次のローパス(簡易)
    a = np.exp(-2 * np.pi * cutoff / SR)
    y = np.empty_like(x)
    acc = 0.0
    for i, v in enumerate(x):
        acc = (1 - a) * v + a * acc
        y[i] = acc
    return y


def highpass(x, cutoff):
    return x - lowpass(x, cutoff)


def sweep(sec, f0, f1, shape="sine"):
    t = t_axis(sec)
    f = f0 * (f1 / f0) ** (t / sec)
    ph = 2 * np.pi * np.cumsum(f) / SR
    return np.sin(ph) if shape == "sine" else 2 * ((ph / (2 * np.pi)) % 1) - 1


def fit(x, n):
    return np.pad(x, (0, max(0, n - len(x))))[:n]


def save(name, x, peak_db=-1.0):
    x = x / (np.max(np.abs(x)) + 1e-9) * 10 ** (peak_db / 20)
    # 末尾のプチッという音を防ぐ短いフェードアウト(ループ用の BGM は呼び出し側で扱う)
    os.makedirs(OUT, exist_ok=True)
    data = (np.clip(x, -1, 1) * 32767).astype(np.int16)
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(data.tobytes())
    print("wrote", name, f"{len(x) / SR:.2f}s")


def fade_out(x, sec=0.01):
    n = int(SR * sec)
    x = x.copy()
    x[-n:] *= np.linspace(1, 0, n)
    return x


# ---------- 銃声: 重低音のバキューン ----------
# 「バ」: 鋭い破裂 + 太い爆風 + 胸に来る重低音。「キューン」は低めで短く、主役は低音と破裂にする。
# 最後に軽く歪ませて(tanh)、音量を上げずに迫力を出す
L = 1.1
t = t_axis(L)
crack = highpass(noise(L), 1800) * env_exp(L, 0.01) * 1.4
blast = lowpass(noise(L), 1800) * env_exp(L, 0.11) * 1.6
sub = sweep(L, 130, 34) * env_exp(L, 0.28) * 2.6          # 重低音: 130Hz から 34Hz へ下がる
punch = np.sin(2 * np.pi * 62 * t) * env_exp(L, 0.07) * 1.5  # 立ち上がりの押し
f = 1500 * (380 / 1500) ** (t / 0.5)
kyun = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.minimum(1, t / 0.03) * np.exp(-t / 0.16) * 0.35
room = lowpass(noise(L), 700) * np.minimum(1, t / 0.05) * np.exp(-t / 0.35) * 0.35   # 射撃場の残響
gun = crack + blast + sub + punch + kyun + room
gun = np.tanh(gun * 1.8)
gun[: int(SR * 0.002)] *= np.linspace(0, 1, int(SR * 0.002))
save("SW_Gun_Fire", fade_out(gun, 0.08), peak_db=-0.3)

# ---------- 空撃ち: 弾切れがすぐ分かる、大きめの金属の「カシャカシャッ」(2026-12-06 ユーザーの指示) ----------
_ = noise(0.09)   # 以前の空撃ち音が使っていた分の乱数を進めておく(後に続く音を変えないため)
dry_rng = np.random.default_rng(61)


def dry_noise(sec):
    return dry_rng.uniform(-1, 1, int(SR * sec))


def kasha(sec, pitch):
    """引き金と撃鉄が空振りする金属音1回分: カチッという当たり + シャッというこすれ + 短い金属の響き"""
    t = t_axis(sec)
    hit = highpass(dry_noise(sec), 2500) * env_exp(sec, 0.003)
    scrape = lowpass(highpass(dry_noise(sec), 3000), 9000) * np.sin(np.pi * np.minimum(1, t / 0.05)) * np.exp(-t / 0.03) * 0.6
    ring = sum(np.sin(2 * np.pi * f * pitch * t) * a for f, a in [(2300, 0.5), (3700, 0.3), (5200, 0.15)]) * env_exp(sec, 0.02)
    return hit + scrape + ring


L = 0.24
dry = np.zeros(int(SR * L))
for start, pitch, gain in [(0.0, 1.0, 1.0), (0.055, 1.12, 0.8), (0.11, 0.95, 0.55)]:   # カシャ・カシャ・ッ
    piece = kasha(0.12, pitch) * gain
    i = int(SR * start)
    n = min(len(piece), len(dry) - i)
    dry[i:i + n] += piece[:n]
save("SW_Gun_DryFire", fade_out(np.tanh(dry * 1.5), 0.02), peak_db=-1)

# ---------- リロード: カシャッ(差し込みの金属音 + こすれる音 + 止まる音) ----------
L = 0.3
t = t_axis(L)
ka = highpass(noise(L), 2500) * env_exp(L, 0.003) + sum(np.sin(2 * np.pi * f * t) * a for f, a in [(2900, 0.5), (4300, 0.3)]) * env_exp(L, 0.012)
sha_len = 0.09
sha = lowpass(highpass(noise(sha_len), 3500), 9000) * np.sin(np.pi * t_axis(sha_len) / sha_len) ** 0.7 * 0.6
stop = highpass(noise(0.05), 2000) * env_exp(0.05, 0.004) * 0.9 + np.sin(2 * np.pi * 1900 * t_axis(0.05)) * env_exp(0.05, 0.01) * 0.4
reload = fit(ka, int(SR * L))
i = int(SR * 0.035)
reload[i:i + len(sha)] += sha
j = int(SR * 0.125)
reload[j:j + len(stop)] += stop
save("SW_Gun_Reload", fade_out(reload), peak_db=-2)

# ---------- 命中(倒しきれなかったとき): 硬いものに弾が食い込む「ドスッ」+ 火花のパチッ ----------
L = 0.35
t = t_axis(L)
thud = sweep(L, 180, 60) * env_exp(L, 0.05) * 1.4
smack = lowpass(noise(L), 2500) * env_exp(L, 0.025)
spark = highpass(noise(L), 5000) * env_exp(L, 0.01) * 0.6
hit = np.tanh((thud + smack + spark) * 1.5)
save("SW_Hit", fade_out(hit), peak_db=-1)

# ---------- 弱点に命中: 鋭い「バシッ」+ 小さな破裂 ----------
L = 0.4
t = t_axis(L)
snap = highpass(noise(L), 2500) * env_exp(L, 0.012) * 1.3
pop = sweep(L, 260, 70) * env_exp(L, 0.06) * 1.2
crackle = lowpass(highpass(noise(L), 1500), 6000) * env_exp(L, 0.05) * 0.5
weak = np.tanh((snap + pop + crackle) * 1.6)
save("SW_HitWeakpoint", fade_out(weak), peak_db=-1)

# ---------- 撃破: 派手な爆発(破裂 + 低音のうなり + 爆風 + 破片 + 金属の残響) ----------
L = 1.4
t = t_axis(L)
crack = highpass(noise(L), 2500) * env_exp(L, 0.008) * 1.2
sub = sweep(L, 110, 28) * env_exp(L, 0.35) * 1.3
blast = lowpass(noise(L), 1400) * env_exp(L, 0.22) * 1.1
mid = lowpass(highpass(noise(L), 400), 3000) * env_exp(L, 0.09) * 0.7
# 破片: 0.05〜0.8 秒にばらまいた短いパチッという音。後ろほど小さく
debris = np.zeros(int(SR * L))
for _ in range(45):
    at = rng.uniform(0.05, 0.8)
    n = int(SR * rng.uniform(0.004, 0.015))
    i = int(at * SR)
    debris[i:i + n] += highpass(rng.uniform(-1, 1, n), 3000) * np.exp(-np.arange(n) / (n / 4)) * rng.uniform(0.2, 0.6) * np.exp(-at / 0.4)
# 金属の残響: ずれた高さの音を重ねてゆっくり消す
ring = sum(np.sin(2 * np.pi * f * t) * a for f, a in [(523, 0.5), (781, 0.4), (1187, 0.3), (1693, 0.2)]) * env_exp(L, 0.3) * 0.25
boom = crack + sub + blast + mid + debris + ring
boom[: int(SR * 0.002)] *= np.linspace(0, 1, int(SR * 0.002))
save("SW_EnemyDefeat", fade_out(boom, 0.1), peak_db=-0.5)

# ---------- 警告: 2音のビープ ----------
L = 0.12
t = t_axis(L)
beep = lambda f: np.sign(np.sin(2 * np.pi * f * t)) * 0.5 * np.minimum(1, (L - t) / 0.01) * np.minimum(1, t / 0.005)
warn = np.concatenate([beep(988), np.zeros(int(SR * 0.04)), beep(1319)])
save("SW_Warning", lowpass(warn, 5000), peak_db=-6)

# ---------- BGM: 120BPM、8小節(16秒)でループするシンセの曲 ----------
BPM = 120
BEAT = 60 / BPM
BARS = 8
N = int(SR * BEAT * 4 * BARS)
mix = np.zeros(N)


def place(sig, start_sec):
    i = int(start_sec * SR)
    end = min(N, i + len(sig))
    mix[i:end] += sig[: end - i]
    # ループの継ぎ目をまたぐ分は頭に回す
    if i + len(sig) > N:
        rest = sig[end - i:]
        mix[: len(rest)] += rest


def note(f, sec, shape="saw", decay=None, cutoff=None):
    t = t_axis(sec)
    ph = f * t
    if shape == "saw":
        s = 2 * (ph % 1) - 1
    elif shape == "square":
        s = np.sign(np.sin(2 * np.pi * ph))
    else:
        s = np.sin(2 * np.pi * ph)
    e = np.exp(-t / decay) if decay else np.ones_like(t)
    e *= np.minimum(1, t / 0.003) * np.minimum(1, (sec - t) / 0.01)
    s = s * e
    return lowpass(s, cutoff) if cutoff else s


def hz(midi):
    return 440 * 2 ** ((midi - 69) / 12)


# コード進行: Am - F - C - G(各2小節ずつではなく各1小節を2周)
roots = [57, 53, 48, 55] * 2          # ベースの根音(MIDI)
chords = {57: [57, 60, 64], 53: [53, 57, 60], 48: [48, 52, 55], 55: [55, 59, 62]}

kick = sweep(0.25, 150, 40) * env_exp(0.25, 0.06)
snare = (highpass(noise(0.2), 1500) * 0.7 + np.sin(2 * np.pi * 190 * t_axis(0.2)) * 0.5) * env_exp(0.2, 0.05)
hat = highpass(noise(0.05), 7000) * env_exp(0.05, 0.01)

for bar, root in enumerate(roots):
    b0 = bar * 4 * BEAT
    for beat in range(4):
        place(kick * 0.9, b0 + beat * BEAT)
        if beat in (1, 3):
            place(snare * 0.45, b0 + beat * BEAT)
    for eighth in range(8):
        place(hat * (0.25 if eighth % 2 else 0.15), b0 + eighth * BEAT / 2)
        # ベース: 8分音符で根音とオクターブ上を行き来
        f = hz(root - 24 + (12 if eighth % 2 else 0))
        place(note(f, BEAT / 2 * 0.95, "saw", decay=0.12, cutoff=600) * 0.55, b0 + eighth * BEAT / 2)
    # アルペジオ: 16分音符でコードの音を上下に
    tones = chords[root]
    pattern = [0, 1, 2, 1, 0, 1, 2, 1] * 2
    for s16, idx in enumerate(pattern):
        place(note(hz(tones[idx] + 12), BEAT / 4 * 0.9, "square", decay=0.07, cutoff=3500) * 0.12, b0 + s16 * BEAT / 4)
    # パッド: 1小節伸ばす和音
    pad = sum(note(hz(m), 4 * BEAT, "saw", cutoff=1200) for m in tones) / 3
    place(pad * 0.12, b0)

save("BGM_Stage1_Loop", mix, peak_db=-3)


# ---------- 追跡戦(設計書 23章): 走行音のループ ----------
# 継ぎ目が出ないように、雑音は周波数の領域で形を作り(FFT は輪のようにつながる)、うなりは周期がちょうど割り切れる周波数にする
def shaped_noise(n, lo, hi):
    spec = np.fft.rfft(rng.standard_normal(n))
    f = np.fft.rfftfreq(n, 1 / SR)
    spec[(f < lo) | (f > hi)] = 0
    return np.fft.irfft(spec, n)


ROAD_SEC = 8.0
n_road = int(SR * ROAD_SEC)
t = np.arange(n_road) / SR
road = shaped_noise(n_road, 30, 260) * 1.0                      # タイヤと路面のごろごろ
wind = shaped_noise(n_road, 600, 3500)                          # 風切り音
wind *= 0.75 + 0.25 * np.sin(2 * np.pi * t / ROAD_SEC * 3)      # 風のゆらぎ(8秒で3周)
engine = sum(np.sin(2 * np.pi * (k * 46.0) * t) / k for k in range(1, 6))   # エンジンのうなり(46Hz とその倍音)
engine *= 0.85 + 0.15 * np.sin(2 * np.pi * t / ROAD_SEC * 5)
road_mix = road / np.max(np.abs(road)) * 0.6 + wind / np.max(np.abs(wind)) * 0.25 + engine / np.max(np.abs(engine)) * 0.35
save("SW_Road_Loop", np.tanh(road_mix * 1.2), peak_db=-3)

# ---------- 追跡戦の BGM: 140BPM、8小節でループする暗めで速い曲 ----------
BPM = 140
BEAT = 60 / BPM
BARS = 8
N = int(SR * BEAT * 4 * BARS)
mix = np.zeros(N)

# コード進行: Dm - Bb - C - Am を2周
roots = [50, 46, 48, 45] * 2
chords = {50: [50, 53, 57], 46: [46, 50, 53], 48: [48, 52, 55], 45: [45, 48, 52]}
kick = sweep(0.22, 160, 42) * env_exp(0.22, 0.05)
snare = (highpass(noise(0.18), 1800) * 0.8 + np.sin(2 * np.pi * 200 * t_axis(0.18)) * 0.4) * env_exp(0.18, 0.045)
hat = highpass(noise(0.04), 8000) * env_exp(0.04, 0.008)

for bar, root in enumerate(roots):
    b0 = bar * 4 * BEAT
    for beat in range(4):
        place(kick * 1.0, b0 + beat * BEAT)
        if beat in (1, 3):
            place(snare * 0.5, b0 + beat * BEAT)
    for s16 in range(16):
        place(hat * (0.22 if s16 % 4 == 2 else 0.1), b0 + s16 * BEAT / 4)
        # ベース: 16分音符で根音を刻み、拍の頭だけオクターブ下を強く
        f = hz(root - 12 - (12 if s16 % 4 == 0 else 0))
        place(note(f, BEAT / 4 * 0.9, "saw", decay=0.06, cutoff=700) * (0.6 if s16 % 4 == 0 else 0.4), b0 + s16 * BEAT / 4)
    # 上の音: 8分音符で根音・5度・オクターブを繰り返す短い音型
    tones = chords[root]
    lead = [tones[0] + 24, tones[2] + 12, tones[0] + 24, tones[1] + 24, tones[2] + 12, tones[0] + 24, tones[2] + 24, tones[1] + 24]
    for e8, m in enumerate(lead):
        place(note(hz(m), BEAT / 2 * 0.8, "square", decay=0.09, cutoff=2800) * 0.1, b0 + e8 * BEAT / 2)
    pad = sum(note(hz(m), 4 * BEAT, "saw", cutoff=900) for m in tones) / 3
    place(pad * 0.14, b0)
    # 2小節ごとの終わりに、スネアの連打で次へつなぐ
    if bar % 2 == 1:
        for k in range(4):
            place(snare * (0.25 + 0.08 * k), b0 + 3 * BEAT + k * BEAT / 4)

save("BGM_Chase_Loop", mix, peak_db=-3)


# ---------- ミサイルの発射音: 「シュバッ」(点火の破裂 + 噴射のシューという音が遠ざかる)(設計書 3章) ----------
mis_rng = np.random.default_rng(77)
L = 0.9
t = t_axis(L)
burst = highpass(mis_rng.uniform(-1, 1, len(t)), 800) * np.exp(-t / 0.02) * 0.9 + np.sin(2 * np.pi * 90 * t) * np.exp(-t / 0.06) * 0.8
hiss = lowpass(highpass(mis_rng.uniform(-1, 1, len(t)), 1500), 7000)
hiss *= np.minimum(1, t / 0.02) * np.exp(-t / 0.3)
whoosh = sweep(L, 900, 250) * np.exp(-t / 0.25) * 0.25          # 遠ざかるにつれて低くなる
missile = np.tanh((burst + hiss * 0.7 + whoosh) * 1.4)
save("SW_Missile_Launch", fade_out(missile, 0.1), peak_db=-1)


# ---------- ボス戦の BGM(設計書 15章): 150BPM、8小節でループする緊迫した曲 ----------
# 乱数は専用のものを使う(前の音を変えないため)
boss_rng = np.random.default_rng(150)
def boss_noise(sec): return boss_rng.uniform(-1, 1, int(SR * sec))
BPM = 150
BEAT = 60 / BPM
BARS = 8
N = int(SR * BEAT * 4 * BARS)
mix = np.zeros(N)

# コード進行: Em - C - D - B(和声的短音階の B で緊張させる)を2周
roots = [52, 48, 50, 47] * 2
chords = {52: [52, 55, 59], 48: [48, 52, 55], 50: [50, 54, 57], 47: [47, 51, 54]}
kick = sweep(0.25, 170, 38) * env_exp(0.25, 0.07)
snare = (highpass(boss_noise(0.22), 1500) * 0.9 + np.sin(2 * np.pi * 180 * t_axis(0.22)) * 0.5) * env_exp(0.22, 0.06)
hat = highpass(boss_noise(0.04), 8000) * env_exp(0.04, 0.008)

for bar, root in enumerate(roots):
    b0 = bar * 4 * BEAT
    for beat in range(4):
        place(kick * 1.0, b0 + beat * BEAT)
        if beat == 2:
            place(kick * 0.7, b0 + beat * BEAT + BEAT / 2)   # 3拍目の裏にも踏む
        if beat in (1, 3):
            place(snare * 0.55, b0 + beat * BEAT)
    for e8 in range(8):
        place(hat * (0.2 if e8 % 2 else 0.12), b0 + e8 * BEAT / 2)
        # ベース: 8分音符でオクターブを行き来する
        f = hz(root - 24 + (12 if e8 % 2 else 0))
        place(note(f, BEAT / 2 * 0.9, "saw", decay=0.1, cutoff=650) * 0.6, b0 + e8 * BEAT / 2)
    tones = chords[root]
    # 小節の頭に、和音を短く強く鳴らす(ブラスの代わり)
    stab = sum(note(hz(m + 12), BEAT * 0.9, "saw", decay=0.25, cutoff=2200) for m in tones) / 3
    place(stab * 0.32, b0)
    # 警報のように上下する高い音(半音で行き来する)
    for q in range(4):
        m = tones[0] + 24 + (1 if q % 2 else 0)
        place(note(hz(m), BEAT * 0.85, "square", decay=0.3, cutoff=2600) * 0.07, b0 + q * BEAT)
    pad = sum(note(hz(m), 4 * BEAT, "saw", cutoff=800) for m in tones) / 3
    place(pad * 0.13, b0)
    # 4小節ごとの終わりに、スネアの連打
    if bar % 4 == 3:
        for k in range(8):
            place(snare * (0.2 + 0.05 * k), b0 + 2 * BEAT + k * BEAT / 4)

save("BGM_Boss_Loop", mix, peak_db=-3)


# ---------- 特殊武器と青い標的の音(設計書 4章)。乱数は専用のもの ----------
sp_rng = np.random.default_rng(404)
def sp_noise(sec): return sp_rng.uniform(-1, 1, int(SR * sec))

# サブマシンガン: 拳銃より軽く短い「パパパ」の1発分
L = 0.16
t = t_axis(L)
crack = highpass(sp_noise(L), 1200) * np.exp(-t / 0.018)
body = lowpass(sp_noise(L), 900) * np.exp(-t / 0.04) * 0.8 + np.sin(2 * np.pi * 120 * t) * np.exp(-t / 0.03) * 0.6
save("SW_SMG_Fire", fade_out(np.tanh((crack + body) * 1.6), 0.02), peak_db=-2)

# ショットガン: 低く太い「ドンッ」と、後ろに散る「シャッ」
L = 0.7
t = t_axis(L)
boom = lowpass(sp_noise(L), 500) * np.exp(-t / 0.12) * 1.2 + sweep(L, 90, 40) * np.exp(-t / 0.15) * 1.0
blast = highpass(sp_noise(L), 1500) * np.exp(-t / 0.05) * 0.9
tail = lowpass(highpass(sp_noise(L), 300), 3000) * np.exp(-t / 0.25) * 0.25
save("SW_Shotgun_Fire", fade_out(np.tanh((boom + blast + tail) * 1.5), 0.1), peak_db=-1)

# 誤射のブザー: 低い音2つを重ねて「ブブーッ」(短く2回)
L = 0.55
t = t_axis(L)
buzz = (np.sign(np.sin(2 * np.pi * 110 * t)) + np.sign(np.sin(2 * np.pi * 116 * t))) * 0.5
gate = ((t < 0.2) | ((t > 0.27) & (t < 0.5))).astype(float)
save("SW_Penalty", fade_out(lowpass(buzz * gate, 1800) * 0.9, 0.03), peak_db=-3)

# 特殊武器が台に出た音: 上がっていく明るい3音(ピロリン)
L = 0.5
mix_sp = np.zeros(int(SR * L))
for k, m in enumerate([76, 81, 88]):
    tt = t_axis(0.22)
    tone = (np.sin(2 * np.pi * hz(m) * tt) + 0.3 * np.sin(2 * np.pi * hz(m) * 2 * tt)) * np.exp(-tt / 0.08)
    i0 = int(SR * 0.08 * k)
    mix_sp[i0:i0 + len(tone)] += tone[: len(mix_sp) - i0]
save("SW_SpecialAppear", fade_out(mix_sp, 0.05), peak_db=-4)
