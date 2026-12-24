# Instrument separation for CueSlice

Windows 11 · Research reviewed 15 December 2026 · Application baseline 0.16.4

## Listening checks before sharing comparisons

Listen to both sides of every proposed loop at matched levels, including the repeat boundary. Check the candidate in isolation and against the baseline. Include exposed notes, sustained slides and quiet passages where other instruments are easy to hear. Use waveform and spectral checks to investigate what you hear.

If obvious bleed, distortion, clicks, missing notes or cut-off tails make a candidate unsuitable, stop and record the reason. Summarise the result without sending listening assignments. If playback cannot be checked, disclose that and hold the comparison. Share only the shortest set of examples that can settle a meaningful listening question. Name A and B and give the exact listening range for each.

## Quality across different recordings

Use one general separation approach with the same settings for every song. Choose it for the best overall quality across varied recordings. The algorithm can respond to the audio using the same rules everywhere. Do not select models or settings by song, artist or genre, or add track-specific frequency cuts or timestamp exceptions.

Treat Mother Mary and Time On My Hands as development examples from one artist and album. Multiple excerpts or different exports of one song still count as one recording. Use individual problem passages to diagnose weaknesses and check for regressions.

Before promoting a change to the default, test the same settings on unfamiliar recordings reserved for evaluation. Include different genres, eras, sparse and dense arrangements, clean and distorted instruments, acoustic and synth bass, and live and studio mixes as material becomes available. Keep the results provisional while coverage is narrow.

Record improvements, ties and regressions per song against the current baseline. Give each song equal weight regardless of the number of excerpts. Review the typical result and the worst regressions separately. A slight loss on one track can be acceptable if overall quality improves. Investigate severe failures such as lost notes or obvious bleed even when most songs improve.

## Recommendation

**Split the original recording once, then practise from the cached audio.** For a guitarist, the useful test is whether the picking, slides and bends remain clear at 0.60× and whether the backing sounds natural with the guitar muted. A model can do well on one and poorly on the other. Evaluate both before choosing the default.

## Seven required stem options

Use these labels and this order for listening, drills, mixing and individual file export.

| Stem | Intended content |
|---|---|
| Guitar (Lead) | Lead melodies, solos and featured fills |
| Guitar (Rhythm) | Chords, strumming, backing riffs and other rhythm parts |
| Bass | Bass parts |
| Drums | Drum parts |
| Vocals | Lead and backing vocals together |
| Keyboards | Piano, synths, organ and other keyboard instruments |
| Other instruments | Remaining instruments outside the six groups above |

**BS-RoFormer SW** is a candidate for the first separation pass, subject to confirming weight provenance and permissions. Its six outputs include one combined guitar track and a piano track. The published guitar and piano scores below do not measure either the lead/rhythm distinction or full keyboard coverage. Evaluate the complete seven-output result before choosing an engine.

### Two gaps to resolve

**Guitar roles.** [Moises documents separate lead and rhythm guitar isolation](https://moises.ai/newsroom/product-announcements/new-guitar-separation-models/). This is a useful product reference. I did not verify a downloadable local Windows model with equivalent performance. Compare a dedicated second pass on the combined guitar with direct separation from the full mix, where drums and vocals provide musical context. Classify by role, since the same player may switch from chords to a solo. Neither stereo position nor acoustic versus electric tone reliably identifies the role.

**Keyboard coverage.** [MVSep lists distinct Keys and Synth models](https://de.mvsep.com/en/algorithms). Use those categories as evaluation references. Test extracting keyboards from the combined piano and residual tracks against a dedicated full-mix approach. Route each sound once. Adding independently estimated piano, organ and synth tracks can double overlapping notes. Check that removing Keyboards leaves unrelated instruments intact in Other instruments.

**Fallback.** If the engine can only deliver combined guitar or piano, identify that limitation explicitly and offer aligned stem import. Never duplicate guitar across both roles or describe a piano-only result as complete keyboard coverage. Keep the seven requested categories fixed and mark unavailable controls clearly.

This is a design study. No runtime, model or audio was downloaded for inference. No local quality, hardware or speed measurements were made. Published scores below are external results.

## What the reference apps offer

| Project | Finding | Relevance to CueSlice |
|---|---|---|
| [StemDeck](https://github.com/stemdeckapp/stemdeck#readme) | Runs Demucs `htdemucs_6s` locally. Its practice view combines solo, mute, speed, key and looping. Its portable Windows distribution keeps runtime and data close to the app. | Closest workflow. Borrow the idea of switching instruments within the same practice session. CueSlice already has a Qt interface, audio output and drills, so there is little benefit in adopting its FastAPI server and web interface. |
| [MuScriptor](https://github.com/muscriptor/muscriptor#readme) | Estimates musical notes and produces MIDI and sheet music. | Useful for a separate, future transcription feature. It does not recover the recorded guitar tone, effects or room sound as an audio stem. |
| [Isolate](https://github.com/mc-acoustics/Isolate#readme) | Offline desktop mixer with synchronised tracks, mix export and a Demucs six-source option. | A second example of local practice mixing. Using the same model in a different interface does not independently establish better separation. |

Treat the app repositories as design references. StemDeck lists AGPL-3.0 and Isolate lists GPL-3.0. Review code, dependencies and model weights separately before distribution.

## Evidence for choosing a model

Signal-to-distortion ratio (SDR) measures how closely an estimate matches a known isolated recording. Higher is better under the same test conditions. It can miss distracting details such as watery tails, doubled attacks and brief missing notes.

| Evidence | Guitar SDR | Interpretation |
|---|---:|---|
| HTDemucs six-source, [Solovyev et al., Table 4](https://reference-global.com/download/article/10.5334/tismir.366.pdf#page=8) | 5.24 dB | Useful baseline for reproducing the StemDeck approach. |
| BS-RoFormer by viperx, same table | 7.12 dB | Stronger single model in that comparison. |
| BS-RoFormer plus MelBand RoFormer, same table | 7.51 dB | An ensemble helped here. This does not justify doubling the work on every recording. |
| BS-RoFormer SW six-source, [MVSep algorithm results](https://www.mvsep.com/en/algorithms) | 9.05 dB | Promising single pass for a practice mixer. MVSep also reports 7.83 dB for piano on its separate piano test. |
| BS-RoFormer SW (UVR5.6), [MVSep guitar entry 9245](https://www.mvsep.com/quality_checker/leaderboard/guitar/?sort=guitar) | 9.012 dB | A second named implementation near the top of the live table, where the leading listed entry scored 9.1555 dB at review time. |

The last two rows are separate reports. Do not infer an exact gain over Demucs from different runs, assume the hosted and local weights match, or select a Windows engine solely by a live ranking. Some top submissions lack a reproducible public package. A four-source model grouping guitar with keyboards and other instruments cannot provide the desired guitar control, even with outstanding vocal scores.

### Which candidates are practical?

- **BS-RoFormer SW six-source.** Test first if the exact checkpoint and configuration can be sourced with appropriate permission. The [available mirror](https://huggingface.co/koidn/BS-RoFormer-SW-6stem) declares an unknown licence. The MVSep website score alone does not establish permission to bundle the model or equivalence to the mirror.
- **HTDemucs 6s.** [Meta's archived repository](https://github.com/facebookresearch/demucs#readme) calls the six-source model experimental and flags substantial piano leakage. The [maintainer's licensing note](https://github.com/adefossez/demucs#license) distinguishes MIT code from uncertain weight terms. Use as a comparison where permitted.
- **Dedicated guitar model.** [Becruily's Mel-Band RoFormer](https://huggingface.co/becruily/mel-band-roformer-guitar) is worth auditioning on difficult passages. The [author's discussion](https://huggingface.co/becruily/mel-band-roformer-guitar/discussions/9) describes non-commercial use. Confirm terms before packaging. Compare the solo and the remainder against the six-source result. Replacing only guitar in an existing six-way mix can double sounds or leave holes.
- **Unusual instruments.** [SAM Audio](https://github.com/facebookresearch/sam-audio#readme) can target a sound using text or time cues, with gated checkpoints and a recommended CUDA GPU. Treat this as a later experiment for instruments outside the fixed list. There is no evidence here that it reliably distinguishes two similar guitars.

**Practical limit.** A stereo master no longer contains independently accessible studio tracks. A guitar stem may include lead and rhythm together, and reverb can land in Other. Cymbals may leak into distorted guitar. A faint or absent instrument may yield noise. Offer an immediate comparison with Original and support importing genuine aligned stems when available. Those are the best reference for fidelity.

## Proposed practice workflow

1. Open an MP3 or WAV as usual. **Original** remains active. Choose **Separate instruments…** explicitly. Show the engine, estimated storage, local processing device, progress and Cancel. Keep normal playback available.
2. Show a compact **Listen to** control with **Original**, the seven stem options and **Mix…**. Offer Solo, Mute and level per available stem. For example, mute **Guitar (Lead)** while keeping **Guitar (Rhythm)** audible, then reverse them without losing the selection. Original and Mix are listening modes outside the seven instrument categories.
3. Set a passage once. Listen to the isolated part, then mute it and play along. Preserve the playhead, zoom, selection and loop. During a drill apply a change at the next repeat boundary without restarting the count-in or changing the rep number. Show the active part alongside the drill speed and rep.
4. For example, loop 00:42–00:50, practise guitar at 0.60× for three passes and increase by 0.05× through 1.00×. That is nine speeds and 27 passes with one separation job. Changing speed, semitones or cents requires no further inference.
5. **File → Save stems…** offers checkboxes for individual instruments, a separate **Current mix** option, entire recording or selection, and an output folder. One selected instrument produces one file. Saving is optional and independent of the temporary cache.

### Saving and reopening

- Default to CueSlice's existing 24-bit WAV export. Offer MP3 for convenience. Keep the working cache lossless. Use the original stem level for individual exports, and apply mixer levels only to Current mix. Warn before clipping or overwriting. If attenuation is needed for several aligned files, offer a common gain so their balance survives.
- Follow **Apply speed and pitch on save** using the main controls, never a transient drill step. Examples are `Lesson-Guitar-Lead.wav`, `Lesson-Keyboards-clip.wav` and `Lesson-Guitar-Rhythm-clip_SP0.75,ST-2,CT+15.wav`. Exclude count-in, repeat passes and output-device volume. Independently stretched files may sum differently from a stretched mix. Export Current mix for the closest match to playback.
- Keep the source recording and `Lesson-CueSplice.json` separate. Opening media directly must always restore Original and the existing defaults, even on a cache hit. Explicitly opening a saved configuration may restore optional instrument names, mute/solo, levels and model revision. Old configurations imply Original. If stems are missing or stale, explain why and offer to rebuild or use Original. Never start a drill with a silently substituted mix.

## Windows implementation proposal

| Component | Responsibility |
|---|---|
| [Qt window](../../src/main.cpp) and [settings](../../src/configuration.h) | Own the job, controls, progress and optional configuration values. Discard late results if the recording changed. Keep the UI responsive. |
| Optional local worker | Start a separate process via Qt's QProcess only for separation. Use a pinned portable Python/PyTorch environment in the project, with a small job description and progress messages. No local web server or cloud upload. Exit after each job to release model memory. |
| [Media and Clip](../../src/media.h) and [audioBlocks](../../src/media.cpp) | Keep the recording as timeline owner. Add a choice of original or aligned stem audio before the existing speed and pitch processing. Sum active sources in float, then process the mix once. Preserve the original decode path for Original. |
| [Playback and export](../../src/output.cpp) | Feed the same source choice to WASAPI playback and FFmpeg export. Keep one clock for every instrument and preserve the drill scheduler. Snapshot the mix when exporting. Keep model work, file discovery and cache writes off the playback thread. |

For evaluation, compare [Music Source Separation Training](https://github.com/ZFTurbo/Music-Source-Separation-Training), which supports both RoFormer families, with [audio-separator](https://github.com/nomadkaraoke/python-audio-separator), a convenient wrapper. Verify the exact checkpoint, configuration, output labels, memory use and waveform against the reference implementation. A compatible architecture name alone is insufficient. Start with [Windows PyTorch](https://pytorch.org/get-started/locally/) on CPU and CUDA where supported. The wrapper labels Windows DirectML support for AMD and Intel experimental. Evaluate it separately before offering acceleration. No GPU or runtime assumptions have been made about this PC.

### Protect timing, quality and memory

1. Decode the original once at normal speed. Use the model's required sample rate, channel layout, normalisation and inverse scaling. Preserve stereo. Process the whole track by default so loop edges have context. For a future short preview, include context on both sides and trim after separation.
2. Use the model's validated overlapping windows and weighted reconstruction. Stream completed regions to disk. Confirm the chosen library actually bounds memory, since chunked inference can still allocate full-song accumulators. Start with batch size one and full precision as a reference. Compare reduced precision, extra overlap or multiple passes before enabling them.
3. Remove padding, compensate measured delay, and align every output to the same decoded sample origin and frame count. Avoid per-stem peak normalisation. For **Without lead guitar**, compare summing the remaining stems with subtracting the aligned guitar estimate from the original. Subtraction can expose estimation errors. Keep Original as a direct bypass.
4. Cache stereo float32 audio at the model rate and read only the blocks needed. At 44.1 kHz, seven five-minute stems require 44,100 × 2 × 4 × 300 × 7 = 740,880,000 bytes, about **707 MiB** on disk, excluding intermediate stems, temporary files and weights. A single stereo stem is about 101 MiB. These are storage estimates, not inference RAM or VRAM requirements.
5. Key the cache by recording content, decoder settings, model and weight hashes, and processing parameters. Keep a manifest with stem names, frame count, rate and completion status. Write into a temporary directory, validate and publish atomically. Check free space first, cap cache size, allow clearing it, and never evict active files or user exports.
6. Preload short buffers for source switches and ramp gains to avoid clicks. Use one shared seek position. Cache waveform peaks separately. On cancellation, worker failure, low memory or disk exhaustion, preserve Original and discard incomplete results. Offer a CPU retry when appropriate.

## How to establish the highest useful quality

**First milestone — a listening comparison before building the mixer.** Use authorised multitracks with isolated references and representative practice recordings. Include clean fingerpicking, fast distorted runs, doubled guitars, bass under kick, piano under vocals, sustained reverb, a passage with no guitar and a compressed MP3. Keep input, alignment and playback level identical across candidates. Include overlapping lead and rhythm guitars, a player switching roles, rhythm-only sections, sustained organ under piano, synth pads and keyboard-free passages. Score lead and rhythm separately. Verify that muting one preserves the other, and that every keyboard family is audible when Keyboards is soloed.

| Test | Decision criterion |
|---|---|
| Blind listening at 1.00× and 0.60× | Randomise labels. Score note clarity, missing attacks, bleed, stereo image and unnatural tails separately for solo and backing. Record preferences by passage, including failures. |
| Reference measurements | Report per-instrument SDR and SI-SDR with the same alignment and evaluation method, plus leakage during rests. Inspect the error between the sum of stems and the original. A perfect sum alone cannot prove good isolation. |
| Timing and drills | Check equal frame counts, no added sample offset on aligned test material, no drift across 100 repeats, correct count-in and speed changes, and no clicks at internal chunk boundaries. |
| Export and reopening | Verify selected and full WAV lengths, MP3 decoding delay, filenames, mix levels, cancellation and missing-cache behaviour. Test JSON → direct media → JSON to confirm isolation of settings. |
| Windows performance | Log hardware, exact model revision, precision, peak RAM/VRAM, disk use, first-run setup and processing seconds per minute of audio. Compare short and long inputs and check playback for dropouts while separating. |

**Decision rule.** Choose the permitted local model that consistently preserves the target instrument and leaves the most usable backing on those tests. Add a slower specialist or ensemble only if blind comparisons show a meaningful improvement. If model permissions or hardware prevent a suitable local release, support importing aligned WAV stems first. That would deliver solo, mute, drills and export without locking CueSlice to a particular separator.

**Suggested order.** Confirm model terms and run the comparison, validate aligned playback with known stems, integrate the chosen optional worker and cache, then add batch export and configuration recall. Defer MP4 audio separation until audio-only timing is proven. No application changes are part of this investigation.
