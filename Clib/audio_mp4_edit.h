/*
 * audio_mp4_edit.h - where an MP4's sound really starts and stops, from its
 * edit list (simple_audio 1.3.0).
 *
 * An AAC track holds samples before and after the sound: the encoder's delay
 * (priming, 1,024 or 2,112 frames) and the padding of its last packet. The
 * file's edit list (moov/trak/edts/elst, ISO base media: MP4, M4A, M4V, MOV)
 * says which part of the track is presented, and when. FFmpeg and
 * AVFoundation apply it; Media Foundation does not (2026-11-29: a two-second
 * tone came out as 90,112 frames, not 88,200, and 1,024 frames late). The
 * Windows decoder reads the edit here and trims the same way, so the sound of
 * one file is the same frames at the same times on every platform.
 *
 * audio_mp4_edit(path, &lead, &media_start, &length) reads the first audio
 * track ("soun" handler): `lead' is the seconds of empty edits before it,
 * `media_start' the seconds into the track where the first real edit starts,
 * `length' that edit's seconds (0 when it runs to the end). 1 when the file
 * has such a track with an edit list, 0 otherwise (nothing to trim).
 *
 * Paths arrive as AUDIO_DECODER hands them over: wide on Windows, UTF-8 bytes
 * elsewhere. No mutable statics.
 *
 * Copyright (c) 2026 Larry Rix - MIT License
 */

#ifndef AUDIO_MP4_EDIT_H
#define AUDIO_MP4_EDIT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static unsigned long long audio_mp4_be(const unsigned char* l_p, int l_n) {
    unsigned long long l_v = 0;
    int l_i;
    for (l_i = 0; l_i < l_n; l_i++) l_v = (l_v << 8) | l_p[l_i];
    return l_v;
}

/* The body of the next box of type `l_type' in `l_data' (`l_size' bytes), from
   offset `*l_from' on; `*l_from' moves past it. NULL when there is none. */
static const unsigned char* audio_mp4_box(const unsigned char* l_data, unsigned long long l_size, const char* l_type,
                                          unsigned long long* l_body_size, unsigned long long* l_from) {
    unsigned long long l_at = *l_from;
    while (l_at + 8 <= l_size) {
        unsigned long long l_box = audio_mp4_be(l_data + l_at, 4);
        unsigned long long l_head = 8;
        if (l_box == 1) {
            if (l_at + 16 > l_size) return NULL;
            l_box = audio_mp4_be(l_data + l_at + 8, 8);
            l_head = 16;
        } else if (l_box == 0) {
            l_box = l_size - l_at;
        }
        if (l_box < l_head || l_at + l_box > l_size) return NULL;
        if (memcmp(l_data + l_at + 4, l_type, 4) == 0) {
            *l_body_size = l_box - l_head;
            *l_from = l_at + l_box;
            return l_data + l_at + l_head;
        }
        l_at += l_box;
    }
    return NULL;
}

/* The timescale of an mvhd or mdhd body (version 0 or 1). */
static unsigned long long audio_mp4_timescale(const unsigned char* l_body, unsigned long long l_size) {
    if (l_size < 4) return 0;
    if (l_body[0] == 1) return l_size >= 24 ? audio_mp4_be(l_body + 20, 4) : 0;
    return l_size >= 16 ? audio_mp4_be(l_body + 12, 4) : 0;
}

static FILE* audio_mp4_fopen(const wchar_t* l_path) {
#if defined(_WIN32)
    FILE* l_file = NULL;
    if (_wfopen_s(&l_file, l_path, L"rb") != 0) return NULL;
    return l_file;
#else
    return fopen((const char*) l_path, "rb");
#endif
}

#if defined(_WIN32)
#define AUDIO_MP4_SEEK(f, at) _fseeki64((f), (long long) (at), SEEK_SET)
#else
#define AUDIO_MP4_SEEK(f, at) fseeko((f), (off_t) (at), SEEK_SET)
#endif

static int audio_mp4_edit(const wchar_t* l_path, double* l_lead, double* l_media_start, double* l_length) {
    FILE* l_file;
    unsigned char l_head[16];
    unsigned char* l_moov = NULL;
    unsigned long long l_moov_size = 0, l_at = 0, l_box, l_head_size;
    unsigned long long l_size, l_from, l_movie_scale = 0;
    const unsigned char* l_body;
    int l_found = 0;
    *l_lead = 0.0;
    *l_media_start = 0.0;
    *l_length = 0.0;
    if (!l_path) return 0;
    l_file = audio_mp4_fopen(l_path);
    if (!l_file) return 0;
    for (;;) {   /* the top-level moov box */
        if (AUDIO_MP4_SEEK(l_file, l_at) != 0 || fread(l_head, 1, 8, l_file) != 8) break;
        l_box = audio_mp4_be(l_head, 4);
        l_head_size = 8;
        if (l_box == 1) {
            if (fread(l_head + 8, 1, 8, l_file) != 8) break;
            l_box = audio_mp4_be(l_head + 8, 8);
            l_head_size = 16;
        }
        if (l_box < l_head_size && l_box != 0) break;
        if (l_at == 0 && memcmp(l_head + 4, "ftyp", 4) != 0 && memcmp(l_head + 4, "moov", 4) != 0
            && memcmp(l_head + 4, "wide", 4) != 0 && memcmp(l_head + 4, "mdat", 4) != 0
            && memcmp(l_head + 4, "free", 4) != 0 && memcmp(l_head + 4, "skip", 4) != 0) break;   /* not an ISO base media file */
        if (memcmp(l_head + 4, "moov", 4) == 0) {
            if (l_box == 0 || l_box - l_head_size > 64ull * 1024 * 1024) break;
            l_moov_size = l_box - l_head_size;
            l_moov = (unsigned char*) malloc((size_t) l_moov_size);
            if (l_moov && fread(l_moov, 1, (size_t) l_moov_size, l_file) != (size_t) l_moov_size) {
                free(l_moov);
                l_moov = NULL;
            }
            break;
        }
        if (l_box == 0) break;
        l_at += l_box;
    }
    fclose(l_file);
    if (!l_moov) return 0;
    l_from = 0;
    l_body = audio_mp4_box(l_moov, l_moov_size, "mvhd", &l_size, &l_from);
    if (l_body) l_movie_scale = audio_mp4_timescale(l_body, l_size);
    l_from = 0;
    for (;;) {
        unsigned long long l_trak_size, l_mdia_size, l_part_size, l_inner, l_media_scale;
        const unsigned char* l_trak = audio_mp4_box(l_moov, l_moov_size, "trak", &l_trak_size, &l_from);
        const unsigned char* l_mdia;
        const unsigned char* l_part;
        if (!l_trak) break;
        l_inner = 0;
        l_mdia = audio_mp4_box(l_trak, l_trak_size, "mdia", &l_mdia_size, &l_inner);
        if (!l_mdia) continue;
        l_inner = 0;
        l_part = audio_mp4_box(l_mdia, l_mdia_size, "hdlr", &l_part_size, &l_inner);
        if (!l_part || l_part_size < 12 || memcmp(l_part + 8, "soun", 4) != 0) continue;
        l_inner = 0;
        l_part = audio_mp4_box(l_mdia, l_mdia_size, "mdhd", &l_part_size, &l_inner);
        l_media_scale = l_part ? audio_mp4_timescale(l_part, l_part_size) : 0;
        l_inner = 0;
        l_part = audio_mp4_box(l_trak, l_trak_size, "edts", &l_part_size, &l_inner);
        if (l_part && l_movie_scale > 0 && l_media_scale > 0) {
            unsigned long long l_elst_size, l_e = 0, l_count, l_i, l_entry;
            const unsigned char* l_elst = audio_mp4_box(l_part, l_part_size, "elst", &l_elst_size, &l_e);
            if (l_elst && l_elst_size >= 8) {
                int l_v1 = l_elst[0] == 1;
                l_count = audio_mp4_be(l_elst + 4, 4);
                l_entry = l_v1 ? 20 : 12;
                for (l_i = 0; l_i < l_count && 8 + (l_i + 1) * l_entry <= l_elst_size; l_i++) {
                    const unsigned char* l_p = l_elst + 8 + l_i * l_entry;
                    unsigned long long l_duration = l_v1 ? audio_mp4_be(l_p, 8) : audio_mp4_be(l_p, 4);
                    long long l_media = l_v1 ? (long long) audio_mp4_be(l_p + 8, 8) : (long long) (int) (unsigned int) audio_mp4_be(l_p + 4, 4);
                    if (l_media == -1) {
                        *l_lead += (double) l_duration / (double) l_movie_scale;
                    } else {
                        *l_media_start = (double) l_media / (double) l_media_scale;
                        *l_length = (double) l_duration / (double) l_movie_scale;
                        l_found = 1;
                        break;
                    }
                }
            }
        }
        break;   /* the first audio track decides */
    }
    free(l_moov);
    return l_found;
}

#endif /* AUDIO_MP4_EDIT_H */
