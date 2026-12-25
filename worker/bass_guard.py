"""CueSlice bass processing from rounds 5–17. Stereo float PCM at 44.1 kHz.

Limit transient buffers to one section with context on both sides. The guitar
estimate is used only to detect overlap. No song-specific timing or references.
"""

import numpy as np


def ease(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


def average(t):
    return sum(a * np.roll(t, k, 0) for k, a in zip(range(-2, 3), [1, 2, 3, 2, 1])) / 9


def level(x):
    return 20 * np.log10(x + 1e-10)


def magnitude(z):
    return np.sqrt(np.mean(abs(z) ** 2, axis=2) + 1e-12)


def masks(f, s, hz):
    # Local power for each stereo bin. Preserve phase by blending complex coefficients.
    a, b = magnitude(f), magnitude(s)

    def donor(x, y, limit):
        level = 20 * np.log10(x / 1024)
        prominence = x / (x.max(axis=1, keepdims=True) + 1e-6)
        strength = ease((level + 61) / 17) * ease((prominence - 0.012) / 0.12)
        dominance = ease((20 * np.log10(x / y) - 1) / 9)
        return (
            strength
            * dominance
            * ease((limit - hz) / (0.35 * limit))
            * ease((hz - 14) / 19)
        )

    # Look for a pair of moving peaks an octave apart in FT.
    # Score over adjacent frames with 4 extra frames of context at both edges.
    candidates = np.arange(38, 161, 2)
    idx = candidates / hz[1]

    def sample(k):
        j = k.astype(int)
        return a[:, j] + (a[:, j + 1] - a[:, j]) * (k - j)

    peak = a.max(axis=1, keepdims=True)
    pair = np.sqrt(sample(idx) * sample(2 * idx)) / (peak + 1e-6)

    def smooth_time(v):
        ext = np.pad(v, ((2, 2), (0, 0)), mode="edge")
        return sum(w * ext[k : k + len(v)] for k, w in enumerate([1, 2, 3, 2, 1])) / 9

    score = smooth_time(pair)
    pitch = candidates[score.argmax(axis=1)][:, None]
    confidence = ease((score.max(axis=1, keepdims=True) - 0.11) / 0.21)
    distance = abs(hz - pitch * np.maximum(1, np.rint(hz / pitch)))
    harmonic = 1 - ease((distance - 10 - 0.025 * hz) / 15)
    # Protect attacks and upper partials, restrict unrelated lower peaks.
    reject = confidence * (1 - harmonic) * ease((hz - 66) / 42) * ease((310 - hz) / 65)
    # Hold a confident rejection for one adjacent frame during transitions.
    held = np.maximum(
        reject, np.maximum(np.roll(reject, 1, axis=0), np.roll(reject, -1, axis=0))
    )
    borrow = donor(a, b, 950) * smooth_time(1 - held)
    # Preserve weaker upper tails where FT has a strong local peak.
    tail = ease((hz - 230) / 55) * ease((650 - hz) / 160)
    tonal = ease((a / (peak + 1e-6) - 0.055) / 0.25)
    extra = (
        tail
        * tonal
        * ease((20 * np.log10(a / 1024) + 69) / 20)
        * ease((20 * np.log10(a / b) - 0.3) / 5)
    )
    borrow = np.maximum(borrow, extra)
    delta = borrow[:, :, None] * (f - s)

    # Mild presence lift and low shelf with a bounded boost for quiet partials.
    lift = ease((hz - 170) / 145) * ease((925 - hz) / 360)
    quiet = ease((-20 * np.log10(peak / 1024) - 21) / 18)
    # Ease off if upper harmonics already carry much of the note.
    power = magnitude(s + delta) ** 2
    share = (power * lift).sum(axis=1, keepdims=True) / (
        power.sum(axis=1, keepdims=True) + 1e-9
    )
    room = smooth_time(1 - ease((share - 0.06) / 0.40))
    gain = 10 ** (
        (lift * (1.6 + 2.2 * quiet) * room - 0.7 * ease((120 - hz) / 68)) / 20
    )
    return (s + delta) * gain[:, :, None] - s


def clarity(ft, sc):
    length = len(sc)
    N = 4096
    step = 512
    win = np.hanning(N).astype("f")
    hz = np.arange(96) * 44100 / N
    block = 32 * step
    tail = np.zeros((N, 2), "f")
    weight = np.zeros(N, "f")

    result = np.empty_like(sc)
    for start in range(-N // 2, length, block):
        offsets = np.arange(start, min(start + block, length), step)
        context = np.arange(offsets[0] - 4 * step, offsets[-1] + 5 * step, step)
        pos = (context[:, None] + np.arange(N)).clip(0, length - 1)

        def fft(x):
            return np.fft.rfft(x[pos] * win[None, :, None], axis=1)[:, :96].copy()

        delta = masks(fft(ft), fft(sc), hz)[4:-4]
        buf = np.fft.irfft(delta, n=N, axis=1) * win[None, :, None]
        y = np.zeros((block + N, 2), "f")
        w = np.zeros(block + N, "f")
        y[:N] = tail
        w[:N] = weight
        for j, o in enumerate(offsets):
            i = o - start
            y[i : i + N] += buf[j]
            w[i : i + N] += win**2
        left = max(0, start)
        r = min(start + block, length)
        z = slice(left - start, r - start)
        assert w[z].min() > 0
        data = sc[left:r] + y[z] / w[z, None]

        result[left:r] = data
        tail[:] = y[block:]
        weight[:] = w[block:]
    return result


def clean(x):
    # Look for brief, strong 2-4 kHz bursts with quieter flanks.
    hop = 220
    centers = np.arange(441, len(x) - 441, hop)
    levels = []
    for off in range(0, len(centers), 256):
        t = centers[off : off + 256]
        buf = x[t[:, None] + np.arange(-220, 221)] * np.hanning(441)[None, :, None]
        powers = (abs(np.fft.rfft(buf, axis=1)[:, 20:40]) ** 2).sum(1).mean(1) / 36382
        levels.extend(10 * np.log10(powers + 1e-14))
    v = np.array(levels)
    flank = np.maximum.reduce(
        [
            np.median(np.stack([np.roll(v, k * i) for i in range(10, 18)]), 0)
            for k in (-1, 1)
        ]
    )
    score = ease((v + 66) / 8) * ease((v - flank - 5) / 8)
    score[:18] = score[-18:] = 0
    # Smooth shared stereo mask. Only subtract the upper band.
    taps = np.arange(-128, 129)
    h = np.sinc(taps * 2 * 1050 / 44100) * np.hanning(257)
    h = -h / h.sum()
    h[128] += 1
    y = x.copy()
    hits = np.flatnonzero(score > 0.02)
    for group in np.split(hits, np.flatnonzero(np.diff(hits) > 16) + 1):
        if not len(group):
            continue
        a = centers[group[0]] - 8 * hop
        b = centers[group[-1]] + 8 * hop
        t = np.arange(a, b)
        mask = np.zeros(len(t))
        for i in group:
            loc = slice(centers[i] - a - 8 * hop, centers[i] - a + 8 * hop)
            mask[loc] = np.maximum(
                mask[loc], score[i] * ease((8 - abs(t[loc] - centers[i]) / hop) / 5)
            )
        for ch in range(2):
            y[a:b, ch] -= (
                0.91 * mask * np.convolve(x[a - 128 : b + 128, ch], h, "valid")
            )
    return y


n = 4096
hop = 512
w = np.hanning(n).astype("f")
freq = np.arange(65) * 44100 / n


def blocks(x):
    length = len(x)
    for off in range(0, length, hop * 96):
        t = np.arange(off, min(length, off + hop * 96), hop)
        j = (t[:, None] + np.arange(-n // 2, n // 2)).clip(0, length - 1)
        yield t, np.fft.rfft(x[j] * w[None, :, None], axis=1)[:, :65].copy()


def scan(x):
    return np.vstack([abs(z.mean(2)) / 1024 for _, z in blocks(x)])


def detect(a, m):
    k = a[:, 15:39].argmax(1) + 15
    power = a[np.arange(len(k)), k]
    groups = []
    for i in range(14, len(a) - 84):
        line = k[i - 12 : i + 1]
        if (
            power[i] < 0.035
            or line[-1] - line[0] < 5
            or np.min(np.diff(line)) < -1
            or np.max(np.diff(line)) > 2
        ):
            continue
        if np.min(power[i - 12 : i]) < 0.015:
            continue
        if groups and i - groups[-1][-1] < 12:
            groups[-1].append(i)
        else:
            groups.append([i])
    for group in groups:
        if len(group) < 4:
            continue
        i = group[-1]
        j = k[i] + np.median(m[i : i + 16, k[i] : k[i] + 4], 0).argmax()
        if (
            np.median(m[i : i + 16, j]) < 0.032
            or np.median(m[i + 16 : i + 32, j]) < 0.021
        ):
            continue
        yield i, j, max(power[group])


def slide_masks(a, m):
    add = np.zeros_like(a)
    cutmask = np.zeros_like(a)
    u = np.arange(86) - 8
    bins = np.arange(65)
    for i, j, peak in detect(a, m):
        t = slice(i - 13, i - 13 + len(u))
        target = min(0.062, peak * 0.72) * ease(u / 6) * ease((77 - u) / 68)
        partial = a[t, j - 1 : j + 2].max(1)
        src = m[t, j]
        gain = np.clip((target - partial) / np.maximum(0.018, src), 0, 1.25) * ease(
            (src - 0.006) / 0.013
        )
        # Back off if the bass foundation vanishes or the slide already held its landing.
        bed = np.median(a[i : i + 30, 3:11].max(1))
        present = np.median(partial[13:25])
        confidence = ease((bed - 0.004) / 0.012) * ease((0.034 - present) / 0.02)
        # A loud competing source can otherwise dominate a weak recovery.
        competition = ease((np.median(src[13:23]) / peak - 0.9) / 0.85)
        strength = 1 - competition * (1 - confidence) * 1.08
        gain *= (
            confidence
            * max(0.25, strength)
            * ease((77 - u) / 68) ** (competition * (1 - confidence))
        )
        gain = np.convolve(gain, [0.1, 0.2, 0.4, 0.2, 0.1], "same")
        band = ease((2.1 - abs(bins - j)) / 1.25)
        add[t] = np.maximum(add[t], gain[:, None] * band)
        # Suppress a competing upper tone only after the ascent, when the landing has faded.
        upper = 1.5 * j
        support = (
            ease((u - 8) / 16) * ease((77 - u) / 17) * ease((0.038 - partial) / 0.025)
        )
        band = ease((2.8 - abs(bins - upper)) / 1.5)
        rejection = 0.92 * ease(confidence / 0.7)
        cutmask[t] = np.maximum(cutmask[t], rejection * support[:, None] * band)
        # Only soften a pronounced attack on a slide with a weak landing.
        height = ease((peak - 0.07) / 0.025) * ease((confidence - 0.35) / 0.35)
        ridge = a[t, 15:39].argmax(1) + 15
        rising = ease((u + 8) / 5) * ease((4 - u) / 6)
        around = ease((3.3 - abs(bins[None, :] - ridge[:, None])) / 1.8)
        cutmask[t] = np.maximum(cutmask[t], 0.58 * height * rising[:, None] * around)
    return add, cutmask


def contour(x, src, a, m):
    add, damp = slide_masks(a, m)
    y = x.copy()
    for off in np.flatnonzero((add + damp).max(1) > 0):
        t = off * hop
        # A detection at the edge of a section may lack a full FFT window.
        if t < n // 2 or t + n // 2 > len(x):
            continue
        ix = slice(t - n // 2, t + n // 2)

        def transform(z):
            return np.fft.rfft(z[ix] * w[:, None], axis=0)[:65]

        mix = transform(src).mean(1, keepdims=True)
        delta = mix * add[off, :, None] - transform(x) * damp[off, :, None]
        y[ix] += np.fft.irfft(delta, n=n, axis=0) * w[:, None] / (3 * n / (8 * hop))

    return y


def glide(x, a, m):
    y = x.copy()
    N = 2048
    step = 128
    w = np.hanning(N)
    hz = np.fft.rfftfreq(N, 1 / 44100)
    for i, j, h in detect(a, m):
        target = freq[j]
        # Require an ascent that reaches the upper note and fades quickly.

        strong = np.median(a[i : i + 12, j - 1 : j + 2].max(1))
        ridge = a[i - 14 : i + 1, 15:39].argmax(1) + 15
        if ridge[-1] < j - 1 or strong > 0.033 or min(ridge) > j - 5:
            continue
        t = i * hop + np.arange(-68, 6) * step
        ix = t[:, None] + np.arange(-N // 2, N // 2)
        if ix.min() < 0 or ix.max() >= len(x):
            continue
        f = np.fft.rfft(x[ix] * w[None, :, None], axis=1)
        # Interpolate the dominant rising component in a 46 ms window.
        z = np.abs(np.fft.rfft(x[ix].mean(2) * w, 8192, axis=1)[:, :90]) / 512
        grid = np.arange(90) * 44100 / 8192
        z[:, (grid < target * 0.6) | (grid > target * 1.05)] = 0
        k = z.argmax(1)
        pitch = (
            np.convolve(np.pad(grid[k], 2, mode="edge"), [1, 2, 3, 2, 1], "valid") / 9
        )

        weight = ease((t - t[0]) / 1500) * ease((i * hop + 400 - t) / 1350)
        # Protect faint approaches and back off where low bass support is weak.
        bed = np.median(a[i : i + 30, 3:11].max(1))
        edges = z.max(1)[(pitch > target * 0.78) & (pitch < target * 0.95)]
        if not len(edges):
            continue
        edge = np.median(edges)
        if not np.isfinite(edge):
            continue
        depth = (0.51 + 0.35 * ease((edge - 0.052) / 0.023)) * ease(
            (bed - 0.003) / 0.005
        )
        start = ease((pitch / target - 0.74) / 0.125)
        release = ease((1.018 - pitch / target) / 0.09)
        if depth < 0.05:
            continue
        local = np.convolve(z.max(1), np.ones(7) / 7, "same")
        amount = (
            depth
            * start
            * release
            * weight
            * (0.40 + 0.60 * ease((local - 0.045) / 0.025))
        )
        band = ease((70 - abs(hz[None, :] - pitch[:, None])) / 38)
        delta = (
            np.fft.irfft(f * (amount[:, None] * band)[:, :, None], axis=1)
            * w[None, :, None]
            / (3 * N / (8 * step))
        )
        for idx, row in zip(ix, delta):
            y[idx] -= row

    return y


def restore_detail(x, ft, sc, old):
    N = 4096
    hop = 1024
    w = np.hanning(N).astype("f")
    hz = np.arange(240) * 44100 / N
    length = len(x)
    y = x.copy()
    for start in range(0, length + N // 2, hop * 64):
        pos = np.arange(start - 4 * hop, start + 68 * hop, hop)
        idx = (pos[:, None] + np.arange(-N // 2, N // 2)).clip(0, length - 1)

        def fft(v):
            return np.fft.rfft(v[idx].mean(2) * w, axis=1)[:, :240].copy() / 1024

        z, f, s = map(fft, (x, ft, sc))
        a, b, c = map(abs, (z, f, s))
        low = b[:, 3:30].max(1, keepdims=True)
        strong = ease((level(low) + 36) / 14)
        mid = b[:, 22:55].max(1, keepdims=True)
        clear = ease((level(mid) + 52) / 16)
        phase = (s * f.conj()).real / (b * c + 1e-14)
        shared = ease((phase - 0.25) / 0.68) * ease((level(c) + 90) / 23)
        # Favour stable local peaks over broadband spill from drums.
        env = sum(np.roll(b, k, 1) for k in range(-6, 7)) / 13
        tone = ease((b / (env + 1e-9) - 1.05) / 1.75)
        sustain = ease(
            (level(np.minimum(np.roll(b, 1, 0), np.roll(b, -1, 0))) - level(b) + 21)
            / 16
        )
        gate = strong * clear * (0.75 * shared + 0.8 * tone * sustain).clip(0, 1)
        gain = ease((hz - 390) / 240) * ease((2450 - hz) / 550)
        # Crossfade toward stronger FT peaks, retain raw SC where both agree.
        donor = np.where(b > c, f, s)
        support = np.where(b > c, gate, shared * strong)
        ratio = ease((level(abs(donor)) - level(a) - 0.3) / 6)
        cap = np.minimum(1, low * 0.12 / (abs(donor) + 1e-10))
        delta = (1.25 * donor - z) * average(support * ratio) * cap * gain
        block = np.fft.irfft(delta[4:-4] * 1024, n=N, axis=1) * w / 1.5
        for j, buf in zip(pos[4:-4], block):
            if j >= length + N // 2:
                break
            left = max(0, j - N // 2)
            h = min(length, j + N // 2)
            y[left:h] += buf[left - j + N // 2 : h - j + N // 2, None]

    hits = []
    for start in range(0, len(x) - 441, 441 * 256):
        p = np.arange(start, min(len(x) - 441, start + 441 * 256), 441)
        ix = p[:, None] + np.arange(441)
        z = (old[ix] - x[ix]) * np.hanning(441)[None, :, None]
        power = (abs(np.fft.rfft(z, axis=1)[:, 20:40]) ** 2).sum(1).mean(1) / 36382
        hits.extend(p[power > 10 ** (-6.3)])
    del old
    mask = np.ones(len(x), "f")
    for p in hits:
        a = max(0, p - 3087)
        b = min(len(x), p + 3528)
        mask[a:b] = np.minimum(
            mask[a:b], ease((abs(np.arange(a, b) - p - 220) - 1985) / 1323)
        )
    y[:] = x + mask[:, None] * (y - x)
    del mask

    return y


def reduce_guitar(x, sc, ft, guitar):
    N = 4096
    hop = 1024
    w = np.hanning(N).astype("f")
    hz = np.arange(108) * 44100 / N
    n = len(x)
    y = np.zeros_like(x)
    for start in range(0, n + N // 2, 64 * hop):
        centers = np.arange(start - 5 * hop, start + 69 * hop, hop)
        ix = (centers[:, None] + np.arange(-N // 2, N // 2)).clip(0, n - 1)

        def st(v):
            return (
                np.fft.rfft(v[ix.clip(0, len(v) - 1)].mean(2) * w, axis=1)[
                    :, :108
                ].copy()
                / 1024
            )

        z, s, f, g = map(st, (x, sc, ft, guitar))
        a, b, c, h = map(abs, (z, s, f, g))

        # Only intervene on existing FT additions with sustained guitar evidence.
        def agree(u, v):
            return (
                average((u * v.conj()).real)
                / np.sqrt(average(abs(u) ** 2) * average(abs(v) ** 2) + 1e-20)
            ).clip(0, 1)

        guitar_match = (
            ease((agree(z, g) - 0.63) / 0.32)
            * ease((level(h) - level(a) + 4) / 8)
            * ease((level(h) + 52) / 17)
        )
        excess = (
            ease((level(a) - level(b) - 2) / 12)
            * ease((level(c) - level(a) + 6) / 5)
            * ease((agree(z, f) - 0.68) / 0.27)
        )
        stable = ease(
            (level(np.minimum(np.roll(h, 2, 0), np.roll(h, -2, 0))) - level(h) + 23)
            / 19
        )
        window = ease((hz - 235) / 120) * ease((1100 - hz) / 275)
        strength = average(excess * guitar_match * stable) * window
        # Reduce toward SC amplitude without changing the phase or raising any bin.
        delta = -z * strength * np.minimum(0.88, np.maximum(0, 1 - b / (a + 1e-10)))
        block = np.fft.irfft(delta[5:-5] * 1024, n=N, axis=1) * w / 1.5
        for p, buf in zip(centers[5:-5], block):
            if p >= n + N // 2:
                break
            left = max(p - N // 2, 0)
            r = min(n, p + N // 2)
            y[left:r] += buf[left - p + N // 2 : r - p + N // 2, None]

    n = len(x) // 882
    power = np.mean(sc[: n * 882].reshape(-1, 1764) ** 2, 1)
    strength = ease((10 * np.log10(power + 1e-15) + 37) / 6)
    gain = np.convolve(
        np.minimum(strength, average(strength)), [0.25, 0.5, 0.25], mode="same"
    )
    for a in range(0, len(x), 441000):
        q = slice(a, min(len(x), a + 441000))
        mask = np.interp(np.arange(q.start, q.stop), np.arange(n) * 882 + 441, gain)
        y[q] = x[q] + y[q] * mask[:, None]

    return y


def process_section(mix, sc, ft, guitar):
    base = clarity(ft, sc)
    cleaned = clean(base)
    a, m = scan(cleaned), scan(mix)
    controlled = glide(contour(cleaned, mix, a, m), a, m)
    return reduce_guitar(restore_detail(controlled, ft, sc, base), sc, ft, guitar)


def render(mix, sc, ft, guitar, output, progress):
    # Keep FFT grids aligned and crossfade the overlap to avoid seams.
    block = 1376 * 1024
    context = 96 * 1024
    fade = 4096
    tail = None
    for start in range(0, len(mix), block):
        end = min(start + block, len(mix))
        lo = max(0, start - context)
        hi = min(end + context, len(mix))

        def section(x):
            part = x[lo:hi]
            if len(part) < 16384:
                return np.pad(part, ((0, 16384 - len(part)), (0, 0)))
            return part

        data = process_section(*(section(x) for x in (mix, sc, ft, guitar)))
        y = data[start - lo : end - lo]
        if tail is not None:
            nfade = min(len(y), fade)
            y[:nfade] += (tail[:nfade] - y[:nfade]) * np.linspace(1, 0, nfade)[:, None]
        tail = data[end - lo : end - lo + fade].copy()
        if not np.isfinite(y).all():
            raise ValueError("Invalid bass samples.")
        y.tofile(output)
        progress(end / len(mix))
