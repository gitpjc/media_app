# Round 20 · Testing one bass setup on unfamiliar music

**Keep SC Guitar Guard as the experimental baseline.** The equal blend had the highest average waveform score but weakened too many notes. No candidate passed the listening screen for a new comparison session. The production separator remains unchanged.

![Six fixed bass methods on six SonicSets recordings](Bass_Round20_Scores.svg)

## Results

| Method | Mean SI-SDR, dB | Mean excluding edges, dB | Active windows down over 6 dB | Mean of median band errors, dB |
|---|---:|---:|---:|---:|
| CueSlice HTDemucs 6s | 8.80 | 8.88 | 17 | 2.42 |
| HTDemucs4 FT Bass | 9.32 | 9.31 | 15 | 2.62 |
| SC-Former Small | 9.98 | 10.10 | 9 | 1.68 |
| Equal blend of FT and SC-Former | 10.62 | 10.67 | 13 | 2.02 |
| SC Detail Guard | 9.93 | 10.07 | 6 | 1.44 |
| SC Guitar Guard | 9.93 | 10.07 | 6 | 1.43 |

Higher SI-SDR and lower error or window counts are preferable. The counts are totals across 848 active windows, not numbers of notes. Each mean gives every demo equal weight. Scores are rounded. Guitar Guard beat the production model on five demos but lost by 1.96 dB on demo 6. Its score was almost identical to Detail Guard on this set, so the extra guitar stage has yet to demonstrate a broad benefit.

I listened to the same two-second passage at 6–8 seconds on all six demos, then inspected the weaker passages with stereo waveform, spectrogram and subtraction checks. Short mono auditions revealed a clearer attack than production on demo 2 but a voice-like background on demo 3. The blend had nine weak windows on demo 4 versus three for Guitar Guard. Both lost sustain in demo 6 around 8.9 seconds, with a visible dip before the next note and audible background sound. The isolated part sustains through the dip. Neither result is clean enough to send for listening.

On the original two songs the same 100 ms level check against Moises found 8 weak windows for the equal blend versus 2 for Guitar Guard on Mother Mary, and 59 versus 31 on Time On My Hands. These are separate preference comparisons. Moises estimates are not isolated studio references and do not enter the independent scores.

**Next test.** Check whether a single rule can preserve sustained notes during transitions without admitting vocals or other instruments. Freeze the settings before evaluating additional full songs by different artists. Keep both the current experimental baseline and production model as controls.

## Independent recordings

The original two CueSlice sessions come from the same album. This test uses all six numbered demos in the [SonicSets Stems Evaluation Kit](https://huggingface.co/datasets/sonicsets-data/Stems-Evaluation-Kit) by SonicSets, released under [CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/). The 12 original WAV files are kept locally for non-commercial evaluation only. SHA-256 digests matched the published file metadata. FFmpeg resampled each stereo mix and isolated bass track from 48 kHz to 44.1 kHz for analysis. The source files remain unmodified.

There are 15 seconds per recording, 90 seconds total. The reference is the supplied isolated bass. Only the mix enters the separator. No Moises estimates or reference-driven settings are used. Each demo has an equal vote regardless of how many notes it contains. The two earlier songs remain useful regression cases outside this six-demo scorecard.

The clips are new to this CueSlice evaluation. Their artists, full-song arrangements and possible overlap with model training data are unknown. The kit is a small independent check, not a representative sample of all music. Once examined, these clips become regression material. Keep additional full recordings separate for a fresh check.

## Fixed test protocol

The isolated project workspace is `scratch/phase3/round20`. It contains the file manifest, staged inference and processing scripts, logs, scores and internal screening plots. The existing models ran sequentially on the RTX A2000 with temperature checks and cooling pauses. The maximum sampled temperature was 66°C. Peak PyTorch allocations were approximately 603 MiB for 6s, 538 MiB for FT and 379 MiB for SC-Former. The final worker exited and total GPU memory read 782 MiB compared with 724 MiB at the start. These system-wide readings include other applications. Timings with cooling pauses are unsuitable for predicting throughput.

Use the same model weights, one pass per network, full precision, batch size one and the existing separation settings on all six mixes. Compare the production HTDemucs 6s bass, HTDemucs4 FT Bass, SC-Former Small, an equal sample-by-sample average of the two specialists, SC Detail Guard and SC Guitar Guard. The average is a simple control for the cost and value of the frequency selection and cleanup stages. SC Guitar Guard uses CueSlice's estimated guitar track. The isolated bass is reserved for scoring.

The primary measure is scale-invariant signal-to-distortion ratio (SI-SDR) over both channels after removing the mean of each channel. Project the estimate onto the reference using one common scale, then compare projected signal power with residual power in dB. Higher is better. No model-specific timing correction is applied. Mix and reference cross-correlation peaked within three samples of zero. A second pass through the scoring calculation excludes half a second at each edge to check whether short-clip padding changes the conclusion.

For a note-level check, match whole-clip RMS to the reference, then compare non-overlapping 100 ms stereo windows. A window is active when reference level exceeds its own clip RMS minus 10 dB. Count windows where the estimate falls more than 6 dB below the active reference. Adjacent windows may represent a single note. For spectral checks compare power in 30–150, 150–300, 300–500, 500–1000, 1000–2000 and 2000–8000 Hz bands using 100 ms Hann windows. Exclude bands over 35 dB below their reference frame. These measures can reveal problems but do not establish audible quality by themselves.
