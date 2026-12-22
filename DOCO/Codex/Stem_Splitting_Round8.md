# Round 8 · Bass slides, clicks and difference listening

CueSlice 0.26.1 · 07 - Time On My Hands · [Waveforms, spectrograms and difference plots](Bass_Round8_Explorer.html)

Keep SC Clarity 1+1 as the control. SC Clean is the first candidate to audition. SC Focus is a separate tone experiment. No application or model changes. All work used local saved audio on CPU. The two names describe processing on the same SC-Former Small and HTDemucs4 FT Bass blend.

## Processing

SC Clean detects isolated 2–4 kHz bursts across the whole file in stereo 10 ms Hann windows about 5 ms apart. It compares each burst with both flanks 50–85 ms away. A shared tapered mask subtracts up to 91% of a 257-tap high-pass signal above approximately 1,050 Hz. The detector touched 53 regions. Some may contain legitimate attacks. No timestamps or Moises data enter processing.

SC Focus applies linear-phase EQ to SC Clean, cutting up to 1.25 dB below 150 Hz and lifting up to 2.4 dB across 230–1,050 Hz, strongest at 465–750 Hz. This may expose background sounds. The local CPU trial took about 0.95 s for decoding and transient processing and 0.66 s for EQ, excluding FLAC encoding and model work.

## Results

| Measure | SC Clarity 1+1 | SC Clean | SC Focus |
| --- | ---: | ---: | ---: |
| Peak 1.2–4 kHz at 01:48.310–01:48.350, dBFS | −51.33 | −63.70 | −63.66 |
| Weak 20 ms windows after level matching against Moises | 127 | 127 | 123 |
| Excess in quiet windows before matching | 6 | 6 | 6 |
| Median absolute level difference in active windows, matched, dB | 0.49 | 0.49 | 0.57 |
| Solo peak | 0.597 | 0.580 | 0.632 |
| Four-stem benchmark peak before limiting | 1.055 | 1.055 | 1.036 |

Paul heard the click disappear in SC Clean. The four-stem sum still needs headroom. Thresholds follow [Round 6](Stem_Splitting_Round6.md). Equal quiet counts cannot establish equal bleed.

## Listening decision and follow-up

Keep SC Clean as the experimental candidate and SC Clarity 1+1 as the rollback point. Set aside the extra SC Focus EQ. Paul preferred SC Clean in 02, heard no clear difference in 03 apart from a shared loop click, and heard little change with EQ in 04 and 06–08. Moises AI was clearer in 05 and had smoother, better defined slides in 09. Paul auditioned 10–12 without reporting a preference.

Three additional sessions reuse the original FLACs. All passed the CueSlice reader and frame-count checks on both sides. The original JSON files are unchanged.

Paul confirmed that the repeat click disappeared in 13, agreed with the assessment in 14 and heard a clear difference in 15. See [Round 9](Stem_Splitting_Round9.md) for the playback fix and independent bass experiments.

| ID | A | B | Inspection |
| --- | --- | --- | --- |
| 13 | SC Clarity 1+1 | SC Clean | Session 03 with only the loop end moved from 02:16.150 to 02:16.190. Start remains 02:12.450. |
| 14 | Moises AI | SC Focus | 01:38.159–01:40.286, possible bleed or artifacts |
| 15 | Moises AI | SC Clean | 01:42.960–01:43.347, slide dropout |

**Loop click.** At 48 kHz the larger channel jump from the final sample back to the first fell from 0.4044 to 0.0121 full scale in both files, about 30 dB smaller. The sharp click was much less apparent in an offline playback of the revised join. The player repeats this short cached range directly. Test 13 checks the boundary hypothesis without changing player code.

**Possible bleed.** The largest matched 40 ms difference in 14 began at 01:39.039. In a 120 ms window starting at 01:39.000, SC Focus and the imported guitar both had strong components around 226 Hz. The bass reference also has a nearby harmonic. Overlap alone cannot identify leakage. Check the shared frequencies before boosting harmonics.

**Slide.** SC Clean is 7.9–8.2 dB below Moises AI across three consecutive matched 40 ms windows from 01:43.080 to 01:43.200. The first 226 ms of session 15 overlap the second original regression range, where SC Clean and SC Clarity cancel exactly. The dropout predates click control. Around 01:43.120–01:43.240 a 299 Hz component is much stronger in Moises AI bass and also present in imported vocals and guitar. Track pitch and continuity before considering any recovery. Include the full extended range in future tests.

### Slide regression checks

Common-duration RMS matched changes against SC Clarity 1+1, in dB. The raw difference column uses original sample levels.

| Selection | SC Clean | SC Focus | SC Clarity 1+1 minus SC Clean RMS |
| --- | ---: | ---: | ---: |
| 01:40.209–01:40.479 | 0.00 | +1.18 | Digital silence |
| 01:42.799–01:43.186 | 0.00 | +1.33 | Digital silence |
| 01:45.583–01:45.815 | 0.00 | +1.14 | −78.58 dBFS |
| 01:48.136–01:48.406 | −0.01 | +1.44 | −61.17 dBFS |

SC Clean kept the strongest 32–603 Hz bin in every measured slide frame. Summed energy in that band changed by under 0.004 dB per frame using a 4,096-sample Hann window and 220-sample hop. The fourth slide retains its rising harmonics in the plot. These checks compare with the existing baseline and cannot establish fidelity to an isolated studio performance.

## Listening guide

Open the numbered JSON files in `Sessions/Bass round 8 (CueSlice Session)`. All 12 passed the session reader and decoded the expected frame count on both sides. Sessions 01–09 have loudness matching enabled.

| ID | A | B | Listen for |
| --- | --- | --- | --- |
| 01 | SC Clarity 1+1 | SC Clean | Click near 01:48.319 |
| 02 | SC Clarity 1+1 | SC Clean | Four slides |
| 03 | SC Clarity 1+1 | SC Clean | Softened attacks near 02:12.9 and 02:15.6 |
| 04 | SC Clean | SC Focus | Tone across the benchmark |
| 05 | Moises AI | SC Focus | Definition and boominess |
| 06 | SC Clean | SC Focus | Muffled phrase near 01:38 |
| 07 | SC Clean | SC Focus | Background around 02:10.5 |
| 08 | SC Clean | SC Focus | Sustain and noise near 03:30 and 03:34 |
| 09 | Moises AI | SC Clean | Four slides against reference |
| 10 | SC Clarity 1+1 | SC Clarity 1+1 minus SC Clean | Removed sound, +24 dB |
| 11 | SC Clean | SC Clean minus matched SC Focus | Tone change, +12 dB |
| 12 | Moises AI | Moises AI minus matched SC Focus | Combined differences, unity gain |

### How to read the difference

Keep Match loudness off in 10–12. B is the stereo sample difference with a fixed audition gain. Both files share the original timeline. Session 10 uses unity subtraction. Sessions 11 and 12 first multiply SC Focus by 1.101129 and 1.179120 respectively to match the A recording's RMS over the shared 10,989,944 frames. All difference tracks use only this common duration with silence appended to the recording length. Each decoded result agreed within half a 16-bit step. The viewer shows 100 ms RMS before audition gain through 04:09.200.

The largest 100 ms changes start at 02:12.900 in 10, 01:45.300 in 11 and 01:32.200 in 12. Timing, phase and the balance of harmonics all affect cancellation, especially across independent models. Audition both sources before deciding which sounds better. The local scripts and measurements are under `scratch/phase3/round8`. No separate difference playback mode was added to the app.
