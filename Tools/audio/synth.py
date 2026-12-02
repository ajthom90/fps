#!/usr/bin/env python3
"""Synthesizes every STORMGLASS placeholder sound from scratch (no samples, no recordings).

    python3 Tools/audio/synth.py [--out Saved/AudioSynth] [--only Carbine] [--reel]

Needs numpy only. Output: 48 kHz mono 16-bit WAVs plus manifest.json, which
Tools/audio/import_audio.py imports into /Game/Audio (the committed .uasset files are the
shipped copies; the WAVs are build products). Every sound uses a fixed seed, so a rerun gives the
same audio.

Naming is the contract with SGAudio (SGAudioSubsystem.cpp): variations of one sound share a name
and end in _01, _02, ...; loops have no number and are flagged in the manifest.

--reel also writes preview_reel.wav, a scripted mix of the sounds at the game's own levels, for
listening without the engine.

How the sounds are built
- One-shots are sums of physical-ish parts: pressure pulses, decaying noise bands, damped modes
  (struck steel), bubble chirps (water). Filters are minimum phase, so nothing rings before an attack.
- Loops are built from noise and LFOs that are periodic over the loop length, so they repeat with
  no seam and no crossfade.
"""

import argparse
import json
import os
import struct
import sys
import wave
import zlib

import numpy as np

SR = 48000


# --------------------------------------------------------------------------- helpers

def rng_for(name):
    return np.random.default_rng(zlib.crc32(name.encode()))


def secs(n):
    return np.arange(n) / SR


def n_of(seconds):
    return int(round(seconds * SR))


def lp(fc, order=2):
    return lambda f: 1.0 / np.sqrt(1.0 + (f / fc) ** (2 * order))


def hp(fc, order=2):
    return lambda f: (f / fc) ** order / np.sqrt(1.0 + (f / fc) ** (2 * order))


def bp(lo, hi, order=2):
    return lambda f: hp(lo, order)(f) * lp(hi, order)(f)


def peak(fc, q, gain_db):
    """Resonant bump (or dip) around fc."""
    g = 10 ** (gain_db / 20.0) - 1.0
    return lambda f: 1.0 + g / (1.0 + (q * (f / fc - fc / np.maximum(f, 1e-3))) ** 2)


def tilt(db_per_octave, ref=1000.0):
    return lambda f: (np.maximum(f, 20.0) / ref) ** (db_per_octave / 6.0206)


def chain(*fns):
    def mag(f):
        out = np.ones_like(f)
        for fn in fns:
            out = out * fn(f)
        return out
    return mag


def filt(x, mag_fn, tail=0.3):
    """Causal (minimum-phase) filter with the given magnitude response."""
    n = len(x)
    size = 1 << int(np.ceil(np.log2(n + n_of(tail))))
    f = np.abs(np.fft.fftfreq(size, 1.0 / SR))
    mag = np.maximum(mag_fn(f), 1e-5)
    # Minimum phase from magnitude via the real cepstrum.
    cep = np.fft.ifft(np.log(mag)).real
    fold = np.zeros(size)
    fold[0] = cep[0]
    fold[1:size // 2] = 2 * cep[1:size // 2]
    fold[size // 2] = cep[size // 2]
    h = np.exp(np.fft.fft(fold))
    return np.fft.ifft(np.fft.fft(x, size) * h).real[:n]


def pfilt(x, mag_fn):
    """Zero-phase circular filter: keeps a periodic signal periodic."""
    f = np.fft.rfftfreq(len(x), 1.0 / SR)
    return np.fft.irfft(np.fft.rfft(x) * mag_fn(f), len(x))


def pnoise(n, rng, mag_fn):
    """Noise that is periodic over n samples, with the given spectrum, RMS 1."""
    f = np.fft.rfftfreq(n, 1.0 / SR)
    spec = mag_fn(f) * np.exp(2j * np.pi * rng.random(len(f)))
    spec[0] = 0
    x = np.fft.irfft(spec, n)
    return x / np.sqrt(np.mean(x * x))


def plfo(n, rng, max_cycles, power=1.0, min_cycles=1):
    """Slow random curve in 0..1, periodic over n samples."""
    t = np.arange(n) / n
    x = np.zeros(n)
    for k in range(min_cycles, max_cycles + 1):
        x += np.sin(2 * np.pi * (k * t + rng.random())) / k ** power
    x -= x.min()
    return x / x.max()


def pconv(impulses, kernel):
    """Circular convolution: scatters a kernel over a loop, wrapping at the seam."""
    n = len(impulses)
    return np.fft.irfft(np.fft.rfft(impulses) * np.fft.rfft(kernel, n), n)


def decay(n, tau):
    return np.exp(-secs(n) / tau)


def hump(n, rise, fall):
    """Smooth attack then exponential decay, peak 1."""
    t = secs(n)
    env = (1 - np.exp(-t / (rise / 3.0))) * np.exp(-np.maximum(t - rise, 0) / fall)
    return env / env.max()


def modes(n, freqs, taus, amps, rng):
    """Struck-object ring: a sum of damped sine partials."""
    t = secs(n)
    out = np.zeros(n)
    for f, tau, a in zip(freqs, taus, amps):
        out += a * np.exp(-t / tau) * np.sin(2 * np.pi * f * t + rng.random() * 2 * np.pi)
    return out


def sweep(n, f0, f1, tau):
    """Sine whose pitch glides from f0 to f1 with time constant tau."""
    t = secs(n)
    f = f1 + (f0 - f1) * np.exp(-t / tau)
    return np.sin(2 * np.pi * np.cumsum(f) / SR)


def bubble(rng, f_lo, f_hi):
    """One air bubble: a short sine that rises in pitch as it rings down."""
    f0 = np.exp(rng.uniform(np.log(f_lo), np.log(f_hi)))
    tau = rng.uniform(0.006, 0.022) * (900.0 / f0) ** 0.4
    n = n_of(tau * 6)
    t = secs(n)
    f = f0 * (1 + 0.35 * t / (tau * 6))
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / tau) * (1 - np.exp(-t / 0.0006))


def add(dst, src, at, gain=1.0):
    """Mix src into dst starting at sample `at`, clipped to dst."""
    at = int(at)
    if at >= len(dst) or at + len(src) <= 0:
        return
    s0 = max(0, -at)
    count = min(len(src) - s0, len(dst) - max(at, 0))
    dst[max(at, 0):max(at, 0) + count] += gain * src[s0:s0 + count]


def add_wrap(dst, src, at, gain=1.0):
    idx = (int(at) + np.arange(len(src))) % len(dst)
    np.add.at(dst, idx, gain * src)


def fade(x, fade_in=0.0, fade_out=0.02):
    x = x.copy()
    a, b = n_of(fade_in), n_of(fade_out)
    if a:
        x[:a] *= np.linspace(0, 1, a) ** 2
    if b:
        x[-b:] *= np.linspace(1, 0, b) ** 2
    return x


def drive(x, amount):
    """Soft saturation, like an overloaded mic or ear."""
    return np.tanh(x * amount) / np.tanh(amount)


def norm(x, peak_level):
    return x * (peak_level / np.max(np.abs(x)))


def norm_rms(x, rms, ceiling=0.95, knee=0.6):
    """Sets the level of a bed by RMS; rare peaks above the knee are rounded off under the ceiling."""
    x = x - np.mean(x)
    x = x * (rms / np.sqrt(np.mean(x * x)))
    over = np.abs(x) > knee
    span = ceiling - knee
    x[over] = np.sign(x[over]) * (knee + span * np.tanh((np.abs(x[over]) - knee) / span))
    return x


# --------------------------------------------------------------------------- weapon

def gunshot_dry(rng, n=n_of(0.42)):
    """Close rifle shot: muzzle blast, crack, bark and body driven into saturation, over a low thump."""
    x = np.zeros(n)
    # Muzzle blast: Friedlander pressure pulse, then its ground bounce a couple of ms later.
    t = secs(n_of(0.02))
    T = rng.uniform(0.00030, 0.00042)
    blast = (1 - t / T) * np.exp(-t / T)
    add(x, blast, 0, 1.0)
    add(x, filt(blast, lp(5500), 0.01), n_of(rng.uniform(0.0016, 0.0026)), -0.45)
    # Crack: a few ms of hard high noise.
    k = n_of(0.05)
    crack = filt(rng.standard_normal(k) * decay(k, rng.uniform(0.0025, 0.004)), hp(1500), 0.01)
    add(x, crack, 0, 0.9 / np.max(np.abs(crack)))
    # Bark: the 1-3 kHz punch that makes a rifle sound like a rifle and not a drum.
    bark = filt(rng.standard_normal(k) * decay(k, rng.uniform(0.009, 0.013)), bp(900, 3400), 0.01)
    add(x, bark, 0, 0.8 / np.max(np.abs(bark)))
    # Body: the gas expanding, mid band, tens of ms.
    body_n = n_of(0.25)
    body = filt(rng.standard_normal(body_n) * decay(body_n, rng.uniform(0.022, 0.032)),
                chain(bp(170, 3600), peak(rng.uniform(600, 850), 1.5, 5)))
    add(x, body, 0, 0.6 / np.max(np.abs(body)))
    x = drive(x, 2.4)
    # Thump: the chest-felt low end, added after the saturation so it does not swallow the crack.
    thump = sweep(body_n, rng.uniform(140, 170), rng.uniform(46, 58), 0.03) * decay(body_n, 0.042)
    add(x, thump, 0, 0.45)
    sub = filt(rng.standard_normal(n) * decay(n, 0.06), lp(240))
    add(x, sub, 0, 0.2 / np.max(np.abs(sub)))
    return fade(drive(x, 1.3), 0, 0.04)


def carbine_close(rng):
    return norm(gunshot_dry(rng), 0.97)


def carbine_mech(rng):
    """Bolt carrier going back and forward, and the buffer spring: only heard up close."""
    n = n_of(0.2)
    x = np.zeros(n)
    for at, gain in ((rng.uniform(0.010, 0.014), 0.8), (rng.uniform(0.044, 0.054), 1.0)):
        k = n_of(0.06)
        f = np.array([1900, 3100, 4700, 6800]) * rng.uniform(0.94, 1.06, 4)
        clack = modes(k, f, [0.006, 0.005, 0.004, 0.003], [1, 0.8, 0.6, 0.4], rng)
        clack += 1.5 * filt(rng.standard_normal(k) * decay(k, 0.0015), hp(3000), 0.01)
        add(x, clack, n_of(at), gain)
    spring = sweep(n, 470, 400, 0.05) * decay(n, 0.05) * (1 + 0.5 * np.sin(2 * np.pi * 61 * secs(n)))
    add(x, spring, n_of(0.012), 0.25)
    return norm(fade(x), 0.6)


def carbine_tail_outdoor(rng):
    """Open-air tail: the report rolling away, with slaps off distant walls."""
    n = n_of(2.4)
    noise = rng.standard_normal(n)
    x = (1.0 * filt(noise, bp(60, 400)) * decay(n, 0.55) / 0.12
         + 0.7 * filt(noise, bp(400, 2000)) * decay(n, 0.32) / 0.2
         + 0.25 * filt(noise, bp(2000, 7000)) * decay(n, 0.12) / 0.3)
    x *= 1 - np.exp(-secs(n) / 0.012)
    x *= 1 + 0.3 * (plfo(n, rng, 14, 0.7, 2) - 0.5)
    x = x / np.max(np.abs(x)) * 0.6
    shot = gunshot_dry(rng)
    for base, gain, cutoff in ((0.09, 0.5, 3000), (0.16, 0.36, 2000), (0.27, 0.26, 1400), (0.41, 0.16, 900)):
        add(x, filt(shot, lp(cutoff)), n_of(base * rng.uniform(0.8, 1.2)), gain)
    return norm(fade(x, 0, 0.5), 0.8)


def carbine_tail_indoor(rng):
    """Room tail: a dense cluster of early reflections, then a short boomy reverb."""
    n = n_of(1.1)
    x = np.zeros(n)
    shot = filt(gunshot_dry(rng)[:n_of(0.05)], lp(5000), 0.02)
    for i in range(14):
        at = rng.uniform(0.004, 0.06)
        add(x, shot, n_of(at), (0.7 - 0.5 * at / 0.06) * rng.choice([-1, 1]))
    late = filt(rng.standard_normal(n),
                chain(bp(150, 6000), peak(110, 8, 6), peak(172, 8, 5), peak(243, 8, 4), tilt(-2)))
    late *= decay(n, rng.uniform(0.14, 0.19)) * (1 - np.exp(-secs(n) / 0.01))
    x += late / np.max(np.abs(late)) * 0.9
    return norm(fade(x, 0, 0.2), 0.9)


def carbine_distant(rng):
    """The same shot from far away: air has eaten the highs and the terrain smears it."""
    n = n_of(2.2)
    x = np.zeros(n)
    shot = filt(gunshot_dry(rng), lp(750))
    add(x, shot, 0, 1.0)
    scatter_n = n_of(0.3)
    scatter = filt(rng.standard_normal(scatter_n) * decay(scatter_n, 0.045), lp(1500))
    smear = np.convolve(shot, scatter)[:n]
    add(x, smear, 0, 0.9 * np.max(np.abs(shot)) / np.max(np.abs(smear)))
    rumble = filt(rng.standard_normal(n), bp(40, 350)) * hump(n, 0.06, 0.5)
    add(x, rumble, 0, 0.5 * np.max(np.abs(shot)) / np.max(np.abs(rumble)))
    add(x, filt(shot, lp(400)), n_of(rng.uniform(0.28, 0.42)), 0.45)
    return norm(fade(x, 0, 0.5), 0.9)


def bullet_crack(rng):
    """Supersonic bullet passing close: an N-wave snap and its ground bounce."""
    n = n_of(0.14)
    x = np.zeros(n)
    k = int(rng.integers(9, 15))
    nwave = np.concatenate([np.linspace(1, -1, k), np.zeros(4)])
    add(x, nwave, 2, 1.0)
    add(x, filt(np.concatenate([nwave, np.zeros(200)]), lp(7000), 0.01), n_of(rng.uniform(0.0012, 0.0035)), -0.5)
    hiss = filt(rng.standard_normal(n) * decay(n, 0.009), hp(3000), 0.01)
    add(x, hiss, 0, 0.18 / np.max(np.abs(hiss)))
    flutter = filt(rng.standard_normal(n) * decay(n, 0.03), bp(900, 5000), 0.01)
    add(x, flutter, n_of(0.004), 0.1 / np.max(np.abs(flutter)))
    return norm(fade(x), 0.95)


def reload_mag_out(rng):
    n = n_of(0.32)
    x = np.zeros(n)
    k = n_of(0.05)
    click = modes(k, np.array([2600, 3900, 5200]) * rng.uniform(0.95, 1.05, 3), [0.006, 0.005, 0.004], [1, 0.7, 0.5], rng)
    add(x, click, n_of(0.005), 0.8)
    scrape = filt(rng.standard_normal(n_of(0.16)), bp(1000, 4200)) * hump(n_of(0.16), 0.05, 0.04)
    scrape *= 0.6 + 0.4 * np.abs(filt(rng.standard_normal(len(scrape)), lp(180)))
    add(x, scrape, n_of(0.03), 0.3 / np.max(np.abs(scrape)))
    thock = modes(n_of(0.12), [340, 890, 1450], [0.03, 0.02, 0.012], [1, 0.6, 0.3], rng)
    add(x, thock, n_of(0.17), 0.5)
    return norm(fade(x), 0.55)


def reload_mag_in(rng):
    n = n_of(0.34)
    x = np.zeros(n)
    scrape = filt(rng.standard_normal(n_of(0.14)), bp(900, 3800)) * hump(n_of(0.14), 0.08, 0.02)
    add(x, scrape, 0, 0.25 / np.max(np.abs(scrape)))
    k = n_of(0.15)
    clack = modes(k, np.array([620, 1400, 3100, 4600]) * rng.uniform(0.95, 1.05, 4), [0.028, 0.018, 0.009, 0.006], [1, 0.9, 0.7, 0.4], rng)
    clack += 1.2 * filt(rng.standard_normal(k) * decay(k, 0.002), hp(2500), 0.01)
    add(x, clack, n_of(0.13), 1.0)
    return norm(fade(x), 0.7)


def reload_bolt(rng):
    n = n_of(0.4)
    x = np.zeros(n)
    k = n_of(0.2)
    shing = modes(k, rng.uniform(2200, 7200, 6), rng.uniform(0.02, 0.05, 6), rng.uniform(0.3, 1, 6), rng)
    shing *= 1 - np.exp(-secs(k) / 0.002)
    add(x, shing, 0, 0.35 / np.max(np.abs(shing)))
    clack = modes(k, np.array([450, 1200, 2700, 5200]) * rng.uniform(0.95, 1.05, 4), [0.03, 0.022, 0.015, 0.008], [1, 0.9, 0.8, 0.5], rng)
    clack += 1.5 * filt(rng.standard_normal(k) * decay(k, 0.002), hp(2000), 0.01)
    add(x, clack, n_of(rng.uniform(0.04, 0.05)), 1.0)
    return norm(fade(x), 0.8)


# --------------------------------------------------------------------------- impacts

def impact_concrete(rng):
    n = n_of(0.5)
    x = np.zeros(n)
    crack = filt(rng.standard_normal(n_of(0.03)) * decay(n_of(0.03), 0.003), hp(1200), 0.01)
    add(x, crack, 0, 1.0 / np.max(np.abs(crack)))
    add(x, modes(n_of(0.06), rng.uniform(800, 2800, 3), [0.008] * 3, [1, 0.8, 0.6], rng), 0, 0.5)
    debris = filt(rng.standard_normal(n) * decay(n, 0.045), bp(1500, 9000))
    add(x, debris, 0, 0.4 / np.max(np.abs(debris)))
    grain = filt(np.concatenate([[1.0], np.zeros(n_of(0.01))]), bp(2000, 6500), 0.005)
    for _ in range(30):
        at = rng.uniform(0.05, 0.38)
        add(x, grain, n_of(at), rng.uniform(0.1, 1.0) * 1.6 * (1 - at / 0.4))
    return norm(fade(x), 0.85)


def impact_steel(rng, ricochet):
    n = n_of(0.8)
    x = np.zeros(n)
    click = filt(rng.standard_normal(n_of(0.02)) * decay(n_of(0.02), 0.0015), hp(2500), 0.01)
    add(x, click, 0, 1.0 / np.max(np.abs(click)))
    ring = modes(n, np.sort(rng.uniform(900, 9000, 9)), rng.uniform(0.07, 0.33, 9), rng.uniform(0.2, 1.0, 9), rng)
    add(x, ring, 0, 0.55 / np.max(np.abs(ring)))
    if ricochet:
        t = secs(n)
        f = 1800 + (rng.uniform(4200, 5200) - 1800) * np.exp(-t / 0.16) + 60 * np.sin(2 * np.pi * 31 * t)
        whine = np.sin(2 * np.pi * np.cumsum(f) / SR) * hump(n, 0.01, 0.16)
        add(x, whine, n_of(0.004), 0.3)
    return norm(fade(x, 0, 0.1), 0.85)


def impact_water(rng):
    n = n_of(0.65)
    x = np.zeros(n)
    plop = sweep(n_of(0.2), rng.uniform(220, 300), rng.uniform(600, 800), 0.03) * decay(n_of(0.2), 0.04)
    add(x, plop, 0, 0.8)
    splash = filt(rng.standard_normal(n), bp(1000, 8000)) * hump(n, 0.006, 0.12)
    add(x, splash, 0, 0.7 / np.max(np.abs(splash)))
    for _ in range(22):
        add(x, bubble(rng, 500, 3500), n_of(rng.exponential(0.09)), rng.uniform(0.05, 0.35))
    return norm(fade(x, 0, 0.1), 0.8)


# --------------------------------------------------------------------------- footsteps

def boot_strike(rng, weight):
    """Rubber-soled boot on something hard: low thud and a small click."""
    k = n_of(0.14)
    # Kept out of the sub-bass: a step has to read on phone and TV speakers, and say what it landed on.
    thud = filt(rng.standard_normal(k) * decay(k, 0.018), bp(70, rng.uniform(380, 520)))
    thud = thud / np.max(np.abs(thud)) + 0.25 * sweep(k, rng.uniform(130, 160), rng.uniform(85, 100), 0.02) * decay(k, 0.022)
    click = filt(rng.standard_normal(k) * decay(k, 0.004), bp(1500, 5000), 0.01)
    return weight * (thud + 0.6 * click / np.max(np.abs(click)))


def step_concrete(rng):
    n = n_of(0.34)
    x = np.zeros(n)
    add(x, boot_strike(rng, 1.0), 0)
    toe = n_of(rng.uniform(0.07, 0.11))
    add(x, boot_strike(rng, 0.45), toe)
    # Grit under the sole: crackly high noise between heel and toe.
    k = n_of(0.16)
    crackle = np.abs(filt(rng.standard_normal(k), lp(900), 0.01)) ** 2
    scuff = fade(filt(rng.standard_normal(k), bp(2000, 8000), 0.01) * hump(k, 0.02, 0.05) * crackle / crackle.max(), 0, 0.04)
    add(x, scuff, n_of(0.01), rng.uniform(0.5, 0.8) / np.max(np.abs(scuff)))
    return norm(fade(x), 0.8)


def step_steel(rng):
    n = n_of(0.5)
    x = np.zeros(n)
    add(x, boot_strike(rng, 0.45), 0)
    toe = n_of(rng.uniform(0.07, 0.11))
    add(x, boot_strike(rng, 0.2), toe)
    # The plate itself: inharmonic partials that ring on.
    f0 = rng.uniform(140, 195)
    ratios = np.array([1, 2.3, 3.9, 5.6, 8.1, 10.9, 14.2]) * rng.uniform(0.96, 1.04, 7)
    taus = np.array([0.11, 0.095, 0.08, 0.065, 0.05, 0.04, 0.03]) * rng.uniform(0.8, 1.2)
    amps = rng.uniform(0.5, 1.0, 7) / np.arange(1, 8) ** 0.7
    ring = modes(n, f0 * ratios, taus, amps, rng)
    add(x, ring, 0, 0.6 / np.max(np.abs(ring)))
    add(x, ring, toe, 0.25 / np.max(np.abs(ring)))
    k = n_of(0.2)
    clank = filt(rng.standard_normal(k) * decay(k, 0.03), bp(300, 3000))
    add(x, clank, 0, 0.5 / np.max(np.abs(clank)))
    # Grating rattling in its frame.
    for at, gain in ((0.018, 0.45), (toe / SR + 0.015, 0.3)):
        k = n_of(0.1)
        rattle = modes(k, rng.uniform(2000, 5200, 4), rng.uniform(0.012, 0.03, 4), rng.uniform(0.4, 1, 4), rng)
        add(x, rattle, n_of(at), gain / np.max(np.abs(rattle)))
    return norm(fade(x, 0, 0.1), 0.8)


def step_water(rng):
    """Ankle-deep splash."""
    n = n_of(0.55)
    x = np.zeros(n)
    add(x, boot_strike(rng, 0.4), 0)
    splash = filt(rng.standard_normal(n), bp(700, 7000)) * hump(n, 0.008, rng.uniform(0.09, 0.14))
    add(x, splash, 0, 0.8 / np.max(np.abs(splash)))
    for _ in range(26):
        add(x, bubble(rng, 500, 3500), n_of(0.01 + rng.exponential(0.07)), rng.uniform(0.05, 0.4))
    return norm(fade(x, 0, 0.1), 0.85)


def step_wade(rng):
    """Waist-deep: a slow, heavy slosh as the leg pushes through."""
    n = n_of(0.8)
    x = np.zeros(n)
    slosh = filt(rng.standard_normal(n), chain(bp(250, 3500), tilt(-3))) * hump(n, rng.uniform(0.1, 0.14), 0.22)
    add(x, slosh, 0, 0.8 / np.max(np.abs(slosh)))
    low = filt(rng.standard_normal(n), bp(60, 300)) * hump(n, 0.08, 0.2)
    add(x, low, 0, 0.5 / np.max(np.abs(low)))
    for _ in range(48):
        add(x, bubble(rng, 300, 2200), n_of(rng.uniform(0.03, 0.6)), rng.uniform(0.05, 0.4))
    return norm(fade(x, 0.005, 0.15), 0.9)


def land(rng, surface):
    """Both feet coming down from a jump or drop, plus kit shifting."""
    n = n_of(0.8)
    x = np.zeros(n)
    gap = n_of(rng.uniform(0.018, 0.035))
    k = n_of(0.25)
    for at in (0, gap):
        thud = filt(rng.standard_normal(k) * decay(k, 0.035), bp(60, 320))
        add(x, 0.7 * thud / np.max(np.abs(thud)) + 0.3 * sweep(k, 120, 70, 0.03) * decay(k, 0.04), at)
    gear = filt(rng.standard_normal(n), bp(300, 2500)) * hump(n, 0.04, 0.09)
    add(x, gear, n_of(0.01), 0.18 / np.max(np.abs(gear)))
    extra = {"concrete": step_concrete, "steel": step_steel, "water": step_water}[surface](rng)
    add(x, extra, 0, 1.0)
    add(x, extra, gap, 0.8)
    return norm(fade(x, 0, 0.1), 0.92)


# --------------------------------------------------------------------------- ambience loops

def amb_wind(rng):
    n = n_of(16)
    x = pnoise(n, rng, chain(tilt(-3), lp(700))) * (0.55 + 0.45 * plfo(n, rng, 7))
    for fc in (220, 340, 520, 800):
        # Gusts howling through structure: narrow bands that swell on their own schedule.
        howl = pnoise(n, rng, peak(fc, 9, 40))
        x += 0.22 * howl * plfo(n, rng, 9, 0.8) ** 2.5
    x += 0.07 * pnoise(n, rng, bp(2000, 6000)) * plfo(n, rng, 11) ** 3
    return norm_rms(x, 0.16)


def amb_rain(rng):
    n = n_of(10)
    x = 0.6 * pnoise(n, rng, chain(hp(500), lp(9000), peak(5000, 0.8, 6))) * (0.9 + 0.1 * plfo(n, rng, 6))
    # Fine patter: thousands of tiny ticks.
    ticks = np.zeros(n)
    idx = rng.integers(0, n, 9000)
    np.add.at(ticks, idx, np.minimum(rng.pareto(2.5, 9000), 6.0) + 0.2)
    patter = pfilt(ticks, bp(1500, 8000))
    x += 0.5 * patter / np.sqrt(np.mean(patter * patter))
    # Nearer drops on wet ground: little pitched plips.
    near = np.zeros(n)
    for _ in range(9):
        drops = np.zeros(n)
        np.add.at(drops, rng.integers(0, n, 60), rng.uniform(0.2, 1.0, 60))
        f0 = rng.uniform(700, 2600)
        near += pconv(drops, sweep(n_of(0.04), f0, f0 * rng.uniform(1.6, 2.4), 0.01) * decay(n_of(0.04), rng.uniform(0.003, 0.008)))
    x += 0.35 * near / np.sqrt(np.mean(near * near))
    return norm_rms(x, 0.14)


def amb_rain_roof(rng):
    """Rain heard from indoors: drumming on a steel roof, the hiss mostly gone."""
    n = n_of(9)
    hits = np.zeros(n)
    idx = rng.integers(0, n, 5000)
    np.add.at(hits, idx, np.minimum(rng.pareto(2.5, 5000), 6.0) + 0.2)
    k = n_of(0.15)
    kernel = modes(k, [230, 410, 660, 980], [0.03, 0.025, 0.018, 0.012], [1, 0.8, 0.5, 0.3], rng)
    kernel += 0.5 * np.concatenate([[1.0], np.zeros(k - 1)])
    drum = pfilt(pconv(hits, kernel), lp(2500))
    x = drum / np.sqrt(np.mean(drum * drum)) + 0.5 * pnoise(n, rng, chain(bp(80, 900), tilt(-3)))
    return norm_rms(x, 0.14)


def swell_envelope(n, rng, starts):
    """Waves arriving: quick rise, slow fall, wrapping around the loop."""
    env = np.zeros(n)
    for start, length, height in starts:
        k = n_of(length)
        ph = np.arange(k) / k
        shape = ph ** 1.5 * np.exp(-5.0 * ph)
        add_wrap(env, shape / shape.max(), n_of(start), height)
    return env


def amb_sea(rng):
    n = n_of(18)
    env = swell_envelope(n, rng, ((1.0, 9.0, 1.0), (7.5, 8.0, 0.7), (12.5, 9.5, 0.9)))
    late = np.roll(env, n_of(0.9))
    x = pnoise(n, rng, chain(lp(180), tilt(-3))) * (0.5 + 0.5 * env)
    x += 0.9 * pnoise(n, rng, chain(bp(300, 2500), tilt(-3))) * (0.15 + env ** 1.5)
    x += 0.35 * pnoise(n, rng, bp(2500, 9000)) * (0.05 + late ** 2)
    return norm_rms(x, 0.15)


def amb_water_lap(rng):
    """Still water in a concrete channel: small laps and the odd drip."""
    n = n_of(11)
    x = 0.5 * pnoise(n, rng, chain(bp(200, 1800), tilt(-3))) * (0.3 + 0.7 * plfo(n, rng, 9))
    bubbles = np.zeros(n)
    for _ in range(150):
        add_wrap(bubbles, bubble(rng, 400, 2500), rng.integers(0, n), rng.uniform(0.1, 1.0) ** 2)
    x += 0.9 * bubbles / np.sqrt(np.mean(bubbles * bubbles))
    return norm_rms(x, 0.09)


def amb_water_surge(rng):
    """The Surge: tons of water forced through the channel."""
    n = n_of(8)
    x = pnoise(n, rng, chain(tilt(-3), bp(50, 6000), peak(300, 0.7, 6))) * (0.8 + 0.2 * plfo(n, rng, 40, 0.5, 4))
    x += 0.35 * pnoise(n, rng, bp(2500, 9000)) * (0.6 + 0.4 * plfo(n, rng, 30, 0.5, 3))
    bubbles = np.zeros(n)
    for _ in range(700):
        add_wrap(bubbles, bubble(rng, 250, 2600), rng.integers(0, n), rng.uniform(0.1, 1.0))
    x += 0.5 * bubbles / np.sqrt(np.mean(bubbles * bubbles))
    return norm_rms(x, 0.2)


def amb_turbine(rng):
    """Turbine drums at speed: mains-like hum, blade whine and flow noise. The game pitches it for spin-up."""
    n = n_of(6)
    t = secs(n)
    x = np.zeros(n)
    for k in range(1, 15):
        a = 1.0 / k ** 0.7
        x += a * np.sin(2 * np.pi * (50.0 * k * t + rng.random()))
        # A second rotor a hair off speed makes the hum beat slowly (whole cycles per loop).
        x += 0.5 * a * np.sin(2 * np.pi * ((50.0 * k + rng.integers(1, 4) / 6.0) * t + rng.random()))
    whine = np.sin(2 * np.pi * 650 * t) + 0.5 * np.sin(2 * np.pi * 1300 * t + 1.0)
    x += 0.25 * whine * (1 + 0.4 * np.sin(2 * np.pi * 6.5 * t))
    x = x / np.sqrt(np.mean(x * x))
    x += 0.5 * pnoise(n, rng, chain(bp(80, 1200), tilt(-3)))
    return norm_rms(x, 0.16)


def amb_mover(rng):
    """Heavy door or bridge drive: motor, gear whine, rumble and chain clanks."""
    n = n_of(4)
    t = secs(n)
    motor = sum(np.sin(2 * np.pi * (87.5 * k * t + rng.random())) / k for k in range(1, 12))
    x = pfilt(motor, lp(1200)) / 1.5
    x += 0.15 * np.sin(2 * np.pi * 712.5 * t) * (1 + 0.5 * np.sin(2 * np.pi * 8.75 * t))
    x += 0.6 * pnoise(n, rng, chain(lp(300), tilt(-3)))
    clanks = np.zeros(n)
    for i in range(16):
        clanks[(i * n // 16 + rng.integers(0, 400)) % n] = rng.uniform(0.5, 1.0)
    k = n_of(0.12)
    kernel = modes(k, rng.uniform(800, 3200, 5), rng.uniform(0.012, 0.03, 5), rng.uniform(0.4, 1, 5), rng)
    x += 0.5 * pconv(clanks, kernel)
    return norm_rms(x, 0.17)


def mover_stop(rng):
    """Tons of steel seating in its frame."""
    n = n_of(1.0)
    x = np.zeros(n)
    add(x, sweep(n, 75, 48, 0.05) * decay(n, 0.12), 0, 1.0)
    thud = filt(rng.standard_normal(n) * decay(n, 0.06), lp(400))
    add(x, thud, 0, 0.9 / np.max(np.abs(thud)))
    f = np.array([210, 380, 640, 1100, 1900]) * rng.uniform(0.92, 1.08, 5)
    add(x, modes(n, f, [0.3, 0.24, 0.17, 0.11, 0.08], [1, 0.8, 0.6, 0.4, 0.25], rng), 0, 0.35)
    k = n_of(0.1)
    for at in (0.05, 0.11, 0.2):
        rattle = modes(k, rng.uniform(1500, 4500, 4), rng.uniform(0.01, 0.03, 4), rng.uniform(0.4, 1, 4), rng)
        add(x, rattle, n_of(at * rng.uniform(0.8, 1.2)), 0.12)
    return norm(fade(drive(x, 1.5), 0.002, 0.2), 0.95)


def station_chain(rng):
    """A hand chain hauled over a sprocket: links clinking through the guide, a pawl clicking on
    the ratchet, and the chain's loose fall rattling. Two pulls a second; the loop holds four."""
    n = n_of(2)
    x = np.zeros(n)
    k = n_of(0.08)
    for pull in range(4):
        start = pull * n // 4
        # Each arm's length of chain: a run of link clinks that slows as the pull ends.
        at = 0.0
        while at < 0.36:
            link = modes(k, rng.uniform(2200, 6500, 5), rng.uniform(0.004, 0.015, 5), rng.uniform(0.4, 1, 5), rng)
            add_wrap(x, link, start + n_of(at), rng.uniform(0.45, 0.8))
            at += rng.uniform(0.022, 0.034) * (1 + 1.5 * at)
        # The pawl drops into the ratchet as the pull ends.
        pawl = modes(n_of(0.15), np.array([900, 1700, 2900]) * rng.uniform(0.95, 1.05, 3), [0.03, 0.02, 0.012], [1, 0.7, 0.5], rng)
        add_wrap(x, pawl, start + n_of(0.4), 0.9)
    x += 0.35 * pnoise(n, rng, chain(bp(1500, 7000), tilt(-2))) * (0.5 + 0.5 * np.abs(np.sin(2 * np.pi * 2 * secs(n))))
    # The sprocket's shaft groans under the door's weight.
    x += 0.25 * pfilt(sum(np.sin(2 * np.pi * (62 * j * secs(n) + rng.random())) / j for j in range(1, 6)), lp(500)) * np.max(np.abs(x))
    return norm_rms(x, 0.15)


def siren_loop(rng):
    """Two-rotor mechanical siren at full speed (a minor third apart). The game spins it up and
    down by pitching this loop, which is what a real rotor does."""
    n = n_of(4)
    t = secs(n)
    x = np.zeros(n)
    for f, gain in ((465.0, 0.55), (558.0, 0.45)):
        for k in range(1, 13):
            x += gain / k ** 1.1 * np.sin(2 * np.pi * (f * k * t + rng.random()))
    x = pfilt(x, chain(bp(380, 3200), peak(900, 1.2, 5)))
    x *= 1 + 0.15 * np.sin(2 * np.pi * 0.5 * t)
    x = x / np.sqrt(np.mean(x * x)) + 0.06 * pnoise(n, rng, bp(500, 4000))
    return norm_rms(x, 0.22)


def thunder(rng):
    """Distant thunder: a run of low claps that merge into a long rumble."""
    n = n_of(rng.uniform(7.0, 9.0))
    x = np.zeros(n)
    for _ in range(int(rng.integers(5, 10))):
        k = n_of(rng.uniform(1.5, 4.0))
        clap = filt(rng.standard_normal(k) * hump(k, rng.uniform(0.02, 0.15), rng.uniform(0.2, 0.9)),
                    chain(lp(rng.uniform(250, 700)), tilt(-1.5)))
        add(x, clap / np.max(np.abs(clap)), n_of(rng.uniform(0, 2.6)), rng.uniform(0.3, 1.0))
    sub = filt(rng.standard_normal(n), bp(25, 90)) * hump(n, 0.6, n / SR / 3.5)
    x += 0.6 * sub / np.max(np.abs(sub))
    x *= 1 + 0.4 * (plfo(n, rng, 20, 0.7, 2) - 0.5)
    return norm(fade(filt(x, lp(900)), 0.15, 2.0), 0.85)


# --------------------------------------------------------------------------- catalogue

# (name, generator, variations, folder). Variations 0 = a loop (one file, no number).
SOUNDS = [
    ("Carbine_Close", carbine_close, 4, "Weapons"),
    ("Carbine_Mech", carbine_mech, 3, "Weapons"),
    ("Carbine_TailOutdoor", carbine_tail_outdoor, 3, "Weapons"),
    ("Carbine_TailIndoor", carbine_tail_indoor, 3, "Weapons"),
    ("Carbine_Distant", carbine_distant, 3, "Weapons"),
    ("Bullet_Crack", bullet_crack, 4, "Weapons"),
    ("Reload_MagOut", reload_mag_out, 2, "Weapons"),
    ("Reload_MagIn", reload_mag_in, 2, "Weapons"),
    ("Reload_Bolt", reload_bolt, 2, "Weapons"),
    ("Impact_Concrete", impact_concrete, 4, "Impacts"),
    ("Impact_Steel", None, 4, "Impacts"),
    ("Impact_Water", impact_water, 3, "Impacts"),
    ("Step_Concrete", step_concrete, 6, "Footsteps"),
    ("Step_Steel", step_steel, 6, "Footsteps"),
    ("Step_Water", step_water, 5, "Footsteps"),
    ("Step_Wade", step_wade, 4, "Footsteps"),
    ("Land_Concrete", lambda r: land(r, "concrete"), 2, "Footsteps"),
    ("Land_Steel", lambda r: land(r, "steel"), 2, "Footsteps"),
    ("Land_Water", lambda r: land(r, "water"), 2, "Footsteps"),
    ("Amb_Wind", amb_wind, 0, "Ambience"),
    ("Amb_Rain", amb_rain, 0, "Ambience"),
    ("Amb_RainRoof", amb_rain_roof, 0, "Ambience"),
    ("Amb_Sea", amb_sea, 0, "Ambience"),
    ("Amb_WaterLap", amb_water_lap, 0, "Ambience"),
    ("Amb_WaterSurge", amb_water_surge, 0, "Ambience"),
    ("Amb_Turbine", amb_turbine, 0, "Ambience"),
    ("Thunder", thunder, 3, "Ambience"),
    ("Siren_Loop", siren_loop, 0, "Shift"),
    ("Mover_Loop", amb_mover, 0, "Shift"),
    ("Mover_Stop", mover_stop, 2, "Shift"),
    ("Station_Chain", station_chain, 0, "Station"),
]


def generate(only=None):
    """Yields (file name, folder, is loop, samples)."""
    for name, fn, count, folder in SOUNDS:
        if only and only.lower() not in name.lower():
            continue
        for i in range(max(count, 1)):
            file_name = name if count == 0 else f"{name}_{i + 1:02d}"
            rng = rng_for(file_name)
            if name == "Impact_Steel":
                x = impact_steel(rng, ricochet=(i % 2 == 1))
            else:
                x = fn(rng)
            if count and abs(np.mean(x)) > 0.001:
                # One-shots must not carry DC: it clicks when the sound starts and stops.
                x = fade(x - np.mean(x), 0, 0.005)
            yield file_name, folder, count == 0, x


def write_wav(path, x):
    peak_level = float(np.max(np.abs(x)))
    if peak_level > 1.0:
        raise ValueError(f"{path}: clips (peak {peak_level:.2f})")
    data = np.round(x * 32767).astype("<i2")
    with wave.open(path, "wb") as fh:
        fh.setnchannels(1)
        fh.setsampwidth(2)
        fh.setframerate(SR)
        fh.writeframes(data.tobytes())


# --------------------------------------------------------------------------- preview reel

def resample(x, rate):
    """Plays x at a (possibly time-varying) speed, like the engine's pitch multiplier."""
    pos = np.cumsum(np.broadcast_to(rate, (len(rate),)) if np.ndim(rate) else np.full(int(len(x) / rate), rate))
    pos = pos % len(x)
    i = pos.astype(int)
    frac = pos - i
    return x[i] * (1 - frac) + x[(i + 1) % len(x)] * frac


def reel(sounds):
    """About 50 s of the sounds layered with the game's own levels (SGAudioSubsystem.cpp), as the
    local player hears them. No limiter: if this clips, so would the game."""
    s = sounds
    rng = np.random.default_rng(7)
    out = np.zeros(n_of(52))

    def loop(name, start, length, gain, fade_s=1.5):
        reps = int(np.ceil(length * SR / len(s[name])))
        x = fade(np.tile(s[name], reps)[:n_of(length)], fade_s, fade_s)
        add(out, x, n_of(start), gain)

    def pick(name):
        keys = sorted(k for k in s if k.startswith(name + "_"))
        return s[keys[rng.integers(0, len(keys))]] * rng.uniform(0.9, 1.0)

    def natural(dist, inner, falloff, db_at_max):
        """The engine's NaturalSound falloff: linear in dB from the inner radius."""
        return 10 ** (db_at_max * np.clip((dist - inner) / falloff, 0, 1) / 20.0)

    def shot(at, indoor, dist=0.0):
        if not dist:                         # the player's own gun
            add(out, pick("Carbine_Close"), n_of(at), 0.45)
            add(out, pick("Carbine_Mech"), n_of(at), 0.18)
            add(out, pick("Carbine_TailIndoor" if indoor else "Carbine_TailOutdoor"), n_of(at), 0.32 if indoor else 0.26)
            return
        late = at + dist / 343.0             # someone else's, heard late
        near = natural(dist, 3, 140, -46)
        add(out, pick("Carbine_Close"), n_of(late), 0.55 * near)
        add(out, pick("Carbine_TailIndoor" if indoor else "Carbine_TailOutdoor"), n_of(late), (0.38 if indoor else 0.32) * near)
        t = np.clip((dist - 40) / 70.0, 0, 1)
        add(out, pick("Carbine_Distant"), n_of(late), 0.13 * t * t * (3 - 2 * t) * natural(dist, 40, 300, -30))

    # Outdoors: wind, rain, sea under everything.
    loop("Amb_Wind", 0, 30, 0.4)
    loop("Amb_Rain", 0, 30, 0.31)
    loop("Amb_Sea", 0, 30, 0.45)
    for i in range(7):                       # run on concrete
        add(out, pick("Step_Concrete"), n_of(1.5 + i * 0.31), 0.33)
    for i in range(7):                       # run on a steel catwalk
        add(out, pick("Step_Steel"), n_of(4.0 + i * 0.31), 0.33)
    add(out, pick("Land_Steel"), n_of(6.5), 0.4)
    shot(7.5, False)                         # single shot, open air
    for i in range(8):                       # burst, open air
        shot(9.5 + i / 12.0, False)
    add(out, s["Reload_MagOut_01"], n_of(11.4), 0.55)
    add(out, s["Reload_MagIn_01"], n_of(12.3), 0.55)
    add(out, s["Reload_Bolt_01"], n_of(12.9), 0.55)
    for i in range(5):                       # incoming fire from 95 m: crack first, report after
        at = 14.5 + i / 12.0
        add(out, pick("Bullet_Crack"), n_of(at), 0.6)
        add(out, pick("Impact_Concrete" if i % 2 else "Impact_Steel"), n_of(at + 0.02), 0.3)
        shot(at, False, 95.0)
    for i in range(4):                       # someone firing 40 m away
        shot(17.5 + i * 0.22, False, 40.0)
    add(out, s["Thunder_01"], n_of(19.5), 0.5)
    # Shift warning: siren spins up, drops back after a few seconds, runs down after T 0.
    rate = np.concatenate([np.linspace(0.3, 1.0, n_of(3)) ** 0.7, np.ones(n_of(5)), np.linspace(1.0, 0.25, n_of(5))])
    level = np.concatenate([np.linspace(0, 1, n_of(1)), np.ones(n_of(3)), np.linspace(1, 0.5, n_of(3)), np.full(n_of(1), 0.5),
                            0.5 * (1 - np.linspace(0, 1, n_of(5)) ** 2)])
    siren = resample(s["Siren_Loop"], rate) * level
    add(out, siren, n_of(22), 0.6 * natural(60, 25, 150, -30))
    add(out, siren, n_of(22.3), 0.6 * natural(110, 25, 150, -30))  # a second horn, further off
    loop("Mover_Loop", 29, 5, 0.35, 0.3)
    add(out, s["Mover_Stop_01"], n_of(34), 0.5)
    # Indoors: rain on the roof, the hall, the flood.
    loop("Amb_RainRoof", 30, 21, 0.35)
    loop("Amb_WaterSurge", 34, 17, 0.4, 3.0)
    spin = resample(s["Amb_Turbine"], np.concatenate([np.linspace(0.7, 1.0, n_of(8)), np.ones(n_of(9))]))
    add(out, fade(spin, 3.0, 2.0), n_of(34), 0.3)
    for i in range(8):                       # burst in the hall
        shot(37.5 + i / 12.0, True)
    for i in range(5):                       # ankle-deep
        add(out, pick("Step_Water"), n_of(40.5 + i * 0.36), 0.3)
    for i in range(5):                       # waist-deep
        add(out, pick("Step_Wade"), n_of(42.8 + i * 0.55), 0.36)
    add(out, pick("Impact_Water"), n_of(46.0), 0.35)
    add(out, pick("Impact_Water"), n_of(46.3), 0.35)
    shot(47.5, True)
    print(f"reel peak before the end fades: {np.max(np.abs(out)):.2f}")
    return fade(np.clip(out, -1, 1), 0.5, 2.0)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--out", default=os.path.join("Saved", "AudioSynth"))
    parser.add_argument("--only", help="only sounds whose name contains this")
    parser.add_argument("--reel", action="store_true", help="also write preview_reel.wav")
    args = parser.parse_args()

    os.makedirs(args.out, exist_ok=True)
    manifest, sounds = [], {}
    for file_name, folder, is_loop, x in generate(args.only):
        if not np.all(np.isfinite(x)):
            raise ValueError(f"{file_name}: not finite")
        write_wav(os.path.join(args.out, file_name + ".wav"), x)
        manifest.append({"name": file_name, "folder": folder, "loop": is_loop, "seconds": round(len(x) / SR, 3)})
        sounds[file_name] = x
        print(f"{file_name:28s} {len(x) / SR:6.2f} s  peak {np.max(np.abs(x)):.2f}  rms {np.sqrt(np.mean(x * x)):.3f}")
    if not args.only:
        with open(os.path.join(args.out, "manifest.json"), "w", encoding="utf-8") as fh:
            json.dump({"sampleRate": SR, "sounds": manifest}, fh, indent=1)
            fh.write("\n")
    if args.reel:
        write_wav(os.path.join(args.out, "preview_reel.wav"), reel(sounds))
    print(f"{len(manifest)} sounds in {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
