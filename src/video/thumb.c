/* thumb.c - see thumb.h. */
#include "thumb.h"

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>

int tv_thumb_load(const char *path, int width, int height, uint8_t *rgba)
{
    AVFormatContext *fmt = NULL;
    AVCodecContext *dec = NULL;
    AVFrame *frame = NULL;
    AVPacket *pkt = NULL;
    struct SwsContext *sws = NULL;
    int result = -1;

    /* A thumbnail needs one picture, not a long probe of the file. */
    AVDictionary *opts = NULL;
    av_dict_set_int(&opts, "probesize", 256 * 1024, 0);
    av_dict_set_int(&opts, "analyzeduration", 500000, 0);
    int open_rc = avformat_open_input(&fmt, path, NULL, &opts);
    av_dict_free(&opts);
    if (open_rc < 0) {
        return -1;
    }
    if (avformat_find_stream_info(fmt, NULL) < 0) {
        goto done;
    }
    int stream = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    if (stream < 0) {
        goto done;
    }
    const AVCodecParameters *par = fmt->streams[stream]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(par->codec_id);
    if (!codec || par->width <= 0 || par->height <= 0 || par->width > 4096 || par->height > 4096) {
        goto done;
    }
    dec = avcodec_alloc_context3(codec);
    frame = av_frame_alloc();
    pkt = av_packet_alloc();
    if (!dec || !frame || !pkt || avcodec_parameters_to_context(dec, par) < 0 || avcodec_open2(dec, codec, NULL) < 0) {
        goto done;
    }
    /* Read until the decoder gives a picture; give up after 64 packets. */
    int got = 0;
    for (int i = 0; i < 64 && !got; i++) {
        if (av_read_frame(fmt, pkt) < 0) {
            avcodec_send_packet(dec, NULL); /* end of file: flush */
            got = avcodec_receive_frame(dec, frame) == 0;
            break;
        }
        if (pkt->stream_index == stream && avcodec_send_packet(dec, pkt) >= 0) {
            got = avcodec_receive_frame(dec, frame) == 0;
        }
        av_packet_unref(pkt);
    }
    if (!got || frame->width <= 0 || frame->height <= 0) {
        goto done;
    }
    sws = sws_getContext(frame->width, frame->height, frame->format, width, height, AV_PIX_FMT_RGBA, SWS_BILINEAR, NULL,
                         NULL, NULL);
    if (!sws) {
        goto done;
    }
    /* swscale assumes limited range and BT.601 unless told otherwise. */
    const AVPixFmtDescriptor *desc = av_pix_fmt_desc_get((enum AVPixelFormat)frame->format);
    if (desc && !(desc->flags & AV_PIX_FMT_FLAG_RGB)) {
        int full = frame->color_range == AVCOL_RANGE_JPEG || frame->format == AV_PIX_FMT_YUVJ420P ||
                   frame->format == AV_PIX_FMT_YUVJ422P || frame->format == AV_PIX_FMT_YUVJ444P ||
                   frame->format == AV_PIX_FMT_YUVJ440P || frame->format == AV_PIX_FMT_YUVJ411P;
        int bt709 = frame->colorspace == AVCOL_SPC_BT709 ||
                    (frame->colorspace == AVCOL_SPC_UNSPECIFIED && frame->height >= 720);
        const int *coeffs = sws_getCoefficients(bt709 ? SWS_CS_ITU709 : SWS_CS_ITU601);
        sws_setColorspaceDetails(sws, coeffs, full, coeffs, 1, 0, 1 << 16, 1 << 16);
    }
    uint8_t *dst[4] = {rgba, NULL, NULL, NULL};
    int dst_stride[4] = {width * 4, 0, 0, 0};
    sws_scale(sws, (const uint8_t *const *)frame->data, frame->linesize, 0, frame->height, dst, dst_stride);
    result = 0;

done:
    sws_freeContext(sws);
    av_packet_free(&pkt);
    av_frame_free(&frame);
    avcodec_free_context(&dec);
    avformat_close_input(&fmt);
    return result;
}
