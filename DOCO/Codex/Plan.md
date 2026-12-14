# CueSlice

**Windows 11 media player and clip extractor · Design proposal · 14 December 2026**

CueSlice describes the two main actions, cueing up a passage and saving a slice of it. The name works for audio and video. Treat it as a working title until name availability is checked before any public release.

The design goal is to let someone drop in a recording, drag over a passage, loop it at a comfortable speed and save it without opening an editor or learning a project format. Everything runs locally. The source file stays untouched.

## Recommended technology

Use **C++20 with Qt 6 Widgets**, built with **CMake and MSVC 2022** for Windows 11 x64. Confirm the PC architecture before selecting binaries. Keep one application with a small media engine behind the window. No background service or separate player process is needed.

| Component | Choice and reason |
| --- | --- |
| Desktop UI | [Qt Widgets](https://doc.qt.io/qt-6/qtwidgets-index.html) provides menus, dialogs, keyboard focus and drag/drop. A custom painted timeline can draw just the visible waveform and handles. [Qt for Windows](https://doc.qt.io/qt-6/windows.html) supports the proposed compiler and platform. |
| File handling | [FFmpeg libraries](https://ffmpeg.org/documentation.html) provide demuxing and muxing via libavformat, decoding and encoding via libavcodec, audio conversion via libswresample and pixel conversion via libswscale. Using the same decoder and timestamps for playback, waveform and export makes boundary errors easier to trace. |
| Speed and pitch | [SoundTouch](https://www.surina.net/soundtouch/README.html) processes streaming audio and controls tempo and pitch independently. Test sound quality and processing delay before committing to it. Bypass it at neutral settings. |
| Audio output | Windows WASAPI in shared, event-driven mode allows other apps to play sound. Use the [device playback clock](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclock-getposition) to schedule video against audio actually heard. |
| Video display | Start with FFmpeg software decoding into reusable image buffers and a Qt video widget. Measure 1080p playback first. Consider D3D11 hardware decoding and rendering if CPU use, copying or dropped frames justify that extra complexity. |
| Builds and tests | Commit shared CMake presets, pin dependency versions and build options, and use CTest and Qt Test for engine and UI tests. Keep machine paths in untracked user presets. |

**Why C++ here?** Most of the difficult work happens in native libraries. C++ can pass buffers directly between them, control their lifetime and keep allocations off the audio thread. The cost is more care around ownership and concurrency. Use scoped resource owners, bounded queues and a single owner for each decoder. Measure memory instead of assuming the language guarantees it.

C# with WPF is a strong Windows alternative for quicker UI development. It would still need bindings and buffer lifetime management for this particular media engine. Flutter would also need a native layer for precise processing and video presentation. A ready-made player would simplify basic playback, but we would still need to prove its loop points and pitch controls agree with a separate export path. For this single-platform project I would start with one native stack.

## Windows audio output comparison

**Start with WASAPI Shared** so CueSlice can play alongside other apps without an extra driver. Keep device output and playback timing separate from decoding and effects. This lets us add WASAPI Exclusive and ASIO later without changing how selections, loops or exports work.

WASAPI is the Windows audio API. ASIO is Steinberg’s audio driver interface. [ASIO4ALL](https://asio4all.org/about/) is a third-party driver that exposes Windows WDM audio devices to applications supporting ASIO. One ASIO backend could support both ASIO4ALL and manufacturer-provided ASIO drivers.

| Feature | WASAPI Shared | WASAPI Exclusive | ASIO4ALL |
| --- | --- | --- | --- |
| Output latency | Low with supported small buffers | Potentially very low | Potentially very low |
| Included in Windows 11 | Yes | Yes | Separate installation |
| Other apps using the same output | Yes | No | Generally unavailable while active |
| Buffer adjustment | Request a supported engine period | Choose a device-supported buffer | Set in the driver control panel |
| Bit-perfect playback | Depends on mixer, format and processing | Possible with matching format and unchanged samples | Possible depending on device, driver and settings |
| Setup | Use the Windows output device | Check device availability and format support | Install and configure the driver and channels |
| Everyday playback | Recommended default | Useful for dedicated listening | Optional for existing ASIO setups |
| Live monitoring or recording | Depends on device latency | Low-latency option | Low-latency option for WDM devices |

[Microsoft’s low-latency audio guide](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/low-latency-audio) explains how to query supported shared-mode periods through `IAudioClient3`. [ASIO4ALL’s troubleshooting guide](https://asio4all.org/troubleshooting/) covers device conflicts and latency reporting. ASIO4ALL may outperform shared mode on a particular PC. There is no guaranteed winner against exclusive mode. If the interface has a native ASIO driver, test that first.

### What latency changes in CueSlice

Smaller output buffers can make play, seek and adjustment controls feel more responsive. They also leave less time to supply the next samples before a dropout. Decoding, time stretching, pitch shifting, queued audio and the hardware all contribute to the delay. Video scheduling must account for it. Changing drivers alone cannot remove the delay introduced by effects.

Selection boundaries come from decoded sample positions and video timestamps. A faster driver cannot make an exported cut more precise. For uninterrupted looping, prepare the next pass before the current one runs out. Speed or pitch changes intentionally alter samples, so bit-perfect playback applies only to an unchanged signal path.

### Proposed Settings → Audio

Offer the output device and mode first. Keep buffer size, sample rate, reported output latency and a dropout counter under Advanced. Show only supported choices and distinguish reported device latency from measured end-to-end response. If an exclusive device is busy, offer a switch back to shared mode.

During the engine trial, measure shared-mode response and dropouts on the target PC with effects both off and on. When testing optional modes, use the same device, sample rate and workload. Compare the smallest stable buffers during repeated seeks, short loops and video playback. Prefer the simplest mode that meets the responsiveness target without dropouts.

## One-window workflow

1. **Open** with File → Open, Ctrl+O or a drop anywhere in the window. Start with one file at a time. Validate the streams before replacing the current file. Show the filename, duration and an actionable error if loading fails.
2. **Inspect** a large waveform for audio or an aspect-correct video preview for MP4. Both use the same elapsed-time ruler, playhead, total duration and zoom controls. Show a compact waveform below video when it has sound. Keep silent videos usable.
3. **Select** by dragging on the timeline. Move either handle, type start and end times, or press I and O during playback. Show the duration immediately. Click to seek without losing the range. Offer frame steps for video and sample steps at maximum audio zoom. Double-clicking a time field selects it for editing.
4. **Play** with Start, Play/Pause and End buttons or Home, Space and End. These jumps refer to the entire file. End shows the last video frame and stops. Play Selection plays once. Loop repeats the marked range until switched off. Disable range actions for an empty selection and provide Clear Selection.
5. **Adjust** speed and pitch independently while listening. Keep a visible reset beside each control. Proposed starting ranges are 0.5×–2× speed, ±12 semitones and ±99 cents of fine adjustment. One semitone equals 100 cents. Show the combined shift, with 1× and zero pitch as defaults.
6. **Save Selection** opens a small dialog with the range, output duration, format and destination. Default to original speed and pitch. An explicit **Apply speed and pitch** option saves the previewed changes. Suggest a new filename, prevent source overwrite, confirm replacement of other files and support cancellation.

Use a quiet background, high-contrast waveform, translucent selection and distinct playhead. Give each handle a visible grip and a generous hit area. Use the Windows system theme initially with Light and Dark overrides through [Qt colour scheme support](https://doc.qt.io/qt-6/qstylehints.html). Remember the theme and volume locally. Check keyboard navigation, accessible labels, contrast and display scaling at 100%, 150% and 200%.

The design borrows [ocenaudio’s large-file approach](https://www.ocenaudio.com/en/features), [Audacity’s semitone controls](https://manual.audacityteam.org/man/change_pitch.html), [Shotcut’s timeline conventions](https://www.shotcut.org/features/) and YouTube-style speed presets. Multitrack editing, recording, online playback and other operating systems are outside the first release.

## File support and export

MP4 and WAV are containers. Identify their actual streams when opening them. The following is the proposed first test matrix.

| Input | Initial coverage | Save Selection |
| --- | --- | --- |
| WAV | Mono/stereo PCM 16, 24 and 32-bit integer, plus 32-bit float | WAV by default, MP3 optional |
| MP3 | Mono/stereo, constant and variable bitrate | MP3 or WAV |
| MP4 | H.264/AVC 8-bit SDR, with mono/stereo AAC or no audio, including variable frame rates | MP4 with video and any audio, or WAV/MP3 from the audio track alone |

Preserve source sample rate and channel count where supported. Preserve video dimensions, orientation and relative stream offsets. Explain unsupported codecs such as HEVC when encountered. Broaden the matrix after checking representative files. Never silently drop an unsupported audio track.

Use PCM for WAV, an FFmpeg build with libmp3lame for MP3 and AAC for MP4 audio. Prototype the [Windows Media Foundation H.264 encoder](https://learn.microsoft.com/en-us/windows/win32/medfound/h-264-video-encoder) through FFmpeg. Verify the actual build exposes the encoder and test it on the target PC before relying on it. Report unavailable export options clearly.

**Accurate cuts take priority.** [FFmpeg documents why seeks can start at an earlier seek point](https://ffmpeg.org/ffmpeg.html#Main-options). Seek back, decode forward, discard the lead-in and encode only the selected interval. Avoid keyframe-only stream copying as the default. MP3, AAC and H.264 re-encoding can lose quality. Recommend WAV for precise audio boundaries and repeated editing. Account for encoder delay and padding and verify by decoding the result. Write to a temporary file beside the destination, finalize and validate it, then rename it into place.

## Timing and memory design

- **One definition of a range.** Include the start and exclude the end. Keep integer sample positions for audio and rational presentation timestamps for video. Round only for display. Snap video edges to actual frame boundaries and show the adjusted times. Map audio to those times on the same clock. A frame rate estimate cannot locate every frame in variable-rate video.
- **One definition of speed.** A 10-second selection at 0.5× lasts 20 seconds. Tempo changes leave pitch unchanged. A +12 semitone shift doubles frequency without changing duration. Combine coarse and fine pitch into one value before processing. Retiming video uses the same speed factor as audio. Keep selection coordinates in source time.
- **Playback.** Decode on a worker, process audio ahead into a bounded ring buffer and keep only a few video frames queued. The output thread only supplies ready samples. Map device frames back to source time, compensating for buffering and processor latency. Re-anchor on seeks and speed changes. Use a monotonic clock for silent video. Discard stale work after seeks and drop late display frames before interrupting sound.
- **Loops.** Prepare the next start before reaching the end. Cache short selections only within a fixed budget. For long loops, prefetch the next head while streaming the tail. Prime the processor and trim its delay. Test very short loops separately. A discontinuity in the recording can click even at an exact cut. Keep any smoothing optional so it cannot change the chosen boundaries silently.
- **Waveforms.** Scan decoded audio in blocks on a low-priority worker. Store minimum and maximum values per channel at progressively coarser zoom levels. At 48 kHz stereo, one hour of float audio would occupy about 1.29 GiB. With 512-sample blocks and 16-bit display peaks, the first overview is about 2.6 MiB. Successive levels doubling block size keep the total below 5.2 MiB per hour before overhead. Page long overviews from a size-limited disk cache, invalidate on file changes and decode visible samples for close zoom. Never use display peaks for export.
- **Resource limits.** Start with three queued video frames and a 32 MiB in-memory waveform budget. Measure decoder buffers, temporary conversions and GPU usage separately. Pause background scanning if playback struggles. Cancel old jobs on file change. Stream export in blocks using the same range and effect logic, with a fresh processor and a final drain to avoid clipping the tail.

## Delivery and verification

| Checkpoint | Evidence needed to proceed |
| --- | --- |
| 1. Prove the engine | On the Windows 11 PC, verify decoder and encoder availability, sample cuts, short loops, independent tempo and pitch, and synchronized MP4 playback. Listen for artifacts on speech and transients at the extremes. Resolve latency or quality problems before building the full interface. |
| 2. Build the player | Open and drop all supported formats, render progressive waveforms and video, seek and use all transport controls. Verify both themes and keyboard access. |
| 3. Add precise selections | Drag, type, step, loop and clear ranges. Check that zoom, rapid scrubbing, speed changes and repeated loops preserve the selected source times. |
| 4. Export and validate | Reopen every output format. Compare the first and last samples or frames, duration, pitch and sync with the selection. Test cancellation, insufficient disk space and filenames containing Unicode. |
| 5. Prepare the Windows build | Profile release builds, package required DLLs and notices, test on a clean Windows installation and document supported formats and measured limits. |

### Proposed acceptance tests

- Use synthetic timing markers and numbered frames. A neutral PCM cut from sample 48,000 through 95,999 must contain exactly 48,000 samples per channel. Compare values for matching PCM formats. Test MP3/AAC padding separately in more than one player.
- Cut between keyframes and across variable frame intervals. Confirm the first included frame and first excluded frame. Target audio/video offset within one displayed frame over ten minutes at 0.5×, 1× and 2×. Check silent MP4 and nonzero stream start times.
- Measure a steady calibration tone with a proposed tolerance of ±5 cents after settling. Check 100 consecutive loops for accumulated drift, missing starts, extra silence and audio underruns. Include a 100 ms range and a selection ending at EOF.
- Compare a short recording and a two-hour recording with matching formats. Record time to first playback, peak and steady memory, CPU, dropped frames and underruns during scanning, playback and export. Repeat open/close cycles to detect leaks. Set final budgets from the PC measurements.

### Packaging and project records

Review [Qt licensing](https://doc.qt.io/qt-6/licensing.html), the [SoundTouch licence](https://www.surina.net/soundtouch/README.html) and [FFmpeg build options and licensing](https://ffmpeg.org/legal.html) before distribution. Prefer shared libraries with documented configurations. Verify notices, source and replacement obligations, and codec rights for the chosen distribution. Enabling libx264 changes the FFmpeg licensing analysis.

Use [Semantic Versioning](https://semver.org/) and maintain `assets/version_history.json` with each change. The planning entry is 0.0.1. No application has been built or benchmarked yet. The next step after approval is the engine feasibility check.
