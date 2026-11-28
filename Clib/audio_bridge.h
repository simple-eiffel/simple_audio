/*
 * audio_bridge.h - WASAPI bridge for simple_audio
 *
 * Provides Windows Audio Session API access for Eiffel. macOS has the same
 * calls on Core Audio in audio_bridge_mac.h; elsewhere audio_bridge_none.h
 * reports no devices until a backend exists.
 * Uses Eric Bezault inline C pattern.
 *
 * Extended for full spec compliance:
 * - Volume control (IAudioEndpointVolume)
 * - Peak level monitoring (IAudioMeterInformation)
 */

#ifndef AUDIO_BRIDGE_H
#define AUDIO_BRIDGE_H

#if defined(_WIN32) || defined(EIF_WINDOWS)

#include <windows.h>

/* Forward-declare kernel streaming types needed by devicetopology.h
   (pulled in via mmdeviceapi.h) when WIN32_LEAN_AND_MEAN is defined */
#ifndef __KSJACK_DESCRIPTION__
#define __KSJACK_DESCRIPTION__
typedef struct _tagKSJACK_DESCRIPTION {
    DWORD ChannelMapping;
    DWORD Color;
    DWORD ConnectionType;
    DWORD GeoLocation;
    DWORD GenLocation;
    DWORD PortConnection;
    BOOL  IsConnected;
} KSJACK_DESCRIPTION, *PKSJACK_DESCRIPTION;
#endif

#ifndef __KSJACK_DESCRIPTION2__
#define __KSJACK_DESCRIPTION2__
typedef struct _tagKSJACK_DESCRIPTION2 {
    DWORD DeviceStateInfo;
    DWORD JackCapabilities;
} KSJACK_DESCRIPTION2, *PKSJACK_DESCRIPTION2;
#endif

#ifndef __KSJACK_SINK_INFORMATION__
#define __KSJACK_SINK_INFORMATION__
typedef struct _tagKSJACK_SINK_INFORMATION {
    DWORD ConnType;
    WORD  ManufacturerId;
    WORD  ProductId;
    WORD  AudioLatency;
    BOOL  HDCPCapable;
    BOOL  AICapable;
    UCHAR SinkDescriptionLength;
    WCHAR SinkDescription[32];
    GUID  PortId;
} KSJACK_SINK_INFORMATION, *PKSJACK_SINK_INFORMATION;
#endif

#include <mmdeviceapi.h>
#include <audioclient.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <initguid.h>
#include <math.h>

/* GUIDs for WASAPI */
DEFINE_GUID(CLSID_MMDeviceEnumerator_Local, 0xBCDE0395, 0xE52F, 0x467C, 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E);
DEFINE_GUID(IID_IMMDeviceEnumerator_Local, 0xA95664D2, 0x9614, 0x4F35, 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6);
DEFINE_GUID(IID_IAudioClient_Local, 0x1CB9AD4C, 0xDBFA, 0x4c32, 0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2);
DEFINE_GUID(IID_IAudioRenderClient_Local, 0xF294ACFC, 0x3146, 0x4483, 0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2);
DEFINE_GUID(IID_IAudioCaptureClient_Local, 0xC8ADBD64, 0xE71E, 0x48a0, 0xA4, 0xDE, 0x18, 0x5C, 0x39, 0x5C, 0xD3, 0x17);
DEFINE_GUID(IID_IAudioEndpointVolume_Local, 0x5CDF2C82, 0x841E, 0x4546, 0x97, 0x22, 0x0C, 0xF7, 0x40, 0x78, 0x22, 0x9A);
DEFINE_GUID(IID_IAudioClock_Local, 0xCD63314F, 0x3FBA, 0x4a1b, 0x81, 0x2C, 0xEF, 0x96, 0x35, 0x87, 0x28, 0xE7);
DEFINE_GUID(IID_IAudioMeterInformation_Local, 0xC02216F6, 0x8C67, 0x4B5B, 0x9D, 0x00, 0xD0, 0x08, 0xE7, 0x3E, 0x00, 0x64);

/* Device flow direction */
#define AUDIO_FLOW_RENDER  0
#define AUDIO_FLOW_CAPTURE 1

/* Static enumerator (one per process) */
static IMMDeviceEnumerator* g_enumerator = NULL;

/* COM and the enumerator are held for the life of the process, never given back.
   - COM references belong to a THREAD, but `audio_cleanup' runs from `dispose', which the
     collector may run on another thread (SCOOP); a CoUninitialize there would take a
     reference that thread never took - possibly the GUI thread's - and tear COM down under
     whoever owns it (simple_shell's spell checker crashed exactly so).
   - The enumerator is shared by every SIMPLE_AUDIO, so one instance's dispose must not
     release it under the others.
   The same choice simple_shell's spell checker makes. */

/* Initialize COM and get enumerator */
static int audio_init(void) {
    HRESULT hr;

    if (g_enumerator != NULL) return 1;

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return 0;

    hr = CoCreateInstance(
        &CLSID_MMDeviceEnumerator_Local,
        NULL,
        CLSCTX_ALL,
        &IID_IMMDeviceEnumerator_Local,
        (void**)&g_enumerator
    );

    return SUCCEEDED(hr) ? 1 : 0;
}

/* Cleanup: nothing to give back - see above. Kept so callers need not change. */
static void audio_cleanup(void) {
}

/* Count audio devices */
static int audio_device_count(int flow) {
    IMMDeviceCollection* collection = NULL;
    UINT count = 0;
    HRESULT hr;
    EDataFlow data_flow = (flow == AUDIO_FLOW_RENDER) ? eRender : eCapture;

    if (!g_enumerator) {
        if (!audio_init()) return 0;
    }

    hr = g_enumerator->lpVtbl->EnumAudioEndpoints(
        g_enumerator, data_flow, DEVICE_STATE_ACTIVE, &collection
    );

    if (SUCCEEDED(hr) && collection) {
        collection->lpVtbl->GetCount(collection, &count);
        collection->lpVtbl->Release(collection);
    }

    return (int)count;
}

/* Get device handle by index */
static void* audio_get_device(int flow, int index) {
    IMMDeviceCollection* collection = NULL;
    IMMDevice* device = NULL;
    HRESULT hr;
    EDataFlow data_flow = (flow == AUDIO_FLOW_RENDER) ? eRender : eCapture;

    if (!g_enumerator) {
        if (!audio_init()) return NULL;
    }

    hr = g_enumerator->lpVtbl->EnumAudioEndpoints(
        g_enumerator, data_flow, DEVICE_STATE_ACTIVE, &collection
    );

    if (SUCCEEDED(hr) && collection) {
        hr = collection->lpVtbl->Item(collection, (UINT)index, &device);
        collection->lpVtbl->Release(collection);
        if (FAILED(hr)) device = NULL;
    }

    return device;
}

/* Get default device */
static void* audio_get_default_device(int flow) {
    IMMDevice* device = NULL;
    HRESULT hr;
    EDataFlow data_flow = (flow == AUDIO_FLOW_RENDER) ? eRender : eCapture;

    if (!g_enumerator) {
        if (!audio_init()) return NULL;
    }

    hr = g_enumerator->lpVtbl->GetDefaultAudioEndpoint(
        g_enumerator, data_flow, eConsole, &device
    );

    return SUCCEEDED(hr) ? device : NULL;
}

/* Get device friendly name */
static int audio_get_device_name(void* device_ptr, wchar_t* buffer, int buffer_size) {
    IMMDevice* device = (IMMDevice*)device_ptr;
    IPropertyStore* props = NULL;
    PROPVARIANT var;
    HRESULT hr;

    if (!device) return 0;

    hr = device->lpVtbl->OpenPropertyStore(device, STGM_READ, &props);
    if (FAILED(hr) || !props) return 0;

    PropVariantInit(&var);
    hr = props->lpVtbl->GetValue(props, &PKEY_Device_FriendlyName, &var);

    if (SUCCEEDED(hr) && var.vt == VT_LPWSTR && var.pwszVal) {
        wcsncpy(buffer, var.pwszVal, buffer_size - 1);
        buffer[buffer_size - 1] = 0;
        PropVariantClear(&var);
        props->lpVtbl->Release(props);
        return 1;
    }

    PropVariantClear(&var);
    props->lpVtbl->Release(props);
    return 0;
}

/* Get device ID */
static int audio_get_device_id(void* device_ptr, wchar_t* buffer, int buffer_size) {
    IMMDevice* device = (IMMDevice*)device_ptr;
    LPWSTR id = NULL;
    HRESULT hr;

    if (!device) return 0;

    hr = device->lpVtbl->GetId(device, &id);
    if (SUCCEEDED(hr) && id) {
        wcsncpy(buffer, id, buffer_size - 1);
        buffer[buffer_size - 1] = 0;
        CoTaskMemFree(id);
        return 1;
    }

    return 0;
}

/* Release device */
static void audio_release_device(void* device_ptr) {
    IMMDevice* device = (IMMDevice*)device_ptr;
    if (device) {
        device->lpVtbl->Release(device);
    }
}

/* ================================================================
 * VOLUME CONTROL via IAudioEndpointVolume
 * ================================================================ */

/* Get device volume (0.0 to 1.0) */
static float audio_get_device_volume(void* device_ptr) {
    IMMDevice* device = (IMMDevice*)device_ptr;
    IAudioEndpointVolume* volume = NULL;
    float level = 0.0f;
    HRESULT hr;

    if (!device) return 0.0f;

    hr = device->lpVtbl->Activate(
        device,
        &IID_IAudioEndpointVolume_Local,
        CLSCTX_ALL,
        NULL,
        (void**)&volume
    );

    if (SUCCEEDED(hr) && volume) {
        volume->lpVtbl->GetMasterVolumeLevelScalar(volume, &level);
        volume->lpVtbl->Release(volume);
    }

    return level;
}

/* Set device volume (0.0 to 1.0) */
static int audio_set_device_volume(void* device_ptr, float level) {
    IMMDevice* device = (IMMDevice*)device_ptr;
    IAudioEndpointVolume* volume = NULL;
    HRESULT hr;

    if (!device) return 0;
    if (level < 0.0f) level = 0.0f;
    if (level > 1.0f) level = 1.0f;

    hr = device->lpVtbl->Activate(
        device,
        &IID_IAudioEndpointVolume_Local,
        CLSCTX_ALL,
        NULL,
        (void**)&volume
    );

    if (SUCCEEDED(hr) && volume) {
        hr = volume->lpVtbl->SetMasterVolumeLevelScalar(volume, level, NULL);
        volume->lpVtbl->Release(volume);
        return SUCCEEDED(hr) ? 1 : 0;
    }

    return 0;
}

/* Get mute state */
static int audio_get_device_mute(void* device_ptr) {
    IMMDevice* device = (IMMDevice*)device_ptr;
    IAudioEndpointVolume* volume = NULL;
    BOOL muted = FALSE;
    HRESULT hr;

    if (!device) return 0;

    hr = device->lpVtbl->Activate(
        device,
        &IID_IAudioEndpointVolume_Local,
        CLSCTX_ALL,
        NULL,
        (void**)&volume
    );

    if (SUCCEEDED(hr) && volume) {
        volume->lpVtbl->GetMute(volume, &muted);
        volume->lpVtbl->Release(volume);
    }

    return muted ? 1 : 0;
}

/* Set mute state */
static int audio_set_device_mute(void* device_ptr, int muted) {
    IMMDevice* device = (IMMDevice*)device_ptr;
    IAudioEndpointVolume* volume = NULL;
    HRESULT hr;

    if (!device) return 0;

    hr = device->lpVtbl->Activate(
        device,
        &IID_IAudioEndpointVolume_Local,
        CLSCTX_ALL,
        NULL,
        (void**)&volume
    );

    if (SUCCEEDED(hr) && volume) {
        hr = volume->lpVtbl->SetMute(volume, muted ? TRUE : FALSE, NULL);
        volume->lpVtbl->Release(volume);
        return SUCCEEDED(hr) ? 1 : 0;
    }

    return 0;
}

/* ================================================================
 * PEAK LEVEL MONITORING via IAudioMeterInformation
 * ================================================================ */

/* Get peak level (0.0 to 1.0) */
static float audio_get_device_peak_level(void* device_ptr) {
    IMMDevice* device = (IMMDevice*)device_ptr;
    IAudioMeterInformation* meter = NULL;
    float peak = 0.0f;
    HRESULT hr;

    if (!device) return 0.0f;

    hr = device->lpVtbl->Activate(
        device,
        &IID_IAudioMeterInformation_Local,
        CLSCTX_ALL,
        NULL,
        (void**)&meter
    );

    if (SUCCEEDED(hr) && meter) {
        meter->lpVtbl->GetPeakValue(meter, &peak);
        meter->lpVtbl->Release(meter);
    }

    return peak;
}

/* ================================================================
 * AUDIO STREAM
 * ================================================================ */

/* Shared-mode conversion flags (audioclient.h, Windows 7): ISE builds C with an
   older WINVER, so name them here when the header hid them. */
#ifndef AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000
#endif
#ifndef AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY
#define AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY 0x08000000
#endif

/* Audio stream structure */
typedef struct {
    IMMDevice* device;
    IAudioClient* client;
    IAudioRenderClient* render;
    IAudioCaptureClient* capture;
    IAudioClock* clock;          /* the engine's position of this stream (render only) */
    UINT64 clock_frequency;      /* position units per second */
    double clock_base;           /* frames the clock read at the last reset */
    long long played_before;     /* frames played before the last reset */
    WAVEFORMATEX* format;
    UINT32 buffer_frames;
    int is_render;
    int is_started;
} AudioStream;

/* Create audio stream */
static void* audio_stream_create(void* device_ptr, int is_render, int sample_rate, int channels, int bits_per_sample) {
    IMMDevice* device = (IMMDevice*)device_ptr;
    AudioStream* stream;
    WAVEFORMATEX* format;
    HRESULT hr;
    REFERENCE_TIME duration = 10000000; /* 1 second buffer */

    if (!device) return NULL;

    stream = (AudioStream*)calloc(1, sizeof(AudioStream));
    if (!stream) return NULL;

    format = (WAVEFORMATEX*)calloc(1, sizeof(WAVEFORMATEX));
    if (!format) {
        free(stream);
        return NULL;
    }

    format->wFormatTag = WAVE_FORMAT_PCM;
    format->nChannels = (WORD)channels;
    format->nSamplesPerSec = (DWORD)sample_rate;
    format->wBitsPerSample = (WORD)bits_per_sample;
    format->nBlockAlign = format->nChannels * format->wBitsPerSample / 8;
    format->nAvgBytesPerSec = format->nSamplesPerSec * format->nBlockAlign;
    format->cbSize = 0;

    stream->format = format;
    stream->is_render = is_render;
    stream->device = device;
    device->lpVtbl->AddRef(device);

    hr = device->lpVtbl->Activate(
        device,
        &IID_IAudioClient_Local,
        CLSCTX_ALL,
        NULL,
        (void**)&stream->client
    );

    if (FAILED(hr)) goto error;

    hr = stream->client->lpVtbl->Initialize(
        stream->client,
        AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
        duration,
        0,
        format,
        NULL
    );

    if (FAILED(hr)) goto error;

    hr = stream->client->lpVtbl->GetBufferSize(stream->client, &stream->buffer_frames);
    if (FAILED(hr)) goto error;

    if (is_render) {
        hr = stream->client->lpVtbl->GetService(
            stream->client,
            &IID_IAudioRenderClient_Local,
            (void**)&stream->render
        );
        /* The clock is optional: without it the stream plays, and reports no position. */
        if (SUCCEEDED(hr) && SUCCEEDED(stream->client->lpVtbl->GetService(
                stream->client, &IID_IAudioClock_Local, (void**)&stream->clock))) {
            if (FAILED(stream->clock->lpVtbl->GetFrequency(stream->clock, &stream->clock_frequency))
                || stream->clock_frequency == 0) {
                stream->clock->lpVtbl->Release(stream->clock);
                stream->clock = NULL;
            }
        }
    } else {
        hr = stream->client->lpVtbl->GetService(
            stream->client,
            &IID_IAudioCaptureClient_Local,
            (void**)&stream->capture
        );
    }

    if (FAILED(hr)) goto error;

    return stream;

error:
    if (stream->clock) stream->clock->lpVtbl->Release(stream->clock);
    if (stream->render) stream->render->lpVtbl->Release(stream->render);
    if (stream->capture) stream->capture->lpVtbl->Release(stream->capture);
    if (stream->client) stream->client->lpVtbl->Release(stream->client);
    if (stream->device) stream->device->lpVtbl->Release(stream->device);
    free(format);
    free(stream);
    return NULL;
}

/* Start stream */
static int audio_stream_start(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    HRESULT hr;

    if (!stream || !stream->client || stream->is_started) return 0;

    hr = stream->client->lpVtbl->Start(stream->client);
    if (SUCCEEDED(hr)) {
        stream->is_started = 1;
        return 1;
    }
    return 0;
}

/* Stop stream */
static int audio_stream_stop(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    HRESULT hr;

    if (!stream || !stream->client || !stream->is_started) return 0;

    hr = stream->client->lpVtbl->Stop(stream->client);
    if (SUCCEEDED(hr)) {
        stream->is_started = 0;
        return 1;
    }
    return 0;
}

/* Frames the clock has counted, in the stream's own rate; -1 with no clock. */
static double audio_stream_clock_frames(AudioStream* stream) {
    UINT64 position = 0;
    if (!stream || !stream->clock || !stream->format) return -1.0;
    if (FAILED(stream->clock->lpVtbl->GetPosition(stream->clock, &position, NULL))) return -1.0;
    return (double)position / (double)stream->clock_frequency * (double)stream->format->nSamplesPerSec;
}

/* Frames of a render stream the audio engine has played since the stream was
   created (counted across resets). It runs while the stream is started, silence
   included. The engine's position excludes what the endpoint and its driver add
   after the engine (output latency): the speaker is a little behind it. */
static long long audio_stream_get_played_frames(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    double now;
    if (!stream) return 0;
    now = audio_stream_clock_frames(stream);
    if (now < 0.0) return stream->played_before;
    now -= stream->clock_base;
    if (now < 0.0) now = 0.0;
    return stream->played_before + (long long)now;
}

static int audio_stream_has_play_position(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    return (stream && stream->clock) ? 1 : 0;
}

/* Throw away what the stream holds (scan 21, for a seek): stop, reset the
   client's buffer, start again if it was running. 1 when it was reset. */
static int audio_stream_reset(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    int was_started;
    HRESULT hr;

    if (!stream || !stream->client) return 0;
    stream->played_before = audio_stream_get_played_frames(stream);
    was_started = stream->is_started;
    if (was_started) {
        stream->client->lpVtbl->Stop(stream->client);
        stream->is_started = 0;
    }
    hr = stream->client->lpVtbl->Reset(stream->client);
    {   /* the clock may or may not restart at zero: count from wherever it reads now */
        double now = audio_stream_clock_frames(stream);
        stream->clock_base = now < 0.0 ? 0.0 : now;
    }
    if (was_started && SUCCEEDED(stream->client->lpVtbl->Start(stream->client))) stream->is_started = 1;
    return SUCCEEDED(hr) ? 1 : 0;
}

/* Get available frames for writing (render) */
static int audio_stream_get_available_frames(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    UINT32 padding = 0;
    HRESULT hr;

    if (!stream || !stream->client) return 0;

    hr = stream->client->lpVtbl->GetCurrentPadding(stream->client, &padding);
    if (FAILED(hr)) return 0;

    return (int)(stream->buffer_frames - padding);
}

/* Write audio data (render) */
static int audio_stream_write(void* stream_ptr, const void* data, int frame_count) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    BYTE* buffer;
    HRESULT hr;
    int bytes_to_copy;

    if (!stream || !stream->render || !data || frame_count <= 0) return 0;

    hr = stream->render->lpVtbl->GetBuffer(stream->render, (UINT32)frame_count, &buffer);
    if (FAILED(hr)) return 0;

    bytes_to_copy = frame_count * stream->format->nBlockAlign;
    memcpy(buffer, data, bytes_to_copy);

    hr = stream->render->lpVtbl->ReleaseBuffer(stream->render, (UINT32)frame_count, 0);
    return SUCCEEDED(hr) ? frame_count : 0;
}

/* Read audio data (capture) */
static int audio_stream_read(void* stream_ptr, void* data, int max_frames) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    BYTE* buffer;
    UINT32 frames_available;
    DWORD flags;
    HRESULT hr;
    int bytes_to_copy;

    if (!stream || !stream->capture || !data || max_frames <= 0) return 0;

    hr = stream->capture->lpVtbl->GetBuffer(
        stream->capture, &buffer, &frames_available, &flags, NULL, NULL
    );

    if (FAILED(hr) || frames_available == 0) return 0;

    if ((int)frames_available > max_frames) {
        frames_available = (UINT32)max_frames;
    }

    if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
        bytes_to_copy = frames_available * stream->format->nBlockAlign;
        memset(data, 0, bytes_to_copy);
    } else {
        bytes_to_copy = frames_available * stream->format->nBlockAlign;
        memcpy(data, buffer, bytes_to_copy);
    }

    stream->capture->lpVtbl->ReleaseBuffer(stream->capture, frames_available);
    return (int)frames_available;
}

/* Get stream format info */
static int audio_stream_get_sample_rate(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    return stream && stream->format ? (int)stream->format->nSamplesPerSec : 0;
}

static int audio_stream_get_channels(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    return stream && stream->format ? (int)stream->format->nChannels : 0;
}

static int audio_stream_get_bits_per_sample(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    return stream && stream->format ? (int)stream->format->wBitsPerSample : 0;
}

static int audio_stream_get_buffer_size(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;
    return stream ? (int)stream->buffer_frames : 0;
}

/* Destroy stream */
static void audio_stream_destroy(void* stream_ptr) {
    AudioStream* stream = (AudioStream*)stream_ptr;

    if (!stream) return;

    if (stream->is_started) {
        stream->client->lpVtbl->Stop(stream->client);
    }

    if (stream->clock) stream->clock->lpVtbl->Release(stream->clock);
    if (stream->render) stream->render->lpVtbl->Release(stream->render);
    if (stream->capture) stream->capture->lpVtbl->Release(stream->capture);
    if (stream->client) stream->client->lpVtbl->Release(stream->client);
    if (stream->device) stream->device->lpVtbl->Release(stream->device);

    free(stream->format);
    free(stream);
}

#elif defined(__APPLE__)
#include "audio_bridge_mac.h"
#elif defined(__linux__)
#include "audio_bridge_linux.h"
#else
#include "audio_bridge_none.h"
#endif

/* The same everywhere: a wait and a millisecond clock. */
#if defined(_WIN32) || defined(EIF_WINDOWS)
static void audio_sleep_ms(int a_ms) { Sleep((DWORD) a_ms); }
static double audio_now_ms(void) { return (double) GetTickCount64(); }
#else
#include <errno.h>
#include <time.h>
static void audio_sleep_ms(int a_ms) {
    struct timespec l_left;
    l_left.tv_sec = a_ms / 1000;
    l_left.tv_nsec = (long) (a_ms % 1000) * 1000000L;
    while (nanosleep(&l_left, &l_left) != 0 && errno == EINTR) { }
}
static double audio_now_ms(void) {
    struct timespec l_now;
    clock_gettime(CLOCK_MONOTONIC, &l_now);
    return (double) l_now.tv_sec * 1000.0 + (double) (l_now.tv_nsec / 1000000);
}
#endif

#endif /* AUDIO_BRIDGE_H */
