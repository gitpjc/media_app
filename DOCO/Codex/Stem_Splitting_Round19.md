# Round 19 · Residual bass ringing

**Keep SC Guitar Guard.** Neither setting earned a listening session. The stronger treatment reduced the high ring but exposed a thin, hollow note tail in Time On My Hands. The gentler setting was too subtle to establish a useful improvement. Mother Mary sounded essentially unchanged. The earlier [Round 17 baseline](Stem_Splitting_Round17.md), app and models remain intact.

## Internal screening

The offline trial used the two full recordings and cached estimates. It reduced existing centre-channel energy between 325 and 950 Hz where the guitar maintained a strong phase match and the current bass was stronger than SC-Former Small. It backed off where SC-Former had little low-end support. No fixed song timestamps, Moises input, new model weights or GPU inference were used. The gentler test mixed the trial and baseline equally on selected excerpts.

I listened to short matched mono previews, checked stereo waveforms and spectrograms and measured stereo differences. Times below refer to the original recordings. Numbers are dBFS before matching, using three adjacent 10 Hz bins around the indicated centre, 100 ms Hann windows and mean stereo power.

| Recording and range | Hz | SC Guitar Guard | Half | Full | Moises AI |
|---|---:|---:|---:|---:|---:|
| Time On My Hands 0:50.350–0:50.450 | 450 | −36.72 | −40.62 | −47.82 | −45.87 |
| Time On My Hands 1:40.449–1:40.549 | 450 | −41.36 | −45.57 | −53.90 | −44.08 |
| Time On My Hands 1:40.650–1:40.950 | 450 | −42.08 | −45.98 | −53.08 | −50.84 |
| Mother Mary 0:41.462–0:42.040 | 740 | −60.66 | −60.97 | −61.27 | −57.76 |
| Mother Mary 2:31.775–2:31.875 | 590 | −38.21 | −38.22 | −38.22 | −41.33 |

The strongest cut reduced the 450 Hz region by 12.54 dB at 1:40.449. Overall RMS there dropped only 0.16 dB, yet the tone changed. The earlier click window at 1:48.310–1:48.350 was unchanged. Full-track 20 ms weak-frame counts stayed at 127 for Time On My Hands and 1 for Mother Mary under the Round 17 test. That broad check missed the loss of definition.

## A separate sustain problem

At 0:50.550–0:50.650 the 270–330 Hz band measured about −63 dBFS in the full trial and −27 dBFS in Moises. The baseline spectrogram already shows the early fade. The underlying SC-Former and HTDemucs4 FT bass estimates both lose this tone. The original mix and the imported vocal and guitar estimates also contain energy near 300 Hz. Ownership remains uncertain. Moises is an independent estimate, not a clean studio reference.

The next useful check is whether the pitch and timing of this component follow the preceding slide across repeated phrases. Avoid adding the original mix back solely to match Moises. Local screening scripts and plots are in `scratch/phase3/round19`. No comparison sessions were created.
