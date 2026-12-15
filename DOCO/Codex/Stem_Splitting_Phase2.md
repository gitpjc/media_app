# Stem splitting, phase 2 — Can CueSlice match Moises?

15 December 2026 · Windows 11 · Research only · [Original investigation](Stem_Splitting.md)

## Decision

**Keep Moises as the listening benchmark. Build the case for local separation one instrument at a time.** I found promising models for isolating all guitars together, but no verified, locally downloadable Windows model that reliably separates lead from rhythm at Moises quality. A combined guitar score cannot answer the question that matters during practice — can you mute the solo, keep the chords intact and still hear the drummer clearly?

The first useful capability would be **importing aligned stems**, including existing Moises exports that the user can use. This would put known-quality tracks through CueSlice's drills and give every experimental separator the same playback and export path. Automatic local separation remains the goal. Keep it independent of the importer so neither a model licence nor a GPU requirement prevents practice.

| Decision | Recommendation | Evidence still needed |
|---|---|---|
| Use a single six-source model for all seven parts | Reject this shortcut. It merges the two guitars and lacks complete keyboard coverage. | A model evaluated against the exact seven roles |
| Local general separation | Compare BS-RoFormer SW, a suitable Mel-Band specialist and HTDemucs 6s where terms permit. | Reproducible weights, memory measurements and blind listening |
| Lead and rhythm | Give dedicated role separation its own test before investing in a full mixer. | Lossless, same-song comparisons including role swaps |
| Keyboards | Evaluate a broad keyboard target against specialist outputs with overlap removed. | Organ, synth and piano present together, plus absent-instrument tests |
| Speed versus fidelity | Pick the best audible result. Use extra passes when they improve it. | Test on unseen songs, including slowed playback |
| Distribution | Hold model bundling until the exact artefacts have documented terms. | Separate records for code, weights and data |

No separator was run, no music was uploaded, and no packages, weights or drivers were installed. Hardware figures below are local queries. Quality numbers come from published sources. No Moises parity or processing time has been measured on this computer.

## 1. What Moises establishes

[Moises describes two different guitar splits](https://moises.ai/newsroom/product-announcements/new-guitar-separation-models/). Acoustic versus electric identifies a sound source. Lead versus rhythm identifies its role in a passage. An electric guitar can play both roles and a single player can switch between them.

[Music AI's advanced stem documentation](https://music.ai/modules/stem-separation/musical-stems-advanced/) lists solo and rhythm guitars, as well as separate piano and keys outputs. It establishes that relevant commercial functions exist. It does not establish which weights the consumer app uses, whether outputs from different runs sum cleanly, or a right to embed those models locally.

The group's [Moises-Light paper](https://arxiv.org/abs/2510.06785) describes a compact band-split U-Net evaluated on **four** sources. That makes efficient inference worth exploring, but the published result cannot validate a lead/rhythm separator. The public [MoisesDB taxonomy, Table 2](https://arxiv.org/pdf/2307.15913#page=2) distinguishes acoustic, clean electric and distorted electric guitar. Its track labels cannot directly supervise lead versus rhythm. It does distinguish piano and other keys, including organ and synth sounds.

**Implication for CueSlice.** Use Moises as a listening comparator. For measurements requiring the real isolated parts, use authorised studio multitracks. A competing estimate can have errors of its own. Treat cloud processing as a separate choice. No automatic uploads or service dependency are proposed.

## 2. The strongest evidence for guitar practice

### A promising comparison with a significant limitation

[MVSep's model catalogue, entry 101](https://mvsep.com/en/full_api) lists dedicated one-stage and two-stage lead/rhythm options. The catalogue reports 9.02 and 9.21 dB SDR respectively. It does not provide enough detail there to reproduce those scores locally.

An independent developer tested both on the **same 30-second controlled duet**. The [SoloTrace experiment](https://github.com/EzraCerpac/solotrace/blob/main/docs/lead-separation-benchmark-results.md) also tested generic guitar extraction and text-guided separation. Higher SI-SDR indicates a closer match to the reference after gain compensation. Lower leakage is better. These numbers belong to this experiment alone.

| Approach on that duet | Lead SI-SDR | Rhythm leakage into lead | Backing SI-SDR |
|---|---:|---:|---:|
| MVSep one-stage | **6.43 dB** | 0.72% | **8.87 dB** |
| MVSep two-stage | 2.16 dB | **0.21%** | 5.07 dB |
| Local BS-RoFormer SW, all guitar | 2.75 dB | 34.21% | 2.87 dB |
| Guided SAM Audio | −4.20 dB | 56.98% | −2.76 dB |

The two-stage result suppressed more rhythm but lost lead detail. The generic guitar model was trained to retain both guitars, which explains its behaviour. The service outputs used MP3, the duet was constructed, and Moises was absent from this comparison. **No winner against Moises can be inferred.** The experiment is valuable because it demonstrates why listening to both the solo and the backing is essential.

Compare two possible local designs when suitable weights become available.

1. **Direct role separation.** Estimate the roles in the full mix, retaining phrasing and accompaniment context. Check for voice, organ and cymbal leakage.
2. **Two passes.** Extract all guitar, then divide it by role. Measure how much of the original lead disappeared during the first pass. The second pass cannot reliably recover a missing attack.

Do not automatically treat everything left after removing estimated lead as rhythm. That remainder can include noise, missing lead fragments and other instruments. If only one combined guitar is available, identify it accurately and let the user supply separate files. Never duplicate a combined track across both role controls.

### Which general models deserve a trial?

| Candidate | Finding | Decision |
|---|---|---|
| BS-RoFormer SW, six-source | The [guitar leaderboard](https://www.mvsep.com/quality_checker/leaderboard/guitar/?sort=guitar) showed 9.012 dB for entry 9245 at review. The top reported submission reached 9.1555 dB. Neither result measures guitar roles. | First combined-guitar quality candidate once provenance and terms are resolved. |
| Becruily Mel-Band RoFormer | Its [configuration](https://huggingface.co/becruily/mel-band-roformer-guitar/blob/main/config_guitar_becruily.yaml) targets Guitar at 44.1 kHz. Its reference window of 485,100 samples is 11 seconds. | Test on distorted passages, clean attacks and long decays. Preserve the reference window for baseline runs. |
| BS plus Mel-Band ensemble | [Solovyev et al., Table 4](https://reference-global.com/download/article/10.5334/tismir.366.pdf#page=8) reports 7.51 dB compared with 7.12 for the listed viperx BS model, 6.85 for viperx Mel-Band and 5.24 for six-source Demucs. | Compare against each constituent on identical input. Those older numbers cannot rank the ensemble against a different live submission. |
| HTDemucs 6s and a guitar fine-tune | The [fine-tune author](https://huggingface.co/adityalakhani/htdemucs-6s-guitar-ft) reports 8.42 to 8.73 dB SDR and 20.41 to 21.30 dB interference rejection on 24 held-out MoisesDB tracks. | Evidence that specialisation can help combined guitar. Self-reported, with a different test set and no role labels. |
| SC-Former Small and SubRoFormer | [MSST releases](https://github.com/ZFTurbo/Music-Source-Separation-Training/releases) include newer alternatives. A four-output model still places much of the requested material in Other. | Consider for bass, drums or vocals only when blind tests identify a weakness. |

**How to test ensembles.** Start with each reference model independently. Then try increased overlap, repeated time shifts with exact inverse alignment, and finally combining two estimates of the same target. Change one variable per comparison. [Demucs documents the shift technique](https://github.com/facebookresearch/demucs#readme). Check polarity, gain, latency and stereo image before averaging. Misalignment can erase frequencies. Keep an extra pass only when it improves unseen material, even if it takes considerably longer. Never average the Lead and combined Guitar targets.

## 3. Seven outputs and what each must preserve

| CueSlice label | Intended content | A failure the listening test must catch |
|---|---|---|
| Guitar (Lead) | Melodies, fills, solos | A missing bend or short pickup when rhythm is loud |
| Guitar (Rhythm) | Chords, strumming, accompaniment riffs | Chords disappear when the lead is muted |
| Bass | Bass parts | Kick attacks leak into bass or bass notes lose their beginning |
| Drums | The drum performance | Cymbal tails turn into a metallic wash |
| Vocals | Lead and backing voices together | Harmonies remain audible in the backing |
| Keyboards | Piano, synths, organ and other keyboards | A sustained pad disappears, or an organ doubles in volume |
| Other instruments | Remaining instrumental content | Strings, brass or the decay of an unrelated part disappear |

**One mapping to test explicitly.** MoisesDB places synth bass under Bass. The requested Keyboards group includes synths. Start by mapping identifiable synth parts to Keyboards and document any inseparable bass/synth output. Let imported tracks be reassigned. Count a source once, even when a dataset offers multiple labels.

### Keyboard strategy

A public [53-output BS-RoFormer release](https://github.com/ZFTurbo/Music-Source-Separation-Training/releases/tag/v1.0.21) covers keys, piano, digital piano, organ, harpsichord and synth. Its author explicitly warns that outputs overlap and recommends at least **16 GB VRAM** even at batch size one. The [hosted comparison](https://mvsep.com/algorithms/135) separates public and newer versions. On the public model, reported organ SDR was 10.37 dB and synth only 2.05 dB. These are different categories. Good organ results cannot establish good synth coverage.

For this PC, favour sequential specialist evaluation over loading that 53-output model. [MVSep lists Keys, Organ and Synth separately](https://mvsep.com/en/full_api), providing useful target definitions. Availability in the catalogue does not establish downloadable local weights.

- Compare a broad keyboard estimate from the original mix with a specialist applied to the combined piano and remaining-instruments audio from a first pass. The second approach can lose synths wrongly routed to guitar or vocals. Check both.
- Check the actual label hierarchy before mixing. Never add an inclusive Keys estimate to a second copy of its piano or organ. Compare a single broad estimate with mutually exclusive components and inspect sustained chords for cancellation or gain changes.
- Keep Original untouched. Compare a muted mix built from the other groups against subtracting an aligned target from Original. Score leakage, missing notes and tails in both. A perfect reconstruction by subtraction only proves arithmetic consistency.
- Where separation is uncertain, preserve the audible remainder and label partial coverage. Do not silently present piano alone as the complete Keyboards result.

## 4. Feasibility on this Windows PC

Read-only measurements from Windows CIM and NVIDIA's management utility on 15 December 2026.

| Component | Observed | Consequence |
|---|---|---|
| CPU and system memory | Intel Core i7-13700K, approximately 31.8 GiB available to the OS in total | CPU inference is a fallback worth testing. Available working memory changes with other applications. |
| Discrete GPU | NVIDIA RTX A2000, 6,138 MiB total VRAM | Run one model at a time with batch size one. Desktop use reduces free VRAM. Fit is unverified for each model. |
| Driver | NVIDIA 537.13 | Above NVIDIA's Windows CUDA 12.x minor-compatibility threshold of 528.33, below the CUDA 13.x family requirement. |
| Integrated graphics | Intel UHD Graphics | Leave available for desktop use. No need for a second inference backend initially. |

[NVIDIA's Windows compatibility table](https://docs.nvidia.com/cuda/archive/12.8.0/cuda-toolkit-release-notes/index.html) and [minor-version guidance](https://docs.nvidia.com/deploy/cuda-compatibility/minor-version-compatibility.html) describe important exceptions, including newer driver features and runtime compilation. **CUDA compatibility is preliminary.** Select a supported [PyTorch Windows build](https://pytorch.org/get-started/previous-versions/) with a CUDA 12 runtime compatible with the chosen model dependencies. Validate actual inference before suggesting a driver update. No hardware purchase is justified by this research.

### Preserve quality under memory pressure

1. Use an optional, project-contained worker and a verified model manifest. Start with original sample rate conversion as required by the checkpoint, stereo, reference context and overlap. Keep one CPU or full-precision result as the comparison point.
2. Stream overlapping blocks and completed audio to disk. Check the implementation for full-track GPU allocations. At 44.1 kHz, seven five-minute stereo float32 files occupy roughly 707 MiB on disk. This says nothing about peak GPU activation memory.
3. If the GPU runs out of memory, release unused models and run sequentially. Compare reduced precision against the reference. Prefer slower CPU execution with the full context over a quality regression from smaller windows. Do not silently reduce quality.
4. Log model hash, settings, peak RAM, peak VRAM, elapsed seconds per minute and any dropouts. Test a short excerpt, a full track and a long recording. Verify cancellation, clean retries and bounded memory. On success unload the worker. Cache by source content and model settings, independent of speed, pitch and drill repetitions.

## 5. What to listen for and how to decide

A [listener study on MUSDB18](https://arxiv.org/abs/2507.06917) found that the best objective predictor depended on the instrument. Use signal-to-distortion ratio (SDR), scale-invariant SDR, interference and artefact measures as supporting evidence. Keep guitar-role scores separate from whole-guitar scores. Score leakage during silent passages directly because SDR is unhelpful when the target is silent.

### Proposed blind comparison

Use 12 authorised recordings for an initial screening, with two 20–30 second passages per recording. Reserve four complete recordings for final checks. Keep artists, alternate mixes and related takes in the same partition. This is a practical screening set, not a statistical claim of universal parity.

- Include simultaneous similar-tone guitars, lead changing to rhythm, doubled rhythm, fast solos, long bends and tracks with no lead. Include piano under vocals, organ with distorted guitars, synth pads over acoustic piano, keyboard-free sections, sparse arrangements and dense live recordings.
- Use the identical original master for every candidate. Prefer lossless exports without mastering, pitch changes or speed changes. Record service option, date, sample rate, file format and model version if known. If only MP3 is available, flag the codec difference.
- Align using the original timeline, accounting for encoder delay. Preserve leading silence, both channels and relative balance. Level-match for blind solo comparisons. Use a common gain for each backing mix so the test does not hide balance changes.
- Randomise A/B order. Allow ties. Compare solo, target muted and full mix at 1.00× and 0.60×. Replay disagreements at 0.75× and the 0.50× lower speed limit. Repeat a few hidden pairs to check listener consistency. Choose primarily by the guitarist's ability to hear and practise the intended passage.
- Rate each of the five agreed objectives from 1 (unusable) to 5 (transparent for practice). Record the timestamp of every severe defect. Report wins, ties, losses and worst cases by instrument and speed. Averages must not hide a missing solo or broken backing.

| Agreed objective | Specific check |
|---|---|
| Minimal bleed between all seven stems | Check every instrument pair in both directions during rests and overlapping passages. |
| Correct lead and rhythm | Mute each role in turn. Check phrases that swap roles and passages with only one guitar. |
| Natural tone and sustain | Follow pick attacks, vibrato, bends, stereo space and reverb tails. |
| Minimal slowed-playback artefacts | Listen for doubled notes, flutter, clicks, metallic ringing and smeared attacks. |
| Convincing backing | Play along with the target muted. Check bass weight, chord continuity and drum timing. |

**Proposed acceptance rule.** A role swap, dropped phrase, clipping or repeatable timing error blocks that candidate for the affected use. Prefer a slower approach when it sounds better. Report mixed evidence as mixed, and require a repeatable blind preference or tie against Moises across the held-out examples before claiming comparable quality for that specific task. Use memory and speed to break audible ties.

### Bleed acceptance test

For each of the seven stems, listen for each of the other six instruments. Track all 42 directions separately. A clean lead stem can still leave the solo audible in the rhythm stem. Mark untested pairs as untested when the reference material lacks the relevant instruments.

1. **Solo the target** at 1.00× and 0.60×. Check exposed rests, quiet notes and dense passages. Record the intruding instrument, timestamp and whether it obscures the part being learned.
2. **Mute the target** and listen to the backing. Check for remnants of the muted part and confirm that the remaining instruments retain their attacks, tone and sustain.
3. **Compare blindly with Moises** at matched levels. Where clean references exist, measure interference during overlap and residual level during target rests. Keep these separate from the listening scores.

Reject a candidate for that use if repeatable bleed masks a note or leaves a distracting copy of the muted part. Among candidates that preserve the intended performance, prefer the one with the least audible bleed, even if it takes longer. Do not reward stronger suppression that cuts off wanted notes or produces audible artefacts.

### Separate model faults from slowdown faults

Use a clean reference stem, the Moises estimate and the local estimate. Listen to each at native speed, then pass all three through the **same** CueSlice slowdown. A fault present at native speed points toward the source or separation. A doubled attack on the clean slowed reference implicates time stretching. A fault unique to a slowed estimate suggests an interaction. [Driedger and Müller](https://www.mdpi.com/2076-3417/6/2/57) explain transient doubling and smearing. The [existing CueSlice checks](AudioAccuracy.md) establish timing and pitch behaviour on calibration signals, without resolving these musical listening questions.

Separate before altering pitch or speed. Sum the active sources in float and time-stretch the mix once so independently adjusted parts cannot drift against each other. Compare 100 loop boundaries, count-in, rep changes and selection exports. Changing the listening part must preserve the selection and drill state. Keep original-speed aligned stem exports available for future remixing.

## 6. Fine-tuning and licences

**Defer training until the listening tests identify the failure.** Improving all-guitar isolation and distinguishing musical roles require different labels. Training on guitar tone alone could teach a model to call every distorted part lead. Start with authorised, separately recorded guitar parts annotated by passage, with role swaps, silence, overlapping parts, harmonised lines and ambiguous sections flagged for review. Hold artists out of training. Include similar rigs playing different roles and different rigs playing the same role.

Compare a frozen baseline, then a small adaptation with a role-specific output layer, then broader fine-tuning only if needed. [MSST documents low-rank adaptation for BS-RoFormer](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/LoRA.md). Low-rank adaptation reduces the number of trainable parameters. It does not supply missing labels or guarantee a fit in 6 GB. Do not use Moises exports as training labels without appropriate permission.

| Item | What the evidence supports |
|---|---|
| [MoisesDB](https://github.com/moises-ai/moises-db) | CC BY-NC-SA 4.0. Review its terms for the intended research or distribution. Its guitar categories need additional role annotation. |
| [SW checkpoint mirror](https://huggingface.co/koidn/BS-RoFormer-SW-6stem) and [inference project](https://github.com/openmirlab/bs-roformer-infer) | Unknown weight licence and uncertain trainer provenance. Do not bundle on the strength of the inference code licence. |
| [Becruily guitar discussion](https://huggingface.co/becruily/mel-band-roformer-guitar/discussions/9) | The author describes non-commercial use. Confirm exact scope before distributing the weights. |
| [Demucs maintainer statement](https://github.com/adefossez/demucs#license) | MIT code, unclear weight terms. Check underlying rights even if a derivative card lists a permissive licence. |
| [Mega 53 release](https://github.com/ZFTurbo/Music-Source-Separation-Training/releases/tag/v1.0.21) | Publicly downloadable. Verify the exact weight terms independently of repository code. |
| Imported recordings, stems and service outputs | Keep permissions for personal use, evaluation, training and distribution distinct. A service subscription does not by itself document all four. |

For each candidate record the publisher, immutable revision, checksum, matching configuration, weight terms, code licence, permitted use and outstanding questions. Review these before packaging. This is an engineering review, not a legal determination.

## 7. Recommended sequence

1. **Establish the reference set.** Pair existing authorised Moises exports with their exact originals and any available studio stems. Include at least one simultaneous guitar passage and one layered keyboard passage. No new cloud account or automatic service call is needed.
2. **Validate aligned import first.** Map files to the seven labels, flag duration or offset mismatches and preserve the source timeline. Allow a partial set for solo listening. Explain when a complete backing mix cannot be reconstructed. Keep opening raw media at defaults. Restore optional stem mappings only from an explicitly opened configuration.
3. **Run the smallest decisive local comparison.** Validate permission and GPU fit, compare combined guitar models, then test a role-specific candidate separately. If none is available, retain imported parts for the two roles. Test keyboard coverage independently. Keep the evidence for each instrument visible.
4. **Only then choose a local engine.** Extend successful models to cached full-track separation, selected-stem WAV or MP3 export and configuration recall. Retain the existing speed and pitch suffix rules. Consider specialist training only for a repeatable defect that matters in practice.

**Bottom line.** The PC is a credible evaluation platform for sequential local inference. The unresolved issues are demonstrable lead/rhythm quality, keyboard completeness, permission for particular weights and actual memory fit. The next useful evidence is a controlled listening comparison on representative tracks. No application implementation is included in this phase.
