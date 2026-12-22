# Round 12 · Rising tone before the sustained bass note

CueSlice 0.26.2 · 07 - Time On My Hands · [Waveforms, spectrograms and difference plots](Bass_Round12_Explorer.html)

SC Glide Control is an offline experiment using [SC Contour](Stem_Splitting_Round11.md) as its input. SC Clean remains the earlier control. No change to the playback engine or production separator.

## What changed

Paul heard a swoop in SC Contour where Moises AI sounded more like a ringing note. The test reduces the moving component as it approaches the steady pitch. It does not shift pitch or generate notes. The detector uses earlier SC Clean and original mix spectra to find rising notes with a weak landing. It follows the dominant frequency in SC Contour with 2,048-sample Hann windows and 128-sample steps at 44.1 kHz. A shared stereo mask eases off for weaker tones and as pitch settles. No timestamp edits, Moises samples in processing, new models or GPU inference.

SC Rise, the first trial, reduced the early 01:45 passage by too much. SC Approach varied the reduction by note. SC Glide Control also reduces processing when the moving tone itself becomes faint. The final FLAC differs from SC Contour in 26,622 stereo frames (0.604 seconds) within 01:45.593–01:45.782, 03:37.441–03:37.647 and 03:45.326–03:45.541. The sustained parts from 01:45.790, 03:37.650 and 03:45.550 through the respective session ends are sample-identical before playback gain. So are the prior checks at 01:42.620–01:43.990 and 01:47.650–01:49.250.

## Listening and measurements

In short mono auditions the rising sound was less prominent, particularly at 03:37. Some movement was still audible. The earlier approach around 01:45 may now sound too soft.

### Paul's listening feedback

Paul heard no difference between SC Contour and SC Glide Control in 01 or 03. In 02 he heard no swoop in SC Glide Control and found it close to Moises AI, with a longer perceived ring in SC Glide Control. In 04 Moises AI rang more strongly early on. In 05 the two sounded slightly different without a clear preference.

Follow-up checks used the saved session gains and 80 ms Hann windows on the stereo average at 5 ms intervals. The thresholds describe frequency components and cannot measure the perceived duration of a whole note.

- **02** · The 285–315 Hz peak last exceeded −40 dBFS at 03:38.025 in SC Glide Control and 03:38.065 in Moises AI. The higher 420–479 Hz band spent more time above −35 dBFS in SC Glide Control during the comparison from 03:37.450 to 03:38.500 (140 ms versus 40 ms). The perceived longer ring remains unexplained. Avoid shortening the whole tail on this evidence.
- **04** · Both 285–315 Hz peaks first crossed −30 dBFS at 01:45.690. At 01:45.725 Moises AI was about 3 dB stronger in this band. The upper 420–479 Hz peak was also about 7 dB stronger at 01:45.650. Test early harmonic balance before moving the start of the note.
- **05** · At 03:45.450 the strongest 215–279 Hz component was about 15 dB weaker in SC Glide Control. The changing pitch is less prominent on the way into the note. From 03:45.550 the source samples match SC Contour through the end of the loop.

Keep SC Clean as the control. The direct comparisons do not establish a consistent preference for SC Glide Control. Future tests should separate early brightness from decay and use another recording before generalising.

| Interval | SC Contour | SC Glide Control | Moises AI |
| --- | ---: | ---: | ---: |
| 03:37.496–03:37.689 | −25.8 | −29.7 | −32.1 |
| 01:45.600–01:45.700 | −24.7 | −27.2 | −24.8 |
| 03:45.370–03:45.540 | −23.6 | −27.9 | −28.6 |

Stereo RMS in dBFS after matching to the common-duration Moises AI level. The peak near 287 Hz at 03:37.580 fell from about −21 to −36 dBFS, close to Moises AI in that 50 ms window. The entire 193 ms interval remains 2.4 dB above Moises AI. Similar levels cannot establish equal separation quality. The matched weak-window count stayed at 127, with six excess quiet windows. The four-stem benchmark still needs headroom at 1.055 peak.

## Bleed investigation

Compared the original mix, CueSlice and imported bass, drums, guitar and vocals, plus the saved Kim vocal estimate at the moving frequencies. At 03:37.480–03:37.600 the original CueSlice vocal output closely followed the SC Contour rise. The Kim and imported vocal estimates were weaker early on, with their strongest nearby pitches already around 294–304 Hz. At 01:45.620–01:45.680 the CueSlice drum estimate overlapped the rise while the Kim and imported vocal estimates had little energy there. Different separators may assign the same sound to different instruments. This does not establish a common source of bleed. Avoid subtracting an entire vocal or drum stem.

## Listening sessions

Open the JSON files in `Sessions/Bass round 12 (CueSlice Session)`. Both tracks in each pair passed the C++ session reader, frame count and edge checks. Plots are diagnostic only.

| ID | A | B | Listen for |
| --- | --- | --- | --- |
| 01 | SC Contour | SC Glide Control | Less swoop near 03:37 without losing the note |
| 02 | Moises AI | SC Glide Control | Remaining difference in the same passage |
| 03 | SC Contour | SC Glide Control | Whether the 01:45 slide starts too softly |
| 04 | Moises AI | SC Glide Control | Attack and ringing near 01:45 |
| 05 | SC Contour | SC Glide Control | Other affected slide near 03:45 |

Scripts and trials are in `scratch/phase3/round12`. Findings apply to this song. Prior sessions remain intact.
