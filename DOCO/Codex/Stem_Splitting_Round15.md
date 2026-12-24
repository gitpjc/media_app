# Round 15 · Where does bass detail disappear?

The raw SC-Former Small output already has much less energy at 1–2 kHz on two Mother Mary phrases. The later cleanup also removes some high frequencies, particularly around short sounds. The balance varies with the passage. On the Time On My Hands slide there is already more energy in this band than in Moises.

[Waveforms, spectrograms and stereo differences](Bass_Round15_Explorer.html) · [Previous listening results](Stem_Splitting_Round14.md)

## Measured differences from Moises AI in dB at 1–2 kHz

| Passage | HTDemucs4 FT Bass | SC-Former Small | SC Clarity 1+1 | SC Glide Control | SC Detail Guard |
|---|---:|---:|---:|---:|---:|
| Mother Mary 0:36.400–0:36.990 | −4.0 | −33.9 | −33.9 | −33.9 | −14.0 |
| Mother Mary 2:30.950–2:35.600 | −5.9 | −13.8 | −13.8 | −14.6 | −9.7 |
| Mother Mary 0:10.500–0:16.500 | −1.7 | −3.6 | −3.6 | −9.0 | −8.4 |
| Time On My Hands 1:38.159–1:40.286 | +1.9 | −2.1 | −2.4 | −3.7 | −1.0 |
| Time On My Hands 1:42.960–1:43.347 | +21.1 | +17.9 | +17.7 | +17.7 | +17.7 |

Each file was matched to the reference over the shared duration using stereo RMS. Band measurements average stereo power in 100 ms Hann windows spaced 1,102 samples apart at 44.1 kHz. The Moises slide is very quiet in this band, exaggerating relative differences. Moises is a preference reference. Its processing and the isolated studio bass are unknown.

The held note gained 19.9 dB in a very weak band. Its normalized spectral correlation to Moises rose only from 0.22 to 0.30. At 1:38 in Time On My Hands, correlation fell from 0.52 to 0.48 despite the smaller level difference. Extra energy can include bleed. The full mix has only 0.15 and 0.03 correlation respectively in the same windows. It was excluded from the blend.

## Experiment

SC Detail Guard starts from SC Glide Control. It blends existing central-channel peaks from cached HTDemucs4 FT Bass and SC-Former Small between 390 and 2450 Hz. It uses bass strength, phase agreement, peak prominence and persistence, with a level cap. A second pass fades the addition out around strong 2–4 kHz bursts previously removed between SC Clarity and Glide. The same rules apply to both songs without timestamp overrides or Moises input. No new inference was needed. Local scripts are in `scratch/phase3/round15`.

The first attempt raised peak 1.2–4 kHz energy at 1:48.310–1:48.350 from −63.70 to −61.12 dBFS. The guard returned it to −63.70 using 10 ms windows every millisecond. The samples across that click window still differ. The Mother Mary sound at 0:21.052–0:21.199 and gap at 2:13.850–2:14.180, plus Time On My Hands at 1:42.960–1:43.347 and 3:37.496–3:37.689, are identical to Glide before playback gain. Earlier faults there remain.

In both variants, 1 Mother Mary frame and 127 Time On My Hands frames were over 12 dB below Moises when Moises exceeded −35 dBFS. Counts above −55 dBFS with Moises below −70 were 180 and 6. These 20 ms counts check gross changes only. Short mono auditions suggested a subtle change in texture with the held bass still less defined than Moises. Keep Glide as the baseline pending stereo feedback.

## Listening sessions

Open the numbered JSON files under `Sessions/Round 15 Mother Mary (CueSlice Session)` or `Sessions/Round 15 Time On My Hands (CueSlice Session)`. All start in A, with full-recording RMS matching. The session reader loaded each pair and decoded equal frame counts with loop smoothing at 48 kHz. Live device playback was not tested. CueSlice 0.26.2 is unchanged.

| Session | A | B | Loop |
|---|---|---|---|
| 01 | SC Glide Control | SC Detail Guard | Mother Mary 0:34.650–0:39.450 |
| 02 | Moises AI | SC Detail Guard | Mother Mary 0:34.650–0:39.450 |
| 03 | SC Glide Control | SC Detail Guard | Mother Mary 2:30.950–2:35.600 |
| 04 | Moises AI | SC Detail Guard | Mother Mary 2:30.950–2:35.600 |
| 05 | SC Glide Control | SC Detail Guard | Time On My Hands 1:37.350–1:41.450 |
| 06 | Moises AI | SC Detail Guard | Time On My Hands 1:37.350–1:49.400 |

## Paul's listening results

In 01 Paul heard no difference. In 03 he preferred B (SC Detail Guard) for clarity and note definition. In 05 he also preferred B over SC Glide Control. In 02, 04 and 06 he consistently preferred A (Moises AI), describing clearer, less muddy bass with more apparent high frequencies. These observations do not establish whether Moises applies EQ.

### Balance over the full listening loops

Each value is the 1–2 kHz level in dB relative to that stem’s own 40–150 Hz level in the same loop. This measures the balance Paul heard across the phrase. The earlier table compares shorter excerpts to Moises after whole-track level matching.

| Sessions | SC Glide Control | SC Detail Guard | Moises AI |
|---|---:|---:|---:|
| 01 and 02 | −48.5 | −41.7 | −27.5 |
| 03 and 04 | −40.7 | −35.7 | −26.1 |
| 05 | −45.6 | −42.8 | −40.3 |
| 06 | −38.8 | −38.0 | −35.4 |

The largest rise occurred in 01, where Paul heard no change. The upper band remained very quiet. In 05, Detail Guard also increased 500–1000 Hz relative to the low end by 1.33 dB versus Glide, compared with 0.25 dB in 01. The 150–300 Hz band relative to 40–150 Hz was 1.69 dB stronger in Detail Guard than Moises in 05, but only 0.09 dB stronger in 01. A fixed cut across both songs could remove body unnecessarily. Use Detail Guard as the next experimental starting point and retain Glide as a control. Test changes to low mids separately from changes to attack detail.
