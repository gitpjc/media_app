"""Optional stereo guitar suppression for Mega 53 bowed strings at 44.1 kHz."""

from pathlib import Path

import numpy as np


def run(audio, progress, refine):
    def track(role, raw):
        path = Path(role + ".wav")
        if path.is_file():
            return np.memmap(path, mode="r", dtype="<f4", offset=44).reshape(audio.shape)
        return np.memmap(raw, mode="r", dtype="<f4").reshape(audio.shape)

    raw = track("Strings", "bowed.f32")
    guitar = track("Guitar-Combined", "Guitar-Combined.f32")
    with open("Strings.f32", "wb") as out:
        render(audio, raw, guitar, out, lambda p: progress(.35 * p))
    result = np.memmap("Strings.f32", mode="r+", dtype="<f4").reshape(audio.shape)
    weights = activation(raw, result)
    regions = windows(weights, len(audio))
    total = sum(end - start for start, end in regions)
    done = 0
    for start, end in regions:
        span = slice(start, end)
        size = end - start

        def report(p):
            progress(.35 + .65 * (done + p * size) / total)

        # Reuse the first scratch file once the model has read its input.
        with open("filtered.f32", "wb") as out:
            render(audio[span], audio[span], guitar[span], out,
                   lambda p: report(.1 * p), pre_filter, start)
        filtered = np.memmap("filtered.f32", mode="r", dtype="<f4").reshape(-1, 2)
        refine(filtered, "refined.f32", lambda p: report(.1 + .8 * p))
        del filtered
        estimate = np.memmap("refined.f32", mode="r", dtype="<f4").reshape(size, 2)
        with open("filtered.f32", "wb") as out:
            render(raw[span], estimate, guitar[span], out,
                   lambda p: report(.9 + .1 * p), post_filter, start)
        del estimate
        candidate = np.memmap("filtered.f32", mode="r", dtype="<f4").reshape(size, 2)
        for i in range(0, size, 44100):
            block = candidate[i:i + 44100]
            index = start + i
            pos = (index + np.arange(len(block))) / TICK - .5
            gain = np.interp(pos, np.arange(len(weights)), weights).astype("f")
            current = result[index:index + len(block)]
            current += (block - current) * gain[:, None]
        del candidate
        done += size
    result.flush()
    progress(1)


N = 4096
HOP = 1024
CONTEXT = 16  # Covers both smoothing stages, including the nine-frame tail.
BLOCK = 96
TICK = 4410  # 100 ms at 44.1 kHz


def activation(raw, guarded):
    """Crossfade only where the first guard removes substantial sustained energy."""
    count = len(raw) // TICK
    if count < 16:
        return np.zeros(count)
    energy = np.empty(count)
    removed = np.empty(count)
    for i in range(0, count, 100):
        span = slice(i * TICK, min(count, i + 100) * TICK)
        a = raw[span].reshape(-1, TICK * 2)
        diff = a - guarded[span].reshape(a.shape)
        energy[i:i + 100] = np.mean(a * a, axis=1)
        removed[i:i + 100] = np.mean(diff * diff, axis=1)

    def smooth(a, n):
        return np.convolve(np.pad(a, n // 2), np.ones(n) / n, mode="valid")

    level = smooth(energy, 5)
    fraction = smooth(removed, 5) / (level + 1e-10)
    relative = db((level + 1e-15) / (energy.max() + 1e-12))
    conflict = ease((fraction - .15) / .35) * ease((relative + 40) / 10)
    # Require roughly two seconds of conflict in a six-second neighbourhood.
    support = ease((smooth(conflict, 61) * 61 - 15) / 10)
    extended = np.lib.stride_tricks.sliding_window_view(np.pad(support, 12), 25)
    return smooth(extended.max(axis=1), 11)


def windows(weights, length):
    """Merge overlapping model contexts and retain the full-recording hop grid."""
    hop = 4 * 44100
    edges = np.flatnonzero(np.diff(np.r_[False, weights > 0, False]))
    regions = []
    for left, right in edges.reshape(-1, 2):
        start = max(0, (left * TICK // hop - 2) * hop)
        end = min(length, ((right * TICK + hop - 1) // hop + 2) * hop)
        if regions and regions[-1][1] >= start:
            start = regions.pop()[0]
        regions.append((start, end))
    return regions


def guitar_width(guitar, frames):
    side = power(guitar[:, :, :1] - guitar[:, :, 1:]) / 2
    return db(average(side, frames, 1) / average(power(guitar), frames, 1))


def pre_filter(mix, _, guitar):
    residual = average(power(mix - guitar), 1, 1)
    clear = db(residual / average(power(mix), 1, 1))
    amount = ease((-clear - 9) / 15) * ease((-guitar_width(guitar, 1) - 2) / 12)
    return -guitar * amount[:, :, None]


def post_filter(raw, estimate, guitar):
    p = power(estimate)
    agreement = db(average(power(raw), 3, 1) / average(p, 3, 1))
    wide = ease((guitar_width(guitar, 3) + 16) / 11)
    sustained = average(p, 13, 1)
    relative = db(sustained / np.maximum(sustained.max(1, keepdims=True), 1e-9))
    support = ease((relative + 23) / 17)
    gain = ease((agreement + 11) / 10) * (.12 + .88 * wide) * (.55 + .45 * support)
    return estimate * (average(gain, 2, 1) - 1)[:, :, None]


def average(values, frames, bins=0):
    """Centred box average with double precision sums for very quiet tails."""
    a = np.pad(values, ((frames, frames), (bins, bins)), mode="edge")
    for axis, radius in enumerate((frames, bins)):
        if not radius:
            continue
        width = radius * 2 + 1
        a = np.swapaxes(a, 0, axis)
        total = np.cumsum(a, axis=0, dtype=np.float64)
        a = total[width - 1:].copy()
        a[1:] -= total[:-width]
        a = np.swapaxes(a, 0, axis) / width
    return np.maximum(a.astype("f"), 1e-12)


def power(z):
    return np.sum(abs(z) ** 2, axis=-1) + 1e-12


def db(ratio):
    return 10 * np.log10(ratio)


def ease(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def correction(mix, strings, guitar):
    p = power(strings)
    q = power(mix)
    residual = power(mix - guitar)
    side = power(strings[:, :, :1] - strings[:, :, 1:]) / 2

    # A narrow stereo image supports a guitar match, but cannot trigger one alone.
    def local(x):
        return average(x * p, 2, 1)

    confidence = db(local(residual) / local(q)) + np.maximum(-14, db(local(side) / local(p)))
    matched = p * ease((-confidence - 27) / 11)
    fraction = average(matched.sum(1, keepdims=True), 10) / average(p.sum(1, keepdims=True), 10)
    active = ease((fraction - .19) / .33)
    if not active.any():
        return None

    score = db(residual / q) + np.maximum(-14, db(side / p))
    # Cover bending notes, short echoes and harmonics of the same guitar.
    seed = p * ease((-score - 28) / 12)
    nearby = average(seed, 9, 5)
    harmonic = average(seed, 6, 2)
    for h in range(2, 6):
        nearby = np.maximum(nearby, harmonic[:, np.arange(p.shape[1]) // h] * (.18 / h))
    keep = average(p * ease((score + 33) / 21), 6, 2)
    spread = ease((db(nearby / keep) + 9) / 17)
    direct = ease((-(.6 * confidence + .4 * score) - 18) / 14)
    gain = (1 - .995 * spread) * (1 - .99 * direct)
    gain = average(average(gain, 4, 1), 3, 1) * np.sqrt(gain)
    # Preserve stereo phase and allow limited recovery up to the mixture level.
    gain *= np.minimum(1.6, np.sqrt(q / p))
    return strings * (active * (gain - 1))[:, :, None]


def render(mix, strings, guitar, out, progress, transform=correction, offset=0):
    if mix.shape != strings.shape or mix.shape != guitar.shape:
        raise ValueError("Strings Guitar Guard needs sample-aligned tracks.")
    window = np.hanning(N + 1)[:-1].astype("f")
    length = len(mix)
    # Compute the change only. Unaffected regions keep the exact input samples.
    for start in range(0, length, BLOCK * HOP):
        progress(start / length)
        size = min(BLOCK * HOP, length - start)
        centers = np.arange(start - HOP - offset % HOP, start + size + N // 2, HOP)
        pos = np.arange(centers[0] - CONTEXT * HOP, centers[-1] + (CONTEXT + 1) * HOP, HOP)
        indices = (pos[:, None] + np.arange(N) - N // 2).clip(0, length - 1)

        def spectrum(source):
            samples = source[indices] * window[None, :, None]
            return np.fft.rfft(samples, axis=1).astype("complex64")

        delta = transform(spectrum(mix), spectrum(strings), spectrum(guitar))
        samples = strings[start:start + size]
        if delta is not None:
            change = np.zeros((size + 2 * N, 2), "f")
            for center, frame in zip(centers, delta[CONTEXT:-CONTEXT]):
                i = center - start + N // 2
                change[i:i + N] += np.fft.irfft(frame, axis=0) * window[:, None]
            samples = samples + change[N:N + size] / 1.5
        samples.tofile(out)
