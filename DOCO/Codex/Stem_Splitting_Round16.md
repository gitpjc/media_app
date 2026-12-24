# Round 16 · Bass tone and articulation

[Waveforms, spectrograms and differences from Moises AI](Bass_Round16_Explorer.html) · [Round 15 listening feedback](Stem_Splitting_Round15.md)

Each experiment starts with SC Detail Guard. The three effects were rendered separately from existing audio. No new inference, reference audio blending or changes to CueSlice 0.26.2 were needed. Open the numbered JSON files under Sessions in the corresponding Round 16 folder. A is selected initially. Level matching uses stereo RMS over the shared recording duration.

| Session | A | B | Listen for |
|---|---|---|---|
| 01 | SC Detail Guard | SC Balance | Does the bass lose too much body? |
| 02 | SC Detail Guard | SC Onset | Is the start of each note more distinct? |
| 03 | SC Detail Guard | SC Harmonics | Does the held note sound clearer or more nasal? |
| 04 | Moises AI | SC Harmonics | How much definition is missing? |
| 05 | SC Detail Guard | SC Balance | Is the bass less muddy? |
| 06 | SC Detail Guard | SC Onset | Do attacks sound cleaner or noisier? |
| 07 | SC Detail Guard | SC Harmonics | Does background noise become more obvious? |
| 08 | Moises AI | SC Onset | Compare attacks, slides and sustain. |

01–04 use Mother Mary at 2:30.950–2:35.600. 05–07 use Time On My Hands at 1:37.350–1:41.450. 08 extends the latter to 1:49.400.

## Measurements

Band levels in dB relative to 40–150 Hz in each short loop. Columns within each song show 150–300 Hz, 500–1000 Hz and 1–2 kHz. Stereo power averaged over 100 ms Hann windows every 1102 samples at 44.1 kHz.

| Version | Mother Mary | Time On My Hands |
|---|---|---|
| SC Detail Guard | −2.79 / −18.05 / −35.74 | −2.24 / −29.03 / −42.80 |
| SC Balance | −4.16 / −17.59 / −35.27 | −4.77 / −28.99 / −42.76 |
| SC Onset | −2.11 / −17.25 / −34.19 | −2.09 / −25.99 / −40.23 |
| SC Harmonics | −2.79 / −12.68 / −32.06 | −2.24 / −26.46 / −40.73 |
| Moises AI | −3.32 / −15.11 / −26.13 | −3.93 / −26.23 / −40.34 |

Balance cut the low mids further than Moises on both loops. Harmonics brightened Mother Mary, but 500–1000 Hz now exceeds Moises by 2.43 dB while 1–2 kHz remains 5.93 dB lower. Onset came close to the upper band levels on Time On My Hands. Short mono auditions still left Moises sounding more distinct. Similar power can hide differences in attack timing, bleed and sustain. Retain Detail Guard for comparison until stereo listening feedback is available.

## Processing and checks

Scripts in scratch/phase3/round16 use 4096-sample Hann windows, 512-sample hops and 64-frame blocks. Balance reduces prominent low mids by up to 3.4 dB. Onset raises existing 135–1650 Hz detail by up to 5.3 dB during a rise in bass level and spectral change. Harmonics raises persistent local peaks by up to 7 dB between 290 and 2110 Hz. Peak detection can also catch other instruments. None recreates missing audio.

The rejected first attack detector responded to pitch motion. Adding a bass-level rise criterion reduced the RMS difference from Detail Guard during 1:42.960–1:43.347 from −39.12 to −77.91 dBFS. The 3:37.496–3:37.689 rising sound still differs (−49.87 dBFS). Prior cleanup suppresses processing near removed bursts. All three renders matched the baseline samples in the 0:21.052–0:21.199 Mother Mary event, the 2:13.850–2:14.180 gap and the 1:48.310–1:48.350 Time On My Hands click window before gain matching. Existing bleed in the gap remains.

With the Round 15 quiet-frame check, Mother Mary had 180 flagged frames for Detail Guard, 189 for Balance, 178 for Onset and 179 for Harmonics. Time On My Hands had six for each. Overall matching can change threshold crossings. These counts do not prove audible bleed or its absence.

Full-length FLACs passed length, finite sample, peak and quantisation checks. SessionCheck read eight pairs and decoded the requested loop lengths with smoothed endpoints at 48 kHz. The 45 embedded plots passed decompression checks. Live device playback was not tested.

## Paul's listening results and follow-up

Paul heard no significant difference in 01, 02, 05, 06 or 07. In 03, B (SC Harmonics) sounded slightly clearer and brighter than A (SC Detail Guard). In 04 and 08, A (Moises AI) won. Extra sounds in B (SC Harmonics in 04 and SC Onset in 08) made individual notes less distinct.

I compared Moises, Detail Guard and each processed version in short mono previews and checked the level-matched stereo spectra. For each 100 ms window, I summed power in the 300–1000 Hz bins where the processed stem exceeded Moises by more than 10 dB. The following windows had the most flagged energy in each loop. These are candidate listening locations identified by analysis. Paul did not specify timestamps.

| Session | Window | Strongest flagged bin | Moises AI | SC Detail Guard | Processed B |
|---|---|---:|---:|---:|---:|
| 04 | 2:31.775–2:31.875 | 590 Hz | −41.41 | −35.64 | −29.11 |
| 08 | 1:40.449–1:40.549 | 450 Hz | −42.53 | −26.14 | −26.23 |

Values are dBFS across the flagged bins after matching each stem to −20 dBFS RMS over the common recording duration. The first sound was present before Harmonics and grew by 6.5 dB. The second was already prominent before Onset and barely changed. Selecting bins by their difference from Moises highlights discrepancies but cannot establish that a sound is bleed or identify its source. Keep SC Detail Guard as the control. Trace the second sound through the earlier separation stages before combining any treatments.
