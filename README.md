# CueSlice 0.26.1

Use **Copy range** beside **Clear Selection** to copy the shared timeline selection as text, for example `19.827 => 22.407` or `1:45.572 => 1:48.137`. Times use the original recording timeline, including during slowed playback.

## Portable sessions

Choose **File → Save session…**, name the session and choose its parent folder. CueSlice creates `<name> (CueSlice Session)` containing `<name>-CueSlice-session.json`, the full original recording and full-length copies of every loaded stem, including muted and inactive tracks. A short timeline selection does not trim these copies.

Original recordings and imported stems are copied byte for byte. Generated float WAVs stay in the processing cache. Session copies use FLAC at the lower of the recording and stem sample rates, with up to 24-bit integer precision limited by the known source depth. The float-to-integer conversion rounds samples. For 8-bit sources CueSlice uses 8-bit WAV. Timing, mixer and practice settings are stored separately.

Names such as `CueSlice-Bass.flac` and `Imported-Guitar-Combined.flac` identify the source and instrument. Checksums stay in JSON. Two imported versions of one instrument use A/B suffixes. If a different file already occupies a name, a number such as ` (2)` protects the earlier copy. Older sessions still open. Use **Save session as…** to create a clean folder with the new layout.

Use **File → Open session…**, **Recent Files** or drag the session JSON into CueSlice. Playback starts paused. The session restores the playhead, selection, loop, speed, pitch, save effects, drill settings and progress, zoom, mixer view, A/B or Custom choices, levels, solo, mute, alignment and loudness matching. Audio device, master volume, theme and window preferences stay local to the PC.

**Save session…** updates the open session and reuses identical files. **Save session as…** creates a new independent folder. Existing sessions may retain earlier media after tracks change. For sharing, use **Save session as…** and move or zip the whole new folder. It contains the complete recording and loaded stems, even for a short practice passage. The separate configuration and stem export JSON files keep their existing purposes.

**File → Restore last session on startup** is optional and off by default. It reopens the last session saved or opened when no explicit file is passed. Save before closing to keep changes. If a media file is missing, locate the matching copy when prompted. CueSlice checks SHA-256 fingerprints before changing the current session. Save again after locating files to include them in the folder.

## Compare two stem sources

1. Open the recording and generate stems. **A** holds the CueSlice tracks. Choose **Stems → Import existing stems…** and leave **B · Imported comparison** selected. Choose full-length stems from any app, check the assignments and apply. Two imported sets also work. Use A for the first set and B for the second.
2. The mixer groups each **CueSlice** track and its **Imported** counterpart together in one scrolling list. Drag on any waveform to select the same passage everywhere. Solo an instrument and press **A** or **B** while playing, looping or drilling. Solo follows the instrument. Mute and level belong to each row. A missing soloed instrument on the other side produces silence.
3. **Match loudness** reduces the louder side of each pair using estimated stereo RMS from up to three eight-second windows. This listening adjustment does not affect exports. Click a row's source button for a **Custom** mix with one source per instrument. Use **Original** to hear the recording.
4. **Timing…** adjusts each track in milliseconds. Positive values delay playback and negative values advance it. Source B is checked against its matching A track or the recording. CueSlice compares waveform timing in short windows and warns when it cannot establish a consistent delay. Check uncertain tracks by ear. A fixed offset cannot correct drift or a different edit. Missing audio is padded with silence and excess audio is trimmed at the recording boundaries. Files on disk stay unchanged.
5. **Save stems… → Select all → Selection only** exports the shared range from both sources at original track levels, including muted or inactive parts. Offsets are applied. With both sets loaded, names include the source, for example `Song-stem-Bass - CueSlice-clip.flac` and `Song-stem-Bass - Imported-clip.flac`. Two imported versions of the same instrument get A and B suffixes. The optional current mix uses the selected sources and mixer controls.

## Stem export records

Each completed **Save stems…** batch writes `<recording>-stem.json` beside the audio files. It includes the CueSlice version, source filename, playback, selection, drill and mixer settings captured at export start. Mixer entries retain instrument names, levels, mute and solo settings without storing track paths. The separate `exportRange` identifies the actual source interval even if a selection was highlighted while saving the entire recording. The `exportedFiles` list includes each saved instrument and optional mix, its audio format details and local timestamp with UTC offset. CueSlice asks before replacing a previous record. Use separate folders to keep records for multiple batches of the same song.

## File information and FLAC

Choose **File → Codec information…** or press **Ctrl+I** to view the original recording’s container, duration, file size and available audio and video properties. The dialog uses the source streams even when listening to a mix or changing playback speed. Fields such as bit depth and frame rate appear when reported by the file or codec.

FLAC recordings and stems open directly. **Save entire file…** and **Save selection…** offer FLAC for audio files and the audio track of MP4 videos. FLAC inputs default to FLAC. WAV and MP3 remain available.

## Generate stems locally

Open a local WAV, FLAC, MP3 or MP4 with audio. Choose **Stems ▾ → Generate stems…** or open the empty mixer and click **Generate stems…**. Select the entire recording or the current selection, then choose one or more of **Guitar (Combined)**, **Bass**, **Drums** and **Vocals**. The source is always the original at normal speed and pitch. The worker never sends audio to a service.

Meta HTDemucs 6s estimates all its outputs on every pass. Only selected results are kept. It cannot separate lead and rhythm, and its piano and residual outputs do not cover CueSlice's full Keyboards and Other instruments definitions. Those choices remain disabled for generation. Individual parts can still be imported. A partial mix plays only the loaded instruments. Use **Original** to hear the complete recording. Generating combined guitar replaces separate guitar assignments after confirmation and keeps the original files.

Selection jobs process up to ten extra seconds on each side and silence everything outside the requested boundaries. The cache uses full-length 44.1 kHz stereo float WAVs, about 20.2 MiB per minute per stem, with a 4 GiB limit per output. Repeating **Generate stems…** with the same source content and range loads matching results from **dist/cache/stems**. Speed and pitch changes do not invalidate cached audio. Opening a recording directly still resets the mixer. **Manage cached stems…** protects loaded files. Use **Save stems…** for independent copies.

### Optional local evaluation runtime

This installation uses private Python 3.11, PyTorch 2.8 with CUDA 12.6, and Meta HTDemucs 6s. Only generation uses the private worker. On another local evaluation build, run `worker/setup.ps1` explicitly to download the runtime and weights into the project. Use `worker/setup.ps1 -VerifyOnly` for an offline dependency check. No system Python or PATH change is required for generation. The private runtime and model add about 6.3 GiB excluding installation downloads and cached audio. The model uses full-precision inference and 75% overlapping windows. CUDA is attempted first with CPU fallback. Closing CueSlice or opening another file cancels pending work.

The optional model is for local evaluation only. Keep the checkpoint out of distributions. The [Demucs maintainer](https://github.com/adefossez/demucs#license) identifies uncertainty around weight licensing. Ordinary smoke tests exercise job handling with calibration PCM. Set `CUESLICE_TEST_LOCAL_ENGINE=1` for the integration test using the installed HTDemucs model and synthetic test media.

## Practise with imported stems

1. Open the original MP3, WAV, FLAC or MP4 with audio. Click **Stems** or press **M** to open the mixer, even before importing anything. Choose **Import existing stems…** in the mixer, Stems dropdown or File menu.
2. Use **Choose files…** to assign common filenames, then check the assignments. Use **Browse…** for individual parts. Each source supports one file per instrument. Clear a field to remove a part. You can import a subset of the seven instruments or use combined guitar instead of separate parts.
3. Click **Apply stems**. **Active mix** plays only the assigned files. **Original** switches back to the recording. With a partial set, muting the only stem leaves silence. A complete backing track needs the other instruments too.
4. **Solo** isolates an instrument and **Mute** silences a row. Multiple solos are supported. Moving a fader or using Solo or Mute switches to Active mix. Double-click a fader to restore 100%.
5. Drag across any waveform to set a common selection. Scroll the instrument list vertically. Use Ctrl+wheel over a stem, the wheel over the original, or the zoom buttons to zoom. **Show original waveform** controls visibility independently of playback. Drag the divider under the video to resize it.
6. Press **M** on the keyboard or click **Hide mixer** to return to the normal layout while keeping the selected audio. **Stems · Mix** indicates that the mix is still audible. Choose **Original** to hear the unmodified source.

Use full-length WAV, FLAC or MP3 exports. Imported durations may differ by up to five seconds or 25% of the recording, whichever is shorter. Imported stems work without the optional AI runtime.

**Save stems…** in the mixer, Stems dropdown or File menu writes each selected instrument to a separate file at its original level, even when muted. The current mix is optional. Review the filename preview and choose a destination folder. Choose WAV, lossless FLAC or MP3 up to 320 kbps. Each export uses the lower sample rate of the original and its contributing stems, stepping down if required by MP3. WAV and FLAC use up to 24 bits within known source depths. For 8-bit sources use WAV. The MP3 menu offers the highest compatible bitrate for all checked outputs and 192 kbps when lower than that maximum. Lossy sources cap MP3 choices at the reported audio bitrate (an average for variable bitrate audio). Unknown lossy rates disable MP3. Saving as FLAC avoids additional lossy compression but cannot restore lost detail. For example, `Time On My Hands.mp3` produces `Time On My Hands-stem-Bass.mp3` and `Time On My Hands-stem-Guitar (Combined).mp3`. Selection exports add `-clip`. The main **Apply speed and pitch on save** checkbox controls processing and the SP, ST and CT suffix. For listening comparisons choose WAV or FLAC, the entire recording and original speed and pitch. Ordinary file and selection exports use the listening source, including mixed MP4 audio. Mixer settings are captured when export starts.

**Save configuration** stores playback, selection and drill settings. Keep the configuration beside its original recording when moving them. Opening a configuration starts with the original audio and an empty mixer.

## Save and reopen a configuration

Choose **File → Save configuration** below **Save selection** to write a readable JSON file beside the recording. For example, `lesson.mp3` gets `lesson-CueSplice.json` with `"mediaExtension": "mp3"` inside. The app asks before replacing an existing configuration and confirms the saved path after a successful write. The recording stays unchanged.

Use **File → Open**, **Recent Files** or drag the configuration onto CueSlice to load the recording and restore Speed, Semitones, Cents, Apply speed and pitch on save, selection times in seconds, Loop and all drill settings. Playback stays paused at the selection start. Opening a recording directly always starts paused at zero with speed 1.00×, zero semitones and cents, no selection, Loop off, save effects off and default drill settings. This also applies when reopening the same recording.

Keep both files together. CueSlice combines the configuration's base name with the stored media extension. Recordings with the same base name in one folder, such as `lesson.mp3` and `lesson.wav`, share one configuration filename. Give them distinct names if both need settings. Older files such as `lesson-CueSplice.json.mp3` can still be opened. Saving again writes the new JSON filename.

## Speed drills

**Start drill** gives the audio device 750 ms to start while showing **Get ready**, then plays four woodblock clicks. Set **4-beat count-in** to the tempo you want to hear at your starting speed (30–240 BPM, default 120). The first click is accented. Playback begins on the next beat. This tempo is independent of the speed multiplier. The count-in uses the selected audio output and volume and is excluded from exports.

The embedded click uses [Metronome.wav by Druminfected](https://freesound.org/people/Druminfected/sounds/250552/) under [CC0](https://creativecommons.org/publicdomain/zero/1.0/). The published high-quality preview was converted to 48 kHz mono, trimmed to 200 ms, faded and level adjusted.

Select a passage, click **Drill…** beside Loop and set the starting speed, target, increment and repeats per speed. **Start drill** repeats the selection automatically. By default you play three passes at 0.60×, three at 0.65× and so on through 1.00×. The final step stops exactly at the target. Choose whether to stop after the final set or keep looping there.

The banner above the playback controls shows the current drill speed, rep at that speed, progress through the speed steps and target. Space pauses and resumes. **Stop drill**, changing the selection or seeking outside it ends practice. **Save settings** keeps the drill values for the current session with this recording without starting playback. Drill speeds are separate from the normal Speed and export settings. Semitones and Cents still apply. Use **File → Save configuration** to keep drill settings for later.

## General controls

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

1. Drop one local WAV, FLAC, MP3 or MP4 file onto the window or use Ctrl+O.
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
