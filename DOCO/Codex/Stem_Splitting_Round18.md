# Round 18 · Choosing the next bass separator

**Keep SC Guitar Guard as the experimental baseline.** The standard Sony Research MIMO SCNet checkpoint ran locally on Windows 11, but it cut short several slides and left audible high-frequency sound. The pilot stopped after 61 seconds of source material. CueSlice 0.26.2 and its installed models remain unchanged.

[Open the waveform, spectrogram and difference comparisons](Bass_Round18_Explorer.html) · [Open the eight CueSlice sessions](<../../Sessions/Round 18 Sony pilot (CueSlice Session)>)

## Pilot results

Paul heard obvious bleed from other instruments throughout the Sony examples. Reject this candidate for CueSlice bass separation. The initial audition already exposed problems serious enough to stop before asking Paul to listen. The sessions are archived for reproducibility. No further listening review is needed. See the [listening checks](Stem_Splitting.md#listening-checks-before-sharing-comparisons) for future trials.

The clearest example is session 04. In the original 1:48.320–1:48.850 tail on Time On My Hands, Sony was 14.1 dB below SC Guitar Guard and 17.3 dB below Moises after matching over the 21-second excerpt. The rising note stops early in the spectrogram. I also heard a thin, high background sound in the downsampled mono previews. The stereo FLACs are available for listening. On Mother Mary, Sony retained much of the sustained note but did not resolve the quiet gap. Neither track justified spending more GPU time on full songs.

| Original range | SC Guitar Guard | Sony MIMO SCNet | Moises AI |
|---|---:|---:|---:|
| Time On My Hands 1:34.989–1:35.453 | +1.73 | −2.02 | +1.40 |
| Time On My Hands 1:42.960–1:43.347 | −7.70 | −14.04 | −7.70 |
| Time On My Hands 1:48.320–1:48.850 | −8.87 | −22.94 | −5.60 |
| Mother Mary 2:13.850–2:14.180 | −14.02 | −13.45 | −50.75 |
| Mother Mary 2:32.770–2:33.390 | −3.25 | −3.67 | −3.13 |
| Mother Mary 0:41.462–0:42.040 | −2.34 | −3.15 | −2.53 |

Values are stereo RMS in dB relative to each stem's own excerpt RMS. In the Time On My Hands excerpt the 2–8 kHz band measured −36.43 dB relative to total RMS for Sony, −64.03 for Guard and −73.53 for Moises (100 ms Hann windows). More energy in this band alone cannot identify bleed. Moises is an independent estimate.

### Session guide

All B tracks are Sony MIMO SCNet bass, two iterations. Sessions open on A with RMS matching across the excerpt. The explorer uses original times. CueSlice shows time from the start of each clip, so add the indicated offset when reporting a new location.

| Session | Song | A | B | Loop in CueSlice | Add |
|---|---|---|---|---|---|
| 01 | Time On My Hands | SC Guitar Guard | Sony MIMO SCNet | 8.350–10.550 | 1:31 |
| 02 | Time On My Hands | Moises AI | Sony MIMO SCNet | 8.350–10.550 | 1:31 |
| 03 | Time On My Hands | SC Guitar Guard | Sony MIMO SCNet | 3.500–5.250 | 1:31 |
| 04 | Time On My Hands | Moises AI | Sony MIMO SCNet | 11.650–18.400 | 1:31 |
| 05 | Mother Mary | SC Guitar Guard | Sony MIMO SCNet | 20.950–25.600 | 2:10 |
| 06 | Mother Mary | Moises AI | Sony MIMO SCNet | 20.950–25.600 | 2:10 |
| 07 | Mother Mary | Moises AI | Sony MIMO SCNet | 2.800–5.250 | 2:10 |
| 08 | Mother Mary | SC Guitar Guard | Sony MIMO SCNet | 6.460–8.040 | 0:34 |

### Reproducibility and resource use

The isolated folder `scratch/phase3/round18` contains the pilot, logs and the local evaluation copy of [Sony's v1.0.0 release](https://github.com/SonyResearch/mimo-audio-separation/releases/tag/v1.0.0). The 39,354,515-byte archive `mimo-scnet_small.zip` matched GitHub's SHA-256 `f0eaaab7e899ffc548b29d51d76b89727253fb0a529b787b258eabfcf47db6fb`. Source revision `e172761a0798bef8a549d440a276218529b53edb`. Verified model source blobs before adapting import paths for the local runner. Loaded tensors with weights_only and all keys matched. Used existing embedded PyTorch with no package installation.

An initial 11-second window per song confirmed that output index 1 was bass. Correlations with the imported bass were 0.849 and 0.952 on the inner nine seconds. The four estimates summed back to the mixture within 0.000001 peak error. Bypassing the final mixture projection in a separate diagnostic made leakage worse. All listening sessions use the standard projected second iteration.

The final run used stereo 44.1 kHz original audio, FP32, batch one, 11-second windows with source context, 50% Hann overlap, and 0.75 seconds rest per window. No Moises audio entered inference. Fifteen windows took 6.31 seconds of timed forward work and transfers excluding pauses, monitoring and setup. Peak PyTorch allocation was 684 MiB with 854 MiB reserved. Process peak working set was 1,131 MiB. Total GPU memory sampled 801 MiB before, at most 1,791 MiB during and 802 MiB after exit. Highest temperature sampled during the final run was 57°C and the immediate post-run reading was 58°C. These samples cannot capture every instantaneous peak. The initial pilot was separate.

All eight JSON sessions passed the project reader and loop decoder. FLACs were checked against the rendered audio and all 24 embedded plots passed decompression checks. Live Windows device playback was not tested.

## Why try another SCNet?

In [Round 7](Stem_Splitting_Round7.md), Paul heard lost slides and more noise from starrytong SCNet Small. Sony trained a different model that refines its four estimates together and keeps their sum consistent with the input. A correct sum can still assign guitar to bass. Two iterations reuse the same network but require extra computation. The four outputs are bass, drums, vocals and other. This trial would evaluate bass only and leave the app's instrument choices untouched.

[Sony's four-stem comparison](https://sonyresearch.github.io/mimo-audio-separation/html/) reports the following bass results on MUSDB18-HQ. Higher is better within each column.

| Sony experiment | Parameters | Overall separation SDR | Isolation SIR | Artifact suppression SAR |
|---|---:|---:|---:|---:|
| Sony single-step SCNet | 10.6 million | 9.10 dB | 15.64 dB | 12.47 dB |
| MIMO SCNet, two iterations | 10.6 million | 9.80 dB | 16.98 dB | 13.65 dB |
| Change | Same | +0.70 dB | +1.34 dB | +1.18 dB |

These gains are relative to Sony's own control. Neither SC Guitar Guard nor Moises AI was in that comparison. The [official repository](https://github.com/SonyResearch/mimo-audio-separation#pretrained-checkpoints) separately lists 9.65 and 10.46 dB bass SDR under its museval median-of-medians evaluation. Keep those figures separate from the paper results. Select the row named MIMO SCNet, excluding the gen variant. Confirm checkpoint provenance, file integrity and terms before running. The repository lists MIT for the code. Separate weight redistribution rights remain unverified.

## Other options reviewed

| Option | Evidence and decision |
|---|---|
| Current SC-Former Small | [ZFTurbo v1.0.24](https://github.com/ZFTurbo/Music-Source-Separation-Training/releases/tag/v1.0.24) lists 20 million parameters and 40 MB FP16 weights. Our MUSDB18HQ + MoisesDB checkpoint scores 8.9523 on MUSDB18HQ and 11.9799 on the second benchmark. The often quoted 8.5480 and 11.1425 describe the MUSDB-only variant. No reason to switch to that variant on these figures. |
| Moises-Light | [Paper, tables 4 and 5](https://arxiv.org/pdf/2510.06785) reports about 5 million parameters per target and bass scores of 10.04 dB and 10.77 dB with additional data. I could verify an [independent architecture implementation](https://github.com/crlandsc/moises-light) and [unofficial vocal weights](https://huggingface.co/youngNdum/moises-light-unofficial-vocals), but no official trained bass checkpoint. There is no evidence that this is the model behind Paul's Moises exports. |
| Meta DeFormer-S | [Official weights](https://huggingface.co/facebook/DeFormer) list 46 million parameters, 12 outputs, four-second windows, 12.95 dB bass cSDR on MoisesDB and CC BY-NC 4.0. Different dataset and scoring. The [reference environment](https://github.com/facebookresearch/DeFormer) uses Ubuntu and H100 hardware. Defer given the larger model, untested Windows path and non-commercial terms. |
| SCNet Tran Small and Masked Small | [ZFTurbo's MUSDB-only comparison](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md) reports bass scores of 8.07 and 8.32 versus 8.89 for starrytong Small. No clear reason to prioritize either above Sony's iterative approach. |

## Moises-Light availability

There is public code for the architecture and a vocal model. I could not verify a ready-to-use desktop application shipping trained Moises-Light bass separation, including StemDeck or Muscriptor. This search cannot rule out an unlisted implementation.

| Project | What I could verify |
|---|---|
| [ZFTurbo Music Source Separation Training](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/configs/config_musdb18_moises_light.yaml) | A MUSDB training configuration and [model selection code](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/utils/settings.py) for the moises_light architecture. These alone cannot separate a recording. |
| [crlandsc](https://github.com/crlandsc/moises-light) | Independent PyTorch implementation and model presets. |
| [Talker456](https://github.com/Talker456/Light-Weight-Band-Split-UNet-for-MSS) | Training and evaluation tooling with a bass target. Evaluation expects trained weights. |
| [youngNdum](https://huggingface.co/youngNdum/moises-light-unofficial-vocals) | Independently trained vocal weights based on Talker456's implementation. These do not provide a bass stem. |

Revisit if traceable bass weights become available. Training from scratch would conflict with the preference for modest resource use.

## Windows 11 and resource checks

[Round 6](Stem_Splitting_Round6.md) recorded Python 3.11.9, PyTorch 2.8.0+cu126 and an RTX A2000 with about 6 GiB. On Time On My Hands, single passes took 26.94 s for SC-Former Small and 31.55 s for HTDemucs4 FT Bass. Peak allocated PyTorch memory was 379 and 538 MiB respectively. Those figures exclude runtime overhead, guitar separation and post-processing. [Round 13](Stem_Splitting_Round13.md) documents a pause at 72°C and a paced run peaking at 69°C.

[Sony's setup](https://github.com/SonyResearch/mimo-audio-separation#environment-setup) documents Python 3.10+, PyTorch 2.5.x and CUDA 12.1 with a Linux-oriented container workflow. Native Windows inference in our embedded runtime is unverified. The checkpoint table lists 11-second training examples. At four bytes per parameter, 10.6 million parameters represent about 40.4 MiB of FP32 values alone. Activations, workspace and GPU context could dominate. There is no measured A2000 runtime or memory result for this candidate.

## Proposed evaluation after model selection

1. Keep any trial code, dependencies and weights in an isolated project folder. Inspect the checkpoint and inference path first. Leave the embedded app environment, system Python, production cache and previous sessions alone.
2. Start with one short stereo excerpt, one worker, batch one, full precision and two iterations. Use the documented model window and surrounding context. Sample GPU temperature, total dedicated memory, PyTorch allocated and reserved memory, CPU working set and elapsed time. Pace the worker as in Round 13. Pause at 72°C, stop if resource demand is excessive or monitoring fails, and verify memory release on exit. This is a proposed experimental stop point based on the earlier run.
3. Test the raw bass independently before considering a blend. Use the same aligned original audio, matched levels, normal speed and pitch. Compare A SC Guitar Guard with B Sony MIMO SCNet, then A Moises AI with B Sony MIMO SCNet. No imported stem enters inference.
4. Start with Time On My Hands at 1:39.350–1:41.550 for ringing and slide retention, then Mother Mary at 2:30.950–2:35.600 for definition. Check the missing note at 1:34.989–1:35.453, slide at 1:42.960–1:43.347 and old click at 1:48.310–1:48.350 on Time On My Hands. Check the Mother Mary swish at 0:41.462–0:42.040 and gap at 2:13.850–2:14.180.
5. Only extend to both full songs if the pilot is comfortable and promising. Use waveforms, spectrograms and subtraction alongside listening. Reject a version that removes note tails, restores clicks or needs excessive sustained load. Preserve the [Round 17 sessions](Stem_Splitting_Round17.md) for comparison.
