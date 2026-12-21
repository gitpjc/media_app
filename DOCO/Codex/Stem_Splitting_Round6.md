# CueSlice bass separation — Round 6

## Recommendation

Keep SC Clarity 1+1 as the economical comparison for future tests. Keep FT Primary for slide detail. Neither is ready to replace the existing separator. Paul prioritises clear, complete notes and low bleed while keeping the Windows PC responsive and avoiding sustained heavy loads.

The first number counts SC-Former Small passes and the second counts HTDemucs4 FT Bass passes. This experiment removes three shifted SC-Former passes. It uses the same SC Clarity frequency selection and tonal processing as [Round 5](Stem_Splitting_Phase3.md). The existing app, sessions, model files and worker remain unchanged.

## Research shortlist

| Candidate | Evidence | Decision |
| --- | --- | --- |
| SCNet Small by starrytong | [Official repository](https://github.com/starrytong/SCNet), [published comparison](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md) and [compact ONNX export](https://huggingface.co/square-zero-labs/scnet). About 10.1 million parameters. Published bass SDR of 8.89 dB on MUSDB and 11.07 on Multisong versus 8.54 and 11.14 for SC-Former Small in the same table. | First outside candidate for a short local comparison. Four stems including bass. Try it in place of SC-Former Small, with no third model running. Prefer original precision first. The converted 12.9 MB model would need separate accuracy and runtime checks. |
| SC-Former Small | [Release v1.0.24](https://github.com/ZFTurbo/Music-Source-Separation-Training/releases/tag/v1.0.24) has 20 million parameters. Already available locally. | Continue as baseline. Test whether a different model retains the 225 Hz component around 03:30.051. |
| SubRoFormer-B | [Official results](https://github.com/ArchiMickey/SubRoformer), [paper](https://arxiv.org/html/2611.08130v1) and [weights](https://huggingface.co/archimickey/SubRoformer). The 48 kHz multi-stem base network has 97.23 million parameters. Published base and perceptual bass scores are 11.50 and 11.14 dB on MUSDB18-HQ using museval. | Defer. Larger network and internal resampling with no measured local resource advantage. Its evaluation method differs from the table above. |
| MVSep Bass specialists | [Service results](https://mvsep.com/algorithms/37) include SCNet XL and BS Roformer SW. The [public six-stem mirror](https://huggingface.co/FractalSurfer/BS-RoFormer-SW-6stem) lists an unknown licence. | No verified equivalent local checkpoint for the service's bass specialist. Avoid assuming the service scores transfer. No audio uploaded. |

I found no verified compact bass-only release with a demonstrated advantage across these passages. Model file size, parameter count and published source-to-distortion ratios cannot establish local GPU load or musical quality.

## Local efficiency check

The project runtime reported Python 3.11.9, PyTorch 2.8.0+cu126 and a CUDA-capable RTX A2000 with about 6 GiB VRAM. The trial reused saved estimates of the original 249.754-second FLAC from the previous runs. No new weights were downloaded and no neural inference was run. The blend reads memory-mapped inputs in blocks, uses a shared stereo mask and writes a 16-bit FLAC through single-threaded FFmpeg. It verified all 11,014,144 stereo frames to within half a 16-bit step.

- **Measured here.** The CPU blend and encode took 10.33 seconds. Recomputing and verifying the result took 10.34 seconds. The verification Python process peaked at 214 MiB working set including mapped pages. That figure excludes FFmpeg, the app and any model inference.
- **Prior measurements.** FT took 31.55 seconds and SC-Former Small took 26.94 seconds for one pass each. Prior peak PyTorch allocations were about 538 and 379 MiB respectively. These figures exclude driver and runtime overhead. Three additional shifted SC passes previously took 89.22 seconds in total.
- **Estimate.** Removing those passes saves roughly 89 seconds of model work on this song. The two-pass estimate is about 58 seconds of inference before blending. End-to-end time, temperature, power and sustained utilisation have not been measured in Round 6. Fewer passes shorten work but can leave peak load unchanged.

For any future live model trial, start with a short excerpt, one worker, one model at a time and batch size one. Check available memory, GPU use, power and temperature where exposed, playback responsiveness and resource release. Pace chunks with idle time when needed, pause during playback if contention occurs and avoid automatic CPU fallback that would saturate the processor. Keep model loading on demand. These are proposed controls, not features installed in CueSlice.

## Audio checks

| Test against Moises bass | SC Clarity 4+1 | SC Clarity 1+1 |
| --- | ---: | ---: |
| Weak 20 ms windows before gain matching | 126 | 133 |
| Weak windows after gain matching | 115 | 127 |
| Excess in quiet windows before matching | 5 | 6 |
| Median absolute level difference in active windows, matched | 0.48 dB | 0.49 dB |
| Solo peak | 0.600 | 0.597 |
| Four-stem mix peak before limiting | 1.051 | 1.055 |

Same criteria as Round 5. Differences are relative to another separator. Consecutive windows may represent one musical event. The unity mix still requires headroom.

| Start of 80 ms window | SC Clarity 4+1 minus Moises | SC Clarity 1+1 minus Moises |
| --- | ---: | ---: |
| 00:49.755 | +6.6 dB | +6.6 dB |
| 01:38.440 | −2.9 dB | −2.9 dB |
| 01:39.510 | +1.5 dB | +1.6 dB |
| 03:30.011 | −8.0 dB | −8.0 dB |
| 03:34.700 | −5.9 dB | −5.6 dB |

After common-duration RMS matching the three 450 ms slide windows starting at 01:43.000, 01:45.700 and 01:48.400 differed by at most 0.2 dB between candidates. Listening excerpts at 01:37.750 and 03:29.250 sounded similar, including the early fade. The extra 168 Hz tone near 00:49.755 persists in both. The efficiency trial does not resolve the two main separation faults.

## Listening set

Open a session in `Sessions/Bass round 6 (CueSlice Session)` with CueSlice 0.26.1. The first source is A. All five passed session loading, hashes and decoding on both sides. Keep the files together.

| Session | A | B | Focus |
| --- | --- | --- | --- |
| 01 | SC Clarity 4+1 | SC Clarity 1+1 | Benchmark with slides |
| 02 | SC Clarity 4+1 | SC Clarity 1+1 | Extra tone around 00:49.755 |
| 03 | SC Clarity 4+1 | SC Clarity 1+1 | Muffled notes around 01:38 |
| 04 | SC Clarity 4+1 | SC Clarity 1+1 | Early fade at 03:30 and slide at 03:34 |
| 05 | Moises AI | SC Clarity 1+1 | Full benchmark |

Local scripts and output are under `scratch/phase3/round6`. The original recordings, model outputs and prior A/B comparisons remain available.

## Paul's listening results and click investigation

In sessions 01–04 Paul heard practically no difference between SC Clarity 4+1 and SC Clarity 1+1. Keep 1+1 as the efficient baseline for future experiments on this song. In 05, Moises AI bass sounded clearer, more defined and less boomy than SC Clarity 1+1. Paul also heard a click in SC Clarity 1+1 at 01:48.058–01:48.484.

![Upper-frequency energy around the reported click](Bass_Round6_Click.png)

Replaying the decoded files with lead-in revealed a brief click near 01:48.320 in both SC Clarity versions and in SC-Former Small before blending. It was absent to my ear in Moises bass. Within the highlighted 40 ms, SC Clarity 1+1 and SC-Former Small both peaked at 01:48.319 in the 1.2–4 kHz band. SC Clarity 4+1 peaked at the same time, about 2 dB lower. The Moises drum stem peaked at 01:48.320. This is consistent with a little drum sound entering the bass estimate, although the timing alone cannot establish its origin. The SC Clarity 1+1 sample peak stayed below 0.25 of full scale in the reported range.

The chart uses original file levels, stereo band power and 10 ms Hann windows spaced 1 ms apart. The drum trace is a timing reference. Include this event in future comparisons, with enough lead-in to hear the slide and enough time afterwards to judge its decay. Check any proposed fix against the two earlier slides as well.
