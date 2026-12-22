# Round 10 · Selective bass slide recovery

CueSlice 0.26.2 · 07 - Time On My Hands · [Waveforms, spectrograms and differences](Bass_Round10_Explorer.html)

SC Tail is an offline candidate. Keep SC Clean as the control. Paul preferred SC Sustain for the second slide but preferred SC Clean overall in the four-slide comparison. He heard a higher ring in SC Sustain than in Moises AI at 01:43.022–01:43.720. The original Round 8 loop-click retest remains unconfirmed.

## Results

The second slide sounds less shrill to me and sustains longer. The plot shows the upper line fading while the lower one continues. A small fluctuation remains near the end, where Moises AI sounds steadier. These observations are based on short mono auditions and the stereo file measurements below.

### Paul's listening review

Paul heard less ringing in SC Tail than SC Sustain in 01 and slightly louder ringing in Moises AI than SC Tail in 02. SC Clean and SC Tail sounded similar overall in 03. In 04 SC Tail had a distinctly louder sound at 01:45.642–01:46.610 than Moises AI. In 05 the ring in SC Tail was louder and lasted longer than in SC Clean.

**04 · Moises AI versus SC Tail.** Over the reported range, SC Tail averaged 1.0 dB below Moises AI, but individual tones stood out. In the first 100 ms the strongest 150–350 Hz peak was near 283 Hz in SC Tail and 301 Hz in Moises AI, about 8 dB stronger in SC Tail. SC Clean already has that strong onset. In the 100 ms centred at 01:46.192, SC Tail's 450 Hz tone was about 16 dB above Moises AI even after attenuation from SC Clean. These are possible contributors to the perceived difference.

**05 · SC Clean versus SC Tail.** The recovery raised the 300 Hz tone. In 100 ms windows spaced 10 ms apart, the last centre with a 280–320 Hz peak above −40 dBFS was 03:37.730 for SC Clean, 03:38.140 for SC Tail and 03:38.080 for Moises AI. SC Tail extended that measure by 410 ms over SC Clean. The threshold is a repeatable comparison, not a measured hearing limit.

Keep SC Clean as the control. Retain the second slide improvement for comparison. Test a lower recovery level on the later slide and check the onset and upper tone separately on the third slide. There is no clear overall preference for SC Tail in this round.

| Measurement | SC Clean | SC Sustain | SC Tail | Moises AI |
| --- | ---: | ---: | ---: | ---: |
| 01:43.080–01:43.200 RMS relative to Moises AI, dB | −8.07 | −1.26 | −0.24 | 0 |
| 01:43.340–01:43.550 near 300 Hz, dBFS | −56.9 | −38.9 | −32.1 | −29.9 |
| Same window near 450 Hz, dBFS | −35.2 | −35.2 | −57.0 | −60.9 |
| 01:43.550–01:43.720 near 300 Hz, dBFS | −62.4 | −62.4 | −39.5 | −34.1 |
| 01:45.830–01:46.120 RMS relative to Moises AI, dB | −10.80 | −3.47 | −2.67 | 0 |
| 03:37.650–03:38.240 RMS relative to Moises AI, dB | −2.59 | +2.90 | +1.63 | 0 |
| 01:48.310–01:48.350 click band peak, dBFS | −63.70 | −63.70 | −63.70 | −68.21 |

As in Round 9, narrow peaks use the Hann-windowed stereo average and levels are matched over the shared duration except for the click check. A closer level alone does not establish a cleaner separation. The matched weak-window count remained 127 for both SC Clean and SC Tail, versus 107 for SC Sustain. All three had six excess quiet windows. The four-stem benchmark still peaks at 1.055 before limiting.

## Method and limits

Reused the local SC Clean and original mix spectra with 4,096-frame Hann windows and 512-frame hops. No new inference, GPU workload or model downloads. The detector groups ascending partials and follows a persistent peak in the mix. It estimates room for a decaying, centred contribution from that region. As the original partial fades it reduces a competing tone around 1.5 times the landing frequency. This can attenuate a legitimate harmonic or add another instrument at the same pitch.

The first trial (SC Decay) followed 13 ascents and overshot the Moises AI level by up to 9.2 dB in the 590 ms post-ascent checks. SC Tail backs off when the low bass is weak or the landing is already sustained. It changed 190,554 stereo frames across five regions starting at 00:52.962, 01:42.983, 01:45.706, 03:37.585 and 03:45.464. The fourth slide from 01:48.050 to 01:49.250 matched SC Clean sample for sample. The detector used no timestamps or Moises samples. Its parameters were evaluated and adjusted on this song, so test other songs before adoption.

## Listening sessions

Open the numbered JSON files in `Sessions/Bass round 10 (CueSlice Session)`. All five passed the app reader, both-side frame counts and loop-edge checks. The difference plots are for diagnosis only.

| ID | A | B | Question |
| --- | --- | --- | --- |
| 01 | SC Sustain | SC Tail | Is the higher ring less distracting? |
| 02 | Moises AI | SC Tail | Is the same slide as smooth as it fades? |
| 03 | SC Clean | SC Tail | Which sounds more natural across all four slides? |
| 04 | Moises AI | SC Tail | Does the third slide hold long enough? |
| 05 | SC Clean | SC Tail | Does the later note sound too loud or pick up another instrument? |

The scripts and rejected trial remain under `scratch/phase3/round10`. Previous sessions and the production separator are unchanged.
