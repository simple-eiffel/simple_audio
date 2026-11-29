/*
 * audio_mf_linux.h - the audio_mf.h calls on Linux, on dr_wav and dr_mp3.
 *
 * Decodes WAV and MP3 to 16-bit interleaved PCM at the file's own rate and
 * channels. Paths arrive as UTF-8 from NATIVE_STRING, through the wchar_t*
 * parameter that AUDIO_DECODER declares for Windows. Times are in 100-nanosecond
 * units, as Media Foundation's are.
 *
 * MP3 goes through audio_mp3_dr.h, the same code on every platform. dr_wav.h
 * and dr_mp3.h are mackron/dr_libs at commit 35b5c392cc15, under public
 * domain or MIT-0. Every other format (MP4, M4A, MKV, FLAC, Ogg...) goes
 * through the FFmpeg libraries (audio_ffmpeg_linux.h), as Windows and macOS
 * open them through the system's own decoders.
 *
 * Copyright (c) 2026 Larry Rix - MIT License
 */

#ifndef AUDIO_MF_LINUX_H
#define AUDIO_MF_LINUX_H

#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <math.h>

#define DRWAV_API static
#define DRWAV_PRIVATE static
#define DR_WAV_IMPLEMENTATION
#include "audio_mp3_dr.h"
#include "dr_wav.h"
#include "audio_wav_declared.h"
#include "audio_ffmpeg_linux.h"

typedef long long LONGLONG;

typedef struct {
    int kind;                    /* 0: a WAV handle (AUDIO_MP3_KIND marks an MP3 one) */
    int is_wav;
    drwav wav;
    int rate;
    int channels;
    int is_float;                /* 32-bit float samples, else 16-bit integer */
    unsigned long long total;    /* frames the file says it holds (WAV: truncation shows as an error) */
    unsigned long long cursor;   /* next frame */
} audio_mf_decoder;

static void* audio_mf_open(const wchar_t* l_path, int* l_rate, int* l_channels, LONGLONG* l_duration, int l_float) {
    const char* path = (const char*) l_path;
    audio_mf_decoder* d;
    unsigned long long frames;
    void* mp3;
    long long mp3_duration = 0;

    if (audio_mp3_wants(l_path)) {
        mp3 = audio_mp3_open(l_path, l_rate, l_channels, &mp3_duration, l_float);
        if (mp3) {
            *l_duration = (LONGLONG) mp3_duration;
            return mp3;
        }
    }
    d = (audio_mf_decoder*) calloc(1, sizeof(audio_mf_decoder));
    if (!d) return NULL;
    d->is_float = l_float ? 1 : 0;
    if (drwav_init_file(&d->wav, path, NULL)) {
        d->is_wav = 1;
        d->rate = (int) d->wav.sampleRate;
        d->channels = (int) d->wav.channels;
        frames = d->wav.totalPCMFrameCount;
        d->total = audio_wav_declared_frames(path);   /* the header's promise: a cut file is an error */
        if (d->total == 0) d->total = frames;
    } else {
        void* other;
        long long other_duration = 0;
        int is_mp3 = 0;
        free(d);
        other = audio_ff_open(path, l_rate, l_channels, &other_duration, l_float, &is_mp3);
        if (other) {
            *l_duration = (LONGLONG) other_duration;
            return other;
        }
        /* last chance: an MP3 that neither its name nor its first bytes gave away */
        mp3 = audio_mp3_open(l_path, l_rate, l_channels, &mp3_duration, l_float);
        if (mp3) *l_duration = (LONGLONG) mp3_duration;
        return mp3;
    }
    *l_rate = d->rate;
    *l_channels = d->channels;
    *l_duration = (LONGLONG) ((double) frames / (double) d->rate * 1.0e7);
    return d;
}

/* 1 with `*l_got' bytes, 0 at the end of the file, -1 on an error. A WAV that
   stops before the frames its header promises is an error (a truncated file),
   not an end. */
static int audio_mf_read(void* l_handle, unsigned char* l_out, int l_cap, int* l_got) {
    audio_mf_decoder* d = (audio_mf_decoder*) l_handle;
    int sample_bytes;
    unsigned long long want;
    unsigned long long frames;

    if (audio_mp3_is_handle(l_handle)) return audio_mp3_read(l_handle, l_out, l_cap, l_got);
    if (audio_ff_is_handle(l_handle)) return audio_ff_read(l_handle, l_out, l_cap, l_got);
    sample_bytes = d->is_float ? 4 : 2;
    want = (unsigned long long) l_cap / (unsigned long long) (d->channels * sample_bytes);
    *l_got = 0;
    frames = d->is_float ? drwav_read_pcm_frames_f32(&d->wav, want, (float*) l_out)
                         : drwav_read_pcm_frames_s16(&d->wav, want, (drwav_int16*) l_out);
    if (frames == 0) return (d->is_wav && d->cursor < d->total) ? -1 : 0;
    d->cursor += frames;
    *l_got = (int) frames * d->channels * sample_bytes;
    return 1;
}

static int audio_mf_seek(void* l_handle, LONGLONG l_at) {
    audio_mf_decoder* d = (audio_mf_decoder*) l_handle;
    unsigned long long frame;
    int done;

    if (audio_mp3_is_handle(l_handle)) return audio_mp3_seek(l_handle, (long long) l_at);
    if (audio_ff_is_handle(l_handle)) return audio_ff_seek(l_handle, (long long) l_at);
    frame = (unsigned long long) llround((double) l_at / 1.0e7 * (double) d->rate);   /* the nearest frame: `l_at' arrives cut down */
    done = drwav_seek_to_pcm_frame(&d->wav, frame) ? 1 : 0;
    if (done) d->cursor = frame;
    return done;
}

static LONGLONG audio_mf_position(void* l_handle) {
    audio_mf_decoder* d = (audio_mf_decoder*) l_handle;
    if (audio_mp3_is_handle(l_handle)) return (LONGLONG) audio_mp3_position(l_handle);
    if (audio_ff_is_handle(l_handle)) return (LONGLONG) audio_ff_position(l_handle);
    return (LONGLONG) ((double) d->cursor / (double) d->rate * 1.0e7);
}

static void audio_mf_close(void* l_handle) {
    audio_mf_decoder* d = (audio_mf_decoder*) l_handle;
    if (audio_mp3_is_handle(l_handle)) {
        audio_mp3_close(l_handle);
        return;
    }
    if (audio_ff_is_handle(l_handle)) {
        audio_ff_close(l_handle);
        return;
    }
    drwav_uninit(&d->wav);
    free(d);
}

#endif /* AUDIO_MF_LINUX_H */
