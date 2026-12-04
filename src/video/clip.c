/* clip.c - see clip.h. */
#include "clip.h"

#include "../core/dxv.h"
#include "../core/hap.h"
#include "camera.h"

#include <libavcodec/avcodec.h>
#include <libavdevice/avdevice.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Frames kept decoded ahead of the playhead. 4 frames at 30 fps = 133 ms of
 * slack for a slow SD read; each costs one frame of RAM (<= 1.4 MB at 720p). */
#define QUEUE_LEN 4
#define POOL_LEN (QUEUE_LEN + 2) /* + the frame on screen + the one being decoded */

struct tv_clip {
    tv_clip_info info;

    AVFormatContext *fmt;
    AVCodecContext *dec; /* NULL on the GPU path */
    int dxv;             /* GPU path: the packets are DXV 3 frames, not HAP */
    struct SwsContext *sws;
    AVFrame *av_frame;
    AVFrame *sws_frame;
    AVPacket *pkt;
    int stream;
    double time_base;
    double frame_dur;

    pthread_t thread;
    int thread_started;
    pthread_mutex_t lock;
    pthread_cond_t space; /* signalled when the queue has room */

    /* All below guarded by lock. */
    int quit;
    tv_frame pool[POOL_LEN];
    size_t pool_cap[POOL_LEN];
    int in_use[POOL_LEN]; /* 1 = queued, on screen or being written */
    int queue[QUEUE_LEN]; /* pool indices, oldest first */
    int queue_n;
    int current; /* pool index of the frame last returned, -1 if none */
    long decoded, dropped;
    char err[128];
};

/* What emit_hap() and emit_yuv() report about one frame. */
#define EMIT_STOP (-1) /* the clip is closing or memory ran out: end the thread */
#define EMIT_SKIPPED 0 /* frame dropped, playback goes on */
#define EMIT_QUEUED 1  /* frame is in the queue */

static void set_err(tv_clip *c, const char *msg)
{
    pthread_mutex_lock(&c->lock);
    snprintf(c->err, sizeof c->err, "%s", msg);
    pthread_mutex_unlock(&c->lock);
}

/* Sets the message only if nothing more specific is there already. */
static void set_err_default(tv_clip *c, const char *msg)
{
    pthread_mutex_lock(&c->lock);
    if (!c->err[0]) {
        snprintf(c->err, sizeof c->err, "%s", msg);
    }
    pthread_mutex_unlock(&c->lock);
}

/* Time of a frame within the current pass, in seconds. The first real timestamp
 * of the file is time zero (it may be negative or large). A frame without any
 * timestamp follows the end of the previous one. */
static double frame_time(int64_t ts, double time_base, int *have_first, double *first_pts, double last_end)
{
    if (ts == AV_NOPTS_VALUE) {
        return last_end;
    }
    double pts = (double)ts * time_base;
    if (!*have_first) {
        *first_pts = pts;
        *have_first = 1;
    }
    return pts - *first_pts;
}

/* Takes a free pool slot (never fails: POOL_LEN covers the worst case) and
 * makes sure it can hold `size` bytes. Called by the decode thread only. */
static int take_slot(tv_clip *c, size_t size)
{
    int idx = -1;
    pthread_mutex_lock(&c->lock);
    for (int i = 0; i < POOL_LEN; i++) {
        if (!c->in_use[i]) {
            idx = i;
            c->in_use[i] = 1;
            break;
        }
    }
    pthread_mutex_unlock(&c->lock);
    if (idx < 0) {
        return -1;
    }
    if (c->pool_cap[idx] < size) {
        uint8_t *p = realloc(c->pool[idx].data, size);
        if (!p) {
            pthread_mutex_lock(&c->lock);
            c->in_use[idx] = 0;
            pthread_mutex_unlock(&c->lock);
            return -1;
        }
        c->pool[idx].data = p;
        c->pool_cap[idx] = size;
    }
    return idx;
}

/* Queues a finished frame; blocks while the queue is full. Returns 0, or -1
 * if the clip is closing. */
static int push_frame(tv_clip *c, int idx)
{
    pthread_mutex_lock(&c->lock);
    if (c->info.live && c->queue_n == QUEUE_LEN) {
        /* A camera does not wait: the oldest waiting picture makes room. */
        c->in_use[c->queue[0]] = 0;
        c->dropped++;
        memmove(c->queue, c->queue + 1, (size_t)(QUEUE_LEN - 1) * sizeof c->queue[0]);
        c->queue_n--;
    }
    while (c->queue_n == QUEUE_LEN && !c->quit) {
        pthread_cond_wait(&c->space, &c->lock);
    }
    if (c->quit) {
        c->in_use[idx] = 0;
        pthread_mutex_unlock(&c->lock);
        return -1;
    }
    c->queue[c->queue_n++] = idx;
    c->decoded++;
    pthread_mutex_unlock(&c->lock);
    return 0;
}

static void release_slot(tv_clip *c, int idx)
{
    pthread_mutex_lock(&c->lock);
    c->in_use[idx] = 0;
    pthread_mutex_unlock(&c->lock);
}

/* HAP path: unwrap the packet straight into a pool slot. Returns an EMIT_ value. */
static int emit_hap(tv_clip *c, const AVPacket *pkt, double time)
{
    int w = c->info.width, h = c->info.height;
    size_t cap = tv_hap_texture_size(TV_HAP_TEX_DXT5, w, h); /* largest variant */
    int idx = take_slot(c, cap);
    if (idx < 0) {
        return EMIT_STOP;
    }
    tv_frame *f = &c->pool[idx];
    tv_hap_tex tex;
    size_t len;
    int rc = tv_hap_unpack(pkt->data, (size_t)pkt->size, f->data, cap, &tex, &len);
    if (rc != TV_HAP_OK || len != tv_hap_texture_size(tex, w, h)) {
        release_slot(c, idx);
        set_err(c, rc == TV_HAP_ERR_UNSUPPORTED ? "HAP variant not supported (use Hap, Hap Alpha or Hap Q)"
                                                : "corrupt HAP frame");
        return EMIT_SKIPPED; /* skip this frame, keep playing */
    }
    f->fmt = tex == TV_HAP_TEX_DXT1 ? TV_FRAME_DXT1 : tex == TV_HAP_TEX_DXT5 ? TV_FRAME_DXT5 : TV_FRAME_YCOCG_DXT5;
    f->width = w;
    f->height = h;
    f->size = len;
    f->time = time;
    return push_frame(c, idx) < 0 ? EMIT_STOP : EMIT_QUEUED;
}

/* DXV 3 path: the same for a DXV frame. Returns an EMIT_ value. */
static int emit_dxv(tv_clip *c, const AVPacket *pkt, double time)
{
    int w = c->info.width, h = c->info.height;
    size_t cap = tv_dxv_texture_size(TV_DXV_TEX_DXT5, w, h); /* the larger variant */
    int idx = take_slot(c, cap);
    if (idx < 0) {
        return EMIT_STOP;
    }
    tv_frame *f = &c->pool[idx];
    tv_dxv_tex tex;
    size_t len;
    int rc = tv_dxv_unpack(pkt->data, (size_t)pkt->size, w, h, f->data, cap, &tex, &len);
    if (rc != TV_DXV_OK) {
        release_slot(c, idx);
        set_err(c, rc == TV_DXV_ERR_UNSUPPORTED ? "DXV variant changes inside the file (frame skipped)"
                                                : "corrupt DXV frame");
        return EMIT_SKIPPED;
    }
    f->fmt = tex == TV_DXV_TEX_DXT1 ? TV_FRAME_DXT1 : TV_FRAME_DXT5_PREMUL;
    f->width = w;
    f->height = h;
    f->size = len;
    f->time = time;
    return push_frame(c, idx) < 0 ? EMIT_STOP : EMIT_QUEUED;
}

static void copy_plane(uint8_t *dst, const uint8_t *src, int stride, int w, int h)
{
    for (int y = 0; y < h; y++) {
        memcpy(dst + (size_t)y * (size_t)w, src + (ptrdiff_t)y * stride, (size_t)w);
    }
}

/* Software path: copy (or convert) a decoded AVFrame into a pool slot as
 * tightly packed YUV 4:2:0. Returns an EMIT_ value. */
static int emit_yuv(tv_clip *c, AVFrame *fr, double time)
{
    int w = fr->width, h = fr->height;
    /* A stream may change its frame size mid-file. Buffers and textures are
     * sized for the size announced by the container, so such frames are
     * skipped rather than trusted. */
    if (w != c->info.width || h != c->info.height) {
        set_err(c, "frame size changes inside the file (frame skipped)");
        return EMIT_SKIPPED;
    }
    int cw = (w + 1) / 2, ch = (h + 1) / 2;
    size_t size = (size_t)w * (size_t)h + 2 * (size_t)cw * (size_t)ch;
    int idx = take_slot(c, size);
    if (idx < 0) {
        return EMIT_STOP;
    }
    tv_frame *f = &c->pool[idx];

    AVFrame *src = fr;
    int converted = 0;
    if (fr->format != AV_PIX_FMT_YUV420P && fr->format != AV_PIX_FMT_YUVJ420P) {
        /* Uncommon layouts (4:2:2, 4:4:4, 10-bit, RGB) are converted on the CPU.
         * This is slow; the converter script produces formats that avoid it. */
        c->sws = sws_getCachedContext(c->sws, w, h, fr->format, w, h, AV_PIX_FMT_YUV420P, SWS_FAST_BILINEAR, NULL, NULL,
                                      NULL);
        if (!c->sws) {
            release_slot(c, idx);
            set_err(c, "cannot convert pixel format");
            return EMIT_SKIPPED;
        }
        if (!c->sws_frame->data[0]) {
            c->sws_frame->format = AV_PIX_FMT_YUV420P;
            c->sws_frame->width = w;
            c->sws_frame->height = h;
            if (av_frame_get_buffer(c->sws_frame, 0) < 0) {
                release_slot(c, idx);
                return EMIT_STOP;
            }
        }
        sws_scale(c->sws, (const uint8_t *const *)fr->data, fr->linesize, 0, h, c->sws_frame->data,
                  c->sws_frame->linesize);
        src = c->sws_frame;
        converted = 1;
    }
    copy_plane(f->data, src->data[0], src->linesize[0], w, h);
    copy_plane(f->data + (size_t)w * (size_t)h, src->data[1], src->linesize[1], cw, ch);
    copy_plane(f->data + (size_t)w * (size_t)h + (size_t)cw * (size_t)ch, src->data[2], src->linesize[2], cw, ch);

    f->fmt = TV_FRAME_YUV420;
    f->width = w;
    f->height = h;
    f->size = size;
    f->full_range = fr->color_range == AVCOL_RANGE_JPEG || fr->format == AV_PIX_FMT_YUVJ420P;
    /* Untagged files: assume BT.709 from 720 lines up, BT.601 below (the usual rule). */
    f->bt709 = fr->colorspace == AVCOL_SPC_BT709 ||
               (fr->colorspace != AVCOL_SPC_BT470BG && fr->colorspace != AVCOL_SPC_SMPTE170M && h >= 720);
    if (converted) {
        /* The tags describe the source, not the converted picture: swscale turns
         * the full-range "J" formats into limited range and RGB into BT.601. */
        if (fr->format == AV_PIX_FMT_YUVJ422P || fr->format == AV_PIX_FMT_YUVJ444P ||
            fr->format == AV_PIX_FMT_YUVJ440P || fr->format == AV_PIX_FMT_YUVJ411P) {
            f->full_range = 0;
        }
        /* RGB and grey sources come out as limited-range BT.601 whatever their
         * tags say (most carry none). */
        const AVPixFmtDescriptor *d = av_pix_fmt_desc_get(fr->format);
        if (fr->colorspace == AVCOL_SPC_RGB || (d && ((d->flags & AV_PIX_FMT_FLAG_RGB) || d->nb_components < 3))) {
            f->bt709 = 0;
            f->full_range = 0;
        }
    }
    f->time = time;
    if (c->info.live) {
        /* A camera often delivers one damaged frame right after it starts. That
         * frame is skipped; a good one after it means the camera is fine, so the
         * message goes away. (For a file it stays: the damage is in the file.) */
        set_err(c, "");
    }
    return push_frame(c, idx) < 0 ? EMIT_STOP : EMIT_QUEUED;
}

static void *decode_thread(void *arg)
{
    tv_clip *c = arg;
    double loop_base = 0.0; /* time offset of the current loop pass */
    double first_pts = 0.0;
    int have_first = 0;    /* first_pts is valid */
    double last_end = 0.0; /* end time of the last frame within this pass */
    int frames_this_pass = 0;

    for (;;) {
        pthread_mutex_lock(&c->lock);
        int quit = c->quit;
        pthread_mutex_unlock(&c->lock);
        if (quit) {
            break;
        }

        int rc = av_read_frame(c->fmt, c->pkt);
        if (rc < 0 && c->info.live) {
            /* The camera was unplugged or stopped delivering: nothing to loop
             * back to. Keep the last picture and wait to be closed. */
            set_err(c, "camera not responding (unplugged?)");
            pthread_mutex_lock(&c->lock);
            while (!c->quit) {
                pthread_cond_wait(&c->space, &c->lock);
            }
            pthread_mutex_unlock(&c->lock);
            break;
        }
        if (rc < 0) {
            /* End of file (or read error): loop. Flush the decoder first. */
            if (c->dec) {
                avcodec_send_packet(c->dec, NULL);
                while (avcodec_receive_frame(c->dec, c->av_frame) == 0) {
                    double pts =
                        frame_time(c->av_frame->best_effort_timestamp, c->time_base, &have_first, &first_pts, last_end);
                    last_end = pts + c->frame_dur;
                    int r = emit_yuv(c, c->av_frame, loop_base + pts);
                    if (r == EMIT_STOP) {
                        return NULL;
                    }
                    if (r == EMIT_QUEUED) {
                        frames_this_pass++;
                    }
                }
                avcodec_flush_buffers(c->dec);
            }
            if (frames_this_pass == 0) {
                set_err_default(c, "no decodable frames");
                /* Do not spin on a broken file. */
                pthread_mutex_lock(&c->lock);
                while (!c->quit) {
                    pthread_cond_wait(&c->space, &c->lock);
                }
                pthread_mutex_unlock(&c->lock);
                break;
            }
            loop_base += last_end;
            last_end = 0.0;
            frames_this_pass = 0;
            av_seek_frame(c->fmt, c->stream, 0, AVSEEK_FLAG_BACKWARD);
            continue;
        }
        if (c->pkt->stream_index != c->stream) {
            av_packet_unref(c->pkt);
            continue;
        }

        if (!c->dec) {
            int64_t ts = c->pkt->pts != AV_NOPTS_VALUE ? c->pkt->pts : c->pkt->dts;
            double pts = frame_time(ts, c->time_base, &have_first, &first_pts, last_end);
            last_end = pts + c->frame_dur;
            int r = c->dxv ? emit_dxv(c, c->pkt, loop_base + pts) : emit_hap(c, c->pkt, loop_base + pts);
            av_packet_unref(c->pkt);
            if (r == EMIT_STOP) {
                break;
            }
            if (r == EMIT_QUEUED) {
                frames_this_pass++;
            }
            continue;
        }

        rc = avcodec_send_packet(c->dec, c->pkt);
        av_packet_unref(c->pkt);
        if (rc < 0) {
            set_err(c, "decode error (frame skipped)");
            continue;
        }
        int stop = 0;
        while (avcodec_receive_frame(c->dec, c->av_frame) == 0) {
            double pts =
                frame_time(c->av_frame->best_effort_timestamp, c->time_base, &have_first, &first_pts, last_end);
            last_end = pts + c->frame_dur;
            int r = emit_yuv(c, c->av_frame, loop_base + pts);
            if (r == EMIT_STOP) {
                stop = 1;
                break;
            }
            if (r == EMIT_QUEUED) {
                frames_this_pass++;
            }
        }
        if (stop) {
            break;
        }
    }
    return NULL;
}

/* Looks at the first video packet and says whether the GPU path can take the
 * file: for HAP, whether the unpacker handles that variant (so an unsupported
 * file is refused at open instead of playing as an empty layer); for DXV,
 * whether it is DXV 3 in normal quality (anything else goes to the software
 * decoder). Rewinds the file afterwards. A HAP packet that cannot be read or
 * is too short is not a reason to refuse: the decode thread reports such files
 * itself. */
static int first_packet_ok(tv_clip *c, int dxv)
{
    AVPacket *pkt = av_packet_alloc();
    if (!pkt) {
        return !dxv;
    }
    int ok = !dxv;
    for (int i = 0; i < 64; i++) {
        if (av_read_frame(c->fmt, pkt) < 0) {
            break;
        }
        if (pkt->stream_index == c->stream) {
            if (dxv) {
                ok = tv_dxv_probe(pkt->data, (size_t)pkt->size) != TV_DXV_TEX_NONE;
            } else if (pkt->size >= 4) {
                uint8_t type = pkt->data[3];
                int tex = type & 0x0F;
                int second = type >> 4;
                ok = (tex == 0xB || tex == 0xE || tex == 0xF) && (second == 0xA || second == 0xB || second == 0xC);
            }
            av_packet_unref(pkt);
            break;
        }
        av_packet_unref(pkt);
    }
    av_packet_free(&pkt);
    /* If the rewind fails the thread would start at the second frame; the
     * normal loop-back seek has the same chance of failing, so just go on. */
    av_seek_frame(c->fmt, c->stream, 0, AVSEEK_FLAG_BACKWARD);
    return ok;
}

tv_clip *tv_clip_open(const char *path, char *err, size_t err_len)
{
    char averr[96];
    tv_clip *c = calloc(1, sizeof *c);
    if (!c) {
        snprintf(err, err_len, "out of memory");
        return NULL;
    }
    c->current = -1;
    pthread_mutex_init(&c->lock, NULL);
    pthread_cond_init(&c->space, NULL);

    int rc;
    if (tv_camera_is_device(path)) {
        /* Uncompressed 640x480 at 30 fps fits USB 2.0 and needs no decoder. A
         * camera that refuses it is opened with whatever it offers by default. */
        static int registered;
        if (!registered) {
            avdevice_register_all();
            registered = 1;
        }
        const AVInputFormat *v4l2 = av_find_input_format("v4l2");
        AVDictionary *opts = NULL;
        av_dict_set(&opts, "video_size", "640x480", 0);
        av_dict_set(&opts, "framerate", "30", 0);
        av_dict_set(&opts, "input_format", "yuyv422", 0);
        c->info.live = 1;
        rc = v4l2 ? avformat_open_input(&c->fmt, path, v4l2, &opts) : AVERROR_DEMUXER_NOT_FOUND;
        av_dict_free(&opts);
        if (rc < 0 && v4l2) {
            rc = avformat_open_input(&c->fmt, path, v4l2, NULL);
        }
    } else {
        rc = avformat_open_input(&c->fmt, path, NULL, NULL);
    }
    if (rc < 0) {
        av_strerror(rc, averr, sizeof averr);
        snprintf(err, err_len, "cannot open: %s", averr);
        goto fail;
    }
    if (avformat_find_stream_info(c->fmt, NULL) < 0) {
        snprintf(err, err_len, "cannot read stream info");
        goto fail;
    }
    c->stream = av_find_best_stream(c->fmt, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    if (c->stream < 0) {
        snprintf(err, err_len, "no video stream");
        goto fail;
    }
    AVStream *st = c->fmt->streams[c->stream];
    const AVCodecParameters *par = st->codecpar;
    c->time_base = av_q2d(st->time_base);
    AVRational fr = st->avg_frame_rate.num ? st->avg_frame_rate : st->r_frame_rate;
    c->info.fps = fr.num && fr.den ? av_q2d(fr) : 0.0;
    c->frame_dur = c->info.fps > 0 ? 1.0 / c->info.fps : 1.0 / 30.0;
    c->info.width = par->width;
    c->info.height = par->height;
    c->info.duration = c->fmt->duration > 0 ? (double)c->fmt->duration / AV_TIME_BASE : 0.0;
    snprintf(c->info.codec, sizeof c->info.codec, "%s", c->info.live ? "camera" : avcodec_get_name(par->codec_id));
    if (par->width <= 0 || par->height <= 0 || par->width > 4096 || par->height > 4096) {
        snprintf(err, err_len, "unsupported frame size %dx%d", par->width, par->height);
        goto fail;
    }
    /* Keep every other stream (audio, data) from being read into packets. */
    for (unsigned i = 0; i < c->fmt->nb_streams; i++) {
        if ((int)i != c->stream) {
            c->fmt->streams[i]->discard = AVDISCARD_ALL;
        }
    }

    /* TURVJ_DXV_CPU=1 sends DXV to the software decoder (for comparing the two paths). */
    const char *dxv_cpu = getenv("TURVJ_DXV_CPU");
    if (par->codec_id == AV_CODEC_ID_HAP) {
        if (!first_packet_ok(c, 0)) {
            snprintf(err, err_len, "HAP variant not supported (use Hap, Hap Alpha or Hap Q)");
            goto fail;
        }
        c->info.gpu_decoded = 1;
    } else if (par->codec_id == AV_CODEC_ID_DXV && !(dxv_cpu && dxv_cpu[0] == '1') && first_packet_ok(c, 1)) {
        c->info.gpu_decoded = 1;
        c->dxv = 1;
    } else {
        const AVCodec *codec = avcodec_find_decoder(par->codec_id);
        if (!codec) {
            snprintf(err, err_len, "no decoder for %s", c->info.codec);
            goto fail;
        }
        c->dec = avcodec_alloc_context3(codec);
        if (!c->dec || avcodec_parameters_to_context(c->dec, par) < 0) {
            snprintf(err, err_len, "cannot set up decoder");
            goto fail;
        }
        /* Two threads per clip: leaves cores for other layers and the renderer. */
        c->dec->thread_count = 2;
        c->dec->thread_type = FF_THREAD_FRAME | FF_THREAD_SLICE;
        rc = avcodec_open2(c->dec, codec, NULL);
        if (rc < 0) {
            av_strerror(rc, averr, sizeof averr);
            snprintf(err, err_len, "cannot open decoder: %s", averr);
            goto fail;
        }
    }
    c->pkt = av_packet_alloc();
    c->av_frame = av_frame_alloc();
    c->sws_frame = av_frame_alloc();
    if (!c->pkt || !c->av_frame || !c->sws_frame) {
        snprintf(err, err_len, "out of memory");
        goto fail;
    }
    if (pthread_create(&c->thread, NULL, decode_thread, c) != 0) {
        snprintf(err, err_len, "cannot start decode thread");
        goto fail;
    }
    c->thread_started = 1;
    if (err_len) {
        err[0] = 0;
    }
    return c;

fail:
    tv_clip_close(c);
    return NULL;
}

void tv_clip_close(tv_clip *c)
{
    if (!c) {
        return;
    }
    if (c->thread_started) {
        pthread_mutex_lock(&c->lock);
        c->quit = 1;
        pthread_cond_broadcast(&c->space);
        pthread_mutex_unlock(&c->lock);
        pthread_join(c->thread, NULL);
    }
    for (int i = 0; i < POOL_LEN; i++) {
        free(c->pool[i].data);
    }
    sws_freeContext(c->sws);
    av_frame_free(&c->av_frame);
    av_frame_free(&c->sws_frame);
    av_packet_free(&c->pkt);
    avcodec_free_context(&c->dec);
    avformat_close_input(&c->fmt);
    pthread_cond_destroy(&c->space);
    pthread_mutex_destroy(&c->lock);
    free(c);
}

const tv_clip_info *tv_clip_get_info(const tv_clip *c)
{
    return &c->info;
}

const tv_frame *tv_clip_frame(tv_clip *c, double t)
{
    int picked = -1;
    pthread_mutex_lock(&c->lock);
    /* Pop every queued frame that is already due; show the newest of them.
     * A camera's pictures are always due. */
    int n = 0;
    while (n < c->queue_n && (c->info.live || c->pool[c->queue[n]].time <= t)) {
        n++;
    }
    if (n > 0) {
        picked = c->queue[n - 1];
        for (int i = 0; i < n - 1; i++) {
            c->in_use[c->queue[i]] = 0;
            c->dropped++;
        }
        memmove(c->queue, c->queue + n, (size_t)(c->queue_n - n) * sizeof c->queue[0]);
        c->queue_n -= n;
        if (c->current >= 0) {
            c->in_use[c->current] = 0;
        }
        c->current = picked;
        pthread_cond_signal(&c->space);
    }
    pthread_mutex_unlock(&c->lock);
    return picked >= 0 ? &c->pool[picked] : NULL;
}

void tv_clip_stats(tv_clip *c, long *decoded, long *dropped, char *err, size_t err_len)
{
    pthread_mutex_lock(&c->lock);
    if (decoded) {
        *decoded = c->decoded;
    }
    if (dropped) {
        *dropped = c->dropped;
    }
    if (err && err_len) {
        snprintf(err, err_len, "%s", c->err);
    }
    pthread_mutex_unlock(&c->lock);
}
