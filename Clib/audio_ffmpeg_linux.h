/*
 * audio_ffmpeg_linux.h - every format dr_wav and dr_mp3 do not open, on Linux,
 * through the FFmpeg libraries (libavformat, libavcodec, libavutil).
 *
 * This is what gives Linux the sound of MP4, M4A, MOV, MKV, WebM, FLAC, Ogg,
 * WMA and the rest, as Media Foundation does on Windows and AVFoundation on
 * macOS. WAV stays with dr_wav and MP3 with dr_mp3 (audio_mp3_dr.h, the same
 * code on every platform); a file FFmpeg finds to be MP3 is handed back to
 * dr_mp3 for that reason.
 *
 * Samples come out interleaved at the file's own rate and channels, as 16-bit
 * integers or 32-bit floats. The conversion from FFmpeg's sample formats is
 * done here, sample by sample, so no resampler is involved. Times are in
 * 100-nanosecond units from the file's start time, the same zero simple_video
 * measures video pictures from, so sound and pictures of one file line up.
 * A seek is exact to the frame: it goes back to a key packet at least 0.2
 * seconds before the target (decoders such as AAC need what came before) and
 * drops what precedes the target. FFmpeg applies an MP4 edit list's start
 * (AAC's encoder delay) but hands out the padding of the last packet, so the
 * sound is cut where the edit ends (audio_mp4_edit.h), as on Windows.
 *
 * Every handle starts with `kind' = AUDIO_FF_KIND, so a dispatcher can tell it
 * from a dr_wav or dr_mp3 handle. No mutable statics.
 *
 * Copyright (c) 2026 Larry Rix - MIT License
 */

#ifndef AUDIO_FFMPEG_LINUX_H
#define AUDIO_FFMPEG_LINUX_H

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include "audio_mp4_edit.h"

#define AUDIO_FF_KIND 0x46464D50

typedef struct {
    int kind;                    /* AUDIO_FF_KIND, first so a dispatcher can read it */
    AVFormatContext* format;
    AVCodecContext* codec;
    AVPacket* packet;
    AVFrame* frame;
    int stream;
    int rate;
    int channels;
    int is_float;                /* 32-bit float samples, else 16-bit integer */
    int frame_bytes;             /* bytes of one frame (all channels) as handed out */
    double start;                /* seconds: the file's start time, time 0 of what is handed out */
    long long cursor;            /* number of the next frame handed out, counted from time 0 */
    long long target;            /* while `seeking': the frame wanted next */
    long long end_frames;        /* the frame an MP4 edit ends at, 0 when the sound runs to the end */
    long long next_first;        /* where the next decoded frame starts when it carries no time */
    int seeking;
    int draining;                /* the file is read; the decoder gives what it still holds */
    int at_end;
    unsigned char* pending;      /* converted bytes not yet handed out */
    int pending_count;
    int pending_at;
    int pending_cap;
} audio_ff_decoder;

static int audio_ff_is_handle(void* l_handle) {
    return l_handle && *(int*) l_handle == AUDIO_FF_KIND;
}

static void audio_ff_close(void* l_handle) {
    audio_ff_decoder* l_d = (audio_ff_decoder*) l_handle;
    if (!l_d) return;
    if (l_d->codec) avcodec_free_context(&l_d->codec);
    if (l_d->format) avformat_close_input(&l_d->format);
    if (l_d->packet) av_packet_free(&l_d->packet);
    if (l_d->frame) av_frame_free(&l_d->frame);
    free(l_d->pending);
    free(l_d);
}

/* Open the first audio stream of the file at `l_path' (UTF-8). A handle, or NULL.
   `*l_is_mp3' is 1 when the stream is MP3, which this decoder leaves to dr_mp3. */
static void* audio_ff_open(const char* l_path, int* l_rate, int* l_channels, long long* l_duration, int l_float, int* l_is_mp3) {
    audio_ff_decoder* l_d;
    AVStream* l_s;
    const AVCodec* l_decoder;
    double l_seconds = 0.0;
    *l_is_mp3 = 0;
    l_d = (audio_ff_decoder*) calloc(1, sizeof(audio_ff_decoder));
    if (!l_d) return NULL;
    l_d->kind = AUDIO_FF_KIND;
    av_log_set_level(AV_LOG_QUIET);
    if (avformat_open_input(&l_d->format, l_path, NULL, NULL) < 0) { free(l_d); return NULL; }
    if (avformat_find_stream_info(l_d->format, NULL) < 0) { audio_ff_close(l_d); return NULL; }
    l_d->stream = av_find_best_stream(l_d->format, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);
    if (l_d->stream < 0) { audio_ff_close(l_d); return NULL; }
    l_s = l_d->format->streams[l_d->stream];
    if (l_s->codecpar->codec_id == AV_CODEC_ID_MP3) { *l_is_mp3 = 1; audio_ff_close(l_d); return NULL; }
    l_decoder = avcodec_find_decoder(l_s->codecpar->codec_id);
    if (!l_decoder) { audio_ff_close(l_d); return NULL; }
    l_d->codec = avcodec_alloc_context3(l_decoder);
    if (!l_d->codec || avcodec_parameters_to_context(l_d->codec, l_s->codecpar) < 0) { audio_ff_close(l_d); return NULL; }
    l_d->codec->pkt_timebase = l_s->time_base;
    if (avcodec_open2(l_d->codec, l_decoder, NULL) < 0) { audio_ff_close(l_d); return NULL; }
    l_d->rate = l_d->codec->sample_rate;
    l_d->channels = l_d->codec->ch_layout.nb_channels;
    if (l_d->rate <= 0 || l_d->channels <= 0) { audio_ff_close(l_d); return NULL; }
    l_d->packet = av_packet_alloc();
    l_d->frame = av_frame_alloc();
    if (!l_d->packet || !l_d->frame) { audio_ff_close(l_d); return NULL; }
    l_d->is_float = l_float ? 1 : 0;
    l_d->frame_bytes = l_d->channels * (l_d->is_float ? 4 : 2);
    l_d->start = (l_d->format->start_time != AV_NOPTS_VALUE) ? (double) l_d->format->start_time / AV_TIME_BASE : 0.0;
    l_d->seeking = 1;            /* the first samples set the position: a stream may start after time 0 */
    l_d->target = 0;
    if (l_s->duration != AV_NOPTS_VALUE && l_s->duration > 0) {
        l_seconds = (double) l_s->duration * av_q2d(l_s->time_base);
        if (l_s->start_time != AV_NOPTS_VALUE) l_seconds += (double) l_s->start_time * av_q2d(l_s->time_base) - l_d->start;
    } else if (l_d->format->duration != AV_NOPTS_VALUE) {
        l_seconds = (double) l_d->format->duration / AV_TIME_BASE;
    }
    {
        double l_lead = 0.0, l_media = 0.0, l_length = 0.0;
        if (audio_mp4_edit((const wchar_t*) l_path, &l_lead, &l_media, &l_length) && l_length > 0.0) {
            l_d->end_frames = llround(l_lead * l_d->rate) + llround(l_length * l_d->rate);
            l_seconds = (double) l_d->end_frames / l_d->rate;
        }
    }
    *l_rate = l_d->rate;
    *l_channels = l_d->channels;
    *l_duration = (long long) llround(l_seconds * 1.0e7);
    return l_d;
}

/* Sample `l_i' of channel `l_c' in `l_f', as a value with full scale at 1. */
static double audio_ff_sample(const AVFrame* l_f, int l_i, int l_c, int l_channels) {
    int l_format = l_f->format;
    int l_planar = av_sample_fmt_is_planar((enum AVSampleFormat) l_format);
    const uint8_t* l_p = l_planar ? l_f->extended_data[l_c] : l_f->extended_data[0];
    int l_at = l_planar ? l_i : l_i * l_channels + l_c;
    switch (av_get_packed_sample_fmt((enum AVSampleFormat) l_format)) {
    case AV_SAMPLE_FMT_U8:  return ((int) ((const uint8_t*) l_p)[l_at] - 128) / 128.0;
    case AV_SAMPLE_FMT_S16: return ((const int16_t*) l_p)[l_at] / 32768.0;
    case AV_SAMPLE_FMT_S32: return ((const int32_t*) l_p)[l_at] / 2147483648.0;
    case AV_SAMPLE_FMT_S64: return (double) ((const int64_t*) l_p)[l_at] / 9223372036854775808.0;
    case AV_SAMPLE_FMT_FLT: return ((const float*) l_p)[l_at];
    case AV_SAMPLE_FMT_DBL: return ((const double*) l_p)[l_at];
    default: return 0.0;
    }
}

/* Convert the frame's samples `l_from' up to `l_to' into `pending'. 0 when out of memory. */
static int audio_ff_take_frame(audio_ff_decoder* l_d, const AVFrame* l_f, int l_from, int l_to) {
    int l_count = l_to - l_from;
    int l_need, l_i, l_c;
    unsigned char* l_out;
    if (l_count <= 0) return 1;
    l_need = l_d->pending_count + l_count * l_d->frame_bytes;
    if (l_need > l_d->pending_cap) {
        unsigned char* l_more = (unsigned char*) realloc(l_d->pending, (size_t) l_need);
        if (!l_more) return 0;
        l_d->pending = l_more;
        l_d->pending_cap = l_need;
    }
    l_out = l_d->pending + l_d->pending_count;
    for (l_i = 0; l_i < l_count; l_i++) {
        for (l_c = 0; l_c < l_d->channels; l_c++) {
            double l_v = audio_ff_sample(l_f, l_from + l_i, l_c, l_d->channels);
            if (l_d->is_float) {
                float l_x = (float) l_v;
                memcpy(l_out, &l_x, 4);
                l_out += 4;
            } else {
                double l_s = floor(l_v * 32768.0 + 0.5);
                int16_t l_x = (int16_t) (l_s > 32767.0 ? 32767.0 : (l_s < -32768.0 ? -32768.0 : l_s));
                memcpy(l_out, &l_x, 2);
                l_out += 2;
            }
        }
    }
    l_d->pending_count = l_need;
    return 1;
}

/* Decode until `pending' holds samples. 1 when it does, 0 at the end, -1 on an error. */
static int audio_ff_fill(audio_ff_decoder* l_d) {
    AVStream* l_s = l_d->format->streams[l_d->stream];
    for (;;) {
        int l_r = avcodec_receive_frame(l_d->codec, l_d->frame);
        if (l_r == 0) {
            int l_ok = 1, l_ended = 0;
            long long l_count = l_d->frame->nb_samples;
            long long l_pts = l_d->frame->best_effort_timestamp;
            long long l_first = l_d->seeking ? l_d->target : l_d->next_first;
            long long l_low = l_d->seeking ? l_d->target : 0;
            long long l_from, l_to = l_count;
            if (l_pts != AV_NOPTS_VALUE)
                l_first = llround(((double) l_pts * av_q2d(l_s->time_base) - l_d->start) * l_d->rate);
            l_d->next_first = l_first + l_count;
            l_from = l_low > l_first ? l_low - l_first : 0;
            if (l_d->end_frames > 0 && l_d->end_frames - l_first < l_to) l_to = l_d->end_frames - l_first;
            if (l_d->end_frames > 0 && l_first + l_count >= l_d->end_frames) l_ended = 1;   /* the edit is over */
            if (l_from < l_to) {
                if (l_d->seeking) {
                    l_d->cursor = l_first + l_from;
                    l_d->seeking = 0;
                }
                l_ok = audio_ff_take_frame(l_d, l_d->frame, (int) l_from, (int) l_to);
            }
            av_frame_unref(l_d->frame);
            if (!l_ok) return -1;
            if (l_ended) l_d->draining = 2;
            if (l_d->pending_count > l_d->pending_at) return 1;
            if (l_ended) return 0;
            continue;
        }
        if (l_r == AVERROR_EOF || l_d->draining == 2) return 0;
        if (l_r != AVERROR(EAGAIN)) return -1;
        if (l_d->draining) return 0;
        l_r = av_read_frame(l_d->format, l_d->packet);
        if (l_r < 0) {
            avcodec_send_packet(l_d->codec, NULL);
            l_d->draining = 1;
            continue;
        }
        if (l_d->packet->stream_index == l_d->stream) {
            l_r = avcodec_send_packet(l_d->codec, l_d->packet);
            av_packet_unref(l_d->packet);
            if (l_r < 0 && l_r != AVERROR(EAGAIN) && l_r != AVERROR_INVALIDDATA) return -1;
        } else {
            av_packet_unref(l_d->packet);
        }
    }
}

/* Decoded bytes into `l_out' (room for `l_cap' bytes). 1 with `*l_got' bytes, 0 at the end, -1 on an error. */
static int audio_ff_read(void* l_handle, unsigned char* l_out, int l_cap, int* l_got) {
    audio_ff_decoder* l_d = (audio_ff_decoder*) l_handle;
    int l_n, l_r;
    *l_got = 0;
    if (!l_d || !l_out || l_cap < l_d->frame_bytes) return -1;
    l_cap -= l_cap % l_d->frame_bytes;
    if (l_d->pending_count <= l_d->pending_at) {
        l_d->pending_count = 0;
        l_d->pending_at = 0;
        if (l_d->at_end) return 0;
        l_r = audio_ff_fill(l_d);
        if (l_r <= 0) {
            if (l_r == 0) l_d->at_end = 1;
            return l_r;
        }
    }
    l_n = l_d->pending_count - l_d->pending_at;
    if (l_n > l_cap) l_n = l_cap;
    memcpy(l_out, l_d->pending + l_d->pending_at, (size_t) l_n);
    l_d->pending_at += l_n;
    l_d->cursor += l_n / l_d->frame_bytes;
    *l_got = l_n;
    return 1;
}

/* Move to `l_at' (100-nanosecond units from time 0). 1 when the file moved. */
static int audio_ff_seek(void* l_handle, long long l_at) {
    audio_ff_decoder* l_d = (audio_ff_decoder*) l_handle;
    AVStream* l_s;
    long long l_target, l_ts;
    double l_back;
    if (!l_d) return 0;
    l_s = l_d->format->streams[l_d->stream];
    l_target = llround((double) l_at / 1.0e7 * l_d->rate);
    if (l_target < 0) l_target = 0;
    l_back = (double) l_target / l_d->rate + l_d->start - 0.2;
    l_ts = (long long) floor(l_back / av_q2d(l_s->time_base));
    if (avformat_seek_file(l_d->format, l_d->stream, INT64_MIN, l_ts, l_ts, 0) < 0
        && avformat_seek_file(l_d->format, l_d->stream, INT64_MIN, INT64_MIN, INT64_MIN, 0) < 0) return 0;
    avcodec_flush_buffers(l_d->codec);
    l_d->pending_count = 0;
    l_d->pending_at = 0;
    l_d->draining = 0;
    l_d->at_end = 0;
    l_d->seeking = 1;
    l_d->target = l_target;
    l_d->cursor = l_target;
    l_d->next_first = l_target;
    return 1;
}

static long long audio_ff_position(void* l_handle) {
    audio_ff_decoder* l_d = (audio_ff_decoder*) l_handle;
    return l_d ? (long long) llround((double) l_d->cursor / l_d->rate * 1.0e7) : 0;
}

#endif /* AUDIO_FFMPEG_LINUX_H */
