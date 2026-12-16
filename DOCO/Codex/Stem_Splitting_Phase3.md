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
