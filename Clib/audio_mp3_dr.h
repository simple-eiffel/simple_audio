/*
 * audio_mp3_dr.h - MP3 decoded by dr_mp3 on every platform (simple_audio 1.2.1).
 *
 * Media Foundation (Windows) keeps an MP3's encoder delay and padding, so a
 * file the Info/LAME tag sizes at 88,200 frames came out at 90,480; the song
 * started late and ran long. dr_mp3 honors the tag and gives the gapless
 * length. Windows, Linux and macOS all decode MP3 through this one header, so
 * the frame count, the duration, the samples and seeking are the same
 * everywhere. Every other format stays with the platform decoder.
 *
 * What a caller does:
 *   audio_mp3_wants(path)  - does this file look like an MP3 (see below)?
 *   audio_mp3_open(...)    - a handle, or NULL when dr_mp3 cannot open it
 *   audio_mp3_read / _seek / _position / _frame_count / _close
 *
 * A file is taken as MP3 when it is not a RIFF/WAVE file and either its name
 * ends in .mp3 (any case), or it starts with an ID3v2 tag, or it starts with
 * an MPEG audio frame sync and a valid layer III header. When dr_mp3 cannot
 * open a file named .mp3 (a WAV with the wrong name, say), audio_mp3_open
 * answers NULL and the caller falls back to the platform decoder.
 *
 * Every handle starts with `kind' = AUDIO_MP3_KIND, so a platform header can
 * tell an MP3 handle from its own by reading the first int. Times are in
 * 100-nanosecond units, as Media Foundation's are. Paths arrive as the
 * wchar_t* AUDIO_DECODER hands over: wide on Windows, UTF-8 bytes elsewhere.
 *
 * dr_mp3.h is mackron/dr_libs at commit 35b5c392cc15, public domain or MIT-0.
 * Its API is made static here, and only here: include this header, never
 * dr_mp3.h, so the implementation exists once per C file and nowhere else.
 * No mutable statics.
 *
 * Copyright (c) 2026 Larry Rix - MIT License
 */

#ifndef AUDIO_MP3_DR_H
#define AUDIO_MP3_DR_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define DRMP3_API static
#define DRMP3_PRIVATE static
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"

#define AUDIO_MP3_KIND 0x4D503344

typedef struct {
    int kind;                    /* AUDIO_MP3_KIND, first so a dispatcher can read it */
    drmp3 mp3;
    int rate;
    int channels;
    int is_float;                /* 32-bit float samples, else 16-bit integer */
    unsigned long long total;    /* PCM frames in the file, as dr_mp3 counts them */
    unsigned long long cursor;   /* next frame */
} audio_mp3_decoder;

/* Open the file for reading as bytes; wide path on Windows, UTF-8 elsewhere. */
static FILE* audio_mp3_fopen(const wchar_t* l_path) {
#if defined(_WIN32)
    return _wfopen(l_path, L"rb");
#else
    return fopen((const char*) l_path, "rb");
#endif
}

/* The file name ends in .mp3, in any case. */
static int audio_mp3_named_mp3(const wchar_t* l_path) {
#if defined(_WIN32)
    size_t l_n = wcslen(l_path);
    return l_n >= 4 && l_path[l_n - 4] == L'.'
        && (l_path[l_n - 3] | 0x20) == L'm' && (l_path[l_n - 2] | 0x20) == L'p' && l_path[l_n - 1] == L'3';
#else
    const char* l_text = (const char*) l_path;
    size_t l_n = strlen(l_text);
    return l_n >= 4 && l_text[l_n - 4] == '.'
        && (l_text[l_n - 3] | 0x20) == 'm' && (l_text[l_n - 2] | 0x20) == 'p' && l_text[l_n - 1] == '3';
#endif
}

/* Four bytes that are a valid MPEG-1/2/2.5 layer III frame header. */
static int audio_mp3_is_layer3_header(const unsigned char* l_h) {
    if (l_h[0] != 0xFF || (l_h[1] & 0xE0) != 0xE0) return 0;
    if (((l_h[1] >> 3) & 3) == 1) return 0;     /* reserved version */
    if (((l_h[1] >> 1) & 3) != 1) return 0;     /* not layer III */
    if ((l_h[2] >> 4) == 15 || (l_h[2] >> 4) == 0) return 0;   /* bad or free bitrate */
    if (((l_h[2] >> 2) & 3) == 3) return 0;     /* reserved sample rate */
    return 1;
}

/* 1 when dr_mp3 should be tried first on this file (see the header comment). */
static int audio_mp3_wants(const wchar_t* l_path) {
    unsigned char l_head[4];
    size_t l_got;
    int l_by_content = 0, l_riff = 0;
    FILE* l_file;

    if (!l_path) return 0;
    l_file = audio_mp3_fopen(l_path);
    if (l_file) {
        l_got = fread(l_head, 1, 4, l_file);
        if (l_got == 4) {
            l_riff = (memcmp(l_head, "RIFF", 4) == 0);
            l_by_content = (memcmp(l_head, "ID3", 3) == 0) || audio_mp3_is_layer3_header(l_head);
        }
        fclose(l_file);
    }
    if (l_riff) return 0;
    return l_by_content || audio_mp3_named_mp3(l_path);
}

/* PCM frames in the file. */
static unsigned long long audio_mp3_frame_count(void* l_handle) {
    return ((audio_mp3_decoder*) l_handle)->total;
}

/* A handle on the MP3 at `l_path', or NULL when dr_mp3 cannot open it. */
static void* audio_mp3_open(const wchar_t* l_path, int* l_rate, int* l_channels, long long* l_duration, int l_float) {
    audio_mp3_decoder* l_d;
    int l_ok;

    l_d = (audio_mp3_decoder*) calloc(1, sizeof(audio_mp3_decoder));
    if (!l_d) return NULL;
#if defined(_WIN32)
    l_ok = drmp3_init_file_w(&l_d->mp3, l_path, NULL);
#else
    l_ok = drmp3_init_file(&l_d->mp3, (const char*) l_path, NULL);
#endif
    if (!l_ok) {
        free(l_d);
        return NULL;
    }
    l_d->kind = AUDIO_MP3_KIND;
    l_d->is_float = l_float ? 1 : 0;
    l_d->rate = (int) l_d->mp3.sampleRate;
    l_d->channels = (int) l_d->mp3.channels;
    if (l_d->rate <= 0 || l_d->channels <= 0) {
        drmp3_uninit(&l_d->mp3);
        free(l_d);
        return NULL;
    }
    l_d->total = drmp3_get_pcm_frame_count(&l_d->mp3);
    *l_rate = l_d->rate;
    *l_channels = l_d->channels;
    *l_duration = (long long) (l_d->total * 10000000ULL / (unsigned long long) l_d->rate);
    return l_d;
}

/* 1 with `*l_got' bytes, 0 at the end of the file, -1 on an error. */
static int audio_mp3_read(void* l_handle, unsigned char* l_out, int l_cap, int* l_got) {
    audio_mp3_decoder* l_d = (audio_mp3_decoder*) l_handle;
    int l_sample_bytes = l_d->is_float ? 4 : 2;
    unsigned long long l_want, l_frames;

    *l_got = 0;
    if (l_cap < l_d->channels * l_sample_bytes) return -1;
    l_want = (unsigned long long) l_cap / (unsigned long long) (l_d->channels * l_sample_bytes);
    l_frames = l_d->is_float ? drmp3_read_pcm_frames_f32(&l_d->mp3, l_want, (float*) l_out)
                             : drmp3_read_pcm_frames_s16(&l_d->mp3, l_want, (drmp3_int16*) l_out);
    if (l_frames == 0) return 0;
    l_d->cursor += l_frames;
    *l_got = (int) l_frames * l_d->channels * l_sample_bytes;
    return 1;
}

/* Move to `l_at' (100-nanosecond units), to the nearest frame. 1 when it moved. */
static int audio_mp3_seek(void* l_handle, long long l_at) {
    audio_mp3_decoder* l_d = (audio_mp3_decoder*) l_handle;
    unsigned long long l_frame;

    if (l_at < 0) return 0;
    l_frame = ((unsigned long long) l_at * (unsigned long long) l_d->rate + 5000000ULL) / 10000000ULL;
    if (l_frame > l_d->total) l_frame = l_d->total;
    if (!drmp3_seek_to_pcm_frame(&l_d->mp3, l_frame)) return 0;
    l_d->cursor = l_frame;
    return 1;
}

/* Where the next frame starts, in 100-nanosecond units. */
static long long audio_mp3_position(void* l_handle) {
    audio_mp3_decoder* l_d = (audio_mp3_decoder*) l_handle;
    return (long long) (l_d->cursor * 10000000ULL / (unsigned long long) l_d->rate);
}

static void audio_mp3_close(void* l_handle) {
    audio_mp3_decoder* l_d = (audio_mp3_decoder*) l_handle;
    drmp3_uninit(&l_d->mp3);
    free(l_d);
}

/* 1 when `l_handle' is an MP3 handle from audio_mp3_open. */
static int audio_mp3_is_handle(void* l_handle) {
    return l_handle != NULL && ((audio_mp3_decoder*) l_handle)->kind == AUDIO_MP3_KIND;
}

#endif /* AUDIO_MP3_DR_H */
