/* audio_mf.h - compressed audio decoded through Media Foundation
   (simple_audio 0.2.0, simple_bible GW-25: MP3 for the audio Bible).

   A Media Foundation source reader turns a file (MP3, AAC/M4A, WMA, WAV -
   whatever Windows decodes) into 16-bit PCM at the file's own rate and
   channel count, a chunk at a time, so an hour of audio never sits in
   memory decoded. Seeking moves the reader; reading resumes from there.

   The decoder keeps what a caller's buffer could not take (`pending') and
   hands it over first on the next read. One decoder per handle; a handle
   belongs to one thread (the reader is not shared).

   Frames are placed by the times Media Foundation stamps on its samples, and
   counted as `cursor', the number of the next frame handed out (1.3.0). A
   seek goes back 0.2 seconds (decoders such as AAC need what came before) and
   drops the frames before the target, so it lands on the frame, as FFmpeg
   and dr_mp3 do. Media Foundation ignores an MP4's edit list, which keeps
   AAC's encoder delay and padding; audio_mp4_edit.h reads it and the frames
   outside it are dropped, so an MP4's sound starts and ends where FFmpeg and
   AVFoundation put it.

   ISE builds C with _WIN32_WINNT/WINVER 0x0500 (NTDDI_VERSION 0x05000000),
   which hides the source reader (Windows 7). Only the Media Foundation
   includes below see Windows 10, as audio_bridge.h's WASAPI includes do:
   those headers test the three macros when they are included, even when
   windows.h came in earlier in the same generated C file. Identifiers carry the l_ / audio_mf_ prefixes. */

#ifndef AUDIO_MF_H
#define AUDIO_MF_H

#if defined(__APPLE__)
#include "audio_mf_mac.h"
#elif defined(__linux__)
#include "audio_mf_linux.h"
#elif !defined(_WIN32) && !defined(EIF_WINDOWS)
#include "audio_bridge_none.h"
#else

#ifndef COBJMACROS
#define COBJMACROS
#endif

#include <stdlib.h>
#include <string.h>
#include <windows.h>
#pragma push_macro("WINVER")
#pragma push_macro("_WIN32_WINNT")
#pragma push_macro("NTDDI_VERSION")
#undef WINVER
#undef _WIN32_WINNT
#undef NTDDI_VERSION
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000000
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#pragma pop_macro("NTDDI_VERSION")
#pragma pop_macro("_WIN32_WINNT")
#pragma pop_macro("WINVER")

#include "audio_wav_declared.h"
#include "audio_mp3_dr.h"
#include "audio_mp4_edit.h"

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

typedef struct {
    int kind;                 /* 0: a Media Foundation handle (AUDIO_MP3_KIND marks an MP3 one) */
    IMFSourceReader* reader;
    int rate;
    int channels;
    int sample_bytes;         /* 2 for 16-bit integer, 4 for 32-bit float */
    LONGLONG declared_frames; /* what a WAV header promises (0 for other files or unknown) */
    LONGLONG duration;        /* 100-nanosecond units */
    LONGLONG cursor;          /* number of the next frame handed out */
    LONGLONG target;          /* while `seeking': the frame wanted next */
    int seeking;
    LONGLONG lead_frames;     /* an MP4 edit list's empty edits: where the sound starts */
    LONGLONG media_start_frames;  /* the track's frames before its first edit (AAC's encoder delay) */
    LONGLONG end_frames;      /* the frame the edit ends at, 0 when it runs to the end */
    int at_end;
    int failed;               /* the file ended short of its header's promise */
    unsigned char* pending;   /* decoded bytes a caller could not take yet */
    int pending_count;
    int pending_at;
    int pending_cap;
} audio_mf_decoder;

__declspec(selectany) volatile LONG audio_mf_started = 0;

/* Media Foundation, once per process; COM on this thread. */
static int audio_mf_start(void) {
    HRESULT l_hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    (void)l_hr;   /* S_FALSE or RPC_E_CHANGED_MODE: COM is already up here */
    if (InterlockedCompareExchange(&audio_mf_started, 1, 0) == 0) {
        if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) {
            InterlockedExchange(&audio_mf_started, 0);
            return 0;
        }
    }
    return 1;
}

/* Open `l_path' for 16-bit PCM (`l_float' 0) or for 32-bit IEEE float samples
   (`l_float' 1), at the file's own rate and channels; NULL when Windows cannot
   decode it. */
static void* audio_mf_native_open(const wchar_t* l_path, int* l_rate, int* l_channels, LONGLONG* l_duration, int l_float) {
    audio_mf_decoder* l_d;
    IMFSourceReader* l_reader = NULL;
    IMFMediaType* l_want = NULL;
    IMFMediaType* l_got = NULL;
    PROPVARIANT l_var;
    UINT32 l_rate_value = 0, l_channels_value = 0;
    if (!l_path || !audio_mf_start()) return NULL;
    if (FAILED(MFCreateSourceReaderFromURL(l_path, NULL, &l_reader))) return NULL;
    IMFSourceReader_SetStreamSelection(l_reader, (DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
    IMFSourceReader_SetStreamSelection(l_reader, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
    if (FAILED(MFCreateMediaType(&l_want))) {
        IMFSourceReader_Release(l_reader);
        return NULL;
    }
    IMFMediaType_SetGUID(l_want, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio);
    IMFMediaType_SetGUID(l_want, &MF_MT_SUBTYPE, l_float ? &MFAudioFormat_Float : &MFAudioFormat_PCM);
    IMFMediaType_SetUINT32(l_want, &MF_MT_AUDIO_BITS_PER_SAMPLE, l_float ? 32 : 16);
    if (FAILED(IMFSourceReader_SetCurrentMediaType(l_reader, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, NULL, l_want))) {
        IMFMediaType_Release(l_want);
        IMFSourceReader_Release(l_reader);
        return NULL;
    }
    IMFMediaType_Release(l_want);
    if (FAILED(IMFSourceReader_GetCurrentMediaType(l_reader, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, &l_got))) {
        IMFSourceReader_Release(l_reader);
        return NULL;
    }
    IMFMediaType_GetUINT32(l_got, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &l_rate_value);
    IMFMediaType_GetUINT32(l_got, &MF_MT_AUDIO_NUM_CHANNELS, &l_channels_value);
    IMFMediaType_Release(l_got);
    if (l_rate_value == 0 || l_channels_value == 0) {
        IMFSourceReader_Release(l_reader);
        return NULL;
    }
    l_d = (audio_mf_decoder*)calloc(1, sizeof(audio_mf_decoder));
    if (!l_d) {
        IMFSourceReader_Release(l_reader);
        return NULL;
    }
    l_d->reader = l_reader;
    l_d->rate = (int)l_rate_value;
    l_d->channels = (int)l_channels_value;
    l_d->sample_bytes = l_float ? 4 : 2;
    l_d->declared_frames = audio_wav_declared_frames_wide(l_path);
    PropVariantInit(&l_var);
    if (SUCCEEDED(IMFSourceReader_GetPresentationAttribute(l_reader, (DWORD)MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &l_var))) {
        if (l_var.vt == VT_UI8) l_d->duration = (LONGLONG)l_var.uhVal.QuadPart;
        PropVariantClear(&l_var);
    }
    {   /* an MP4's edit list: what of the track is heard, and from when */
        double l_lead = 0.0, l_media = 0.0, l_length = 0.0;
        if (audio_mp4_edit(l_path, &l_lead, &l_media, &l_length)) {
            l_d->lead_frames = (LONGLONG)(l_lead * l_d->rate + 0.5);
            l_d->media_start_frames = (LONGLONG)(l_media * l_d->rate + 0.5);
            if (l_length > 0.0) {
                l_d->end_frames = l_d->lead_frames + (LONGLONG)(l_length * l_d->rate + 0.5);
                l_d->duration = (LONGLONG)((double)l_d->end_frames / l_d->rate * 1.0e7 + 0.5);
            }
        }
    }
    l_d->seeking = 1;   /* the first samples set the position */
    l_d->target = 0;
    *l_rate = l_d->rate;
    *l_channels = l_d->channels;
    *l_duration = l_d->duration;
    return l_d;
}

/* Keep frames `l_from' up to `l_to' of the `l_bytes' just decoded, in `pending'. 0 when out of memory. */
static int audio_mf_keep(audio_mf_decoder* l_d, const BYTE* l_bytes, LONGLONG l_from, LONGLONG l_to) {
    int l_frame = l_d->sample_bytes * l_d->channels;
    int l_n = (int)(l_to - l_from) * l_frame;
    int l_need = l_d->pending_count + l_n;
    if (l_n <= 0) return 1;
    if (l_need > l_d->pending_cap) {
        unsigned char* l_more = (unsigned char*)realloc(l_d->pending, (size_t)l_need);
        if (!l_more) return 0;
        l_d->pending = l_more;
        l_d->pending_cap = l_need;
    }
    memcpy(l_d->pending + l_d->pending_count, l_bytes + l_from * l_frame, (size_t)l_n);
    l_d->pending_count = l_need;
    return 1;
}

/* Decoded bytes into `l_out' (room for `l_cap' bytes, a whole number of
   frames; 16-bit integer or 32-bit float samples as opened). 1 with `*l_got'
   bytes, 0 at the end, -1 on an error. */
static int audio_mf_native_read(void* l_handle, unsigned char* l_out, int l_cap, int* l_got) {
    audio_mf_decoder* l_d = (audio_mf_decoder*)l_handle;
    IMFSample* l_sample = NULL;
    IMFMediaBuffer* l_buffer = NULL;
    BYTE* l_bytes = NULL;
    DWORD l_flags = 0, l_length = 0, l_index = 0;
    LONGLONG l_time = 0;
    int l_frame = (l_d ? l_d->sample_bytes * l_d->channels : 2);
    int l_n;
    *l_got = 0;
    if (!l_d || !l_out || l_cap < l_frame || l_d->failed) return -1;
    l_cap -= l_cap % l_frame;
    for (;;) {
        if (l_d->pending_count > l_d->pending_at) {
            l_n = l_d->pending_count - l_d->pending_at;
            if (l_n > l_cap) l_n = l_cap;
            memcpy(l_out, l_d->pending + l_d->pending_at, (size_t)l_n);
            l_d->pending_at += l_n;
            l_d->cursor += l_n / l_frame;
            *l_got = l_n;
            return 1;
        }
        l_d->pending_count = 0;
        l_d->pending_at = 0;
        if (l_d->at_end) return 0;
        if (FAILED(IMFSourceReader_ReadSample(l_d->reader, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0,
                                              &l_index, &l_flags, &l_time, &l_sample))) return -1;
        if (l_flags & MF_SOURCE_READERF_ENDOFSTREAM) {
            l_d->at_end = 1;
            if (l_sample) IMFSample_Release(l_sample);
            /* a WAV that stops short of its header's promise is cut, not finished */
            if (l_d->declared_frames > 0 && l_d->cursor + l_d->rate / 100 < l_d->declared_frames) {
                l_d->failed = 1;
                return -1;
            }
            return 0;
        }
        if (!l_sample) continue;   /* a stream tick or a format note: read on */
        if (FAILED(IMFSample_ConvertToContiguousBuffer(l_sample, &l_buffer))) {
            IMFSample_Release(l_sample);
            return -1;
        }
        if (SUCCEEDED(IMFMediaBuffer_Lock(l_buffer, &l_bytes, NULL, &l_length)) && l_length > 0) {
            LONGLONG l_count = (LONGLONG)(l_length / (DWORD)l_frame);
            /* where these frames are heard: the sample's time, less the edit's start, plus its lead */
            LONGLONG l_first = (LONGLONG)((double)l_time / 1.0e7 * l_d->rate + (l_time >= 0 ? 0.5 : -0.5))
                               - l_d->media_start_frames + l_d->lead_frames;
            LONGLONG l_low = l_d->seeking ? l_d->target : 0;
            LONGLONG l_from, l_to = l_count;
            int l_ok = 1;
            if (l_low < l_d->lead_frames) l_low = l_d->lead_frames;
            l_from = l_low > l_first ? l_low - l_first : 0;
            if (l_d->end_frames > 0 && l_d->end_frames - l_first < l_to) l_to = l_d->end_frames - l_first;
            if (l_from < l_to) {
                if (l_d->seeking) {
                    l_d->cursor = l_first + l_from;
                    l_d->seeking = 0;
                }
                l_ok = audio_mf_keep(l_d, l_bytes, l_from, l_to);
            }
            if (l_d->end_frames > 0 && l_first + l_count >= l_d->end_frames) l_d->at_end = 1;   /* the edit is over */
            IMFMediaBuffer_Unlock(l_buffer);
            IMFMediaBuffer_Release(l_buffer);
            IMFSample_Release(l_sample);
            if (!l_ok) return -1;
            continue;
        }
        IMFMediaBuffer_Release(l_buffer);
        IMFSample_Release(l_sample);
    }
}

/* Move to `l_at' (100-nanosecond units). 1 when the reader moved. */
static int audio_mf_native_seek(void* l_handle, LONGLONG l_at) {
    audio_mf_decoder* l_d = (audio_mf_decoder*)l_handle;
    PROPVARIANT l_var;
    HRESULT l_hr;
    LONGLONG l_target, l_raw;
    if (!l_d) return 0;
    l_target = (LONGLONG)((double)l_at / 1.0e7 * l_d->rate + 0.5);
    if (l_target < 0) l_target = 0;
    /* back to the track's own time, 0.2 seconds early */
    l_raw = (LONGLONG)((double)(l_target - l_d->lead_frames + l_d->media_start_frames) / l_d->rate * 1.0e7) - 2000000;
    if (l_raw < 0) l_raw = 0;
    PropVariantInit(&l_var);
    l_var.vt = VT_I8;
    l_var.hVal.QuadPart = l_raw;
    l_hr = IMFSourceReader_SetCurrentPosition(l_d->reader, &GUID_NULL, &l_var);
    PropVariantClear(&l_var);
    if (FAILED(l_hr)) return 0;
    l_d->pending_count = 0;
    l_d->pending_at = 0;
    l_d->at_end = 0;
    l_d->failed = 0;
    l_d->seeking = 1;
    l_d->target = l_target;
    l_d->cursor = l_target;
    return 1;
}

static LONGLONG audio_mf_native_position(void* l_handle) {
    audio_mf_decoder* l_d = (audio_mf_decoder*)l_handle;
    return l_d ? (LONGLONG)((double)l_d->cursor / l_d->rate * 1.0e7 + 0.5) : 0;
}

static void audio_mf_native_close(void* l_handle) {
    audio_mf_decoder* l_d = (audio_mf_decoder*)l_handle;
    if (!l_d) return;
    if (l_d->reader) IMFSourceReader_Release(l_d->reader);
    free(l_d->pending);
    free(l_d);
}

/* MP3 is decoded by dr_mp3 on every platform (audio_mp3_dr.h): Media Foundation
   keeps the encoder delay and padding. Everything else, and an MP3 dr_mp3
   cannot open, goes to Media Foundation. */
static void* audio_mf_open(const wchar_t* l_path, int* l_rate, int* l_channels, LONGLONG* l_duration, int l_float) {
    void* l_handle = NULL;
    long long l_time = 0;
    if (!l_path) return NULL;
    if (audio_mp3_wants(l_path)) {
        l_handle = audio_mp3_open(l_path, l_rate, l_channels, &l_time, l_float);
        if (l_handle) {
            *l_duration = (LONGLONG) l_time;
            return l_handle;
        }
    }
    return audio_mf_native_open(l_path, l_rate, l_channels, l_duration, l_float);
}

static int audio_mf_read(void* l_handle, unsigned char* l_out, int l_cap, int* l_got) {
    if (audio_mp3_is_handle(l_handle)) return audio_mp3_read(l_handle, l_out, l_cap, l_got);
    return audio_mf_native_read(l_handle, l_out, l_cap, l_got);
}

static int audio_mf_seek(void* l_handle, LONGLONG l_at) {
    if (audio_mp3_is_handle(l_handle)) return audio_mp3_seek(l_handle, (long long) l_at);
    return audio_mf_native_seek(l_handle, l_at);
}

static LONGLONG audio_mf_position(void* l_handle) {
    if (audio_mp3_is_handle(l_handle)) return (LONGLONG) audio_mp3_position(l_handle);
    return audio_mf_native_position(l_handle);
}

static void audio_mf_close(void* l_handle) {
    if (audio_mp3_is_handle(l_handle)) {
        audio_mp3_close(l_handle);
    } else {
        audio_mf_native_close(l_handle);
    }
}

#endif /* platform */

#endif
