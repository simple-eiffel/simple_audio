/*
 * audio_mf_mac.h - the audio_mf.h calls on macOS, on ExtAudioFile.
 *
 * Decodes whatever Core Audio can open to 16-bit interleaved PCM at the file's
 * own rate and channels. Paths arrive as UTF-8 from NATIVE_STRING, through the
 * wchar_t* parameter that AUDIO_DECODER declares for Windows. MP3 does not go
 * through Core Audio: audio_mp3_dr.h decodes it, the same code on every platform
 * (Core Audio, like Media Foundation, may not trim the encoder delay). Times are in
 * 100-nanosecond units, as Media Foundation's are.
 *
 * Copyright (c) 2026 Larry Rix - MIT License
 */

#ifndef AUDIO_MF_MAC_H
#define AUDIO_MF_MAC_H

#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "audio_wav_declared.h"
#include "audio_mp3_dr.h"

typedef long long LONGLONG;

/* The Core Audio file type the first bytes of `path' name, or 0 when they name none.
   ExtAudioFileOpenURL goes by the name's extension, so a WAV named .mp3 fails there. */
static AudioFileTypeID audio_mf_sniffed_type(const char* path) {
    unsigned char h[12];
    size_t n = 0;
    FILE* fp = fopen(path, "rb");
    if (fp) {
        n = fread(h, 1, sizeof(h), fp);
        fclose(fp);
    }
    if (n < 12) return 0;
    if (memcmp(h, "RIFF", 4) == 0 && memcmp(h + 8, "WAVE", 4) == 0) return kAudioFileWAVEType;
    if (memcmp(h, "RF64", 4) == 0 && memcmp(h + 8, "WAVE", 4) == 0) return kAudioFileRF64Type;
    if (memcmp(h, "FORM", 4) == 0 && memcmp(h + 8, "AIFF", 4) == 0) return kAudioFileAIFFType;
    if (memcmp(h, "FORM", 4) == 0 && memcmp(h + 8, "AIFC", 4) == 0) return kAudioFileAIFCType;
    if (memcmp(h, "caff", 4) == 0) return kAudioFileCAFType;
    if (memcmp(h, "fLaC", 4) == 0) return kAudioFileFLACType;
    if (memcmp(h + 4, "ftyp", 4) == 0) return kAudioFileM4AType;
    return 0;
}

typedef struct {
    int kind;                /* 0: an ExtAudioFile handle (AUDIO_MP3_KIND marks an MP3 one) */
    ExtAudioFileRef file;
    AudioFileID wrapped;     /* the AudioFile under `file' when opened by a type hint, else NULL */
    int rate;
    int channels;
    int sample_bytes;        /* 2 for 16-bit integer, 4 for 32-bit float */
    long long declared;      /* frames a WAV header promises (0: not a WAV or unknown) */
    long long cursor;        /* frames handed out since the last seek */
} audio_mf_decoder;

static void* audio_mf_open(const wchar_t* l_path, int* l_rate, int* l_channels, LONGLONG* l_duration, int l_float) {
    const char* path = (const char*) l_path;
    CFURLRef url;
    audio_mf_decoder* d;
    ExtAudioFileRef file = NULL;
    AudioFileID wrapped = NULL;
    AudioFileTypeID hint;
    AudioStreamBasicDescription source, client;
    SInt64 frames = 0;
    UInt32 size;
    OSStatus status;
    void* mp3;
    long long mp3_duration = 0;

    if (audio_mp3_wants(l_path)) {
        mp3 = audio_mp3_open(l_path, l_rate, l_channels, &mp3_duration, l_float);
        if (mp3) {
            *l_duration = (LONGLONG) mp3_duration;
            return mp3;
        }
    }
    url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, (CFIndex) strlen(path), false);
    if (!url) return NULL;
    status = ExtAudioFileOpenURL(url, &file);
    if (status != noErr) {
        file = NULL;
        hint = audio_mf_sniffed_type(path);
        if (hint != 0 && AudioFileOpenURL(url, kAudioFileReadPermission, hint, &wrapped) == noErr) {
            if (ExtAudioFileWrapAudioFileID(wrapped, false, &file) != noErr) {
                AudioFileClose(wrapped);
                wrapped = NULL;
                file = NULL;
            }
        } else {
            wrapped = NULL;
        }
    }
    CFRelease(url);
    if (!file) return NULL;

    size = sizeof(source);
    memset(&source, 0, sizeof(source));
    if (ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileDataFormat, &size, &source) != noErr
        || source.mChannelsPerFrame == 0 || source.mSampleRate <= 0) {
        ExtAudioFileDispose(file);
        if (wrapped) AudioFileClose(wrapped);
        return NULL;
    }
    memset(&client, 0, sizeof(client));
    client.mSampleRate = source.mSampleRate;
    client.mFormatID = kAudioFormatLinearPCM;
    client.mFormatFlags = (l_float ? kAudioFormatFlagIsFloat : kAudioFormatFlagIsSignedInteger) | kAudioFormatFlagIsPacked;
    client.mBitsPerChannel = l_float ? 32 : 16;
    client.mChannelsPerFrame = source.mChannelsPerFrame;
    client.mBytesPerFrame = client.mChannelsPerFrame * (l_float ? 4 : 2);
    client.mFramesPerPacket = 1;
    client.mBytesPerPacket = client.mBytesPerFrame;
    if (ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat, sizeof(client), &client) != noErr) {
        ExtAudioFileDispose(file);
        if (wrapped) AudioFileClose(wrapped);
        return NULL;
    }
    size = sizeof(frames);
    ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileLengthFrames, &size, &frames);

    d = (audio_mf_decoder*) malloc(sizeof(audio_mf_decoder));
    if (!d) {
        ExtAudioFileDispose(file);
        if (wrapped) AudioFileClose(wrapped);
        return NULL;
    }
    d->kind = 0;
    d->file = file;
    d->wrapped = wrapped;
    d->rate = (int) source.mSampleRate;
    d->channels = (int) source.mChannelsPerFrame;
    d->sample_bytes = l_float ? 4 : 2;
    d->declared = audio_wav_declared_frames(path);
    d->cursor = 0;
    *l_rate = d->rate;
    *l_channels = d->channels;
    *l_duration = (LONGLONG) ((double) frames / source.mSampleRate * 1.0e7);
    return d;
}

/* 1 with `*l_got' bytes, 0 at the end of the file, -1 on an error. */
static int audio_mf_read(void* l_handle, unsigned char* l_out, int l_cap, int* l_got) {
    audio_mf_decoder* d = (audio_mf_decoder*) l_handle;
    UInt32 frames;
    AudioBufferList list;

    if (audio_mp3_is_handle(l_handle)) return audio_mp3_read(l_handle, l_out, l_cap, l_got);
    frames = (UInt32) (l_cap / (d->channels * d->sample_bytes));
    *l_got = 0;
    list.mNumberBuffers = 1;
    list.mBuffers[0].mNumberChannels = (UInt32) d->channels;
    list.mBuffers[0].mDataByteSize = frames * (UInt32) d->channels * (UInt32) d->sample_bytes;
    list.mBuffers[0].mData = l_out;
    if (ExtAudioFileRead(d->file, &frames, &list) != noErr) return -1;
    if (frames == 0) return (d->declared > 0 && d->cursor < d->declared) ? -1 : 0;   /* a cut WAV is an error */
    d->cursor += frames;
    *l_got = (int) frames * d->channels * d->sample_bytes;
    return 1;
}

static int audio_mf_seek(void* l_handle, LONGLONG l_at) {
    audio_mf_decoder* d = (audio_mf_decoder*) l_handle;
    SInt64 frame;
    if (audio_mp3_is_handle(l_handle)) return audio_mp3_seek(l_handle, (long long) l_at);
    /* to the nearest frame: `l_at' is in 100-nanosecond units, already cut down, so frame 1 at
       44.1 kHz arrives as 226 (226.76), and truncating it gave frame 0 */
    frame = (SInt64) llround((double) l_at / 1.0e7 * d->rate);
    if (ExtAudioFileSeek(d->file, frame) != noErr) return 0;
    d->cursor = frame;
    return 1;
}

static LONGLONG audio_mf_position(void* l_handle) {
    audio_mf_decoder* d = (audio_mf_decoder*) l_handle;
    SInt64 frame = 0;
    if (audio_mp3_is_handle(l_handle)) return (LONGLONG) audio_mp3_position(l_handle);
    if (ExtAudioFileTell(d->file, &frame) != noErr) return 0;
    return (LONGLONG) ((double) frame / d->rate * 1.0e7);
}

static void audio_mf_close(void* l_handle) {
    audio_mf_decoder* d = (audio_mf_decoder*) l_handle;
    if (audio_mp3_is_handle(l_handle)) {
        audio_mp3_close(l_handle);
        return;
    }
    ExtAudioFileDispose(d->file);
    if (d->wrapped) AudioFileClose(d->wrapped);   /* a wrapped AudioFile is ours to close, after the dispose */
    free(d);
}

#endif /* AUDIO_MF_MAC_H */
