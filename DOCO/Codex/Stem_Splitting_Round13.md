# Round 13 · Mother Mary

**Second recording test, CueSlice 0.26.2.** The aim is to test the [Round 12](Stem_Splitting_Round12.md) bass processing without changing its settings to fit this recording. Moises AI is a comparison source. No isolated studio tracks were supplied.

## Source and alignment

The source folder is `Sessions/06 - Mother Mary (CueSlice Session)`. The saved session has combined guitar soloed, speed 1.00×, zero semitones and cents, and no selection. Its recording and four CueSlice files passed the saved SHA-256 checks. The supplied JSON and FLACs are unchanged.

| Track | CueSlice file | File under Moises AI Stems | Moises AI duration |
| --- | --- | --- | ---: |
| Bass | CueSlice-Bass.flac | Bass.flac | 224.261 s |
| Drums | CueSlice-Drums.flac | Drums.flac | 226.812 s |
| Combined guitar | CueSlice-Guitar-Combined.flac | Guitars.flac | 226.812 s |
| Vocals | CueSlice-Vocals.flac | Vocals.flac | 216.875 s |

The original `06 - Mother Mary.flac` and CueSlice stems are stereo 16-bit, 44.1 kHz, 10,002,432 frames (226.812517 seconds). The imported stems are stereo 24-bit, 48 kHz. Cross-correlation of three-second segments starting at 12, 38, 63, 100, 139, 175 and 204 seconds found zero lag for drums and guitars and within two samples at 44.1 kHz for bass. Active vocal checks agreed at zero lag. Two quiet vocal windows were inconclusive. No shift or stretching was applied.

The comparison folder contains separate imported copies padded with silence at the end to 10,887,001 frames at 48 kHz. All original decoded samples were checked for exact equality and each appended sample for zero. Analysis against Moises AI uses only the shared duration.

## Supplied stems

A sustained bass note around 00:36.7 is faint in CueSlice and clear in Moises AI. The pattern repeats near 02:33. The short bass fill around 00:15.7 also sounds less distinct in CueSlice. The sampled drum passage sounded close. The guitar figure near 01:28.9 was clearer in the imported stem.

Near 01:53.5 a high, voice-like phrase in the mix is audible on the CueSlice vocal stem and Moises AI guitar stem. Over 01:53.750–01:54.300 CueSlice vocals measured −28.3 dBFS and Moises AI vocals −78.4 dBFS at original levels. Compare sessions 06 and 07. Assignment differs, and the estimates alone cannot prove the instrument of origin. The supplied CueSlice vocals are distinct from the earlier experimental Kim vocal trial.

## Bass results

[Compare waveforms, spectrograms and difference levels](Mother_Mary_Round13.html). The held notes return in both FT and the blend. In short mono auditions the blend sustained the bass at 00:36.7 and 02:33, with more wavering and less distinct upper harmonics than Moises AI. The blend retained a short note near 00:21 that sounded weak in FT. It also left low sounds in gaps where Moises AI was quieter. The difference at 02:13.850–02:14.180 was particularly clear. Raw levels there were −70.7 dBFS for Moises AI, −40.7 for CueSlice and −34.3 for the blend. These may include residual instruments or a genuine bass decay removed by Moises AI.

| Bass estimate | 00:36.400–00:36.990 | 02:32.770–02:33.390 | Weak windows | Extra sound in quiet windows |
| --- | ---: | ---: | ---: | ---: |
| Moises AI | −23.3 | −23.1 | — | — |
| CueSlice 0.26.2 | −47.6 | −43.4 | 266 | 23 |
| HTDemucs4 FT Bass | −24.3 | −24.0 | 99 | 11 |
| SC-Former Small | −25.4 | −23.3 | 4 | 182 |
| SC Glide Control | −25.1 | −23.3 | 1 | 180 |

Levels are stereo RMS in dBFS after matching the common-duration RMS to Moises AI. Of 9,510 active 20 ms windows above −35 dBFS in Moises AI, weak windows were over 12 dB below the reference. Of 940 quiet windows below −70 dBFS in Moises AI, extra sound means the matched candidate exceeded −55 dBFS. Adjacent windows can represent one event. The numbers do not count individual missed notes or establish bleed.

The experiment used the saved SC-Former Small and HTDemucs4 FT Bass weights, one pass each, followed by SC Clarity 1+1, SC Clean, SC Contour and SC Glide Control. No settings were tuned to Mother Mary. The slide detector made no changes. SC Clean and SC Glide Control have identical FLAC hashes. Keep the production separator unchanged. Future tests should check whether FT can help distinguish a pause from a sustained note without losing the short fill around 00:21.

## Paul's listening review, sessions 01–05

In 01 Paul heard missing notes, distortion and poorer definition in CueSlice than in Moises AI. In 02 he preferred B (SC Glide Control) over A (CueSlice). In 03 B (SC Glide Control) retained the notes but sounded muddier than A (Moises AI). Both measured −21.01 dBFS RMS over this loop at session gains. B had 3.4 dB less energy at 500–1,000 Hz and 14.7 dB less at 1–2 kHz. Increasing those bands could also emphasise unwanted sounds.

In 04 Paul found both versions similar overall but heard a rough sound more prominently in B. His corrected range is **00:21.052–00:21.199**. [Waveform close-up](Mother_Mary_04.svg)

| Session 04 | Full 147 ms RMS | Final 42 ms RMS |
| --- | ---: | ---: |
| A · HTDemucs4 FT Bass | −30.5 dBFS | −42.6 dBFS |
| B · SC Glide Control | −28.5 dBFS | −29.4 dBFS |
| Moises AI bass reference at source gain | −24.6 dBFS | −20.3 dBFS |

The B waveform stays stronger as A fades. A component near 742 Hz was already in SC-Former Small and also appears near 745 Hz in Moises AI. The attack is even stronger in the Moises reference. The level difference alone cannot identify how much is useful note detail or bleed. Check the attack separately from the sustained note before changing the blend.

### 05 · A — Moises AI, B — SC Glide Control

Paul heard all notes in B but found B bassier and muddier. Over 00:10.500–00:25.450 the saved gains gave stereo RMS levels of −21.39 dBFS in A and −21.47 dBFS in B. B was 0.13 dB lower at 30–120 Hz and 0.01 dB higher at 120–250 Hz. B was 2.7 dB lower at 500–1,000 Hz and 16.6 dB lower at 1–2 kHz on average, using overlapping 100 ms Hann windows.

The upper-band gap varies substantially. In a separate check with non-overlapping 50 ms Hann windows, 00:16.600–00:16.650 contributed 84.5% of A's 1–2 kHz energy versus 1% of B's. Excluding that window still left B 7.2 dB lower on average in this band. The brief bright sound in A may include other instruments. Check note attacks and space between notes separately before changing EQ. The level measurements alone cannot determine the cause of muddiness.

## Local verification

The FT worker stopped at a 72°C sample. A slower continuation reused the full recording normalisation and restarted with overlapping audio. Three overlapping hops matched exactly before joining. Both models ran separately with batch size one, one PyTorch CPU thread and cooling pauses. The highest sampled temperature on the slower runs was 69°C. PyTorch peak allocations were 538 MiB on the FT continuation and 379 MiB on SC-Former Small. Total GPU use returned to 939 MiB from 986 MiB before the experiment. These are sampled whole-device readings. The heavily paced SC-Former run took 443 seconds. Logs and local scripts are under `scratch/phase3/mary`.

All ten sessions passed file hash, reader, frame count and stereo loop boundary checks on both sides. The viewer contains 32 checked panels. The original session and app executable remain unchanged.

## Listening guide

Open a JSON in `Sessions/Mother Mary comparisons (CueSlice Session)`. Session 00 contains all eight supplied tracks with a shared selection, loudness matching enabled and no initial solo. Use A for CueSlice and B for Imported. Other sessions isolate one instrument per pair. Experimental tracks load as imported files. The session name gives the A and B order.

| ID | A | B | Passage |
| --- | --- | --- | --- |
| 00 | CueSlice | Moises AI | All four instruments, 00:42–00:58 |
| 01 | CueSlice bass | Moises AI bass | Held note, 00:34.650–00:39.450 |
| 02 | CueSlice bass | SC Glide Control | Same note as 01 |
| 03 | Moises AI bass | SC Glide Control | Repeated phrase, 02:30.950–02:35.600 |
| 04 | HTDemucs4 FT Bass | SC Glide Control | Short note, 00:19.750–00:22.450 |
| 05 | Moises AI bass | SC Glide Control | Longer phrase, 00:10.500–00:25.450 |
| 06 | CueSlice vocals | Moises AI vocals | Voice-like sound, 01:52.800–01:57.600 |
| 07 | CueSlice guitar | Moises AI guitar | Same passage as 06 |
| 08 | CueSlice drums | Moises AI drums | 00:41.600–00:48.400 |
| 09 | Moises AI bass | SC Glide Control | Quiet gap, 02:12.800–02:15.250 |
