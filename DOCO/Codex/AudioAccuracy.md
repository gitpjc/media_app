# CueSlice 0.12.0 audio checks

Windows 11 x64 Release build, 14 December 2026. The tests measure CueSlice's digital processing path using generated calibration signals. They do not measure a physical speaker or establish that every adjustment sounds transparent.

## What changed

SoundTouch now changes tempo with a 90 ms sequence, a 40 ms search window and 10 ms overlap. FFmpeg's band-limited resampler shifts pitch using the ratio 2 raised to the power of total cents divided by 1,200. Tempo compensates for that same ratio. At neutral settings, the effects and peak protection are bypassed.

For processed audio, a 5 ms look-ahead stage reduces gain smoothly on both channels together when a block would exceed 0.9999 full scale. This can reduce loud peaks. When the end of a selection is strongly periodic, the processor uses matching cycles from within the selection for filter context instead of flushing directly into silence. Output is capped at the requested frame count. This approach can change the final cycles of a sustained signal.

Live adjustments keep the WASAPI session open, queue the updated render from the source position and blend the two settings over 5 ms when sufficient audio remains. CueSlice still needs to seek and prime a decoder. Slow storage or heavy processing can cause gaps, and two signals with different phases can briefly cancel during a blend.

## Measurements

The [baseline](AudioAccuracy-0.11.1.csv) contains 152 renders of the original engine. The [updated results](AudioAccuracy-0.12.0.csv) contain those same cases plus 239 more. Each test input is a three-second sine at 0.999 peak. The matrix covers 110, 440, 997 and 6,000 Hz at 44.1 and 48 kHz. At 440 Hz and 48 kHz the suite sweeps all individual control steps, including 0.05× speed increments, all integer semitones and every cent from −99 to +99. Combined settings are sampled, including both opposite extremes.

| Adjustment | Cases | Largest absolute pitch error |
| --- | ---: | ---: |
| Neutral | 8 | 0 cents |
| Speed only | 66 | 0.198 cents |
| Whole semitones only | 52 | 0.182 cents |
| Cents only | 233 | 0.197 cents |
| Combined speed and pitch | 32 | 0.201 cents |

All 391 renders matched the input frame count divided by speed, rounded to the nearest frame. All eight neutral mono renders and the two same-rate stereo bypass checks reproduced the input samples exactly. A one-second WAV selection saved at 0.8× and −317 cents reopened with 60,000 frames at 48 kHz and measured 366.387 Hz from a 440 Hz input.

| Same 152 cases | 0.11.1 | 0.12.0 |
| --- | ---: | ---: |
| Worst absolute pitch error | 10.617 cents | 0.201 cents |
| Renders with sample peaks above full scale | 19 | 0 |
| Longest trailing interval below −60 dBFS | 10.31 ms | 0.021 ms |
| Worst residual relative to signal | −10.04 dB | −27.34 dB |

The test estimates pitch from phase drift and fits a sine at the measured frequency, excluding 200 ms at each end. Residual measures the remaining energy relative to total energy. It includes modulation, noise and harmonics. A more negative number is better. On the 152 matched cases, residual improved by more than 1 dB in 100, worsened by more than 1 dB in 30 and stayed within 1 dB in 22. For example, 997 Hz at 44.1 kHz and 0.75× worsened from −36.52 to −27.34 dB. A trial doubling the internal rate improved worst pitch error to 0.111 cents but worsened the worst residual to −26.49 dB and took longer, so this build uses the requested output rate.

## Other checks and limits

- The suite checks linked stereo levels, clips from 50 ms to one second, 44.1 to 48 kHz conversion, silence and loud square-wave bursts. A 16 kHz tone shifted up an octave at 2× left a steady residual of −115.5 dBFS at 44.1 kHz and −113.2 dBFS at 48 kHz.
- The WASAPI test changes and resets all controls during silent playback and checks session continuity. It cannot determine whether audible clicks occur. No listening test, hardware loopback, inter-sample peak test or subjective rating of real recordings was performed.
- Duration accuracy does not guarantee that each transient stays at the same relative instant. Large shifts can smear attacks, change timbre or remove high frequencies. MP3 and AAC encoding can introduce additional artifacts and peaks after processing. Use WAV when checking the effects alone.
- Run `./build.ps1` to repeat both tests. CTest records the per-case measurements in `build/native/Testing/Temporary/LastTest.log`. See [the audio test](../../tests/audio_check.cpp) for the exact cases and tolerances.
