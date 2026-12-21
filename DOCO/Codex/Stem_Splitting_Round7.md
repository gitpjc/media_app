# Round 7 · SCNet Small bass evaluation

**Keep SC Clarity 1+1 as the experimental baseline.** Paul preferred it overall to SCNet Small on 07 - Time On My Hands. Keep Moises AI as the listening reference.

## Paul's listening review

In 01 Paul heard four missing or nearly missing slides in SCNet Small relative to Moises AI. In 02 the click was gone in SCNet Small. In 03 SCNet Small recovered notes lost by SC-Former Small. In 04–07 Paul consistently preferred SC Clarity 1+1 for less bleed or background noise, including the sustain passage in 06 and the full comparison in 07.

[Compare the four waveforms](Bass_Round7_Slides.svg). Values below are stereo RMS differences in dB relative to Moises AI after matching over the common recording duration. Each column of the figure spans 500 ms. Shading marks the exact measurement range.

| Slide | SCNet Small | SC Clarity 1+1 |
| --- | ---: | ---: |
| 01:40.209–01:40.479 | −0.9 | +2.0 |
| 01:42.799–01:43.186 | −6.3 | −0.5 |
| 01:45.583–01:45.815 | −2.2 | +1.1 |
| 01:48.136–01:48.406 | −6.8 | +0.6 |

The last slide is already 13.1 dB weaker in SCNet Small over 01:48.136–01:48.300, before the click near 01:48.319. Its level recovers around the click. The two effects may have different causes. Total level alone cannot establish whether the sliding pitch survived, especially in the first range. SC Clarity also fades near the end of slide two. Check all four by ear when evaluating any future click treatment. Avoid attenuating the whole phrase.

## Local trial

The [MSST release v.1.0.6](https://github.com/ZFTurbo/Music-Source-Separation-Training/releases/tag/v.1.0.6) provided starrytong's SCNet Small checkpoint and config. The local code matches the Git tree for [scnet.py and separation.py](https://github.com/ZFTurbo/Music-Source-Separation-Training/tree/dfb586a162cf498a7e2b16ae9bf14c58d8b5ec3e/models/scnet). The checkpoint download matched the published size of 42,434,986 bytes. Local SHA-256 was `1bc0d1abb20bfdf966dcd07637bafd03e4bc13653d09ef18bc9b3e342eafe2aa`. The release API supplied no independent digest. PyTorch loaded weights only, with all keys matched and 10,578,768 parameters.

The original decoded FLAC matched the earlier SHA-256. The standalone trial used the project runtime, float32, mono-derived whole-song normalisation, 11-second stereo windows at 44.1 kHz, batch one, reflected edges, 75% overlap and Hann crossfades. PyTorch warned about the model's default rectangular internal STFT window. The model transform was left intact. Only bass was retained from the four output channels. No reference audio entered separation. All 11,014,144 stereo frames in the 16-bit FLAC matched the floating-point result within half a quantisation step. No alignment adjustment was needed.

## Machine load

An 11-second test preceded the full run on the RTX A2000. The worker used one PyTorch CPU thread and slept for at least the processing time after each block. It sampled GPU telemetry every sixth block and paused three extra seconds at 65°C or above. A 72°C sample would have stopped the trial. These settings apply to this experiment only.

| Full run measurement | Result |
| --- | ---: |
| Elapsed including model load, telemetry and idle time, excluding FLAC encoding | 48.8 s |
| PyTorch peak allocated / reserved | 646 / 712 MiB |
| Worker peak working set | 1,165 MiB |
| GPU memory before / highest sample / after exit | 854 / 1,710 / 849 MiB |
| GPU temperature before / highest sample / after exit | 50 / 66 / 60°C |
| Highest sampled GPU power and utilisation | 56.33 W and 87% |

Telemetry covers the whole GPU and can miss short peaks. The earlier SC-Former Small run allocated 379 MiB in PyTorch and FT allocated 538 MiB. SCNet Small used more GPU memory despite fewer parameters. Earlier timings used different pacing and are not directly comparable.

## Quality checks

Same [Round 6](Stem_Splitting_Round6.md) thresholds. Counts use 20 ms windows before matching. Consecutive windows can represent a single sound. Moises is a comparison source, not a studio master.

| Separator | Weak out of 6,799 active | Excess out of 3,266 quiet | Median absolute active error after matching | Solo peak |
| --- | ---: | ---: | ---: | ---: |
| SC-Former Small | 408 | 6 | 0.74 dB | 0.548 |
| SC Clarity 1+1 | 133 | 6 | 0.49 dB | 0.597 |
| SCNet Small | 306 | 92 | 0.53 dB | 0.549 |

At 01:48.310–01:48.350, peak 1.2–4 kHz band level measured −65.0 dBFS in SCNet Small, −51.3 in SC Clarity 1+1 and −68.2 in Moises. The click was less apparent in SCNet Small, although a thin ringing sound remained. At 02:10.520–02:11.020 all 25 quiet windows exceeded −55 dBFS in SCNet Small. Background audio was audible there. Substitution in the four-stem CueSlice benchmark gave −28.90 dBFS residual and a 1.010 pre-limiter peak, so the unity sum still needs headroom.

| Start of matched 80 ms window | SCNet Small minus Moises | SC Clarity 1+1 minus Moises |
| --- | ---: | ---: |
| 00:49.755 | +1.9 dB | +6.6 dB |
| 01:38.440 | −1.5 dB | −2.9 dB |
| 01:39.510 | −0.8 dB | +1.6 dB |
| 03:30.011 | −16.8 dB | −8.0 dB |
| 03:34.700 | −12.1 dB | −5.6 dB |

## Listening and visual review

[Offline spectrogram viewer](Bass_Round7_Explorer.html). The seven passages and seven sources share the Round 5 display settings. The plot ends at 1,500 Hz, so use session 02 to hear the click. The viewer contains measurements only.

Open the JSON files in `Sessions/Bass round 7 (CueSlice Session)` using CueSlice 0.26.1. The files share relative paths, common-duration RMS matching and zero offsets. All seven passed the reader, file hashes and both sides of loop decoding.

| Session | A | B | Focus |
| --- | --- | --- | --- |
| 01 | Moises AI | SCNet Small | Full benchmark |
| 02 | SC Clarity 1+1 | SCNet Small | Click near 01:48.320 |
| 03 | SC-Former Small | SCNet Small | Retention through 01:35–01:40 |
| 04 | SC Clarity 1+1 | SCNet Small | Background around 02:10.520 |
| 05 | SC Clarity 1+1 | SCNet Small | Extra tone at 00:49.755 |
| 06 | SC Clarity 1+1 | SCNet Small | Early fades around 03:30 and 03:34 |
| 07 | SC Clarity 1+1 | SCNet Small | Full benchmark |

Scripts, source, checkpoint and logs remain local under `scratch/phase3/round7`. The production application, runtime and prior sessions are unchanged.
