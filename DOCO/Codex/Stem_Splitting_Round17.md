# Round 17 · Guitar overlap in the bass stem

[Waveforms, spectrograms and differences](Bass_Round17_Explorer.html) · [Round 16 listening feedback](Stem_Splitting_Round16.md)

SC Guitar Guard is an offline variation of SC Detail Guard. The name describes the experiment. Both comparison tracks are bass. CueSlice 0.26.2 and the earlier sessions remain unchanged.

## Where the sound enters

The candidate windows came from the Round 16 comparison. Paul described extra sounds in both loops without specifying timestamps. I compared the original mix, both specialist bass estimates, intermediate blends, CueSlice and imported guitar, drums, vocals and bass.

| Passage and centre frequency | SC-Former Small | HTDemucs4 FT Bass | SC Clarity 1+1 | SC Detail Guard | Round 16 B | SC Guitar Guard | Moises bass |
|---|---:|---:|---:|---:|---:|---:|---:|
| Time On My Hands 1:40.449–1:40.549, 450 Hz | −73.8 | −27.3 | −27.4 | −27.4 | −27.4 | −41.4 | −44.1 |
| Mother Mary 2:31.775–2:31.875, 590 Hz | −43.2 | −35.4 | −36.0 | −36.0 | −29.3 | −38.2 | −41.3 |

Values are native dBFS, stereo mean power in the three 10 Hz bins centred on the indicated frequency, using a 100 ms Hann window. Round 16 B was SC Onset for Time On My Hands and SC Harmonics for Mother Mary. Round 16 used a different measure across a variable set of bins after matching levels.

On Time On My Hands the 451 Hz peak coincides with a series around 150, 300 and 451 Hz in both guitar stems. The 450 Hz region in Detail Guard has 0.97 normalized real spectral correlation with each guitar over nine overlapping analysis frames around the event. The FT estimate carries the strong tone into Clarity. SC Onset barely affects it. Drums and vocals were much weaker at the centre. In short mono previews the tone receded appreciably in Guitar Guard, although the ringing lingered after the slide.

On Mother Mary both guitars carry a strong 589 Hz component. Correlation was 0.89 with CueSlice guitar and 0.83 with imported guitar. The bass also has a series near 118, 235, 354, 471 and 589 Hz. This could be a shared harmonic. The difference from Detail Guard sounds small. These estimates share the same original recording and cannot establish instrument ownership.

## Trial and safeguards

Scripts in scratch/phase3/round17 use existing SC-Former Small, HTDemucs4 FT, SC Detail Guard and CueSlice combined guitar files. No new inference was required. The test needs a local guitar estimate even for bass-only listening. Moises stems were used for evaluation only.

The algorithm inspects 4096-sample Hann frames every 1024 samples at 44.1 kHz in blocks of 64. It reduces the central signal between 235 and 1100 Hz where the baseline exceeds SC-Former, closely follows FT and aligns with sustained guitar energy. The reduction is bounded by the SC-Former magnitude and an 88% maximum per bin. It does not isolate the exact FT contribution. A shared bass harmonic may also become quieter. The rules use no song timestamps.

The first trial added seven weak 20 ms frames around 0:56 and 1:48.64 on Time On My Hands. The final version fades out attenuation when SC-Former is weak, using a smoothed −37 to −31 dBFS ramp. Across both full recordings there were no new frames more than 12 dB below Moises where Moises exceeded −35 dBFS after RMS matching. Existing counts remain 1 and 127 for Mother Mary and Time On My Hands. This check cannot exclude subtler losses.

The 1:42.960–1:43.347 slide difference was −106.17 dBFS RMS. The 1:48.310–1:48.350 click check remained at −63.70 dBFS. The 3:37.496–3:37.689 rising sound dropped by 1.02 dB overall, so session 04 checks whether sustain suffered. The Mother Mary sound at 0:21.052–0:21.199 and quiet gap at 2:13.850–2:14.180 remained unchanged. Earlier leakage in that gap remains unresolved.

## Listening sessions

Open the numbered JSON files under Sessions in the Round 17 folder for each song. Playback begins on A with common-duration RMS matching. The reader verified all seven pairs with equal decoded frame counts and loop smoothing at 48 kHz. Both full FLAC renders passed length, peak and quantisation checks. The 36 embedded images passed decompression checks. Live Windows playback was not tested.

| Session | A | B | Loop |
|---|---|---|---|
| 01 | SC Detail Guard | SC Guitar Guard | Time On My Hands 1:39.350–1:41.550 |
| 02 | Moises AI | SC Guitar Guard | Time On My Hands 1:39.350–1:41.550 |
| 03 | SC Detail Guard | SC Guitar Guard | Time On My Hands 0:49.550–0:51.350 |
| 04 | SC Detail Guard | SC Guitar Guard | Time On My Hands 3:37.020–3:38.580 |
| 05 | SC Detail Guard | SC Guitar Guard | Mother Mary 2:30.950–2:35.600 |
| 06 | Moises AI | SC Guitar Guard | Mother Mary 2:30.950–2:35.600 |
| 07 | SC Detail Guard | SC Guitar Guard | Mother Mary 0:40.460–0:42.040 |

## Paul's listening results

Paul heard less ringing in B in 01. In 02 and 06 he preferred A (Moises AI) for clearer, less muddy notes and more audible high frequencies. In 03 he was unsure which sound was suspected bleed. In 04 and 05 he heard no significant difference. In 07 he slightly preferred B and identified a swish in A at 0:41.462–0:42.040 that was less apparent in B.

I compared the decoded stereo files before playback gain and auditioned short mono previews. I scanned 100 ms Hann windows every 10 ms for the largest A-minus-B difference. The levels below sum the three 10 Hz bins around the strongest difference in that window.

| Session | Window | Centre | A · SC Detail Guard | B · SC Guitar Guard | Moises bass |
|---|---|---:|---:|---:|---:|
| 03 | 0:50.350–0:50.450 | 450 Hz | −27.88 dBFS | −36.72 dBFS | −45.87 dBFS |
| 07 | 0:41.892–0:41.992 | 740 Hz | −48.14 dBFS | −57.39 dBFS | −57.96 dBFS |

In 03 the sound is a higher, steady ring over the tail of the sliding bass note, strongest around 0:50.350–0:50.650. Both versions contain it. Its guitar origin remains a hypothesis. In 07 the strongest differences shift from around 630 to 740 Hz. The full passage changed by only 0.01 dB RMS. This supports a localized tonal change without establishing the cause of the perceived swish. Keep Guitar Guard for further comparisons and preserve Detail Guard as the control. The overall note definition gap remains.
