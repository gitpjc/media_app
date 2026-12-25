"""Offline, one-job CueSlice worker. No model downloads."""
from contextlib import ExitStack
import hashlib
from fractions import Fraction
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent
WEIGHT = ROOT / "models" / "5c90dfd2-34c22ccb.th"
SHA256 = "34c22ccb381c6f9fdbf324f04e1e2fe21aaaf293f5ded163a162697ff9a02ddd"
SOURCES = {
    "Guitar-Combined": "guitar", "Bass": "bass", "Drums": "drums", "Vocals": "vocals",
    "Keyboards": "piano", "Other-Instruments": "other",
}


def report(percent, message):
    print(percent, message, flush=True)


def load_checkpoint(weight=None, digest=None):
    # The upstream package contains Python class metadata. Only deserialize
    # the exact bundled Meta checkpoint after hashing the same open handle.
    with (weight or WEIGHT).open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != (digest or SHA256):
            raise RuntimeError("HTDemucs checkpoint failed verification.")
        stream.seek(0)
        with torch.serialization.safe_globals([HTDemucs, Fraction]):
            package = torch.load(stream, map_location="cpu", weights_only=True)
    model = load_model(package, strict=True)
    if model.samplerate != 44100 or model.audio_channels != 2:
        raise RuntimeError("Unexpected model input format.")
    return model.eval()


def normalisation(audio):
    # Match Demucs' mono reference, with stereo RMS for phase-inverted audio.
    total = squares = energy = 0.
    for start in range(0, len(audio), 262144):
        block = audio[start:start + 262144].astype(np.float64)
        ref = block.mean(axis=1)
        total += ref.sum()
        squares += (ref * ref).sum()
        energy += (block * block).sum()
    mean = total / len(audio)
    scale = np.sqrt(max(0., squares - total * mean) / max(1, len(audio) - 1))
    rms = np.sqrt(energy / (2 * len(audio)))
    return mean, max(scale, rms * 1.e-4, 1.e-9), rms


def separate(model, device, audio, roles, files, progress=None):
    # One forward pass always estimates all six outputs. Selecting fewer
    # instruments only changes which channels we retain after inference.
    indexes = [model.sources.index(SOURCES[name]) for name in roles]
    width = int(model.segment * model.samplerate)
    hop = width // 4
    length = len(audio)
    mean, scale, rms = normalisation(audio)
    pos = np.arange(width, dtype=np.float32)
    weights = np.minimum(pos + 1, width - pos) / width
    accum = np.zeros((len(roles), width, 2), dtype=np.float32)
    sums = np.zeros(width, dtype=np.float32)
    # Centre short clips. Longer recordings use 75% overlap with extra
    # boundary context. Flush completed samples as each window advances.
    offsets = range(-width // 2, length, hop)
    label = torch.cuda.get_device_name() if device == "cuda" else "CPU"
    model.to(device)
    last_percent = -1
    for step, offset in enumerate(offsets):
        percent = 12 + int(83 * step / len(offsets))
        if percent != last_percent:
            if progress:
                progress(step / len(offsets))
            else:
                report(percent, f"Separating on {label} ({step+1}/{len(offsets)})")
            last_percent = percent
        left, right = max(0, offset), min(length, offset + width)
        valid = slice(left - offset, right - offset)
        if rms > 0:
            chunk = np.zeros((2, width), dtype=np.float32)
            chunk[:, valid] = (audio[left:right].T - mean) / scale
            estimate = model(torch.from_numpy(chunk).unsqueeze(0).to(device))[0]
            out = estimate[indexes].transpose(1, 2).cpu().numpy()
            accum += out * weights[None, :, None]
            del estimate, out
        sums += weights
        end = min(length, offset + hop)
        if end > left:
            section = slice(left-offset, end-offset)
            for channel, dest in enumerate(files):
                block = accum[channel, section] / sums[section, None]
                np.asarray(block * scale + mean, dtype="<f4").tofile(dest)
        accum[:, :-hop] = accum[:, hop:]
        accum[:, -hop:] = 0
        sums[:-hop] = sums[hop:]
        sums[-hop:] = 0


def main(roles):
    guard = "Bass:guard" in roles
    kim = "Vocals:kim" in roles
    guard_strings = "Strings:guard" in roles
    mega = [name for name in ("Keyboards", "Strings") if name + ":mega" in roles or
            (name == "Strings" and guard_strings)]
    overrides = {"Bass:guard": "Bass", "Vocals:kim": "Vocals"}
    overrides.update({name + ":mega": name for name in mega})
    overrides["Strings:guard"] = "Strings"
    roles = [overrides.get(role, role) for role in roles]
    if not roles or len(set(roles)) != len(roles) or set(roles).difference(SOURCES, mega):
        raise ValueError("Invalid instrument selection.")
    audio = np.memmap("input.f32", dtype="<f4", mode="r").reshape(-1, 2)
    sys.path.insert(0, str(ROOT))
    global torch, HTDemucs, load_model
    import torch
    from demucs.htdemucs import HTDemucs
    from demucs.states import load_model

    torch.set_num_threads(min(6, torch.get_num_threads()))
    torch.manual_seed(0)
    with torch.inference_mode():
        devices = ["cuda", "cpu"] if torch.cuda.is_available() else ["cpu"]
        if guard or kim or mega:
            import alternatives
        for device in devices:
            try:
                if guard or kim or mega:
                    alternatives.run(sys.modules[__name__], device, audio, roles, guard, kim, mega, guard_strings)
                else:
                    report(9, "Checking local HTDemucs 6s weights…")
                    with ExitStack() as stack:
                        files = [stack.enter_context(open(role + ".f32", "wb")) for role in roles]
                        separate(load_checkpoint(), device, audio, roles, files)
                report(96, f"Finished on {device.upper()}")
                return
            except RuntimeError as error:
                if device != "cuda":
                    raise
                print(f"GPU unavailable: {error}", file=sys.stderr)
                report(10, "GPU unavailable. Retrying on CPU…")
            torch.cuda.empty_cache()


if __name__ == "__main__":
    try:
        report(5, "Starting local separation engine…")
        import numpy as np
        main(sys.argv[1:])
    except Exception as error:
        print(f"{type(error).__name__}: {error}", file=sys.stderr)
        sys.exit(1)
