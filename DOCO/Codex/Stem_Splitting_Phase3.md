# Phase 3 — Testing stem cleanup without changing CueSlice

16 December 2026 · Windows 11 · CueSlice 0.26.0 · [Previous listening benchmark](Stem_Seperation_Quality_Progress.md)

## Decision

**Keep the production separator and cache unchanged.** The saved FLACs reproduced the cached float WAVs within ordinary 16-bit rounding. Aggressive gating cleaned up two vocal noises but cut the preceding tail and made a weak bass note weaker. An experimental vocal-only edit preserved more quiet detail. It merits a listening test on more recordings before any integration.

### Listen in CueSlice

Open `Sessions/Vocal cleanup test (CueSlice Session)/Vocal cleanup test-CueSlice-session.json` from **File → Open session…**. Press Play. The saved loop runs from **01:43.500 to 01:51.000**. Use the A and B keys during playback.

| Source in this test only | Material |
|---|---|
| A · CueSlice | Unmodified CueSlice vocal from the supplied session |
| B · Imported | The same vocal with experimental gap attenuation. B contains no Moises audio in this test. |
| Original | Full unseparated recording for musical context |

First listen for the end of the sustained vocal around 01:44.180–01:44.780. Then listen for the two pitched remnants near **01:45.580** and **01:48.080**. Compare at the same playback volume. Listen for shortened breaths, abrupt changes in background sound and pumping. The quieter artifacts remain faintly audible in boosted previews. A lower reading alone cannot establish better separation.

For a second check, audition 00:26–00:27, 00:37–00:38, 03:15–03:17, 03:54–03:55 and 04:01–04:03. These include quiet passages or disagreements between the two original separators. Check at normal and reduced drill speeds. Record preferences before deciding on a default.

This is a separate local listening session. The test uses the supplied recording and vocals only. Both tracks have unity level, no timing offset and no loudness matching. The session was verified with the 0.26.0 session reader and audio decoder. Each side yielded 360,000 stereo frames for the 7.5-second loop at 48 kHz. Reopening the original session restores the original comparison immediately.

## What was measured

The supplied folder was `Sessions/07 - Time On My Hands (CueSlice Session)`. Its JSON was saved by 0.26.0 on 16 December at 21:43:21 Sydney time. All nine audio files matched their saved SHA-256 values. The saved interval was 78.080–111.433 seconds, or 1,470,867 frames at 44.1 kHz. This interval is **34 frames longer** than the earlier ten-file comparison. The numbers here come from the supplied full-length session.

The original and CueSlice files were stereo 44.1 kHz, 16-bit FLAC. Imported files were stereo 48 kHz, 24-bit FLAC. The imported tracks were resampled in memory to 44.1 kHz for comparisons. Only common time windows were scored because some imported files end early. All timing offsets were zero. No derived gain used information from the imported tracks.

### Check 1 — Is the export introducing distortion?

Compared every decoded channel sample against the matching full-length cache for `07 - Time On My Hands.flac`, engine `htdemucs-5c90dfd2-34c22ccb-fp32-ola75-v1`. Each pair contained 11,014,144 stereo frames. Subtract the decoded FLAC from the 32-bit float WAV without gain changes or resampling.

| Stem | Full recording error, dBFS RMS | Selection error, dBFS RMS | Largest difference in 16-bit steps |
|---|---:|---:|---:|
| Bass | −100.94 | −101.10 | 0.5 |
| Drums | −101.10 | −101.10 | 0.5 |
| Guitar (Combined) | −101.10 | −101.10 | 0.5 |
| Vocals | −101.05 | −101.10 | 0.5 |

No sample exceeded half a quantisation step. On this session, the audible artifacts were already present before export. This check covers raw stems saved at the original rate. It does not test output devices, speed changes, pitch shifts or every resampling path.

### Check 2 — Can a conventional gate help?

Used the bundled [FFmpeg agate filter](https://ffmpeg.org/ffmpeg-filters.html#agate) on the full CueSlice bass and vocals separately. Settings were RMS detection, maximum stereo linking, 5 ms attack, 120 ms release and knee 2. Threshold and maximum reduction in dB were converted to linear amplitude factors. Figures below are stereo RMS in dBFS. The tail, gap and bass columns use 26.1–26.7 s, 27.4–32.6 s and 24.80–25.05 s relative to the selection start.

| Threshold, ratio, maximum cut | Vocal tail | Vocal gap | Quiet vocal windows reduced over 3 dB | Bass note |
|---|---:|---:|---:|---:|
| Untreated CueSlice | −43.15 | −56.71 | 0 / 461 | −57.40 |
| −48 dB, 2 to 1, 12 dB | −43.16 | −56.90 | 0 / 461 | −58.04 |
| −42 dB, 2 to 1, 12 dB | −43.30 | −57.52 | 13 / 461 | −61.79 |
| −36 dB, 2 to 1, 12 dB | −43.44 | −59.35 | 133 / 461 | −68.15 |
| −36 dB, 6 to 1, 36 dB | −43.57 | −61.33 | 178 / 461 | −85.52 |
| −30 dB, 6 to 1, 36 dB | −52.79 | −92.71 | 321 / 461 | −93.40 |
| Imported comparison | −37.24 | −79.41 | — | −26.04 |

The most aggressive setting reduced the vocal gap by 36 dB and cut the tail by 9.64 dB. A gate cannot recreate missing bass sustain or remove interference underneath louder singing. **Do not apply a general gate to the bass.** Moises [describes its separation features](https://moises.ai/features/stem-separation/) without establishing that it uses a gate. The comparison does not identify its internal processing.

### Check 3 — Protect quiet phrases before reducing vocal gaps

The experiment uses a single gain curve for both channels. It only attenuates the supplied vocal. It does not change pitch, timing, source assignments or the other instruments.

1. Measure stereo RMS in consecutive 20 ms windows (882 frames). Mark a window active when it reaches −36 dBFS.
2. Also protect quieter sustained sounds when at least 10 of the 20 nearby windows reach −50 dBFS. This uses a centred 400 ms count.
3. Leave 200 ms before and 600 ms after activity at unity gain. Fade down over the following 200 ms and back up over the 100 ms before the protected interval. Cap attenuation at 18 dB. Where fades overlap, use the smaller cut.
4. Interpolate attenuation in dB between window centres, apply it to the full-resolution samples, round to 16-bit PCM and encode FLAC. Both tracks retain the same frame count.

| Measurement | A · Raw | B · Experimental |
|---|---:|---:|
| Vocal tail, 26.1–26.7 s | −43.15 | −43.15 |
| Vocal gap, 27.4–32.6 s | −56.71 | −74.70 |
| First remnant, 27.50–27.75 s | −48.06 | −66.06 |
| Second remnant, 30.00–30.25 s | −45.99 | −63.99 |

**Full-song checks.** Among 12,412 common 20 ms windows, 461 had both vocals between −50 and −35 dBFS and 5,121 had both at or above −30 dBFS. The experimental gain curve reduced none of these by more than 3 dB. Omitting the quiet-phrase protection reduced 38 of the 461 quiet windows by more than 3 dB.

The screen also identified 635 windows where CueSlice was at least −55 dBFS while the imported vocal was below −70 dBFS. Only 43 of these were reduced by more than 3 dB. In 16 other windows the imported vocal exceeded −40 dBFS while the experiment attenuated an already faint CueSlice signal by over 3 dB. These counts are warning signs to review by ear, not isolated ground truth. The settings were tuned on this recording, so the measured improvement cannot be generalised.

## Follow-up — three short vocal gaps

Paul flagged these times on the full recording. The previous experimental gain curve left the first two selections sample-identical to the untreated vocal. The third had a difference signal of −91.45 dBFS RMS and the same overall level to two decimal places. All three are close to singing, where the phrase protection leaves little room for attenuation.

Open any of the three JSON files inside `Sessions/Three vocal gaps (CueSlice Session)`. Each recalls one exact selection on the same two vocal tracks. **A** is the untreated CueSlice vocal. **B** is the previous full-length cleanup with three additional manual fades. Both retain the original duration. This is a listening test of the trade-off, with no new automatic detection or production change.

| Session | Selection in seconds | Observation and manual test |
|---|---|---|
| Gap 1 | 19.827 → 22.407 | Singing surrounds a faint pitched remnant and a separate breath-like sound. Reduced 20.595–21.025 by up to 12 dB. Kept the airy sound at 21.05–21.34. |
| Gap 2 | 33.503 → 34.068 | A short tick or consonant tail precedes an apparent inhale. Reduced 33.534–33.775 by up to 12 dB. The breath-like sound around 33.80–33.92 is audible in both separators and was preserved. |
| Gap 3 | 41.659 → 42.750 | A percussive edge coincides with drums, followed by a pitched decay around 286 Hz, also strong in the preceding sung note. Reduced 41.740–42.315 by up to 15 dB. Listen for overly short vocal decay. |

All adjustments used smooth stereo-linked fades. In short windows inside the three edits the initial experimental RMS changed from −52.62 to −64.61, −56.17 to −68.15 and −51.85 to −66.85 dBFS respectively. Samples at 21.05–21.34, 33.80–33.92 and 42.40–42.60 stayed identical to the first experiment. The vocal, guitar and drum comparisons cannot conclusively separate natural reverb, breath and leakage. Check both the isolated result and the original context before using these cases as automatic cleanup targets.

### Paul's listening results

Paul compared the untreated CueSlice vocal (A) with the experimental edit labelled Imported (B). These observations refer to the manual cleanup experiment. They do not score Moises.

| Selection | Perceived improvement on B |
|---|---|
| 19.827 → 22.407 | Very slight |
| 33.503 → 34.068 | Very slight |
| 41.659 → 42.750 | Modest, the clearest of the three |

The 12–15 dB cuts applied only to brief parts of each loop. The first two edits deliberately preserved the breath-like sounds. The feedback does not establish whether those sounds should be removed. Keep the edits experimental. Avoid raising the gate threshold across the song on this evidence. Prioritise a comparison of raw separator outputs, including passages with active singing and weak bass sustain.

## Next model comparisons

**Bass first.** Evaluate a separate bass estimate rather than further attenuation. The local worker currently runs all six HTDemucs outputs with 75% overlap and keeps requested roles. Retain that exact path for baseline A. The following candidates were researched only. No new weights, models or Python packages were installed or invoked.

| Candidate | Reason to test | Constraint |
|---|---|---|
| [HTDemucs4 FT Bass, d12395a8](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md) | First proposed local bass comparison. A targeted checkpoint in the current model family limits integration changes. Compare the weak sustain and note attacks directly. | Verify the checkpoint, output mapping, exact inference recipe and use terms. [Meta's four-source FT ensemble](https://github.com/facebookresearch/demucs/blob/main/README.md) is distinct from one specialist checkpoint. |
| [SC-Former Small, release 1.0.24](https://github.com/ZFTurbo/Music-Source-Separation-Training/releases/tag/v1.0.24) | Compact alternative for bass and vocal comparisons. The release lists two training variants and an eight-second inference example. | Four stems only. No separate guitar output. Checkpoint size does not predict peak GPU memory. Verify release terms for the exact weights. |
| [Mel-Band RoFormer](https://arxiv.org/abs/2310.01809) and [BS-RoFormer vocal checkpoints](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md) | Test whether stronger voice isolation reduces bleed during singing while preserving breaths. | Compare exact checkpoints and configurations. Verify code and model terms independently. |
| [SCNet](https://github.com/thuhcsi/SCNet/blob/master/README.md), MDX variants and ensembles | Secondary options if the first trials fail. | Test one estimate at a time first. Combining independent estimates can double-count content and reduce reconstruction accuracy. |

On this PC the earlier inventory found an RTX A2000 with around 6 GiB VRAM. Start with one model and a batch of one. Record peak dedicated GPU memory, process memory, elapsed time and cleanup after every run. Keep CPU fallback available. The bundled Python environment and live model folder stay untouched during experiments. Use a separate worker environment and distinct cache key for each candidate and processing recipe. Never replace or average the baseline in place.

Before running another model, obtain explicit approval for that model and verify the checkpoint source, licence and checksum. Keep weights out of distribution pending review. Do not send recordings to online services.

### Criteria for adoption

- Use at least three additional recordings with different instrumentation, including exposed bass, quiet vocal endings, dense guitar and a passage without vocals. Keep this song as a development example.
- Compare raw and candidate tracks at matched listening levels with source identities hidden when possible. Listen at 1.00× and a slower practice speed. Rate bleed, note continuity, transients, distortion, stereo stability and natural decay separately. [Listener research](https://arxiv.org/abs/2507.06917) motivates checking audible quality alongside objective scores.
- Record per-song results, including losses. Compare reconstructed sums at unity gain and monitor peak levels and alignment. The prior four-stem reconstruction residual of −36.78 dBFS is specific to the earlier clip. Check the same interval when comparing numbers.
- Reject a default change if it clips wanted notes, removes audible breaths or attacks, shifts timing or increases distracting artifacts. Keep cleanup optional and bypassable if it helps only particular material. Preserve the baseline until Paul confirms a repeatable improvement.

## Rollback — verified before experimentation

The running app, source implementation, worker, weights, original session and generated cache were left in place. The local tag **`cueslice-v0.26.0-baseline`** points to **`59f5c78581844692e1a2b237b543a7e4edd2ca86`**. It has not been pushed.

1. **For this listening test**, open the original session in `Sessions/07 - Time On My Hands (CueSlice Session)`. The experiment is a different folder. No software rollback is required.
2. **For a future application regression**, close CueSlice and run `scratch/rollback-0.26.0-59f5c78/dist/CueSlice.exe` from the project. Keep its adjacent files together. The backup has its own settings and cache. Open the saved session to recover the exact stems without regenerating them.
3. **For source recovery**, extract `scratch/rollback-0.26.0-59f5c78/source.zip` into a new folder or use `git archive --format=zip --output=baseline-source.zip cueslice-v0.26.0-baseline` from the repository. This avoids discarding current edits. Git does not contain the bundled runtime, private sessions or weights.
4. **Verify before switching.** Compare the backup against its `SHA256.txt` manifest. All 15,451 copied files matched the corresponding live files at backup time. The separate executable passed its smoke test with the archived sources present. The existing audio quality checker also passed with the backup DLL path. No fresh GPU separation was performed.

| Component | SHA-256 |
|---|---|
| Source archive | `E4E1DFE60FF1B5004A33CA79D39E152A7780324A090C0616C55BBD90D48CD0AB` |
| CueSlice.exe | `E6AE1865308BDC805A9C09E7A2B5339418AFB133B86DE27AC41E1AEC8D72A603` |
| separate.py | `25569FEB5E087A7630B5038768C2FE0F4347EA22B0093CC820AA7E028A527582` |
| HTDemucs 6s weights | `34C22CCB381C6F9FDBF324F04E1E2FE21AAAF293F5DED163A162697FF9A02DDD` |

The backup is local, in the ignored scratch directory on the same disk. Preserve it when cleaning build files. It excludes personal settings, media cache, transient GPU cache, bytecode and superseded executables. Keep the supplied session folder separately. No external backup or publication was performed.

## 17 December 2026 — Local specialist trials

Paul approved two local model evaluations. The original 0.26.0 session and production worker are unchanged. CueSlice 0.26.1, commit `503fa6f`, can open the comparison sessions without installing either model. All experimental code and weights stay under the ignored project directory `scratch/phase3`. Keep these weights out of distribution.

### Listening setup

Open a JSON file in `Sessions/Specialist trials (CueSlice Session)`. **B always plays the new specialist.** A plays the untreated CueSlice stem except in the two files labelled **vs Moises**, where A plays Moises. In those two comparisons both rows are marked Imported. Neither Moises estimates nor manual cleanup edits were used as model input.

The input was the same full-length original FLAC in both runs. Verified SHA-256 `5babff35150df76f2b6fc3c992ef9a6c54e5757272f00e0db33f6fceb3827a1f`. The original contains 11,014,144 stereo frames at 44.1 kHz. Comparison FLACs use 16-bit PCM. The listening adjustment lowers the louder track using whole-song stereo RMS. Measurements below use unadjusted levels. No gate, EQ or manual fades were applied.

### Bass — mixed result

Open `Bass benchmark-CueSlice-session.json` for 01:18.080–01:51.433 and `Bass sustain-CueSlice-session.json` for 01:39.800–01:50.800. The B estimate uses [Meta's d12395a8 checkpoint](https://dl.fbaipublicfiles.com/demucs/hybrid_transformer/d12395a8-e57c48e6.th), the bass component of the [four-source fine-tuned model](https://github.com/facebookresearch/demucs/blob/main/demucs/remote/htdemucs_ft.yaml). Only bass was retained. The remaining components of the ensemble were not run.

The local runner used the existing worker's normalisation, 7.8-second windows, 75% overlap and full precision. A single RTX A2000 run took 31.55 seconds from model load through inference, with 538 MiB peak PyTorch allocation and 770 MiB reserved. The SHA-256 matched Meta's filename prefix. Full digest `e57c48e6b0e38af4f7118d7bd08c49f0a0c0edf7d09143bdd902ea0d237303e6`. The isolated loader used restricted deserialisation with NumPy scalar types explicitly allowed.

| Bass interval | A · HTDemucs 6s | B · FT Bass | Moises |
|---|---:|---:|---:|
| 01:18.080–01:51.433 | −19.32 | −19.18 | −19.16 |
| 01:42.880–01:43.130 | −57.40 | −44.12 | −26.04 |
| 01:45.580–01:45.830 | −23.80 | −31.35 | −25.06 |
| 01:48.080–01:48.330 | −26.90 | −25.74 | −22.09 |

All values are stereo dBFS RMS. The specialist retained 13.28 dB more signal in the weak passage at 01:42.880 but still trailed Moises by 18.08 dB. It was weaker than A at 01:45.580. In the listening previews the busy passage sounded slightly steadier, but the sustained notes still broke up and faded too quickly. Keep A as the default.

Across the common length of the two recordings, 6,799 non-overlapping 20 ms windows had Moises bass above −35 dBFS. A was over 12 dB quieter than Moises in 729 of those windows and B in 421. This measures disagreement with a comparator. It cannot distinguish missing bass from excess bleed in that comparator.

### Vocals — candidate for further listening

The [KimberleyJSN Mel-Band RoFormer checkpoint](https://huggingface.co/KimberleyJSN/melbandroformer/blob/main/MelBandRoformer.ckpt) matched the published SHA-256 `87201f4d31afb5bc79993230fc49446918425574db48c01c405e44f365c7559e`. The restricted loader matched all parameter keys. The trial used the [KimberleyJensen configuration](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/configs/KimberleyJensen/config_vocals_mel_band_roformer_kj.yaml) with a local adaptation of the [inference implementation](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/models/bs_roformer/mel_band_roformer.py). The adapter used NumPy for Slaney filter support, omitted optional runtime type decorators and used [rotary embeddings](https://github.com/lucidrains/rotary-embedding-torch). Inference used float32, one eight-second window at a time, reflected edges and 75% Hann overlap. This differs from the published batch and overlap defaults. The run took 157.45 seconds, with 1,711 MiB peak PyTorch allocation and 2,228 MiB reserved. These are allocator figures, not total GPU memory.

| Vocal interval in the full song | CueSlice | Specialist | Moises |
|---|---:|---:|---:|
| 01:18.080–01:51.433 benchmark | −21.61 | −21.58 | −21.71 |
| 01:44.180–01:44.780 vocal tail | −43.15 | −37.10 | −37.24 |
| 01:45.480–01:50.680 gap | −56.71 | −93.04 | −79.41 |
| 01:45.580–01:45.830 first remnant | −48.06 | −98.30 | −82.11 |
| 01:48.080–01:48.330 second remnant | −45.99 | Digital silence | −92.89 |
| 00:20.600–00:20.860 pitched remnant | −52.15 | −71.86 | −68.43 |
| 00:21.050–00:21.340 breath | −56.05 | −53.39 | −54.15 |
| 00:33.550–00:33.750 transition | −56.81 | −64.77 | −81.98 |
| 00:33.800–00:33.920 breath | −52.17 | −49.53 | −50.20 |
| 00:41.760–00:42.150 decay | −50.21 | −62.50 | −71.53 |
| 00:42.400–00:42.600 breath | −68.03 | −47.95 | −47.48 |

Units are stereo dBFS RMS. The second remnant window contained only zero samples in the encoded 16-bit file. The gap measured 36.33 dB quieter than the untreated CueSlice vocal. In mono listening previews both bleeps disappeared, the phrase ending remained audible, and the breath around 42.5 seconds was clearer. The specialist still left more sound than Moises in two short transitions. A very quiet gap alone does not show that the voice is more faithful.

Across the common length, 5,483 windows had Moises vocals below −70 dBFS. In those windows the number above −55 dBFS fell from 635 to 149. Among 5,756 windows where the reference exceeded −35 dBFS, the count more than 12 dB below it fell from 35 to 8. All window counts use 20 ms stereo RMS with the 48 kHz reference resampled to 44.1 kHz. The reference is an independent estimate, not an isolated studio track.

### Mixing risk and next steps

On the benchmark selection, subtracting the four-stem unity sum from the original yielded −36.78 dBFS for the current separator, −31.09 with just the bass replaced, −31.63 with just vocals replaced and −29.18 with both replaced. Pre-limiter peaks were 1.005, 1.020, 1.066 and 1.081 respectively. These are offline sums. Neither individual specialist file clipped. Mixing independent estimates can duplicate or omit material. Keep both candidates separate from production. Test vocals on more songs and evaluate the backing track with vocals muted before considering integration.

### Paul's listening decision

Paul listened to all nine comparisons and heard an improvement. No numerical scores were assigned.

- **Vocals — retain Mel-Band RoFormer unchanged for now.** Paul found it very close to Moises AI on this recording. Further vocal tuning is on hold. Check how the backing track sounds with vocals muted before any production integration.
- **Bass — keep looking.** Paul found HTDemucs4 FT Bass less clear and less well defined than Moises AI. He still heard distortion and artifacts absent from the Moises comparison. Keep the specialist as a comparison point and leave the production bass model unchanged.

**Resume with bass.** Reuse Bass benchmark, Bass sustain and Bass vs Moises. Listen for clear note attacks in the busy section and smooth, complete note tails in the exposed passage. Rate distortion and bleed separately. A quieter gap is insufficient if a note breaks up or disappears.

All nine JSON files passed CueSlice's session reader, SHA-256 verification and both sides of loop decoding. Keep this folder together. The separate original session is unchanged.

Local runners and logs are in `scratch/phase3` (`bass.py`, `vocal.py`, `compare.py`, `reference.py`). The specialist FLAC SHA-256 prefixes are `fc08ccbf5b70` for bass and `567af06f9337` for voice. The baseline worker digest still matches the rollback record. This evaluation did not replace the current app, modify its cache or distribute any weights.

### Bass round 2 — 17 December 2026

Open a JSON from `Sessions/Bass round 2 (CueSlice Session)` in CueSlice 0.26.1 via **File → Open session…**. Keep the folder together. A is the named comparator and B always plays SC-Former Small. Both external tracks can appear as Imported. The sessions use the original full-length `07 - Time On My Hands.flac`, matched whole-track RMS over the common duration, zero offset and normal speed and pitch. All six passed file hash checks, session loading and loop decoding on both sides.

| A | Benchmark 01:18.080–01:51.433 | Sustain 01:39.800–01:50.800 |
| --- | --- | --- |
| CueSlice HTDemucs 6s | Benchmark CueSlice vs SC-Former-CueSlice-session.json | Sustain CueSlice vs SC-Former-CueSlice-session.json |
| HTDemucs4 FT Bass | Benchmark FT vs SC-Former-CueSlice-session.json | Sustain FT vs SC-Former-CueSlice-session.json |
| Moises | Benchmark Moises vs SC-Former-CueSlice-session.json | Sustain Moises vs SC-Former-CueSlice-session.json |

In short mono listening checks, SC-Former carried the low note through 01:42.880 much more smoothly than FT. Moises still sounded more even through the decay and more distinct on the attacks around 01:21–01:25.

#### Listening follow-up and regression tests

Paul found the full selection close overall. Moises sounded slightly louder and clearer with better note definition. SC-Former sounded muddier. Both reported problems were audible in a repeat listening check. These figures use the benchmark session's playback gains (Moises 0.911505, SC-Former 1.0) and stereo RMS in dBFS. The full selection averaged −19.97 and −20.05 respectively.

| Range | Moises | SC-Former | Observation |
| --- | ---: | ---: | --- |
| 01:29.459–01:30.696 | −19.21 | −19.70 | Brief dip of 4.05 dB at 01:29.559–01:29.659. The 223 Hz harmonic is also about 4 dB weaker across the passage. |
| 01:34.989–01:35.453 | −19.79 | −36.04 | Note nearly lost. The deficit reaches 21.61 dB over 01:35.089–01:35.289. |
| 01:37.780–01:38.100 | −19.92 | −35.53 | Additional audible dropout. |
| 01:39.160–01:39.490 | −21.39 | −36.51 | Additional audible dropout. |

The raw SC-Former output and decoded FLAC agreed within half a 16-bit step from 01:28 to 01:37. The loss precedes encoding and playback. Both Demucs versions retained the note at 01:34.989. Test FT as a fallback for missing notes while protecting the SC-Former sustain at 01:42.880. Recheck bleed and the backing mix before adopting any change.

| Bass file | 01:42.880–01:43.130 | 01:45.580–01:45.830 | 01:48.080–01:48.330 | Weak active windows | Louder quiet windows |
| --- | ---: | ---: | ---: | ---: | ---: |
| CueSlice-Bass.flac | −57.40 | −23.80 | −26.90 | 729 | 7 |
| HTDemucs4 FT Bass.flac | −44.12 | −31.35 | −25.74 | 421 | 1 |
| SC-Former Bass.flac | −27.18 | −24.72 | −21.88 | 408 | 6 |
| Imported-Bass.flac (Moises) | −26.04 | −25.06 | −22.09 | — | — |

Levels are stereo RMS in dBFS before matching. Of 6,799 common 20 ms windows with Moises above −35 dBFS, weak windows fall more than 12 dB below Moises. Of 3,266 with Moises below −70 dBFS, louder windows exceed −55 dBFS. These measure disagreement only. Neither count establishes distortion or bleed. Five active alignment checks were within three samples at 44.1 kHz.

**Keep experimental.** Replacing bass alone on the benchmark raised the four-stem reconstruction residual from −36.78 to −27.48 dBFS and the unity-sum peak from 1.005 to 1.027 before limiting. The solo file did not clip. Check the bass-muted backing and additional songs before considering integration. The existing separator, vocal trial and previous sessions remain unchanged.

Local run with [ZFTurbo SC-Former Small v1.0.24](https://github.com/ZFTurbo/Music-Source-Separation-Training/releases/tag/v1.0.24) trained on MUSDB18HQ and MoisesDB. Runner `scratch/phase3/scformer/run.py` used bass only, float32 inference, reflected edges, eight-second windows, 75% Hann overlap and batch size one. No gate or EQ. RTX A2000 inference took 26.94 seconds with peak allocated PyTorch memory of 379 MiB. The 16-bit stereo FLAC retains all 11,014,144 frames. Checkpoint SHA-256 begins `34e1d65708d7` and output SHA-256 begins `b37a76683ee5`. Weights remain local.

### StemDeck listening comparison — Time On My Hands

The three supplied files in `Sessions/StemDeck_Stems` share the prefix `07_Time_On_My_Hands_StemDeck_` and end in `bass.mp3`, `drums.mp3` and `vocals.mp3`. Each decoded to 11,014,144 stereo frames at 44.1 kHz. Correlation checks supported zero timing offset. The 128 kbps MP3 exports limit comparisons of subtle texture against FLAC. StemDeck version, model choices and processing settings are unknown.

Five portable CueSlice 0.26.1 comparisons are in `Sessions/StemDeck comparisons (CueSlice Session)`. A is the comparator named in the JSON filename and B is StemDeck. The four benchmark sessions loop 01:18.080–01:51.433. Bass Notes loops 01:28.900–01:44.800. Each passed session loading, file hash checks and decoding of both sides. Playback gains match RMS over the common duration. Listening used short mono excerpts. The table uses original stereo RMS in dBFS before matching, so Moises differs from the gain-adjusted table above.

| Bass passage | Moises | StemDeck | SC-Former | HTDemucs4 FT |
| --- | ---: | ---: | ---: | ---: |
| 01:29.459–01:30.696 | −18.41 | −20.94 | −19.70 | −18.02 |
| 01:34.989–01:35.453 | −18.99 | −21.80 | −36.04 | −19.02 |
| 01:37.780–01:38.100 | −19.12 | −19.17 | −35.53 | −17.69 |
| 01:39.160–01:39.490 | −20.58 | −34.30 | −36.51 | −18.20 |
| 01:40.180–01:40.600 | −28.70 | −58.63 | −30.43 | −27.60 |
| 01:42.980–01:43.380 | −28.29 | −70.78 | −32.33 | −41.07 |

StemDeck preserved two notes SC-Former lost but sounded rougher and cut off the last two sustained notes. Of 6,799 active Moises bass windows, 725 were over 12 dB quieter in StemDeck, 729 in CueSlice, 421 in FT and 408 in SC-Former. Similar counts cannot identify the model. Prioritise testing FT for selective recovery while protecting SC-Former's sustain. Check for bleed before accepting louder estimates.

StemDeck vocals sounded close to Moises around 01:22 and avoided the two obvious CueSlice noises near 01:45.572 and 01:48.137. Across 5,483 quiet Moises windows, 325 exceeded −55 dBFS in StemDeck versus 149 for Mel-Band and 635 for CueSlice. Keep Mel-Band as the vocal candidate. Drums sounded close in the two excerpts around 01:22 and 01:35.5, with slightly brighter cymbals in StemDeck. No clear drum winner. All counts use the earlier 20 ms criteria and measure disagreement with Moises only.

### Bass round 3 — 21 December 2026

**StemDeck update.** Paul regenerated the same recording in v0.22.5 with WAV storage and reported selecting Best (two shifted passes). The settings show six-stem HTDemucs for bass, guitar and drums and Kim Mel-Band RoFormer for vocals. The new 44.1 kHz stereo WAVs differ from the previous MP3 exports. The earlier bass, drums and vocal WAVs matched the decoded MP3s sample for sample. Weak bass windows fell from 725 to 667. Storage and separation settings changed together, so their individual contributions are unknown.

**Test material.** Same full original FLAC, CueSlice 0.26.1, unchanged production separator. Reused the verified unshifted float outputs as pass one. For each model, prepend reflected audio of 11,381, 5,227, 18,041, 2,873, 14,213, 8,309 and 21,187 stereo frames respectively, run inference and remove the prepend. Average the first 2, 4 or 8 aligned estimates per model in float32 before FLAC encoding. Fixed offsets make this a repeatable test of shift averaging. Moises and StemDeck are listening and measurement references only. No timestamps or reference audio drive the hybrid.

**Three combinations tested.** A simple average gave 262 weak windows with one pass per model. A full-band crossfade moves from SC-Former to FT as FT becomes 2–10 dB stronger. It restored notes but sometimes added a rough edge. The selective hybrid keeps SC-Former and blends in strong FT frequency components below 500 Hz when FT leads by 1–8 dB. Both use 10 ms energy steps with a smoothed envelope and reduce intervention in quiet passages. The selective blend uses 4,096-sample Hann windows, 512-sample hops and the same weights for both stereo channels.

| Passes per model | FT | SC-Former | Full-band blend | Selective blend |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 421 | 408 | 170 | 158 |
| 2 | 421 | 400 | 170 | 159 |
| 4 | 425 | 391 | 169 | 157 |
| 8 | 423 | 388 | 171 | 158 |

Counts use the same 6,799 active Moises windows and 12 dB deficit threshold before matching. Adjacent windows can belong to one note. These figures measure agreement with Moises and do not establish isolation quality.

**Listening candidate — four passes per model.** At 01:34.989, 01:37.780 and 01:39.160 the SC-Former deficits of 16.2, 15.6 and 15.1 dB became surpluses of 0.1, 1.6 and 2.0 dB after level matching. The recovered notes sound more continuous. At 01:29.459 the average is close but the attack still sounds softer than Moises. The tail at 01:42.980 remains about 3.5 dB down. The later phrase around 03:29.580 also improves. Outside the benchmark the count fell from 291 to 113 weak windows on this recording.

**Trade-offs.** Active windows exceeding Moises by over 6 dB rose from 19 to 36 versus unshifted SC-Former. Check for extra sound near 02:24.600. Six quiet windows exceeded −55 dBFS for both versions. On the benchmark, combining the new bass with CueSlice's existing guitar, drums and vocals gave a −28.74 dBFS residual and a 1.027 peak before limiting, versus −36.78 dBFS and 1.005 for production. No individual candidate clipped. The summed mix needs headroom and a separate check for overlap. Test more songs before changing the app.

**Reproduction.** Local runners, outputs and measurements are under `scratch/phase3/round3`. The portable listening set is `Sessions/Bass round 3 (CueSlice Session)`. Keep all its files together. A and B follow the order in the session name. Sessions 01–06 put the four-pass selective hybrid on B. Session 07 compares blending methods. Sessions 08–09 compare hybrid pass counts and 10–15 compare each individual separator with its one-pass result. Playback uses matched common-duration RMS, no offsets and the original speed and pitch.

All 15 sessions passed CueSlice's session reader, hash checks and both sides of loop decoding. Individual FLACs were compared with the floating point estimates within half a 16-bit step. The seven new passes took 212 seconds for FT and 204 seconds for SC-Former. Peak PyTorch allocations were 538 and 379 MiB respectively on the RTX A2000. The small variation between pass counts does not establish an advantage for four passes across songs. One pass per model remains worth comparing.

#### Paul's round 3 listening feedback

Name both sources in every listening comparison. Here B is the four-pass selective hybrid (SC-Former Small with HTDemucs4 FT Bass recovery).

| Session | A | B | Listening decision |
| --- | --- | --- | --- |
| 01 | Moises AI | Four-pass hybrid | Paul preferred Moises overall. |
| 02 | SC-Former Small | Four-pass hybrid | Hybrid retained missing notes better. |
| 03 | StemDeck Best (HTDemucs 6s) | Four-pass hybrid | Hybrid had noticeably less distortion. |
| 04 | SC-Former Small | Four-pass hybrid | Paul heard the recovered note near 03:29.580. |
| 05 | Moises AI | Four-pass hybrid | No audible bleed reported in either. Moises notes sounded more defined and a little louder. |
| 06 | HTDemucs4 FT Bass | Four-pass hybrid | Paul preferred FT for note definition and the sliding sounds following the last three attacks. |

**05 — Moises AI vs four-pass hybrid.** The flagged gap is 02:24.620–02:24.760, just before the next attack. With session gains the stereo RMS is −47.93 dBFS for Moises and −35.16 for the hybrid. The shared 190–202 Hz content with the imported guitar warrants checking, but no distinct instrument was identifiable by ear. Classify this as a level difference with unconfirmed bleed. Over the whole six-second loop the hybrid averages 0.41 dB higher. Average level does not measure how clearly an attack stands out.

**06 — HTDemucs4 FT Bass vs four-pass hybrid.** Recheck 01:43.000–01:43.450, 01:45.700–01:46.150 and 01:48.400–01:48.850. The higher trailing sound is much weaker in the hybrid, especially after the first attack. Both Moises bass and guitar contain energy near 300 Hz here. Evaluate the movement and decay by ear alongside the original mix before deciding which harmonics to restore. Preserve the lower sustain and the recovered notes in sessions 02 and 04.

### Bass round 4 — 21 December 2026

Paul specifically replayed 02:24.620–02:24.760 in Moises AI vs the round 3 selective hybrid and heard no bleed. Treat the level difference alone as inconclusive. No change targeted this gap.

Both new candidates use the single HTDemucs4 FT Bass pass Paul preferred in session 06 and the four-pass SC-Former Small average. These are full-song experiments on the original Time On My Hands recording. Neither uses reference audio or manually chosen timestamps to produce the separation. The FT pass count also changed from the round 3 hybrid, so listening differences include both changes.

- **FT primary** keeps HTDemucs4 FT Bass as the base, borrowing strong low frequencies below 360 Hz from SC-Former Small where FT drops away. Very weak isolated FT components are gently reduced.
- **SC harmonic** keeps SC-Former Small as the base, borrowing strong HTDemucs4 FT Bass components up to 950 Hz independently of the overall note level. This lets higher partials through even while the low note is strong. The method does not identify an instrument from pitch alone.

Both use shared stereo weights, a 4,096-sample Hann window and a 512-sample hop, with no gain boost or peak limiting. The two full-length 44.1 kHz stereo FLAC files were checked against their floating point estimates to half a 16-bit step.

| Bass estimate | Weak windows | Weak outside benchmark | Over 6 dB louder in active windows | Quiet-window excess | Mix residual dBFS | Mix peak |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Round 3 selective hybrid | 157 | 113 | 36 | 6 | −28.74 | 1.027 |
| FT primary | 144 | 107 | 53 | 4 | −30.90 | 1.078 |
| SC harmonic | 131 | 94 | 48 | 6 | −29.74 | 1.052 |

Same thresholds and unity mix as round 3. Individual peaks were 0.535 and 0.552. Both mixes would need headroom. Fewer weak windows came with more loud ones. Around 03:34.300–03:34.500 both estimates exceed Moises by roughly 7 dB. Check sessions 09 and 10 before accepting that trade-off.

**Listening.** FT primary preserves the clearest slide detail but sounds rougher in the busy passage. SC harmonic sounds smoother and retains the recovered notes around 01:35, 01:38, 01:39 and 03:29.6. Both recover the first slide most clearly. The strongest 285–315 Hz component at 01:43.000–01:43.450 rises about 20 dB versus round 3 after whole-song matching. FT primary stays within 0.3 dB of the single FT estimate in that band for all three slide windows. This measures one component, not the origin or quality of the entire sound. Moises still has stronger definition.

Open the ten verified sessions in `Sessions/Bass round 4 (CueSlice Session)` using CueSlice 0.26.1. Names list A first and B second. Start with 01 (FT primary vs SC harmonic, slides), 06 (FT primary vs SC harmonic, note recovery) and 02 (Moises AI vs SC harmonic, full benchmark). All ten passed the session reader, file hashes and decoding on both sides. The local runners are in `scratch/phase3/round4`. CueSlice and earlier sessions remain unchanged.

#### Paul's round 4 decisions and follow-up listening

| Session | A | B | Paul's feedback |
| --- | --- | --- | --- |
| 01 | FT Primary | SC Harmonic | A sustained notes longer. |
| 02 | Moises AI | SC Harmonic | A sounded clearer and more defined. |
| 03 | Moises AI | FT Primary | B had artifacts or bleed at 01:35.375–01:40.402, absent in Moises and SC Harmonic to Paul's ear. |
| 04 | Round 3 hybrid | SC Harmonic | B recovered audible harmonics. |
| 05 | HTDemucs4 FT Bass | FT Primary | B preserved the slides. |
| 06 | FT Primary | SC Harmonic | No obvious missing notes. B sounded slightly better with less bleed. |
| 07 | FT Primary | SC Harmonic | B sounded better with less bleed. |
| 08 | Round 3 hybrid | FT Primary | B sustained notes better. |
| 09 | Moises AI | SC Harmonic | A sounded clearer, louder and less bassy. Distortion or background noise in B at 03:33.839–03:34.789. |
| 10 | Moises AI | FT Primary | A had clearer, better defined notes. Distortion or background noise in B at 03:32.814–03:35.357. |

In 03 the rough texture is also audible in HTDemucs4 FT Bass alone. FT Primary retains most of its upper-frequency content. No individual leaking instrument was established for this passage.

In 09 and 10, inspect 03:34.300–03:34.500. After whole-song level matching, FT Primary and SC Harmonic averaged 6.0 and 6.4 dB above Moises bass respectively in these 200 ms. A Hann-windowed 168 Hz measurement before matching gave −16.4/−15.8 dBFS peak amplitude (left/right) in both hybrids and single-pass FT. Moises guitar measured −16.5/−15.7 with phase within 3 degrees of both candidates. Moises bass measured −44.3/−44.0 and four-pass SC-Former −44.0/−43.1. The original mix contains this tone. The evidence suggests FT assigns a possible guitar component to bass, and SC Harmonic imports it. The frequency also fits a harmonic of 56 Hz. Instrument ownership remains uncertain without isolated studio tracks. Neither candidate clips digitally.

Prioritise SC Harmonic for busy passages. CueSlice's own guitar estimate has only −37.9/−34.5 dBFS at 168 Hz here, so it is a weak guide. Test whether tracking the movement of adjacent harmonics before borrowing FT components reduces the shared tone without losing slides or recovered notes. Avoid a fixed frequency cut. Keep Moises for evaluation only.

### Bass round 5 — tracking note movement and improving definition

Both experiments use the same full-song HTDemucs4 FT Bass single pass and SC-Former Small four-pass average as round 4. No Moises audio, fixed song timestamps or frequency notch enters the separator. The reference is used for evaluation only.

**SC Guided** scores potential pitches from 38 to 160 Hz using pairs of FT peaks an octave apart, averaged across five frames. Where a pair is convincing, it limits borrowing of lower FT peaks away from that harmonic series. It also preserves prominent upper tails that the earlier version missed. This is a local pitch estimate and can misidentify intervals when instruments overlap.

**SC Clarity** adds a gentle reduction below 120 Hz and lifts upper harmonics when they are weak. The lift tapers off when those frequencies already occupy a large share of the note. An earlier trial with more boost produced 61 loud windows and was set aside. Neither approach can reliably restore missing detail through EQ alone.

| Bass estimate | Weak windows | Loud windows | Quiet-window excess | Mix residual dBFS | Mix peak |
| --- | ---: | ---: | ---: | ---: | ---: |
| Round 4 SC Harmonic | 131 | 48 | 6 | −29.74 | 1.052 |
| SC Guided | 129 | 38 | 5 | −29.45 | 1.051 |
| SC Clarity | 126 | 37 | 5 | −29.36 | 1.051 |

Same round 4 criteria. These measure differences from Moises, not counts of wrong notes. Both individual FLACs passed length and half-step sample checks without clipping. The four-stem remix still needs headroom. The slightly larger reconstruction residual and limited test material warrant keeping these experiments outside the app.

At 03:34.300–03:34.500 the 168 Hz component dropped from −16.4/−15.8 to −40.2/−39.3 dBFS (left/right) in both candidates. Moises bass measured −44.3/−44.0. The note still sounds less distinct than Moises. The previously lost notes around 01:35, 01:38, 01:39 and 03:29.6 remain audible. SC Clarity retains the upper slide sounds, with the first two stronger near 300 Hz than in SC Harmonic. A hollow, overemphasised sound around 00:49.7 remains a concern.

**Why Moises may sound clearer.** Over the first 249.2 seconds, the 350–1,500 Hz share of 30–6,000 Hz energy was −19.6 dB for Moises bass, −22.8 for SC Harmonic, −22.7 for SC Guided and −21.5 for SC Clarity (100 ms Hann windows, stereo power). The greater presence of upper partials coincides with fewer competing sounds in the flagged passage. This comparison cannot establish instrument ownership or how Moises achieved its sound. [Music AI research](https://music.ai/research/) describes bleed research and listening evaluations. It does not identify the exact inference pipeline used for this export.

All nine session JSONs under `Sessions/Bass round 5 (CueSlice Session)` passed loading, file hashes and two-sided loop decoding. File names list A then B. Start with 01 SC Harmonic vs SC Clarity, 02 Moises AI vs SC Clarity, 04 FT Primary vs SC Clarity and 08 Moises AI vs SC Clarity. Local scripts in `scratch/phase3/round5` include `refined.py` for the two listening candidates, `check.py` for measurements and `sessions.py` for packaging. CueSlice 0.26.1 and previous rounds remain intact.

#### Paul's round 5 listening decisions

| Session | A | B | Paul's feedback |
| --- | --- | --- | --- |
| 01 | SC Harmonic | SC Clarity | No noticeable difference. |
| 02 | Moises AI | SC Clarity | Reasonably close. B partly cuts out at 01:37.966–01:39.783. |
| 03 | SC Guided | SC Clarity | Little or no audible difference. |
| 04 | FT Primary | SC Clarity | Preferred A. |
| 05 | FT Primary | SC Clarity | Preferred A. B sounded muffled. Possible bleed or artifacts at 01:38.281–01:38.655 and 01:39.505–01:39.757. |
| 06 | Moises AI | SC Clarity | Unwanted sound still present only in B at 03:33.839–03:34.789. |
| 07 | SC Harmonic | SC Clarity | No obvious recovered note. Level dips in B at 03:29.293–03:30.148. |
| 08 | Moises AI | SC Clarity | Audible and visible artifact in B at 00:49.526–00:49.836. |
| 09 | Moises AI | SC Guided | A clearer and less bassy. Most obvious artifact in B at 01:38.082–01:38.623. |

![Moises AI and SC Clarity waveforms at five flagged passages](Bass_Round5_Waveforms.png)

The plots use decoded stereo samples, matched to −21 dBFS whole-track RMS per file. Each column spans 35 frames and shows both channels' extrema. The labels compare stereo RMS over the highlighted 80 ms starting at the exact displayed time. Moises is an independent estimate.

- **00:49.755** — SC Clarity is 6.6 dB louder. Around 00:49.730–00:49.846 a strong 168 Hz tone is present in HTDemucs4 FT Bass, SC Clarity and Moises guitar. This suggests possible crossover. The source instrument is uncertain.
- **01:38.440** — SC Clarity is 2.9 dB quieter. SC Guided has a similar dip. Around 01:38.390 the components near 100 and 300 Hz weaken more than the low tone near 58 Hz. At 01:39.510 SC Clarity is 1.5 dB louder, with a different harmonic balance. No distinct leaking instrument confirmed.
- **03:30.011** — SC Clarity is 8.0 dB quieter. SC Harmonic and the original FT estimate also fade here. The complete 03:29.293–03:30.148 passage averages only 0.2 dB below Moises in SC Clarity. The short drop is easy to miss in that average.
- **03:34.700** — SC Clarity is 5.9 dB quieter. Reducing 168 Hz earlier in the phrase did not resolve the listener's concern.

Treat clear note attacks, continuity through transitions and audible artifacts as separate checks. Retain FT Primary for comparison. The aggregate counts alone do not justify adopting SC Clarity.

#### Round 5 spectrogram investigation

[Open the offline spectrogram viewer](Bass_Round5_Explorer.html) to compare the seven bass estimates, Moises guitar and drums, and the original mix. Choose a passage and two sources. Move the pointer over a plot for a synchronised reading. The viewer contains spectral measurements only.

![Moises AI bass and SC Clarity spectrograms](Bass_Round5_Spectrograms.png)

The white boxes cover the 80 ms intervals used in the waveform chart. Rows are numbered by passage, independently of session numbers. The table reports SC Clarity minus Moises bass at selected frequencies. Values are differences in local spectral power, so they can be larger than the difference in overall volume.

| Centre | Observation | Interpretation |
| --- | --- | --- |
| 00:49.795 | +36.4 dB near 170 Hz | The tone near 168 Hz is strong in FT and Moises guitar, faint in SC-Former Small and Moises bass. Possible guitar pickup from FT. |
| 01:38.480 | −0.4 dB at 60 Hz, −7.5 dB at 300 Hz | The low tone continues while an upper component fades. |
| 01:39.550 | +1.8 dB at 110 Hz, −8.8 dB at 225 Hz and −9.1 dB at 335 Hz | The waveform is louder overall, yet weaker upper tones can make the note sound muffled. |
| 03:30.051 | −6.2 dB at 110 Hz and −15.2 dB at 225 Hz | Both underlying separators lose energy here. At 225 Hz, FT measures −41.2 dBFS and SC-Former Small −67.4 dBFS against −25.4 dBFS for Moises bass. |
| 03:34.740 | −6.5 dB at 180 Hz and −5.9 dB at 365 Hz | The rising tones weaken during the slide. The earlier reduction in the 168 Hz component does not address this later loss. |

**Method.** Stereo audio at 44.1 kHz. Each bass file is matched to −21 dBFS whole-track RMS. The original mix, guitar and drums retain their recorded levels. Each one-second view samples 100 ms Hann windows every 5 ms, zero-padded to 8,820 points. A 5 Hz grid interpolates the spectrum. Adjacent bins and frames are correlated. Each channel's magnitude is scaled by twice the inverse window sum, then power is averaged across channels. The chart uses a common −68 to −12 dBFS scale. The table averages linear power over 17 frame centres spanning 80 ms. The viewer shows individual frames at 0.5 dB increments. Different window lengths, gains and averaging explain differences from the earlier peak readings. Moises is a comparison source and cannot establish the true instrument in an overlapping frequency band.

**Decision.** Review unwanted borrowed tones and early note decay separately. Test any change against both the 00:49.795 pickup and the 03:30.051 fade. A fixed cut around 168 Hz risks losing genuine bass content. At 03:30.051 neither existing estimate fully preserves the upper tone, making this a useful passage for evaluating another separator. No production settings or audio changed.
