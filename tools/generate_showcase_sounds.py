#!/usr/bin/env python3
"""Звуки витрины (examples/showcase/sounds), синтезированные с нуля.

Своё содержимое без чужих лицензий: шумы, тоны и щелчки из numpy.
Фильтры - через FFT по всей длине клипа: такая фильтрация круговая, поэтому
зацикленный фон сшивается без щелчка. Случайность с постоянным зерном:
повторный запуск даёт те же файлы.

    python3 tools/generate_showcase_sounds.py [папка]
"""

import sys
import wave
from pathlib import Path

import numpy as np

RATE = 44100
PEAK = 0.89  # -1 дБ от полной шкалы: запас от перегруза
SEED = 7

rng = np.random.default_rng(SEED)


def seconds(n):
    return int(round(n * RATE))


def timeline(length):
    return np.arange(seconds(length)) / RATE


def shape_spectrum(signal, gain):
    """gain(частоты в Гц) -> множитель; круговая фильтрация через FFT."""
    spectrum = np.fft.rfft(signal)
    freqs = np.fft.rfftfreq(len(signal), 1.0 / RATE)
    return np.fft.irfft(spectrum * gain(freqs), len(signal))


def band(low, high, slope=2.0):
    """Мягкая полоса low..high: спад степенью slope за краями."""
    def gain(f):
        f = np.maximum(f, 1.0)
        g = np.ones_like(f)
        if low:
            g /= 1.0 + (low / f) ** slope
        if high:
            g /= 1.0 + (f / high) ** slope
        return g
    return gain


def noise(length):
    return rng.standard_normal(seconds(length))


def pink(length):
    """Шум со спадом 3 дБ на октаву: ровнее для уха, чем белый."""
    return shape_spectrum(noise(length), lambda f: 1.0 / np.sqrt(np.maximum(f, 20.0)))


def brown(length):
    return shape_spectrum(noise(length), lambda f: 1.0 / np.maximum(f, 20.0))


def envelope(t, attack, decay):
    """Быстрая атака и экспоненциальный спад (decay - время спада в e раз)."""
    rise = np.clip(t / max(attack, 1e-4), 0.0, 1.0)
    return rise * np.exp(-np.maximum(t - attack, 0.0) / decay)


def place_fast(target, sound, at):
    start = seconds(at) % len(target)
    end = start + len(sound)
    if end <= len(target):
        target[start:end] += sound
    else:
        head = len(target) - start
        target[start:] += sound[:head]
        target[: end - len(target)] += sound[head:]


def normalize(signal, peak=PEAK):
    top = np.max(np.abs(signal))
    return signal * (peak / top) if top > 0 else signal


def even_loudness(signal, decibels):
    """Средняя громкость звучащей части - decibels от полной шкалы: шаги по
    разным поверхностям звучат одинаково громко на слух, а не по пику (у
    короткого щелчка камня пик высокий, а слышно его тише)."""
    loud = np.abs(signal) > 0.05 * np.max(np.abs(signal))
    rms = np.sqrt(np.mean(signal[loud] ** 2))
    scaled = signal * (10.0 ** (decibels / 20.0) / rms)
    top = np.max(np.abs(scaled))
    return scaled * (PEAK / top) if top > PEAK else scaled


def save(folder, name, signal, peak=PEAK, loudness=None):
    data = even_loudness(signal, loudness) if loudness is not None else normalize(signal, peak)
    data = np.clip(data, -1.0, 1.0)
    pcm = (data * 32767.0).astype("<i2")
    with wave.open(str(folder / f"{name}.wav"), "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(pcm.tobytes())


# Разовые звуки


def knock(partials, length, decay, click=0.4, click_band=(800, 6000)):
    """Удар по предмету: затухающие резонансы плюс шумовой щелчок касания."""
    t = timeline(length)
    out = np.zeros_like(t)
    for freq, amp, dec in partials:
        out += amp * np.sin(2 * np.pi * freq * t) * envelope(t, 0.001, decay * dec)
    tick = shape_spectrum(noise(length), band(*click_band)) * envelope(t, 0.0005, 0.006)
    return out + click * tick / np.max(np.abs(tick))


def footstep_grass(variant):
    t = timeline(0.35)
    rustle = shape_spectrum(noise(0.35), band(1500, 9000))
    body = envelope(t, 0.02, 0.07 + 0.02 * variant)
    thud = np.sin(2 * np.pi * (70 + 8 * variant) * t) * envelope(t, 0.003, 0.03)
    return rustle / np.max(np.abs(rustle)) * body + 0.5 * thud


def footstep_wood(variant):
    shift = 1.0 + 0.06 * variant
    return knock(
        [(110 * shift, 1.0, 1.0), (240 * shift, 0.6, 0.6), (470 * shift, 0.35, 0.35), (920 * shift, 0.15, 0.2)],
        0.4,
        0.07,
        click=0.5,
    )


def footstep_stone(variant):
    t = timeline(0.3)
    grit = shape_spectrum(noise(0.3), band(2500, 12000)) * envelope(t, 0.0005, 0.018 + 0.004 * variant)
    thud = np.sin(2 * np.pi * (85 + 6 * variant) * t) * envelope(t, 0.002, 0.025)
    return grit / np.max(np.abs(grit)) + 0.6 * thud


def box_impact(variant):
    shift = 1.0 + 0.08 * variant
    return knock(
        [(95 * shift, 1.0, 1.0), (205 * shift, 0.7, 0.7), (330 * shift, 0.45, 0.5), (610 * shift, 0.25, 0.3),
         (1150 * shift, 0.12, 0.15)],
        0.9,
        0.12,
        click=0.6,
        click_band=(500, 5000),
    )


def clap():
    """Хлопок: короткий широкий шум, чтобы эхо и отзвук было слышно отдельно."""
    t = timeline(0.25)
    burst = shape_spectrum(noise(0.25), band(600, 10000)) * envelope(t, 0.0003, 0.012)
    return burst


def bell():
    """Колокол: негармонические доли, долгий спад; тишина в конце даёт паузу петли."""
    t = timeline(4.0)
    ratios = [(0.5, 0.6, 1.0), (1.0, 1.0, 0.8), (1.183, 0.5, 0.6), (1.506, 0.45, 0.5), (2.0, 0.35, 0.4),
              (2.514, 0.25, 0.3), (2.662, 0.2, 0.25), (3.011, 0.15, 0.2)]
    base = 520.0
    out = np.zeros_like(t)
    for ratio, amp, dec in ratios:
        out += amp * np.sin(2 * np.pi * base * ratio * t) * envelope(t, 0.002, 1.2 * dec)
    return out


def thunder():
    """Гром: треск в начале и долгий низкий раскат."""
    t = timeline(6.0)
    crack = shape_spectrum(noise(6.0), band(300, 6000)) * envelope(t, 0.005, 0.15)
    rumble = shape_spectrum(noise(6.0), band(25, 180, 3.0))
    swell = envelope(t, 0.4, 1.8) * (1.0 + 0.5 * np.sin(2 * np.pi * 0.9 * t) * np.sin(2 * np.pi * 0.37 * t))
    rumble = rumble / np.max(np.abs(rumble)) * swell
    return 0.7 * crack / np.max(np.abs(crack)) + rumble


def splash():
    t = timeline(0.9)
    wash = shape_spectrum(noise(0.9), band(400, 7000)) * envelope(t, 0.01, 0.18)
    out = wash / np.max(np.abs(wash))
    for _ in range(14):
        at = rng.uniform(0.02, 0.6)
        freq = rng.uniform(500, 1500)
        bt = timeline(0.06)
        blip = np.sin(2 * np.pi * freq * (1 + 3 * bt) * bt) * envelope(bt, 0.002, 0.015)
        place_fast(out, 0.3 * blip, at)
    return out


def coin():
    """Звон монетки: две высокие доли, вторая чуть позже - дзынь."""
    t = timeline(0.6)
    out = np.zeros_like(t)
    for at, freq in ((0.0, 1568.0), (0.07, 2349.0)):
        nt = timeline(0.6 - at)
        tone = np.sin(2 * np.pi * freq * nt) + 0.4 * np.sin(2 * np.pi * freq * 2.76 * nt)
        place_fast(out, tone * envelope(nt, 0.002, 0.12), at)
    return out


# Петли: длина - целое число периодов всего, что в них меняется


def wind(length=8.0):
    t = timeline(length)
    base = shape_spectrum(pink(length), band(120, 2500))
    gust = 0.55 + 0.3 * np.sin(2 * np.pi * t / length) + 0.15 * np.sin(2 * np.pi * 3 * t / length + 1.0)
    whistle = shape_spectrum(noise(length), lambda f: np.exp(-((f - 900) / 120) ** 2))
    whistle *= 0.5 + 0.5 * np.sin(2 * np.pi * 2 * t / length)
    return base / np.max(np.abs(base)) * gust + 0.08 * whistle / np.max(np.abs(whistle))


def chirp(freq_from, freq_to, length):
    t = timeline(length)
    freq = np.linspace(freq_from, freq_to, len(t))
    phase = 2 * np.pi * np.cumsum(freq) / RATE
    return np.sin(phase) * np.sin(np.pi * t / length) ** 2


def birds(length=8.0):
    out = np.zeros(seconds(length))
    for _ in range(9):
        at = rng.uniform(0, length)
        top = rng.uniform(2800, 4800)
        for k in range(rng.integers(2, 5)):
            place_fast(out, chirp(top, top * rng.uniform(0.7, 1.2), rng.uniform(0.06, 0.12)), at + k * 0.13)
    return out


def stream(length=6.0):
    out = shape_spectrum(pink(length), band(300, 5000))
    out = out / np.max(np.abs(out)) * 0.6
    for _ in range(160):
        at = rng.uniform(0, length)
        freq = rng.uniform(350, 1400)
        bt = timeline(0.05)
        blip = np.sin(2 * np.pi * freq * (1 + 2.5 * bt) * bt) * envelope(bt, 0.003, 0.012)
        place_fast(out, rng.uniform(0.1, 0.35) * blip, at)
    return out


def clock(length=4.0):
    """Тиканье часов в доме: раз в полсекунды, тик и так по очереди."""
    out = np.zeros(seconds(length))
    for i in range(int(length * 2)):
        pitch = 1.0 if i % 2 == 0 else 0.85
        tick = knock([(2400 * pitch, 1.0, 1.0), (3900 * pitch, 0.5, 0.6)], 0.05, 0.006, click=0.3)
        place_fast(out, tick, i * 0.5)
    hum = 0.03 * np.sin(2 * np.pi * 100 * timeline(length))
    return out + hum


def drips(length=7.0):
    out = np.zeros(seconds(length))
    for at in [0.4, 1.7, 2.3, 3.9, 4.6, 5.8, 6.5]:
        freq = rng.uniform(900, 1700)
        bt = timeline(0.12)
        drop = np.sin(2 * np.pi * freq * (1 + 4 * bt) * bt) * envelope(bt, 0.001, 0.025)
        place_fast(out, drop, at + rng.uniform(-0.1, 0.1))
    return out


def radio(length=8.0):
    """Радио: мелодия с гармониками и лёгкий треск - широкий спектр, на нём
    хорошо слышно, как стена срезает высокие."""
    t = timeline(length)
    notes = [392, 440, 494, 523, 494, 440, 392, 330, 349, 392, 440, 392, 349, 330, 294, 330]
    step = length / len(notes)
    out = np.zeros_like(t)
    for i, freq in enumerate(notes):
        nt = timeline(step)
        tone = sum(np.sin(2 * np.pi * freq * k * nt) / k for k in range(1, 8))
        place_fast(out, tone * envelope(nt, 0.01, step * 0.6), i * step)
    bass = np.sin(2 * np.pi * 98 * t) * (0.5 + 0.5 * np.sin(2 * np.pi * 4 * t / length) ** 2)
    hiss = shape_spectrum(noise(length), band(3000, 9000))
    return out + 0.4 * bass + 0.05 * hiss / np.max(np.abs(hiss))


def rain(length=8.0):
    """Дождь: ровный шум и много мелких капель."""
    out = shape_spectrum(pink(length), band(500, 9000))
    out = out / np.max(np.abs(out)) * 0.5
    for _ in range(900):
        at = rng.uniform(0, length)
        bt = timeline(0.02)
        drop = shape_spectrum(noise(0.02), band(2000, 10000)) * envelope(bt, 0.0005, 0.003)
        place_fast(out, rng.uniform(0.05, 0.3) * drop / np.max(np.abs(drop)), at)
    return out


def fire(length=6.0):
    """Костёр: глухой рокот пламени и сухие щелчки поленьев."""
    t = timeline(length)
    roar = shape_spectrum(brown(length), band(60, 600))
    roar = roar / np.max(np.abs(roar)) * (0.6 + 0.2 * np.sin(2 * np.pi * 3 * t / length))
    out = 0.5 * roar
    for _ in range(70):
        at = rng.uniform(0, length)
        bt = timeline(0.03)
        snap = shape_spectrum(noise(0.03), band(1500, 8000)) * envelope(bt, 0.0003, rng.uniform(0.002, 0.008))
        place_fast(out, rng.uniform(0.2, 1.0) * snap / np.max(np.abs(snap)), at)
    return out


def hum(length=2.0):
    """Гул пролетающего шара: пила 110 Гц, целое число периодов - петля без щелчка."""
    t = timeline(length)
    out = sum(np.sin(2 * np.pi * 110 * k * t) / k for k in range(1, 12))
    wobble = 1.0 + 0.15 * np.sin(2 * np.pi * 4 * t / length)
    return out * wobble


def pulses(length=1.0):
    """Шумовые щелчки дважды в секунду: по ним уху легче всего найти место
    звука (наушники, конус динамика)."""
    out = np.zeros(seconds(length))
    for at in (0.0, 0.5):
        bt = timeline(0.15)
        burst = shape_spectrum(noise(0.15), band(400, 12000)) * envelope(bt, 0.001, 0.03)
        place_fast(out, burst, at)
    return out


def tone(length=2.0):
    """Ровный тон 440 Гц с гармониками для толпы голосов (у каждого свой pitch)."""
    t = timeline(length)
    out = sum(np.sin(2 * np.pi * 440 * k * t) / (k * k) for k in range(1, 6))
    return out * (0.8 + 0.2 * np.sin(2 * np.pi * 2 * t / length))


def music(length=16.0):
    """Музыка для шины Music: четыре аккорда мягкими пэдами и бас."""
    t = timeline(length)
    chords = [(220, 262, 330), (175, 220, 262), (131, 165, 196), (196, 247, 294)]
    step = length / len(chords)
    out = np.zeros_like(t)
    for i, chord in enumerate(chords):
        nt = timeline(step)
        fade = np.sin(np.pi * nt / step) ** 0.5
        pad = sum(np.sin(2 * np.pi * f * nt) + 0.3 * np.sin(2 * np.pi * 2 * f * nt) for f in chord)
        bass = np.sin(2 * np.pi * chord[0] / 2 * nt)
        place_fast(out, (pad + 0.8 * bass) * fade, i * step)
    return out


SOUNDS = {
    "FootstepGrass1": lambda: footstep_grass(0),
    "FootstepGrass2": lambda: footstep_grass(1),
    "FootstepWood1": lambda: footstep_wood(0),
    "FootstepWood2": lambda: footstep_wood(1),
    "FootstepStone1": lambda: footstep_stone(0),
    "FootstepStone2": lambda: footstep_stone(1),
    "BoxImpact1": lambda: box_impact(0),
    "BoxImpact2": lambda: box_impact(1),
    "Clap": clap,
    "Bell": bell,
    "Thunder": thunder,
    "Splash": splash,
    "Wind": wind,
    "Birds": birds,
    "Stream": stream,
    "Clock": clock,
    "Drips": drips,
    "Radio": radio,
    "Hum": hum,
    "Pulses": pulses,
    "Tone": tone,
    "Music": music,
    "Coin": coin,
    "Rain": rain,
    "Fire": fire,
}

# Шаги - по средней громкости, остальное - по пику.
STEP_LOUDNESS = -14.0


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "examples/showcase/sounds"
    folder.mkdir(parents=True, exist_ok=True)
    for name, make in SOUNDS.items():
        save(folder, name, make(), loudness=STEP_LOUDNESS if name.startswith("Footstep") else None)
        print(name)


if __name__ == "__main__":
    main()
