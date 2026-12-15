# CueSlice stem separation quality progress

## 15 December 2026 — Time On My Hands

**Evaluation baseline — CueSlice 0.21.0, Meta HTDemucs 6s.** Bass was the weakest stem for both listeners. The notes were audible, but the attacks and string detail were difficult to hear. Drums and vocals were the strongest in the assistant's assessment. The combined guitar was useful for learning the part, especially in the quieter ending.

### Source selection and export settings

Paul's screenshot shows **CueSlice v0.21.0** reporting that it saved five files. This confirms the export version. The screenshot does not establish which build originally generated the stems. The FLAC metadata identifies the encoder as `Lavf63.16.100`.

| Setting | Value shown |
|---|---|
| Source recording | `07 - Time On My Hands.flac` |
| Full recording duration | `00:04:09.754` |
| Selection start | `00:01:17.631` |
| Selection end | `00:01:50.299` |
| Selection duration | `00:00:32.668` |
| Listening mode | Stems · Mix |
| Speed | 1.00× |
| Semitones | 0 |
| Cents | 0 |
| Apply speed and pitch on save | Unchecked |

All five clips retain the original speed and pitch. For a matching Moises comparison, use the selection boundaries above. The playhead at `00:01:22.222` was already 4.591 seconds into the selection.

### Files compared

Source folder on Paul's PC — `D:\A_A_A_A\CueSlice Testing`

| Role | Filename |
|---|---|
| CueSlice mix | `07 - Time On My Hands-Mix-clip.flac` |
| Bass | `07 - Time On My Hands-stem-Bass-clip.flac` |
| Drums | `07 - Time On My Hands-stem-Drums-clip.flac` |
| Guitar (Combined) | `07 - Time On My Hands-stem-Guitar (Combined)-clip.flac` |
| Vocals | `07 - Time On My Hands-stem-Vocals-clip.flac` |

All five clips were 32.668 seconds long, in stereo, 16-bit FLAC at 44.1 kHz. Times below are relative to the start of the clip. The listening review used mono previews at 24 kHz. Measurements used the decoded 44.1 kHz files. Stereo imaging was outside the listening assessment.

### Listening scores

Paul's earlier ratings and the assistant's scores are subjective. The assistant used a clean, independently recorded studio track as the ideal. The averages give each instrument equal weight. No Moises files or isolated studio tracks were available for this comparison.

| Instrument | Paul's earlier score | Assistant's score | Listening notes |
|---|---:|---:|---|
| Bass | 4/10 | 4/10 | Muddy and overly rounded. Weak picking and string definition, with uneven tone and sustain. Some notes sound synthesised, especially around 23–28 seconds. |
| Drums | 6/10 | 7/10 | Clear snare attacks and fills, with little obvious guitar or vocal bleed. The kick lacks definition. Listen to the watery cymbal tails after the final crashes. |
| Guitar (Combined) | 6/10 | 6/10 | Chord changes are easy to follow. Brightness and string definition vary, and sustained notes sometimes sound phasey. The guitar becomes clearer during the final eight seconds as the arrangement thins out. |
| Vocals | 6/10 | 7/10 | Clear words and recognisable vocal character. Some consonants, sustained notes and transitions sound processed. Faint instrumental sounds remain in vocal gaps around 27–31 seconds. |
| **Average** | **5.5/10** | **6/10** | **Useful for practice, with bass and guitar the leading priorities.** |

### Signal checks

**Mix consistency.** Subtracting the sum of the four aligned stereo stems from the supplied mix left a residual of **−84.6 dBFS RMS**. The stems reproduce the supplied mix very closely. This check cannot establish how much of the original recording was lost or assigned to the wrong instrument. Bleed can still be present even when the tracks add up accurately.

**Clipping.** No decoded sample reached either 16-bit limit in any of the five files. The bass peaked around −5.5 dBFS. The distorted quality Paul heard could come from separation artifacts, the original tone or earlier processing. The exported levels alone cannot identify the cause.

**Bass frequency distribution.** The analysis averaged the left and right channels and measured each band's share of the full clip's squared Fourier magnitudes. Percentages are rounded.

| Frequency band | Bass energy |
|---|---:|
| Below 40 Hz | 0.02% |
| 40–100 Hz | 61.17% |
| 100–200 Hz | 27.08% |
| 200–500 Hz | 11.61% |
| 500 Hz and above | 0.12% |

About **99.88%** of the measured bass energy was below 500 Hz. This is consistent with the perceived lack of string detail. A bass recording can naturally concentrate energy at low frequencies. Compare the same passage against an independent reference before concluding that the separator removed harmonics or applying corrective EQ.

### Priorities for the next evaluation

1. Check bass attacks, upper harmonics and sustain, especially at 23–28 seconds.
2. Compare guitar tone and string definition in the dense passage and the final eight seconds.
3. Check for watery or phase-like artifacts on sustained notes.
4. Compare cymbal decay and kick definition.
5. Listen for bleed in the gaps between parts, particularly the vocal gaps at 27–31 seconds.
6. Compare vocal consonants, phrase endings and natural ambience.

For the next comparison, use the same 32.668-second passage from the original unseparated recording and the Moises Bass, Drums, Guitar and Vocals exports. Prefer FLAC or WAV at original speed and pitch. Align the clips and match listening levels before scoring. Record the app version, model, filenames and scores for each new evaluation. Use Moises as Paul's preferred benchmark and keep the original recording as a separate reference.
