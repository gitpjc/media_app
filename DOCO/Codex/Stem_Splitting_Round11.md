# Round 11 · Bass attack and ringing

CueSlice 0.26.2 · 07 - Time On My Hands · [Waveforms, spectrograms and differences](Bass_Round11_Explorer.html)

SC Contour is an offline candidate. SC Clean remains the control and [SC Tail](Stem_Splitting_Round10.md) is the previous trial. The production separator is unchanged.

## Listening feedback and pitch movement

Paul heard little difference between SC Tail and SC Contour in 01 and 03. In 02 and 04 he described Moises AI as ringing and SC Contour as swooping. In 05 the SC Contour slides rang out longer than SC Clean. He did not state a preference for the longer notes.

[Waveform and spectrogram close-up of 04 and 02](Bass_Round11_Swoop.svg)

In 04 the selected 03:37.496–03:37.689 interval measured −32.08 dBFS in Moises AI and −25.81 dBFS in SC Contour after matching levels over the shared duration. SC Clean measured −25.89 and SC Tail −25.61 dBFS. The pronounced rising sound was already in the control.

| Window centre | Moises AI peak | SC Contour peak |
| --- | ---: | ---: |
| 03:37.520 | 302 Hz at −38 dBFS | 268 Hz at −24 dBFS |
| 03:37.580 | 288 Hz at −36 dBFS | 287 Hz at −21 dBFS |
| 03:37.660 | 299 Hz at −28 dBFS | 299 Hz at −28 dBFS |

In 02, at 01:45.640, both have a moving component near 250 Hz. The peak was about 9 dB stronger in SC Contour. The later 300 Hz tone was stronger in Moises AI. These are the strongest peaks in the 150–350 Hz band using 50 ms Hann windows on the stereo average. They need not represent the bass fundamental or even the same instrument. The audible difference is consistent with a stronger rising sound relative to the sustained tone. Its source remains uncertain.

For a future trial, test reducing the moving component before the note settles, holding the sustained portion fixed. Compare the isolated change with SC Contour and Moises AI, then check the complete phrase. Keep SC Clean as the baseline.

## Method

Paul heard a louder sound in SC Tail at 01:45.642–01:46.610 and a stronger, longer ring around 03:38. SC Contour follows the moving frequency of strong attacks and briefly reduces their level when the slide has a weak landing. It reduces a competing upper tone more strongly and limits recovery gain and duration when the mix is strong relative to the detected note. The mix can contain other instruments at the same frequency. There are no timestamp edits or Moises samples in processing.

The first trial, SC Balance, shortened the later ring too far. SC Contour relaxed the gain reduction and shortened the attack treatment. Both trials used local spectra and CPU processing without new inference. The output differs from SC Tail in four regions starting near 00:52.849, 01:45.590, 03:37.468 and 03:45.464. All samples matched SC Tail at 01:42.620–01:43.990 and 01:47.650–01:49.250.

## Measurements and listening

| Measure | SC Clean | SC Tail | SC Contour | Moises AI |
| --- | ---: | ---: | ---: | ---: |
| 01:45.692 attack peak, 150–350 Hz, dBFS | −20.1 | −20.1 | −25.9 | −28.3 |
| 01:46.192 upper peak, 430–470 Hz, dBFS | −41.9 | −51.3 | −63.2 | −67.3 |
| 01:45.642–01:46.610 RMS relative to Moises AI, dB | −2.54 | −1.00 | −2.84 | 0 |
| 03:37.920 peak, 150–350 Hz, dBFS | −43.1 | −30.1 | −34.5 | −33.8 |
| 03:37.650–03:38.240 RMS relative to Moises AI, dB | −2.59 | +1.63 | −0.61 | 0 |
| Last 280–320 Hz peak above −40 dBFS in the later test | 03:37.730 | 03:38.140 | 03:38.030 | 03:38.080 |

Levels use common-duration RMS matching to Moises AI. Spectral peaks use the stereo average with 100 ms Hann windows centred at the listed times. The last threshold crossing uses 10 ms steps and is only an estimate of ring duration.

In short mono auditions the third slide had a gentler attack and the later ringing was less prominent. The third slide still faded sooner than Moises AI. Its entire reported range was 2.84 dB below Moises AI despite a stronger initial peak. The treatment around 00:52.85 also moved that passage about 0.8 dB lower than SC Tail. The whole-song matched weak-window count remained 127, with six excess quiet windows. The four-stem benchmark still needs headroom at 1.055 peak. All available comparison sessions use this song.

## Listening set

Open the numbered JSON files in `Sessions/Bass round 11 (CueSlice Session)`. Both sides passed the reader, frame count and playback edge checks. Difference plots are diagnostic only.

| ID | A | B | Listen for |
| --- | --- | --- | --- |
| 01 | SC Tail | SC Contour | Attack and upper ringing on the third slide |
| 02 | Moises AI | SC Contour | Whether the third slide fades too quickly |
| 03 | SC Tail | SC Contour | Ring level and duration near 03:38 |
| 04 | Moises AI | SC Contour | Whether the later note sounds natural |
| 05 | SC Clean | SC Contour | Overall preference across all four slides |

Scripts and intermediate files remain in `scratch/phase3/round11`. Earlier sessions are intact.
