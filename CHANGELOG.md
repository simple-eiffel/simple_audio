# Changelog

All notable changes to simple_audio.

## 1.3.0 - 2026-11-29

The sound of an MP4 (or M4A, MOV, MKV, WebM, FLAC, Ogg...) opens on Linux, and it
is the same frames at the same times on every platform. No exported feature
changed.

### Added
- **Linux decodes every format FFmpeg does** (`Clib/audio_ffmpeg_linux.h`, through
  libavformat, libavcodec and libavutil). WAV stays with dr_wav and MP3 with dr_mp3.
  simple_drums plays a video's own sound beside its pictures. Building on Linux now
  needs `libavformat-dev`, `libavcodec-dev` and `libavutil-dev`.

### Fixed
- **An MP4's sound started 23 milliseconds late on Windows.** Media Foundation
  ignores the file's edit list, which cuts AAC's encoder delay and padding:
  `testing/fixtures/tone_440_2s.mp4` (two seconds of 440 Hz) came out as 90,112
  frames, the tone 1,024 frames late. `Clib/audio_mp4_edit.h` reads the edit list
  and the Windows decoder drops the frames outside it; FFmpeg applies its start,
  and Linux cuts at its end. ExtAudioFile on macOS already trimmed them. Every
  platform now gives exactly 88,200 frames in phase with frame 0 (33/0 on
  Windows, Linux and macOS).
- **A seek landed one frame early on macOS and for a WAV on Linux.** A time in
  100-nanosecond units arrives cut down (frame 1 at 44.1 kHz is 226, not
  226.76), and truncating it gave frame 0. Both now round to the nearest frame.
- **Seeking is exact to the frame on Windows.** A seek goes back 0.2 seconds and
  drops the frames before the target, as on Linux; positions come from the times
  Media Foundation stamps on its samples.

## 1.2.2 - 2026-11-29

### Fixed
- **simple_audio and the system file dialog in one program (Windows).** ISE compiles C for
  Windows 2000. `audio_bridge.h` included the WASAPI headers at that target, which pulled in
  `shtypes.h` without `COMDLG_FILTERSPEC`; simple_shell's Open dialog, included later in the
  same generated C file, then failed to compile (found by simple_drums' window). Both Windows
  headers now raise `WINVER`, `_WIN32_WINNT` and `NTDDI_VERSION` to Windows 10 around their
  own includes only (push and pop, as `audio_mf.h` already did for the first two). The
  hand-written KSJACK declarations are gone: `ksmedia.h` gives them at that target. No
  exported feature changed; only Windows C headers changed.

## 1.2.1 - 2026-11-28

MP3 is decoded by dr_mp3 on every platform, so a song has the same length and
the same samples everywhere. No exported feature changed.

### Fixed
- **MP3 length on Windows.** Media Foundation keeps the encoder delay and
  padding. `testing/fixtures/tone_440_2s.mp3` holds 78 MPEG frames of 1,152
  samples (89,856), less 576 of delay and 1,080 of padding: exactly 88,200
  frames, 2.000 seconds at 44,100 Hz, which is what the file's Info/LAME tag
  says and what dr_mp3 decodes. Windows gave 90,480, so a song started late and
  ran long; simple_drums needs the same audio timing everywhere.
- **A WAV, AIFF, CAF, FLAC or M4A file with the wrong extension on macOS.**
  ExtAudioFile goes by the file name, so a WAV named `.mp3` (passed on to the
  platform decoder once dr_mp3 turns it down) failed to open there while it
  opened on Windows and Linux. When the name-based open fails, the first 12
  bytes now pick the Core Audio file type, and the file is opened through
  `AudioFileOpenURL` with that hint and `ExtAudioFileWrapAudioFileID`.

### Changed
- **One MP3 decoder.** `Clib/audio_mp3_dr.h` holds the dr_mp3 calls (open, read
  16-bit and float, seek, tell, frame count, close) and is included by the
  Windows, Linux and macOS backends. dr_mp3's API is made static there and
  nowhere else. Media Foundation (Windows) and ExtAudioFile (macOS) still
  decode every other format.
- A file is taken as MP3 by its name (`.mp3`, any case) or by its first bytes
  (an ID3v2 tag, or an MPEG layer III frame header); a RIFF/WAVE file never is.
  A file named `.mp3` that dr_mp3 cannot open falls back to the platform
  decoder, so nothing that opened before stops opening.
- Windows opens MP3 through `drmp3_init_file_w`, so non-ASCII paths work.
- A seek to a time lands on the nearest MP3 frame (it used to truncate), so a
  seek to frame N, then a read, gives exactly the samples a one-shot decode
  holds from frame N.

### Tests
- The MP3 tests demand the exact values (88,200 frames, 44,100 Hz, mono, 2.0
  seconds, 44,100 frames after a seek to 1.0 second) instead of a 0.1 second
  tolerance, which had hidden the defect. New: float decode dump
  (`testing/output/mp3_float_<platform>.f32`, compared across platforms by
  `tools/compare_f32.py`), seek-equals-one-shot at frames 0, 1, 1151, 1152,
  44100 and 88199 for both decoders, a non-ASCII path, a text file and a WAV
  file named `.mp3`.

## 1.2.0 - 2026-11-28

Closes the five simple_audio gaps the simple_drums spikes found (S2 stems, S4
beats, S5 video). Only additions: `contract_diff.py` lists no changed existing
feature.

### Added
- **Float decode.** `AUDIO_FLOAT_DECODER` (`open`, `read_float_chunk`, `seek`,
  `close`, the same chunked, seekable shape as `AUDIO_DECODER`) returns
  `AUDIO_FLOAT_BUFFER`: interleaved REAL_32 at the file's own rate and channel
  count. Windows asks Media Foundation for `MFAudioFormat_Float`, macOS sets a
  float client format on ExtAudioFile, Linux reads `drwav`/`drmp3` f32.
- **End or error.** `AUDIO_DECODER` and `AUDIO_FLOAT_DECODER` gain
  `is_end_of_stream` and `has_error` beside `last_error`; `read_chunk` still
  returns Void for both. `is_at_end` is kept. A WAV that stops short of its
  header's data size is now an error on all three backends, read from the
  header (`Clib/audio_wav_declared.h`), because Media Foundation and dr_wav
  both size a cut file by what is there and report a clean end. MP3 has no
  such check.
- **Float WAV writer.** `AUDIO_FLOAT_BUFFER.save_to_wav` writes IEEE float
  (format tag 3, 32 bits, `fact` chunk); more than two channels use
  WAVE_FORMAT_EXTENSIBLE with the float sub-format. Nothing is clamped (a
  sample of 1.5 is kept). `AUDIO_BUFFER.save_to_wav` (16-bit) is unchanged.
- **Play position.** `AUDIO_STREAM.has_play_position` and `played_frames`,
  `AUDIO_SINK.has_play_position` (default False) and `played_frames`, with
  `AUDIO_STREAM_SINK` effecting both. Windows: `IAudioClock::GetPosition`.
  Linux: `pa_stream_get_time`. macOS: `AudioQueueGetCurrentTime`. Latency is
  documented on `AUDIO_STREAM.played_frames`.
- **Caller's rate.** On Windows the shared-mode stream is initialized with
  `AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY`,
  so `create_output_stream` accepts 44.1 kHz on a 48 kHz device (it returned
  Void before). PulseAudio and AudioQueue already converted.
- Tests: `test_float_decode_round_trip`, `test_float_wav_keeps_samples_over_one`,
  `test_end_of_stream_is_not_an_error`, `test_play_position_advances_while_playing`,
  `test_stream_opens_at_the_callers_rate`. The two device tests print SKIPPED
  and pass when there is no output device. Generated audio goes to
  `SIMPLE_AUDIO_TEST_DIR`, else the temporary folder, never the repository.

### Changed
- The decoder's and the stream's waiting C calls (`audio_mf_open`, `read`,
  `seek`; stream create, start, stop, reset) are marked `C blocking`.
- 27 pass (22 before) on Windows and on Linux (WSL).

## 1.1.2 - 2026-10-26

### Changed
- Dropped the ISE `wel` library from `simple_audio.ecf`. It was listed from the
  first commit, but no class ever used it; the clean build links without it.
  simple_audio depends only on EiffelBase and simple_file.
- Zero compiler warnings: six test `print` lines use `{STRING_32}` literals
  (obsolete `as_string_8`).
- 22 pass.

## 1.1.1 - 2026-10-25

### Fixed (design scan 21, since 3ed644f)

Report: `.eiffel-workflow/evidence/design-scan-since-3ed644f.md` (2 HIGH,
7 MEDIUM, 9 LOW). Each fix has a test that failed on the old code:
- **HIGH**: `play` filled the sink before starting it, and a device takes
  nothing while stopped, so playback started empty (the test sink hid it by
  taking audio while stopped; it now behaves as a device does). `play`
  starts the sink, then fills it; a device that will not start leaves
  `last_error` instead of breaking the postcondition.
  `test_scan21_play_starts_the_device_with_sound_queued` (old code:
  "started with sound queued: 0"),
  `test_scan21_a_device_that_will_not_start_says_so`.
- **HIGH**: a seek left the device's buffered audio playing and set the
  clock's base below zero (breaking `position_seconds`' postcondition).
  New `AUDIO_SINK.discard_buffered` (`AUDIO_STREAM.reset`: stop, reset the
  WASAPI buffer, start again) is called by `seek`; the clock reads the new
  place at once; invariant `clock_from_zero`.
  `test_scan21_seek_forgets_what_the_device_held`.
- MEDIUM: a decoding error ended nothing - the player waited for an end
  that never came. It now ends the file there and keeps the reason in
  `last_error`.
- 22 pass. Open (in the report): Media Foundation's error and format-change
  flags, COM and MFShutdown balance, a decoder without dispose, tighter
  test tolerances and stereo, and the duplication with AUDIO_PLAYER
  (volume, finish notice, pause) that side-by-side mixins should absorb.

## 1.1.0 - 2026-10-25

### Added (MP3 and other compressed files, for simple_bible GW-25)

- **`AUDIO_DECODER`**: whatever Windows decodes - MP3, AAC/M4A, WMA, WAV -
  through Media Foundation's source reader (`Clib/audio_mf.h`), as 16-bit
  PCM at the file's own rate and channels, a chunk at a time (`read_chunk`),
  with `seek`, `position_seconds` and `duration_seconds`. An hour of audio
  never sits decoded in memory.
- **`AUDIO_FILE_PLAYER`**: a decoded file streamed into a sink; `pump` (from
  the host's clock) keeps the sink topped up; `play`, `pause`, `seek`,
  `volume`, `position_seconds` (what is heard: written less what the sink
  still holds), `on_finished` once at the end. It is the playback a
  simple_widgets SW_MEDIA_TRANSPORT drives.
- **`AUDIO_SINK`** (deferred) and **`AUDIO_STREAM_SINK`** (an output
  AUDIO_STREAM as a sink); `AUDIO_STREAM.write_frames` writes from an
  offset; `AUDIO_BUFFER.set_sample_rate`.
- Media Foundation needs Windows 7: ISE builds C for Windows 2000, and
  raising that for the whole library breaks `audio_bridge.h`'s
  kernel-streaming workaround, so only the Media Foundation includes see
  Windows 10.
- Tests: a two-second 440 Hz MP3 fixture (`testing/fixtures`, made with
  ffmpeg) decodes to about 88,200 frames and 440 Hz by its zero crossings,
  and a seek to one second leaves about half; the player streams it into a
  test sink (`AUDIO_TEST_SINK`: no device, no sound) - the clock follows,
  the end is told once, a seek replays from there. The test runner now
  prints why a test failed. 19 pass.
- Noted, not changed: the library still depends on ISE's `wel` library,
  against the simple_* rule.
