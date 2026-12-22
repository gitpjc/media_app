# Round 9 · Slide recovery and guitar overlap

CueSlice 0.26.2 · 07 - Time On My Hands · [Waveforms, spectrograms and difference levels](Bass_Round9_Explorer.html)

## Listening results

Retain SC Clean as the control. Paul preferred SC Sustain for the isolated second slide in 01. In 02 Moises AI and SC Sustain sounded close apart from a lower ring in Moises AI and a higher one in SC Sustain. In 03 and 05 he preferred SC Clean, with more ringing in SC Sustain in 05. Moises AI won 04. There was little audible difference in 06–08, and 09 was close apart from the slides. There is no clear listening case for applying either treatment across the entire recording.

For the original Round 8 session 03 retest, Paul slightly preferred A (SC Clarity 1+1). Whether the repeat click disappeared at the original boundary remains unconfirmed. For future rounds, reserve subtraction tracks such as 10–12 for analysis. No listener rating is needed.

### Ring near 01:43.022–01:43.720

In the early part at 01:43.100–01:43.320, SC Sustain and Moises AI both have a strong 298–299 Hz component, within 0.2 dB of each other. Later at 01:43.340–01:43.550, the strongest tones in the two measured bands diverge.

| Source | Near 300 Hz | Near 450 Hz |
| --- | ---: | ---: |
| Moises AI | −29.9 dBFS | −60.9 dBFS |
| SC Clean | −56.9 dBFS | −35.2 dBFS |
| SC Sustain | −38.9 dBFS | −35.2 dBFS |

Values are Hann-windowed peak amplitudes of the stereo average after matching overall RMS to −20.05 dBFS. The higher tone already exists in SC Clean. Session 10's difference contains negligible 450 Hz energy here. In the fourth slide at 01:48.360–01:48.850 the added sound instead peaks near 225 Hz in the 220–350 Hz band. The two perceived rings may have different causes. Test selective recovery and decay separately before applying any frequency cut.

## Playback change

Version 0.26.2 applies a smooth stereo gain curve to the first and last 96 frames of repeated playback at 48 kHz. It uses a shorter taper for very short selections. The last frames are held until decoding finishes. Mid-pass tuning and mixer changes retain the existing transition. Cached loops store the processed frames once. Ordinary playback, the drill count-in and file exports bypass the taper.

Paul confirmed the click disappeared when the end of Round 8 session 03 moved by 40 ms in session 13. A local C++ check then decoded the original 02:12.450–02:16.150 selection using the app's mixer and the new taper. On both sides the largest instantaneous jump at the join fell from 0.404 to zero. All 177,600 frames remained and every sample outside the two edges matched the unprocessed render. Smoke and audio quality tests passed. Physical WASAPI playback remains to be assessed by ear.

## Experimental bass processing

SC Clean remains the control. Two independent full-song CPU experiments use the existing local files. Neither requires new inference. Neither is enabled in the application. Moises AI is used only for comparison. The script uses 4,096-sample Hann windows, 512-sample hops and shared stereo masks at 44.1 kHz.

**SC Sustain** follows an ascending upper partial in SC Clean and looks for a persistent nearby peak in the original mix. It adds a tapered, level-limited amount from that frequency region when the partial fades. The first trial, SC Glide, overshot the reference in the second slide. The revised gain accounts for nearby energy already present in SC Clean. The detector found 32 regions above 0.02 mask gain, spanning about 10 seconds. A coincident vocal or guitar tone can still enter.

**SC Filter** attenuates overlapping upper frequencies where the existing CueSlice guitar stem is strong relative to SC Clean. Its maximum mask reduction is 49% in amplitude. It affects about 98 seconds above 0.02 gain reduction. It can remove real bass harmonics. Keep this separate from SC Sustain pending listening feedback.

| Measurement | SC Clean | SC Sustain | SC Filter |
| --- | ---: | ---: | ---: |
| 01:43.080–01:43.200 relative to Moises AI, matched RMS | −8.07 dB | −1.26 dB | −7.94 dB |
| 01:42.960–01:43.347 relative to Moises AI, matched RMS | −2.38 dB | +0.04 dB | −2.25 dB |
| 01:45.830–01:46.120 relative to Moises AI, matched RMS | −10.80 dB | −3.47 dB | −10.67 dB |
| 226 Hz amplitude at 01:39.000–01:39.120, matched, Moises AI −23.1 dBFS | −16.5 | −16.5 | −21.8 |
| Click band peak around 01:48.319, dBFS | −63.70 | −63.70 | −63.71 |
| Weak matched 20 ms windows, Round 6 thresholds | 127 | 107 | 127 |
| Excess in quiet windows before matching | 6 | 6 | 6 |
| Four-stem benchmark peak before limiting | 1.055 | 1.055 | 1.015 |

In the short audition SC Sustain filled more of the dropout but the upper tone still ended sooner than in Moises AI. SC Filter changed the tone near 01:39. Energy at a shared frequency cannot establish which instrument produced it. The four-stem sums still require headroom.

## Sessions

Open the JSON files in `Sessions/Bass round 9 (CueSlice Session)`. Both tracks in each of the 12 sessions passed loading and frame-count checks. Comparisons 01–09 use shared-duration RMS matching. Leave Match loudness off for 10–12. The difference plots show levels before listening gain. Differences can reflect phase and timing as well as separation.

| ID | A | B | Focus |
| --- | --- | --- | --- |
| 01 | SC Clean | SC Sustain | Second slide dropout |
| 02 | Moises AI | SC Sustain | Second slide definition and decay |
| 03 | SC Clean | SC Sustain | All four slides |
| 04 | Moises AI | SC Sustain | Third slide tail |
| 05 | SC Clean | SC Sustain | Fourth slide and click |
| 06 | SC Clean | SC Filter | Possible bleed at 01:38.159–01:40.286 |
| 07 | Moises AI | SC Filter | Same passage |
| 08 | SC Clean | SC Filter | Full benchmark for lost detail |
| 09 | Moises AI | SC Sustain | Full benchmark for added sounds |
| 10 | SC Sustain | SC Sustain minus SC Clean, doubled | Added sound |
| 11 | SC Clean | SC Clean minus SC Filter, doubled | Removed sound |
| 12 | Moises AI | Moises AI minus 1.069682 × SC Sustain | Remaining differences |

The original sessions and FLACs remain intact. Scripts, logs and the prior CueSlice 0.26.1 executable are under `scratch/phase3/round9`. The prior executable needs the DLLs in `dist`. The loop verification harness is under `scratch/loop-check-0262`.
