# Round 14 · Bass definition

Paul heard the notes return in SC Glide Control on Mother Mary, but the bass sounded muddy and lacked the upper detail of Moises AI. This test keeps SC Glide Control intact and compares two ways of improving definition. CueSlice 0.26.2 remains unchanged.

[Open the waveforms, spectrograms and stereo difference plots](Bass_Round14_Explorer.html)

## Listening sessions

Open the numbered JSON files under `Sessions/Round 14 Mother Mary (CueSlice Session)` and `Sessions/Round 14 Time On My Hands (CueSlice Session)`. All start in A with the loop enabled. Match gains use stereo RMS over the common recording duration, so local loudness differences remain. Imported-Bass is Moises AI.

| Song | Session | A | B | Loop | Listen for |
|---|---|---|---|---|---|
| Mother Mary | 01 | SC Glide Control | SC EQ | 2:30.950–2:35.600 | Attack and body |
| Mother Mary | 02 | SC EQ | SC Recovery | 2:30.950–2:35.600 | Clarity of the repeated notes |
| Mother Mary | 03 | Moises AI | SC Recovery | 0:10.500–0:25.450 | Remaining difference in definition |
| Mother Mary | 04 | SC EQ | SC Recovery | 0:20.360–0:22.050 | Noise at 0:21.052–0:21.199 |
| Time On My Hands | 05 | SC Glide Control | SC Recovery | 1:37.350–1:41.450 | Background under notes |
| Time On My Hands | 06 | SC EQ | SC Recovery | 1:37.350–1:41.450 | Brightness versus clarity |
| Time On My Hands | 07 | Moises AI | SC Recovery | 1:37.350–1:49.400 | Slides, sustain and the old click |
| Mother Mary | 08 | Moises AI | SC Recovery | 0:20.360–0:22.050 | Follow-up using the exact loop from 04 |

## Paul's listening results and follow-up

Paul agreed with the assessment after hearing 08 (A Moises AI, B SC Recovery). [Round 15](Stem_Splitting_Round15.md) follows the upper frequencies through the processing stages.

Paul preferred A (SC Glide Control) for clarity in 01. He heard no significant difference in 02, 05 or 06. In 03 he heard more bass, muddier tone and less high-end definition in B (SC Recovery) than A (Moises AI). In 07 he preferred A (Moises AI) for definition, slides and sustain. Neither change earned a consistent preference over the baseline.

In 04 Paul heard the short unwanted sound and asked whether Moises also contained it. Both sides of 04 are local experiments. Session 08 uses the same loop with Moises AI on A and SC Recovery on B. The session reader decoded 81,120 frames per side at 48 kHz.

At 0:21.052–0:21.199 I heard a short, rounder sound in Moises and a more conspicuous hollow onset in both local versions. In a mono comparison over all 147 ms, the 500–1000 Hz waveforms correlated at 0.90 between Moises and each local version. The strongest absolute sample occurred at 21.162 s in Moises and 21.125 s in both local versions. This describes different peak shapes, not a 37 ms track offset. The original mix has overlapping guitar and drums. The shared event alone cannot distinguish a bass articulation from bleed. Avoid gating the entire event.

## Processing

Both full-length variants use the same SC Glide Control files from rounds 12 and 13. SC EQ lifts the existing stem by 3.6 dB at 475–750 Hz and 6 dB at 1.2–1.5 kHz, tapering to zero boost at 250 Hz and 1.85 kHz. SC Recovery adds a limited amount of the original stereo centre signal at 255–1840 Hz. It estimates pitch from 36–171 Hz and weights harmonics, attacks, signal strength and phase agreement with SC Glide Control or HTDemucs4 FT Bass. The confidence checks can still admit other instruments. Moises AI served only as a comparison.

Local scripts in `scratch/phase3/round14` reused cached estimates. No new model runs were needed. Processing used 4096-sample Hann windows with 1024-sample hops at 44.1 kHz. The 16-bit stereo FLAC renders passed length, peak and half-step quantisation checks. SessionCheck loaded seven sessions, decoded both sides to the requested frame counts at 48 kHz and verified smooth loop endpoints. No live device test was performed.

## Results

Band levels in dBFS after matching to the corresponding Moises recording. Each cell lists 500–1000 Hz followed by 1–2 kHz. These are means in linear power from 100 ms Hann windows stepped by 1102 samples. The short artifact row samples only part of the marked event.

| Passage | SC Glide Control | SC EQ | SC Recovery | Moises AI |
|---|---:|---:|---:|---:|
| Mother Mary 2:30.950–2:35.600 | −41.68 / −63.93 | −38.15 / −58.50 | −40.20 / −61.09 | −38.26 / −49.29 |
| Mother Mary 0:21.052–0:21.199 | −34.70 / −50.44 | −31.13 / −45.10 | −34.50 / −49.63 | −36.13 / −43.38 |
| Mother Mary 0:16.750–0:25.450 | −53.54 / −64.95 | −49.91 / −59.70 | −52.45 / −63.30 | −54.72 / −61.03 |
| Time On My Hands 1:38.159–1:40.286 | −49.91 / −64.75 | −46.32 / −59.17 | −48.96 / −63.37 | −46.82 / −61.01 |

In short mono auditions I heard a more distinct leading edge in Moises on the repeated Mother Mary phrase. EQ brightened the rough sound around 21 seconds. Recovery stayed close to Glide Control. On Time On My Hands the differences between local variants sounded subtle. The short audition used downsampled previews. Judge the stereo FLACs in CueSlice for final preference.

The early Mother Mary transient at 16.60–16.65 seconds skews the long average. Even away from it, the repeated phrase still has an 11.8 dB deficit at 1–2 kHz with Recovery. During the quiet gap at 2:13.850–2:14.180, Recovery measures −34.07 dBFS against −70.72 for Moises. The unwanted sound remains. The old Time On My Hands click check at 1:48.310–1:48.350 peaks at −63.70, −58.17 and −62.96 dBFS for Glide Control, EQ and Recovery respectively (unmatched 1.2–4 kHz, 10 ms windows every millisecond). This measures energy, not audibility.

Across each track the number of 20 ms frames more than 12 dB below Moises when Moises exceeds −35 dBFS stayed at 1 for Mother Mary and 127 for Time On My Hands across all three local versions. This checks for gross attenuation only. Differences can reflect timing, phase, bleed or choices by either separator. Moises is a listening reference, not an isolated studio track.

Keep Glide Control as the baseline. The next useful test is to isolate individual note attacks and check whether another cached bass estimate retained the missing harmonics before increasing gain. Neither experiment resolves the quiet gap.
