<p align="center">
  <img src="docs/images/logo.svg" alt="simple_audio logo" width="400">
</p>

# simple_audio

**[Documentation](https://simple-eiffel.github.io/simple_audio/)** | **[GitHub](https://github.com/simple-eiffel/simple_audio)**

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)
[![Eiffel](https://img.shields.io/badge/Eiffel-25.02-blue.svg)](https://www.eiffel.org/)
[![Design by Contract](https://img.shields.io/badge/DbC-enforced-orange.svg)]()
![Windows: tests pass](https://img.shields.io/badge/Windows-tests%20pass-0078D6?logo=windows&logoColor=white) ![Linux: tests pass](https://img.shields.io/badge/Linux-tests%20pass-FCC624?logo=linux&logoColor=black) ![macOS: tests pass](https://img.shields.io/badge/macOS-tests%20pass-000000?logo=apple&logoColor=white)

Real-time audio I/O library for Eiffel: WASAPI on Windows, Core Audio on macOS, PulseAudio on Linux.

Part of the [Simple Eiffel](https://github.com/simple-eiffel) ecosystem.

## Status

**Development** - Windows (WASAPI shared mode), macOS (Core Audio) and Linux (PulseAudio/PipeWire)

## Overview

SIMPLE_AUDIO provides low-latency audio playback and recording using the system audio API (WASAPI, Core Audio or PulseAudio). Features include:

- **Device enumeration** - List input/output devices with names and IDs
- **Stream creation** - Create playback or recording streams
- **Audio buffers** - PCM data with 8/16/24/32-bit sample support
- **WAV file loading** - Load audio from WAV files (PCM format)
- **Sine wave generation** - Built-in test signal generation

Uses inline C externals - no external DLLs required. Linux builds need the PulseAudio client headers (`libpulse-dev`) and FFmpeg's (`libavformat-dev libavcodec-dev libavutil-dev`).

## Quick Start

```eiffel
local
    audio: SIMPLE_AUDIO
do
    create audio.make

    -- List output devices
    across audio.output_devices as d loop
        print (d.display_name + "%N")
    end

    -- Get default device info
    if attached audio.default_output as dev then
        print ("Default: " + dev.name + "%N")
    end

    audio.dispose
end
```

## Loading WAV Files

```eiffel
local
    buffer: AUDIO_BUFFER
do
    -- Load audio from WAV file
    create buffer.make_from_wav ("sound.wav")

    if buffer.is_valid then
        print ("Loaded: " + buffer.duration.out + " seconds%N")
        print ("Sample rate: " + buffer.sample_rate.out + " Hz%N")
        print ("Channels: " + buffer.channels.out + "%N")
    else
        print ("Error: " + buffer.last_error + "%N")
    end
end
```

## Audio Playback

```eiffel
local
    audio: SIMPLE_AUDIO
    buffer: AUDIO_BUFFER
do
    create audio.make

    if attached audio.default_output as dev then
        if attached audio.create_output_stream (dev, 44100, 2, 16) as stream then
            -- Create a 1-second sine wave buffer
            create buffer.make (44100, 2, 16)
            buffer.fill_sine_wave (440.0, 44100)

            stream.start
            stream.write (buffer)
            -- ... wait for playback ...
            stream.stop
            stream.close
        end
    end

    audio.dispose
end
```

## Playing MP3 and Other Compressed Files (1.1.0)

```eiffel
local
    decoder: AUDIO_DECODER
    player: AUDIO_FILE_PLAYER
do
    create decoder.make
    if decoder.open ("Genesis_01.mp3") then
        -- a sink in the decoder's format: an output AUDIO_STREAM as AUDIO_STREAM_SINK
        create player.make (decoder, sink)
        player.play
        -- from the host's clock (a fast GUI tick, a worker loop):
        player.pump
    end
end
```

`AUDIO_DECODER` reads a file a chunk at a time: on Windows, whatever Media
Foundation decodes (MP3, AAC/M4A, WMA, WAV); on macOS, the formats Core Audio
reads (through ExtAudioFile); on Linux, whatever FFmpeg decodes (1.3.0); `AUDIO_FILE_PLAYER` streams it,
with `pause`, `seek` (which drops what the device still holds), `volume`,
`position_seconds`, `on_finished` and `last_error` (1.1.1).

## Practice Audio: Float, End or Error, Position, Any Rate (1.2.0)

Five gaps found by the simple_drums spikes:

```eiffel
local
    decoder: AUDIO_FLOAT_DECODER
    buffer: AUDIO_FLOAT_BUFFER
do
    -- 1. Float decode: interleaved REAL_32 at the file's own rate and channels,
    --    chunked and seekable like AUDIO_DECODER.
    create decoder.make
    if decoder.open ("take.wav") then
        from until decoder.is_end_of_stream or decoder.has_error loop
            if attached decoder.read_float_chunk (4096) as chunk then
                print (chunk.item (0, 0).out + "%N")
            end
        end
        -- 2. Void means the end OR a failure; these tell which.
        --    AUDIO_DECODER has the same is_end_of_stream, has_error, last_error.
        if decoder.has_error then print (decoder.last_error) end
        decoder.close
    end

    -- 3. Float WAV: nothing is clamped, a sample of 1.5 stays 1.5.
    create buffer.make (48000, 2, 48000)
    buffer.put (1.5, 0, 0)
    buffer.save_to_wav ("stem.wav")      -- format tag 3; more than two channels
                                         -- use WAVE_FORMAT_EXTENSIBLE
    -- 4. and 5. any caller rate, and the device's own play position:
    if attached audio.create_output_stream (dev, 44100, 2, 16) as stream then
        stream.start
        if stream.has_play_position then
            print (stream.played_frames.out)
        end
    end
end
```

| | Windows (WASAPI + Media Foundation) | Linux (PulseAudio + dr_wav/dr_mp3/FFmpeg) | macOS (AudioQueue + ExtAudioFile) |
|---|---|---|---|
| Float decode | yes | yes | yes |
| End versus error | yes; a WAV cut short of its header is an error | yes; same rule for WAV, MP3 has no such check | yes; same rule for WAV |
| Float WAV writer | yes (portable Eiffel) | yes | yes |
| Play position | `IAudioClock`; engine position, excludes endpoint latency | `pa_stream_get_time`; latency-compensated | `AudioQueueGetCurrentTime`; excludes device latency |
| Caller's sample rate | `AUTOCONVERTPCM` + `SRC_DEFAULT_QUALITY` | server resamples | queue converts |

`has_play_position` is the contract-visible query: it is False for an input
stream and for any sink that does not override it (`AUDIO_SINK` defaults to
False). `played_frames` counts the device's frames while started, silence
included, across resets and stop/start, and never goes backwards. It is not
the frames submitted minus the frames queued.

macOS code is written to the same design but cannot be built from the
Windows and WSL test machines; it has not been compiled.

## Audio Recording

```eiffel
local
    audio: SIMPLE_AUDIO
    buffer: AUDIO_BUFFER
    frames_read: INTEGER
do
    create audio.make

    if attached audio.default_input as dev then
        if attached audio.create_input_stream (dev, 44100, 2, 16) as stream then
            create buffer.make (44100, 2, 16)  -- 1 second buffer

            stream.start
            frames_read := stream.read (buffer)
            stream.stop

            print ("Recorded " + frames_read.out + " frames%N")
            stream.close
        end
    end

    audio.dispose
end
```

## Working with Samples

```eiffel
local
    buffer: AUDIO_BUFFER
    value: REAL_64
do
    -- Create stereo 16-bit buffer
    create buffer.make (1024, 2, 16)

    -- Set sample value (-1.0 to 1.0)
    buffer.set_sample (0, 0, 0.5)   -- Frame 0, Left channel
    buffer.set_sample (0, 1, -0.5)  -- Frame 0, Right channel

    -- Read sample value
    value := buffer.sample_at (0, 0)

    -- Fill with silence
    buffer.fill_silence

    -- Generate test tone
    buffer.fill_sine_wave (440.0, 44100)
end
```

## Installation

1. Set the environment variable:
```batch
set SIMPLE_EIFFEL=D:\prod
```
On macOS or Linux:
```bash
export SIMPLE_EIFFEL=$HOME/simple_eiffel
```

2. Add to your ECF file:
```xml
<library name="simple_audio" location="$SIMPLE_EIFFEL/simple_audio/simple_audio.ecf"/>
```

## Dependencies

- simple_file (file operations)
- EiffelBase (for MANAGED_POINTER)
- ole32.lib, uuid.lib (Windows system libraries, linked automatically)
- mfplat.lib, mfreadwrite.lib, mfuuid.lib (Media Foundation, linked by `audio_mf.h`; Windows 7 or later)
- macOS: CoreAudio, AudioToolbox and CoreFoundation frameworks (linked automatically)
- Linux: libpulse and FFmpeg's libavformat, libavcodec and libavutil (install `libpulse-dev libavformat-dev libavcodec-dev libavutil-dev` to build)

## API Reference

### SIMPLE_AUDIO (Facade)

| Method | Description |
|--------|-------------|
| `output_devices` | All output (playback) devices |
| `input_devices` | All input (recording) devices |
| `default_output` | Default output device |
| `default_input` | Default input device |
| `create_output_stream` | Create playback stream |
| `create_input_stream` | Create recording stream |
| `refresh` | Re-enumerate devices |
| `dispose` | Release resources |

### AUDIO_DEVICE

| Property | Description |
|----------|-------------|
| `name` | Device friendly name |
| `id` | Unique device identifier |
| `is_output` | True if output device |
| `is_input` | True if input device |
| `display_name` | Name with [IN]/[OUT] prefix |

### AUDIO_STREAM

| Method | Description |
|--------|-------------|
| `start` | Begin streaming |
| `stop` | Stop streaming |
| `write (buffer)` | Write audio data (output) |
| `read (buffer)` | Read audio data (input) |
| `close` | Release stream |
| `available_frames` | Frames ready for I/O |
| `sample_rate` | Stream sample rate |
| `channels` | Number of channels |
| `bits_per_sample` | Bit depth |

### AUDIO_DECODER (1.1.0)

| Method | Description |
|--------|-------------|
| `open (path)` | Open a file the system can decode; True on success |
| `read_chunk (max_frames)` | The next 16-bit PCM chunk; Void at the end |
| `seek (seconds)` | Continue from there |
| `position_seconds`, `duration_seconds` | Where, and how long |
| `close` | Let the file go |

### AUDIO_FILE_PLAYER (1.1.0)

| Method | Description |
|--------|-------------|
| `make (decoder, sink)` | Stream the decoder into a sink of its format |
| `play`, `pause`, `seek (seconds)` | Transport |
| `pump` | Top the sink up (call from the host's clock) |
| `position_seconds` | What is being heard |
| `set_volume`, `set_on_finished` | Volume; told once at the end |

### AUDIO_BUFFER

| Method | Description |
|--------|-------------|
| `make (frames, channels, bits)` | Create buffer |
| `make_from_wav (path)` | Load from WAV file |
| `sample_at (frame, channel)` | Get sample (-1.0 to 1.0) |
| `set_sample (frame, channel, value)` | Set sample |
| `fill_sine_wave (freq, rate)` | Generate sine wave |
| `fill_silence` | Zero all samples |
| `clear` | Same as fill_silence |
| `is_valid` | True if load succeeded |
| `last_error` | Error message if failed |
| `sample_rate` | Sample rate in Hz |
| `duration` | Duration in seconds |

## Supported Formats

- **Sample rates**: Any (common: 44100, 48000, 96000)
- **Channels**: 1-8 (mono, stereo, surround)
- **Bit depths**: 8, 16, 24, 32 (PCM)
- **WAV files**: PCM format only (no compression)
- **Compressed files** (1.1.0): MP3, AAC/M4A, WMA and anything else Windows or macOS decodes, and anything FFmpeg decodes on Linux (1.3.0); through `AUDIO_DECODER`
- **The sound of a video file** (1.3.0): MP4, MOV, MKV and the rest open like any audio file; an MP4's edit list is honored on every platform, so its sound lines up with its pictures
- **MP3 is decoded by dr_mp3 on every platform** (1.2.1)

## Platform Support

- **Windows**: WASAPI (Windows Audio Session API), shared mode (lower latency, device sharing)
- **macOS**: Core Audio. Volume and mute read 0 on devices without those controls.
- **Linux**: PulseAudio (PipeWire works through it). No devices are listed without a running sound server.

Peak level reads 0 on macOS and Linux.

### MP3 is the same on every platform

MP3 is decoded by the bundled dr_mp3 (`Clib/audio_mp3_dr.h`) on Windows, Linux
and macOS; Media Foundation and ExtAudioFile decode every other format. The
reason is length. An encoder adds silence at the start (delay) and end
(padding) of an MP3, and the file's Info/LAME tag records how much to trim.
Media Foundation does not trim it: the 2-second test tone decoded to 90,480
frames on Windows against the 88,200 the tag specifies, so a song started late
and ran long. dr_mp3 trims it, so the tone is exactly 88,200 frames, 44,100 Hz,
2.0 seconds on all three, and the float samples match to the last bit.
Code that times audio against a song (a drum trainer, a click track) sees the
same timing everywhere. A file named `.mp3` that dr_mp3 cannot open falls back
to the platform decoder.

## License

MIT License - see LICENSE file

---

Part of the **Simple Eiffel** ecosystem - modern, contract-driven Eiffel libraries.
