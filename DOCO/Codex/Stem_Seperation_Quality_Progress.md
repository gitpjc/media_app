# CueSlice stem separation quality progress

## 15 December 2026 — Time On My Hands

**Evaluation baseline — CueSlice 0.21.0, Meta HTDemucs 6s.** Bass was the weakest stem for both listeners. The notes were audible, but the attacks and string detail were difficult to hear. Drums and vocals were the strongest in the assistant's assessment. The combined guitar was useful for learning the part, especially in the quieter ending.

### Source selection and export settings

Paul's screenshot shows **CueSlice v0.21.0** reporting that it saved five files. This confirms the export version. The screenshot does not establish which build originally generated the stems. The FLAC metadata identifies the encoder as `Lavf63.16.100`.

| Setting | Value shown |
|---|---|
| Source recording | `07 - Time On My Hands.flac` |
| Full recording duration | `00:04:09.754` |
| Selection start | `00:01:17.631` |
| Selection end | `00:01:50.299` |
| Selection duration | `00:00:32.668` |
| Listening mode | Stems · Mix |
| Speed | 1.00× |
| Semitones | 0 |
| Cents | 0 |
| Apply speed and pitch on save | Unchecked |

All five clips retain the original speed and pitch. For a matching Moises comparison, use the selection boundaries above. The playhead at `00:01:22.222` was already 4.591 seconds into the selection.

### Files compared

Source folder on Paul's PC — `D:\A_A_A_A\CueSlice Testing`

| Role | Filename |
|---|---|
| CueSlice mix | `07 - Time On My Hands-Mix-clip.flac` |
| Bass | `07 - Time On My Hands-stem-Bass-clip.flac` |
| Drums | `07 - Time On My Hands-stem-Drums-clip.flac` |
| Guitar (Combined) | `07 - Time On My Hands-stem-Guitar (Combined)-clip.flac` |
| Vocals | `07 - Time On My Hands-stem-Vocals-clip.flac` |

All five clips were 32.668 seconds long, in stereo, 16-bit FLAC at 44.1 kHz. Times below are relative to the start of the clip. The listening review used mono previews at 24 kHz. Measurements used the decoded 44.1 kHz files. Stereo imaging was outside the listening assessment.

### Listening scores

Paul's earlier ratings and the assistant's scores are subjective. The assistant used a clean, independently recorded studio track as the ideal. The averages give each instrument equal weight. No Moises files or isolated studio tracks were available for this comparison.

| Instrument | Paul's earlier score | Assistant's score | Listening notes |
|---|---:|---:|---|
| Bass | 4/10 | 4/10 | Muddy and overly rounded. Weak picking and string definition, with uneven tone and sustain. Some notes sound synthesised, especially around 23–28 seconds. |
| Drums | 6/10 | 7/10 | Clear snare attacks and fills, with little obvious guitar or vocal bleed. The kick lacks definition. Listen to the watery cymbal tails after the final crashes. |
| Guitar (Combined) | 6/10 | 6/10 | Chord changes are easy to follow. Brightness and string definition vary, and sustained notes sometimes sound phasey. The guitar becomes clearer during the final eight seconds as the arrangement thins out. |
| Vocals | 6/10 | 7/10 | Clear words and recognisable vocal character. Some consonants, sustained notes and transitions sound processed. Faint instrumental sounds remain in vocal gaps around 27–31 seconds. |
| **Average** | **5.5/10** | **6/10** | **Useful for practice, with bass and guitar the leading priorities.** |

### Signal checks

**Mix consistency.** Subtracting the sum of the four aligned stereo stems from the supplied mix left a residual of **−84.6 dBFS RMS**. The stems reproduce the supplied mix very closely. This check cannot establish how much of the original recording was lost or assigned to the wrong instrument. Bleed can still be present even when the tracks add up accurately.

**Clipping.** No decoded sample reached either 16-bit limit in any of the five files. The bass peaked around −5.5 dBFS. The distorted quality Paul heard could come from separation artifacts, the original tone or earlier processing. The exported levels alone cannot identify the cause.

**Bass frequency distribution.** The analysis averaged the left and right channels and measured each band's share of the full clip's squared Fourier magnitudes. Percentages are rounded.

| Frequency band | Bass energy |
|---|---:|
| Below 40 Hz | 0.02% |
| 40–100 Hz | 61.17% |
| 100–200 Hz | 27.08% |
| 200–500 Hz | 11.61% |
| 500 Hz and above | 0.12% |

About **99.88%** of the measured bass energy was below 500 Hz. This is consistent with the perceived lack of string detail. A bass recording can naturally concentrate energy at low frequencies. Compare the same passage against an independent reference before concluding that the separator removed harmonics or applying corrective EQ.

### Priorities for the next evaluation

1. Check bass attacks, upper harmonics and sustain, especially at 23–28 seconds.
2. Compare guitar tone and string definition in the dense passage and the final eight seconds.
3. Check for watery or phase-like artifacts on sustained notes.
4. Compare cymbal decay and kick definition.
5. Listen for bleed in the gaps between parts, particularly the vocal gaps at 27–31 seconds.
6. Compare vocal consonants, phrase endings and natural ambience.

The follow-up review below uses a fresh 33.352-second selection shared by both engines and the original recording. Keep the earlier scores as historical observations.

## 16 December 2026 — Time On My Hands, CueSlice versus Moises AI

**Use this 33.352-second selection for future A/B tests.** Paul heard more distortion and artifacts in CueSlice's bass and vocals. The listening comparison supports that assessment. Moises produced cleaner individual parts, especially bass. When the four stems were added back together, CueSlice reproduced the original more closely. Both results can hold because sound assigned to the wrong instrument can still be present in the sum.

**First priority** — improve bass note continuity and reduce instrumental bleed into the vocal stem. Keep the original recording as a reconstruction check. A cleaner soloed part is the goal for practice.

### Recording and test conditions

- Source recording — `07 - Time On My Hands.flac`. All timestamps below are elapsed time from the beginning of this clip.
- Evaluation build — CueSlice **0.24.1** was current at review time. The project used Meta HTDemucs 6s. Paul identified the Imported tracks as Moises AI. The exact generation and export builds, Moises model and processing settings were not independently verified.
- All ten files contain **1,470,833 stereo sample frames**, 44,100 Hz, 16-bit FLAC. Duration is 33.352222 seconds rounded to six decimals. The original peaks at −0.14 dBFS. No decoded file reached a 16-bit sample limit.
- The earlier 32.668-second selection has different boundaries. Its screenshot, selection times and export settings apply only to the 15 December review. The new clip's absolute source start, speed, pitch and applied offsets were not supplied in a matching export record.
- The listening review used 22.05 kHz mono previews. Full-resolution measurements used decoded 44.1 kHz stereo audio except where a mono average is specified. Stereo imaging and the highest frequencies were not judged by ear.
- No isolated studio tracks were supplied. Moises is Paul's preferred listening benchmark. The original full mix is the independent reference for reconstruction.

### Benchmark files

Folder on Paul's PC — `D:\A_A_A_A\CueSlice Testing\Moises AI`. The first 12 hexadecimal characters of each SHA-256 hash help identify these exact files if they are moved or renamed. This document contains no audio.

| Role | Filename | SHA-256 prefix |
|---|---|---|
| Original recording | `07 - Time On My Hands-clip.flac` | `b712b8c676a8` |
| CueSlice active mix | `07 - Time On My Hands-Mix-clip.flac` | `fd2c3e337376` |
| CueSlice | `07 - Time On My Hands-stem-Bass - CueSlice-clip.flac` | `e6a248d61ed4` |
| Moises AI | `07 - Time On My Hands-stem-Bass - Imported-clip.flac` | `1980301404c3` |
| CueSlice | `07 - Time On My Hands-stem-Drums - CueSlice-clip.flac` | `64aefef82eff` |
| Moises AI | `07 - Time On My Hands-stem-Drums - Imported-clip.flac` | `b03a6d9cfac4` |
| CueSlice | `07 - Time On My Hands-stem-Guitar (Combined) - CueSlice-clip.flac` | `484f083b185a` |
| Moises AI | `07 - Time On My Hands-stem-Guitar (Combined) - Imported-clip.flac` | `673c513438ae` |
| CueSlice | `07 - Time On My Hands-stem-Vocals - CueSlice-clip.flac` | `ffe8b8c63041` |
| Moises AI | `07 - Time On My Hands-stem-Vocals - Imported-clip.flac` | `663f96fd25a0` |

**Keep the two references distinct.** The file ending in `-clip.flac` without a role suffix was exported from Original. The file ending in `-Mix-clip.flac` was exported from the active mixer. In future runs select **Original → Save selection…** to capture the independent reference. The earlier evaluation has an identically named mix file in the parent folder.

### Listening scores and levels

Paul's scores were his initial CueSlice ratings. The two A/B score columns are the assistant's subjective assessments of this selection, out of ten. They give each instrument equal weight. RMS levels are in dBFS before listening adjustments.

| Instrument | Paul, earlier | CueSlice | Moises AI | CueSlice RMS | Moises RMS |
|---|---:|---:|---:|---:|---:|
| Bass | 4 | 4 | 9 | −19.32 | −19.16 |
| Drums | 6 | 7 | 8.5 | −22.99 | −22.82 |
| Guitar (Combined) | 6 | 6 | 8.5 | −20.79 | −19.14 |
| Vocals | 6 | 6.5 | 9 | −21.61 | −21.71 |
| **Mean score** | **5.5** | **5.875 ≈ 5.9** | **8.75** | | |

The guitar comparison used 1.65 dB of attenuation on the louder Moises preview. The other pairs differed by at most 0.17 dB RMS. The apparent bass and vocal quality differences persisted at closely comparable levels. None of these listening adjustments were applied to the reconstruction measurements.

### Listening guide

| Instrument | Clip times | What to listen for |
|---|---|---|
| Bass | 00:03–00:08 and 00:11–00:18 | The original has a rounded bass tone. CueSlice adds a rough, bubbling quality and the notes fluctuate in strength. Moises makes attacks and note changes easier to follow. |
| Bass | 00:22–00:26 and 00:27–00:33 | CueSlice loses parts of sustained notes and the tails become uneven. Moises sustains them more smoothly. Compare the original at 24.8 seconds before judging which instrument owns the sound. |
| Vocals | 00:02–00:03, 00:07–00:09 and 00:22–00:26 | CueSlice retains the voice clearly but has a grainy edge, uneven syllable tails and traces of accompaniment between phrases. Moises sounds smoother through the sustained vocal and decay. |
| Vocals | 00:27.5 and 00:30.0 | Two short pitched remnants stand out in CueSlice after the main vocal ends. The original still contains instrumental playing. Moises suppresses these remnants much more strongly. |
| Guitar | 00:04–00:22, then the final ten seconds | CueSlice chords are intelligible but vary in brightness and sometimes sound phasey. Moises has steadier body, string definition and decay. The difference narrows when the arrangement thins out. |
| Drums | Opening fill and final ten seconds | The closest pair. CueSlice preserves the snare and fills well. Moises gives a more consistent kick and less low-frequency spill under the crashes. Both have some processed-sounding cymbal decay. |

### Bass and vocal evidence

**Vocal gap.** From 27.4 to 32.6 seconds the CueSlice vocal measured **−56.71 dBFS RMS** and Moises measured **−79.38 dBFS RMS**. The 22.67 dB difference describes residual audio in this passage. It is a useful bleed check, although it also includes any real ambience or vocal tail. Do not optimise for silence alone.

| Quarter-second window starting at | Stem | CueSlice RMS | Moises RMS | CueSlice relative to Moises |
|---|---|---:|---:|---:|
| 24.80 s | Bass | −57.40 | −26.05 | 31.35 dB quieter |
| 27.50 s | Vocals | −48.07 | −82.08 | 34.01 dB louder |
| 30.00 s | Vocals | −46.00 | −92.19 | 46.19 dB louder |

At 24.8 seconds the original contains overlapping components around 296–300 Hz. Both guitar and voice are active. The 31.35 dB bass difference establishes a major difference in how the two systems distribute that passage. It cannot prove the entire missing sound belongs to bass.

At 30 seconds a component near **176 Hz** appears in the original and both CueSlice bass and vocals. The following values are approximate single-bin amplitudes from the same quarter-second window, using a mono average, Hann window and 4 Hz bin spacing. They are distinct from the broadband RMS values above.

| Original | CueSlice bass | Moises bass | CueSlice vocals | Moises vocals |
|---:|---:|---:|---:|---:|
| −32 dB | −48 dB | −32 dB | −47 dB | Below −100 dB |

This supports the impression of bass-related leakage into CueSlice vocals. A shared frequency alone cannot establish the instrument of origin.

**Revision to the initial bass diagnosis.** The full-clip mono bass spectra are very similar, despite a large listening difference. The values below use squared Fourier magnitudes. The last two rows overlap.

| Share of bass energy | CueSlice | Moises AI |
|---|---:|---:|
| Below 200 Hz | 88.27% | 87.06% |
| At or above 200 Hz | 11.73% | 12.94% |
| At or above 500 Hz | 0.116% | 0.118% |

The earlier observation that CueSlice has little energy above 500 Hz also holds for Moises. Investigate note-by-note suppression, modulation, decay and allocation between stems before attempting a broad EQ correction.

### Alignment and reconstruction

**Timing.** Cross-correlating six-second mono windows starting at 4, 12, 19 and 26 seconds gave peak offsets of 1–3 samples for bass and zero for drums, guitar and vocals. Three samples correspond to about 0.068 ms. Three-second checks of each reconstructed mix against the original at 0, 5, 13, 21, 27 and 30 seconds also peaked at zero lag. The exports align closely in these windows. The earlier 549 ms difference in full-file duration does not establish the offset applied during import.

**Reconstruction method.** Decode each file to floating-point PCM, keep left and right channels separate, and sum bass, drums, combined guitar and vocals for each engine at unity gain. Do not normalise, limit or round the sums. Subtract each sum from the original sample by sample. Compute RMS over both channels. The reconstruction signal-to-error ratio is original RMS in dBFS minus residual RMS in dBFS.

| Measure | CueSlice | Moises AI |
|---|---:|---:|
| Original RMS | −14.20 dBFS | −14.20 dBFS |
| Four-stem sum RMS | −14.22 dBFS | −14.11 dBFS |
| Original minus sum, RMS | **−36.78 dBFS** | **−29.14 dBFS** |
| Reconstruction signal-to-error ratio | **22.58 dB** | **14.94 dB** |
| CueSlice active mix minus sum, RMS | −84.67 dBFS | −28.57 dBFS |

CueSlice's four-stem reconstruction error was **7.64 dB lower** for this selection. The four supplied parts may omit categories from either model. Export processing and differences in the inputs to each engine may also affect the result. These figures cannot rank individual stem isolation or establish how much music was permanently lost.

**Export consistency.** The CueSlice active mix measured −14.23 dBFS RMS. Its difference from the original was −36.79 dBFS RMS. Approximately 99.31% of its individual channel samples were within two 16-bit steps of the CueSlice sum. This supports consistent mixing and explains why the active mix could not serve as an independent original.

### Frequency preservation in the reconstructed mixes

The analysis used consecutive complete 8,192-frame Hann windows, with no overlap. Sum squared spectral magnitudes across both channels and windows, then calculate 10 log₁₀ of reconstructed band energy divided by original band energy. Zero indicates equal energy. It does not imply identical waveforms.

| Frequency band | Original energy share | CueSlice change | Moises AI change |
|---|---:|---:|---:|
| 0–2 kHz | 85.844% | −0.03 dB | +0.15 dB |
| 2–8 kHz | 12.504% | +0.01 dB | −0.15 dB |
| 8–16 kHz | 1.618% | −0.13 dB | −1.52 dB |
| 16–22.05 kHz | 0.034% | −0.31 dB | −2.55 dB |

CueSlice follows the original's overall energy balance more closely in all four bands. The largest numerical gap is in a band containing only 0.034% of the original energy. The measurements alone cannot attribute the Moises differences to a particular model, codec, filtering step or omitted instrument.

### Development priorities and repeat procedure

1. **Check the export path first.** Compare the cached floating-point WAV stems with their matching FLAC exports over the exact same source samples. Account for offsets, gain, any peak protection and 16-bit conversion. No sample clipping or substantial timing error was detected, and both engines passed through CueSlice's exporter. Separation is the leading suspect for the audible artifacts, but the cache-to-export check remains open.
2. **Prioritise bass continuity and vocal bleed.** Repeat the timed checks above. Listen for lost notes, false modulation and preserved natural vocal tails. Avoid improving a silence metric by removing quiet wanted detail.
3. **Improve guitar and drums.** Compare guitar sustain and attack in dense sections, then check the kick and cymbal tails. Evaluate specialist models or combinations against the existing HTDemucs 6s baseline. Prioritise separation quality over processing speed.
4. **Repeat fairly.** Preserve these ten files in a separate benchmark folder before exporting new runs. Use the same original and sample interval, verify alignment, listen at matched levels, then measure unadjusted outputs. Save the new `-stem.json` alongside each run. Record the generation build, model, export version, absolute selection, offsets, speed, semitones and cents. Use original speed, zero pitch change and processing on save disabled for baseline comparisons.
5. **Check generalisation.** Repeat on several recordings and listen in stereo. Use isolated reference tracks where available. Track both solo quality and reconstruction so improvements to one do not conceal regressions in the other.
