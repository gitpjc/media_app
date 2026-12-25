"""Local specialist models. Run sequentially in the isolated stem job folder."""

import gc
import hashlib
import sys
from contextlib import ExitStack
from pathlib import Path

import numpy as np
import torch
import yaml

MODELS = Path(__file__).resolve().parent / "models"
sys.path.append(str(MODELS))


def weights(name, digest):
    with (MODELS / name).open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != digest:
            raise ValueError(f"Unexpected checkpoint for {name}")
        stream.seek(0)
        return torch.load(stream, map_location="cpu", weights_only=True)


def sc_former():
    from scnet_roformer import SCNetRoformer

    config = (MODELS / "model.yaml").read_bytes()
    if (
        hashlib.sha256(config).hexdigest()
        != "b266174fc1333a3335f9808293d896df8878e7a73c0435b8bd1ea85e8f77de17"
    ):
        raise ValueError("Unexpected SC-Former configuration.")
    params = yaml.safe_load(config.decode().replace("!!python/tuple", ""))["model"]
    model = SCNetRoformer(**params)
    model.load_state_dict(
        weights(
            "model.ckpt",
            "34e1d65708d77491012aeeda3c0a84a6e8da67bc967c75bc2fabcb7ed541f3cb",
        )
    )
    return model.eval()


def kim_vocals():
    from mel import MelBandRoformer

    model = MelBandRoformer(
        dim=384,
        depth=6,
        stereo=True,
        num_stems=1,
        time_transformer_depth=1,
        freq_transformer_depth=1,
        num_bands=60,
        dim_head=64,
        heads=8,
        attn_dropout=0.0,
        ff_dropout=0.0,
        flash_attn=True,
        stft_hop_length=441,
        mask_estimator_depth=2,
        match_input_audio_length=True,
    )
    model.load_state_dict(
        weights(
            "mel.ckpt",
            "87201f4d31afb5bc79993230fc49446918425574db48c01c405e44f365c7559e",
        )
    )
    return model.eval()


def mega_model(roles):
    from bs_roformer import BSRoformer

    config = (MODELS / "mega.yaml").read_bytes()
    if hashlib.sha256(config).hexdigest() != "7e198062a251587088adb91215a4f44ab59e67bd62fcc805cf54d6e7dfc51103":
        raise ValueError("Unexpected Mega 53 configuration.")
    cfg = yaml.safe_load(config.decode().replace("!!python/tuple", ""))
    names = cfg["training"]["instruments"]
    # The general Keys output already includes organ. Summing overlapping
    # specialist outputs would double notes shared by multiple estimates.
    # Mega's broad "strings" output also includes plucked electric guitar.
    outputs = {"Keyboards": "keys", "Strings": "bowed_strings"}
    heads = {names.index(outputs[role]): i for i, role in enumerate(roles)}
    path = MODELS / "mega.ckpt"
    with path.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != "c62820893bbf86d4e734f966bd142d9157cfc8bb8e79e9d8f9ea553f3ff3519f":
            raise ValueError("Unexpected Mega 53 checkpoint.")
    # Map the release on CPU. Only materialise the shared network and requested heads.
    state = torch.load(path, map_location="cpu", weights_only=True, mmap=True)
    selected = {}
    for key, value in state.items():
        if key.startswith("mask_estimators."):
            _, index, suffix = key.split(".", 2)
            if int(index) not in heads:
                continue
            key = f"mask_estimators.{heads[int(index)]}.{suffix}"
        selected[key] = value
    params = cfg["model"]
    params["num_stems"] = len(heads)
    model = BSRoformer(**params)
    model.load_state_dict(selected)
    return model.eval()


def predict(model, device, audio, paths, progress, bass=False, *, refinement=False):
    # The adaptive strings pass uses 50% overlap. All other passes use 75%.
    size = 352800
    hop = size // 2 if refinement else size // 4
    window = np.hanning(size).astype("f")[:, None]
    sums = np.zeros_like(window)
    accum = np.zeros((size, len(paths), 2), "f")
    offsets = range(-size // 2, len(audio), hop)
    model.to(device)
    with ExitStack() as stack:
        files = [stack.enter_context(open(path, "wb")) for path in paths]
        for step, offset in enumerate(offsets):
            progress(step / len(offsets))
            left, right = max(0, offset), min(len(audio), offset + size)
            block = np.pad(
                audio[left:right],
                ((left - offset, offset + size - right), (0, 0)),
                mode="reflect",
            )
            batch = torch.from_numpy(block.T.copy())[None].to(device)
            if bass:
                estimate = model(batch, active_stem_ids=[model.sources.index("bass")])[0]
            else:
                estimate = model(batch)[0]
            if estimate.ndim == 2:
                estimate = estimate.unsqueeze(0)
            samples = estimate.permute(2, 0, 1).cpu().numpy()
            if samples.shape != accum.shape or not np.isfinite(samples).all():
                raise ValueError("Invalid specialist output.")
            accum += samples * window[:, None]
            sums += window
            if offset >= 0:
                count = min(hop, len(audio) - offset)
                for i, out in enumerate(files):
                    (accum[:count, i] / sums[:count]).tofile(out)
            for buf in (accum, sums):
                buf[:-hop] = buf[hop:]
                buf[-hop:] = 0


def run(engine, device, audio, roles, guard, kim, mega, guard_strings=False):
    standard = [
        role
        for role in roles
        if not ((guard and role == "Bass") or (kim and role == "Vocals") or role in mega)
    ]
    # Both guards can share one guitar estimate, even without a guitar export.
    if guard_strings and Path("Strings.wav").is_file():
        mega = [role for role in mega if role != "Strings"]
    if (guard or guard_strings) and "Guitar-Combined" not in standard and not Path("Guitar-Combined.wav").is_file():
        standard.append("Guitar-Combined")
    stages = int(bool(standard)) + 3 * guard + kim + bool(mega) + guard_strings
    stage = 0

    def pcm(name):
        # CueSlice's private cache uses a fixed 44-byte header and stereo float32.
        cache = Path(name + ".wav")
        if cache.is_file():
            return np.memmap(cache, mode="r", dtype="<f4", offset=44).reshape(audio.shape)
        return np.memmap(name + ".f32", mode="r", dtype="<f4").reshape(audio.shape)

    def begin(label):
        nonlocal stage
        gc.collect()
        if device == "cuda":
            torch.cuda.empty_cache()
        stage += 1

        def progress(fraction):
            engine.report(
                8 + int(87 * (stage - 1 + fraction) / stages),
                f"{label} ({stage}/{stages})",
            )

        progress(0)
        return progress

    if standard:
        progress = begin("HTDemucs 6s")
        with ExitStack() as stack:
            files = [
                stack.enter_context(open(role + ".f32", "wb")) for role in standard
            ]
            engine.separate(
                engine.load_checkpoint(), device, audio, standard, files, progress
            )

    if guard:
        import bass_guard

        progress = begin("HTDemucs4 FT Bass")
        with torch.serialization.safe_globals(
            [
                np.core.multiarray.scalar,
                np.dtype,
                np.dtypes.Float64DType,
                np.dtypes.Float32DType,
                np.dtypes.Int64DType,
            ]
        ):
            model = engine.load_checkpoint(
                MODELS / "d12395a8-e57c48e6.th",
                "e57c48e6b0e38af4f7118d7bd08c49f0a0c0edf7d09143bdd902ea0d237303e6",
            )
        with open("ft.f32", "wb") as out:
            engine.separate(model, device, audio, ["Bass"], [out], progress)
        del model
        progress = begin("SC-Former Small")
        predict(sc_former(), device, audio, ["sc.f32"], progress, bass=True)
        progress = begin("SC Guitar Guard")

        with open("Bass.f32", "wb") as out:
            bass_guard.render(
                audio, pcm("sc"), pcm("ft"), pcm("Guitar-Combined"), out, progress
            )

    if kim:
        progress = begin("Mel-Band RoFormer (Kim)")
        predict(kim_vocals(), device, audio, ["Vocals.f32"], progress)

    if mega:
        progress = begin("MVSep Mega 53 · " + " + ".join(mega))
        paths = ["bowed.f32" if guard_strings and role == "Strings" else role + ".f32" for role in mega]
        predict(mega_model(mega), device, audio, paths, progress)

    if guard_strings:
        import strings_guard

        progress = begin("Adaptive Pre-Guard 2")
        model = None

        def refine(samples, path, report):
            nonlocal model
            if model is None:
                model = mega_model(["Strings"])
            predict(model, device, samples, [path], report, refinement=True)

        strings_guard.run(audio, progress, refine)
