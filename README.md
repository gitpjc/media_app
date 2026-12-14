# CueSlice 0.13.1

Use **Save entire file** (Ctrl+S) for the full recording, even when part of it is selected. **Save selection** (Ctrl+Shift+S) exports only the marked range. Both open a Save As dialog and protect the original.

Check **Apply speed and pitch on save** to include the current settings. For example, `song_SP0.75,ST-2,CT+15.mp3` uses 0.75× speed, −2 semitones and +15 cents. A selection adds `-clip` before the settings. Unchecked, the suggested names are `song-copy.mp3` and `song-clip.mp3` and the controls do not affect the export.

See [audio accuracy checks](DOCO/Codex/AudioAccuracy.md) for measured speed, pitch, sample peaks and processing limits. The release build runs both the app smoke test and a separate synthetic audio test.

Choose **File → Recent Files** to reopen one of the last ten recordings. The list is stored locally in `dist/CueSlice.ini`. **Clear Recent Files** removes the saved paths and leaves your recordings intact.

For audio files, use **+** and **−** above the waveform to zoom around the playhead, or scroll over the waveform to zoom around the pointer. Drag the horizontal scrollbar to pan. **Fit** shows the entire recording again. Zoom preserves the selection and leaves the window size unchanged.

Enable **View → Remember window size** to reopen CueSlice at the size it had when you closed it, including maximized windows. Uncheck it to return to the default 1080 × 730 on the next launch.

Choose **Help → About CueSlice** for the app version, supported formats, audio output mode and library versions.

Use the sun or moon at the far right of the menu bar to switch between light and dark mode. CueSlice remembers the choice.

Choose **Help → Version History** to browse release cards in local time. Select any card to read the full change details.

Choose **Help → Keyboard shortcuts** or press **F1** to view the shortcut list. Press **Esc** to close it.

Run **dist/CueSlice.exe** on Windows 11 x64. Keep the files in `dist` together. No driver installation is required. Theme, playback volume and output device are saved in `dist/CueSlice.ini`.

Use **Output** beside Volume to choose an active Windows playback device. **Windows default** uses the system multimedia output when playback starts. Open the list again after connecting or removing a device. If the saved device is unavailable, reconnect it or choose another output. Changing outputs briefly restarts playback at the current position or at the beginning of an active loop. The Windows system default stays unchanged.

## Try a clip

1. Drop one local WAV, MP3 or MP4 file onto the window or use Ctrl+O.
2. Press Space to play or pause. Click the timeline to seek. Home and End jump to the file boundaries.
3. Drag across the waveform or use **Set start** (S) and **Set end** (E) at the playhead. Adjust either time field to update the marker and duration immediately. The exact time briefly appears on the timeline. Press **Play selection** to play once or enable **Loop** and press Play. Click **Clear Selection** to remove the range.
4. Adjust **Speed**, **Semitones** and **Cents**. Each **Reset** button restores just the value beside it. **Reset all** restores 1× speed, 0 semitones and 0 cents.
5. Use **Save selection** to create a file. Enable **Apply speed and pitch on save** to include the changes. Playback volume has no effect on exports. Video with sound also supports audio-only export.

## Local build and checks

Run `./build.ps1` from PowerShell. This build used Visual Studio 2026 with C++ desktop tools, Windows SDK 10.0.26100 and Visual Studio's CMake. An initial setup needs Python with pip (use the script's `-Python` parameter for an explicit executable), curl, tar and internet access. Subsequent builds reuse the project-local dependencies.

The script stages Qt 6.8.3, SoundTouch 2.3.3 and FFmpeg 9.1 under `build/deps`, builds the Release executable and copies runtime libraries to `dist`. CTest generates test signals and video under `build/native/fixtures` and writes `results.txt` there. The WASAPI checks require a working default Windows audio output and send silence only. The build makes no system driver changes.

## Initial build limits

- Selectable WASAPI Shared device, stereo 48 kHz float playback. No ASIO or exclusive mode yet. Playback position uses submitted samples minus queued samples. Real-world latency, long-run sync and memory budgets remain unmeasured.
- The waveform uses up to 8,192 minimum/maximum pairs for the overview and another 8,192 for the visible interval. Zoom in to a 50 ms view. Time editing uses milliseconds for recordings under 24 hours. Sample stepping and video frame snapping remain planned.
- Short loops cache up to four seconds of processed stereo. Longer loops reopen the decoder and can have a gap. Live effect changes keep the audio device open and blend the two settings over 5 ms. Heavy decoding can still cause a gap. Check processed boundaries and transients by ear.
- The primary video target is ordinary H.264 MP4 with AAC or no sound. Rotation, variable frame rate, unequal audio and video durations, and offset tracks need more testing. The preview uses software decoding. MP4 export uses FFmpeg with libx264 and AAC. WAV export uses 24-bit PCM. MP3 and MP4 are re-encoded.
- This is a local development build. Review the GPL-enabled FFmpeg build and the Qt, SoundTouch and runtime redistribution terms before sharing it.

See [the design plan](DOCO/Codex/Plan.md) for the longer-term goals.
