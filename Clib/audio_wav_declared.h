/*
 * audio_wav_declared.h - what a WAV file's header promises (simple_audio 1.2.0).
 *
 * A decoder that sizes a cut file by what is there reports a clean end for a
 * truncated WAV; the header's data chunk size is the only record of what was
 * meant. `audio_wav_declared_frames' reads it, so each backend can call a
 * file that stops short of it an error (AUDIO_DECODER.has_error) instead of
 * an end (is_end_of_stream). Only PCM, float and extensible WAV files count;
 * anything else, and a data size of 0 or 0xFFFFFFFF (a stream still being
 * written), answers 0, meaning "does not say".
 *
 * Copyright (c) 2026 Larry Rix - MIT License
 */

#ifndef AUDIO_WAV_DECLARED_H
#define AUDIO_WAV_DECLARED_H

#include <stdio.h>
#include <string.h>

#if defined(_WIN32) || defined(EIF_WINDOWS)
#define AUDIO_WAV_SEEK(f, n) _fseeki64((f), (long long)(n), SEEK_CUR)
#else
#define AUDIO_WAV_SEEK(f, n) fseeko((f), (off_t)(n), SEEK_CUR)
#endif

/* Frames promised by the data chunk of the WAV in `l_file', or 0. */
static long long audio_wav_declared_frames_file(FILE* l_file) {
    unsigned char l_head[12], l_chunk[8], l_format[16];
    unsigned long l_size;
    int l_block = 0, l_tag = 0, l_have_format = 0, l_count;
    long long l_result = 0;
    if (!l_file) return 0;
    if (fread(l_head, 1, 12, l_file) == 12 && memcmp(l_head, "RIFF", 4) == 0 && memcmp(l_head + 8, "WAVE", 4) == 0) {
        for (l_count = 0; l_count < 64 && fread(l_chunk, 1, 8, l_file) == 8; l_count++) {
            l_size = (unsigned long)l_chunk[4] | ((unsigned long)l_chunk[5] << 8) | ((unsigned long)l_chunk[6] << 16) | ((unsigned long)l_chunk[7] << 24);
            if (memcmp(l_chunk, "fmt ", 4) == 0 && l_size >= 16 && fread(l_format, 1, 16, l_file) == 16) {
                l_tag = l_format[0] | (l_format[1] << 8);
                l_block = l_format[12] | (l_format[13] << 8);
                l_have_format = 1;
                if (AUDIO_WAV_SEEK(l_file, l_size - 16 + (l_size & 1)) != 0) break;
            } else if (memcmp(l_chunk, "data", 4) == 0) {
                if (l_have_format && l_block > 0 && l_size != 0 && l_size != 0xFFFFFFFFUL
                    && (l_tag == 1 || l_tag == 3 || l_tag == 0xFFFE)) {
                    l_result = (long long)(l_size / (unsigned long)l_block);
                }
                break;
            } else if (AUDIO_WAV_SEEK(l_file, l_size + (l_size & 1)) != 0) {
                break;
            }
        }
    }
    return l_result;
}

/* The same for a file named by a UTF-8 path. */
static long long audio_wav_declared_frames(const char* l_path) {
    FILE* l_file = fopen(l_path, "rb");
    long long l_result;
    if (!l_file) return 0;
    l_result = audio_wav_declared_frames_file(l_file);
    fclose(l_file);
    return l_result;
}

#if defined(_WIN32) || defined(EIF_WINDOWS)
#include <wchar.h>
/* The same for a file named by a wide path (Windows). */
static long long audio_wav_declared_frames_wide(const wchar_t* l_path) {
    FILE* l_file = _wfopen(l_path, L"rb");
    long long l_result;
    if (!l_file) return 0;
    l_result = audio_wav_declared_frames_file(l_file);
    fclose(l_file);
    return l_result;
}
#endif

#endif
