/* Android Bink playback bridge. Included by avi.c so the existing Hiigara
 * FFmpeg-enabled movie target supplies the JNI entry point without changing
 * CMake/Sources.cmake or adding another separately linked library.
 *
 * FFmpeg demuxes/decodes Bink 1. Android presents ARGB frames using a View
 * and queues signed 16-bit PCM through AudioTrack on the SDL game thread.
 * No desktop OpenGL calls are made by this transport.
 */
#if defined(__ANDROID__) && defined(HW_ENABLE_MOVIES)
#include <limits.h>
#include <libavutil/channel_layout.h>
#include <libavutil/imgutils.h>
#include <libswresample/swresample.h>

typedef struct HiigaraBinkJNI {
    JNIEnv *env;
    jobject activity;
    jmethodID video;
    jmethodID begin;
    jmethodID audio_init;
    jmethodID audio_write;
    jmethodID complete;
    int audio_ready;
    int output_channels;
    int output_rate;
    struct SwrContext *resampler;
    struct SwsContext *scaler;
    jint *pixels;
    size_t pixel_count;
    jlong frame_number;
    int64_t last_video_us;
    AVRational time_base;
    AVRational frame_rate;
    int64_t stream_start;
    int failed;
} HiigaraBinkJNI;

static int hiigaraBinkException(HiigaraBinkJNI *bridge)
{
    if ((*bridge->env)->ExceptionCheck(bridge->env)) {
        (*bridge->env)->ExceptionDescribe(bridge->env);
        (*bridge->env)->ExceptionClear(bridge->env);
        bridge->failed = 1;
        return 1;
    }
    return 0;
}

static int hiigaraBinkAudioFrame(HiigaraBinkJNI *bridge, const AVFrame *frame)
{
    JNIEnv *env = bridge->env;
    AVChannelLayout output_layout;
    uint8_t *output = NULL;
    int frame_rate = frame->sample_rate;
    int samples, count;
    jbyteArray bytes = NULL;
    jboolean accepted;
    int ok = 0;

    if (frame_rate <= 0 || frame_rate > 192000 || frame->nb_samples <= 0 ||
        frame->ch_layout.nb_channels <= 0) return 0;

    if (!bridge->audio_ready) {
        bridge->output_channels = frame->ch_layout.nb_channels == 1 ? 1 : 2;
        bridge->output_rate = frame_rate;
        accepted = (*env)->CallBooleanMethod(env, bridge->activity,
            bridge->audio_init, (jint)frame_rate, (jint)bridge->output_channels);
        if (hiigaraBinkException(bridge) || !accepted) return 0;
        bridge->audio_ready = 1;
    }
    if (frame_rate != bridge->output_rate) return 0; /* no mid-movie format mutation */

    if (!bridge->resampler) {
        av_channel_layout_default(&output_layout, bridge->output_channels);
        int configured = swr_alloc_set_opts2(&bridge->resampler, &output_layout,
            AV_SAMPLE_FMT_S16, bridge->output_rate, &frame->ch_layout,
            (enum AVSampleFormat)frame->format, frame_rate, 0, NULL);
        av_channel_layout_uninit(&output_layout);
        if (configured < 0 || !bridge->resampler ||
            swr_init(bridge->resampler) < 0) return 0;
    }

    int64_t requested = av_rescale_rnd(swr_get_delay(bridge->resampler, frame_rate)
                         + frame->nb_samples, bridge->output_rate, frame_rate,
                         AV_ROUND_UP);
    if (requested <= 0 || requested > INT_MAX / (bridge->output_channels * 2))
        return 0;
    samples = (int)requested;
    output = av_malloc((size_t)samples * (size_t)bridge->output_channels * 2);
    if (!output) return 0;
    count = swr_convert(bridge->resampler, &output, samples,
                        (const uint8_t **)frame->extended_data, frame->nb_samples);
    if (count < 0 || count > samples) goto done;
    if (count == 0) { ok = 1; goto done; }

    int pcm_size = count * bridge->output_channels * 2;
    bytes = (*env)->NewByteArray(env, pcm_size);
    if (!bytes || hiigaraBinkException(bridge)) goto done;
    (*env)->SetByteArrayRegion(env, bytes, 0, pcm_size, (const jbyte *)output);
    if (hiigaraBinkException(bridge)) goto done;
    accepted = (*env)->CallBooleanMethod(env, bridge->activity, bridge->audio_write, bytes);
    if (!hiigaraBinkException(bridge) && accepted) ok = 1;

done:
    if (bytes) (*env)->DeleteLocalRef(env, bytes);
    av_free(output);
    return ok;
}

static int hiigaraBinkVideoFrame(HiigaraBinkJNI *bridge, const AVFrame *frame)
{
    JNIEnv *env = bridge->env;
    int w = frame->width, h = frame->height;
    uint8_t *output[4];
    int pitches[4];
    jlong pts_us;
    jboolean accepted;
    jintArray pixels = NULL;
    size_t count;
    int ok = 0;

    if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return 0;
    count = (size_t)w * (size_t)h;
    if (count > bridge->pixel_count) {
        jint *new_pixels = av_realloc_array(bridge->pixels, count, sizeof(jint));
        if (!new_pixels) return 0;
        bridge->pixels = new_pixels;
        bridge->pixel_count = count;
    }
    bridge->scaler = sws_getCachedContext(bridge->scaler, w, h,
        (enum AVPixelFormat)frame->format, w, h, AV_PIX_FMT_BGRA,
        SWS_BILINEAR, NULL, NULL, NULL);
    if (!bridge->scaler) return 0;
    /* Android's supported ARM64/x86_64 ABIs are little-endian. BGRA bytes
     * therefore map directly to the ARGB Java int pixel representation. */
    output[0] = (uint8_t *)bridge->pixels;
    output[1] = output[2] = output[3] = NULL;
    pitches[0] = w * 4;
    pitches[1] = pitches[2] = pitches[3] = 0;
    if (sws_scale(bridge->scaler, (const uint8_t *const *)frame->data,
                  frame->linesize, 0, h, output, pitches) != h) return 0;

    if (frame->best_effort_timestamp != AV_NOPTS_VALUE && bridge->time_base.den > 0) {
        int64_t relative = frame->best_effort_timestamp;
        if (bridge->stream_start != AV_NOPTS_VALUE) relative -= bridge->stream_start;
        pts_us = av_rescale_q(relative, bridge->time_base, AV_TIME_BASE_Q);
    } else if (bridge->frame_rate.num > 0 && bridge->frame_rate.den > 0) {
        pts_us = av_rescale_q(bridge->frame_number,
            (AVRational){bridge->frame_rate.den, bridge->frame_rate.num},
            AV_TIME_BASE_Q);
    } else {
        pts_us = bridge->frame_number * (AV_TIME_BASE / 15);
    }
    bridge->frame_number++;
    if (pts_us < bridge->last_video_us) pts_us = bridge->last_video_us;
    bridge->last_video_us = pts_us;

    pixels = (*env)->NewIntArray(env, (jsize)count);
    if (!pixels || hiigaraBinkException(bridge)) goto done;
    (*env)->SetIntArrayRegion(env, pixels, 0, (jsize)count, bridge->pixels);
    if (hiigaraBinkException(bridge)) goto done;
    accepted = (*env)->CallBooleanMethod(env, bridge->activity,
        bridge->video, pixels, (jint)w, (jint)h, pts_us);
    if (!hiigaraBinkException(bridge) && accepted) ok = 1;

done:
    if (pixels) (*env)->DeleteLocalRef(env, pixels);
    return ok;
}

static int hiigaraBinkDrain(HiigaraBinkJNI *bridge, AVCodecContext *codec,
                            AVFrame *frame, int video)
{
    int result;
    while ((result = avcodec_receive_frame(codec, frame)) >= 0) {
        int ok = video ? hiigaraBinkVideoFrame(bridge, frame) :
                         hiigaraBinkAudioFrame(bridge, frame);
        av_frame_unref(frame);
        if (!ok) return -1;
    }
    if (result == AVERROR(EAGAIN) || result == AVERROR_EOF) return 0;
    return -1;
}

/* Call ONLY from the SDL game thread. The java functions invoked from here
 * do not touch Homeworld global state on the Android UI thread. */
JNIEXPORT jboolean JNICALL
Java_org_hiigara_android_GameActivity_nativePlayBink(JNIEnv *env,
                                                       jobject activity,
                                                       jstring path)
{
    const char *source = NULL;
    jclass klass = NULL;
    AVFormatContext *format = NULL;
    AVCodecContext *video_codec = NULL, *audio_codec = NULL;
    AVFrame *video_frame = NULL, *audio_frame = NULL;
    AVPacket *packet = NULL;
    HiigaraBinkJNI bridge = {0};
    int video_id = -1, audio_id = -1;
    const AVCodec *decoder = NULL;
    int ret;
    jboolean success = JNI_FALSE;
    bridge.env = env;
    bridge.activity = activity;
    bridge.stream_start = AV_NOPTS_VALUE;

    if (!path) goto cleanup;
    source = (*env)->GetStringUTFChars(env, path, NULL);
    if (!source) goto cleanup;
    klass = (*env)->GetObjectClass(env, activity);
    if (!klass) goto cleanup;
    bridge.video = (*env)->GetMethodID(env, klass, "binkVideoFrame", "([IIIJ)Z");
    if (hiigaraBinkException(&bridge) || !bridge.video) goto cleanup;
    bridge.begin = (*env)->GetMethodID(env, klass, "binkBegin", "()Z");
    if (hiigaraBinkException(&bridge) || !bridge.begin) goto cleanup;
    bridge.audio_init = (*env)->GetMethodID(env, klass, "binkAudioInit", "(II)Z");
    if (hiigaraBinkException(&bridge) || !bridge.audio_init) goto cleanup;
    bridge.audio_write = (*env)->GetMethodID(env, klass, "binkAudioWrite", "([B)Z");
    if (!bridge.audio_write || hiigaraBinkException(&bridge)) goto cleanup;
    bridge.complete = (*env)->GetMethodID(env, klass, "binkFinished", "(J)Z");
    if (hiigaraBinkException(&bridge) || !bridge.video || !bridge.audio_init ||
        !bridge.audio_write || !bridge.complete) goto cleanup;

    ret = avformat_open_input(&format, source, NULL, NULL);
    if (ret < 0) { SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
        "FFmpeg: cannot open Bink file %s (%d)", source, ret); goto cleanup; }
    if (avformat_find_stream_info(format, NULL) < 0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "FFmpeg: cannot probe Bink streams in %s", source);
        goto cleanup;
    }
    video_id = av_find_best_stream(format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
    if (video_id < 0 || !decoder) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "FFmpeg: missing/unsupported Bink video decoder for %s", source);
        goto cleanup;
    }
    video_codec = avcodec_alloc_context3(decoder);
    if (!video_codec || avcodec_parameters_to_context(video_codec,
        format->streams[video_id]->codecpar) < 0 ||
        avcodec_open2(video_codec, decoder, NULL) < 0) goto cleanup;
    bridge.time_base = format->streams[video_id]->time_base;
    bridge.frame_rate = av_guess_frame_rate(format, format->streams[video_id], NULL);
    bridge.stream_start = format->streams[video_id]->start_time;

    audio_id = av_find_best_stream(format, AVMEDIA_TYPE_AUDIO, -1, video_id,
                                   &decoder, 0);
    if (audio_id < 0) {
        for (unsigned i = 0; i < format->nb_streams; ++i) {
            if (format->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                    "FFmpeg: Bink audio stream present but no compatible decoder");
                goto cleanup;
            }
        }
    }
    if (audio_id >= 0 && !decoder) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "FFmpeg: missing Bink audio decoder");
        goto cleanup;
    }
    if (audio_id >= 0) {
        audio_codec = avcodec_alloc_context3(decoder);
        if (!audio_codec || avcodec_parameters_to_context(audio_codec,
            format->streams[audio_id]->codecpar) < 0 ||
            avcodec_open2(audio_codec, decoder, NULL) < 0) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                "FFmpeg: Bink audio track cannot be decoded");
            goto cleanup;
        }
    }
    packet = av_packet_alloc();
    video_frame = av_frame_alloc();
    audio_frame = av_frame_alloc();
    if (!packet || !video_frame || !audio_frame) goto cleanup;
    jboolean started = (*env)->CallBooleanMethod(env, activity, bridge.begin);
    if (hiigaraBinkException(&bridge) || !started) goto cleanup;

    while ((ret = av_read_frame(format, packet)) >= 0) {
        if (packet->stream_index == video_id) {
            int sent = avcodec_send_packet(video_codec, packet);
            if (sent >= 0 && hiigaraBinkDrain(&bridge, video_codec,
                                               video_frame, 1) < 0) sent = -1;
            if (sent < 0) { av_packet_unref(packet); goto cleanup; }
        } else if (audio_codec && packet->stream_index == audio_id) {
            int sent = avcodec_send_packet(audio_codec, packet);
            if (sent >= 0 && hiigaraBinkDrain(&bridge, audio_codec,
                                               audio_frame, 0) < 0) sent = -1;
            if (sent < 0) { av_packet_unref(packet); goto cleanup; }
        }
        av_packet_unref(packet);
    }
    if (ret != AVERROR_EOF) goto cleanup;
    if (avcodec_send_packet(video_codec, NULL) < 0 ||
        hiigaraBinkDrain(&bridge, video_codec, video_frame, 1) < 0) goto cleanup;
    if (audio_codec && (avcodec_send_packet(audio_codec, NULL) < 0 ||
        hiigaraBinkDrain(&bridge, audio_codec, audio_frame, 0) < 0)) goto cleanup;
    if (bridge.frame_number == 0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "FFmpeg: Bink movie decoded zero video frames: %s", source);
        goto cleanup;
    }
    jlong duration = bridge.last_video_us;
    if (format->duration != AV_NOPTS_VALUE && format->duration > duration)
        duration = format->duration;
    jboolean completed = (*env)->CallBooleanMethod(env, activity, bridge.complete, duration);
    if (hiigaraBinkException(&bridge) || !completed) goto cleanup;
    success = JNI_TRUE;

cleanup:
    if (bridge.failed) success = JNI_FALSE;
    swr_free(&bridge.resampler);
    sws_freeContext(bridge.scaler);
    av_free(bridge.pixels);
    av_packet_free(&packet);
    av_frame_free(&video_frame);
    av_frame_free(&audio_frame);
    avcodec_free_context(&video_codec);
    avcodec_free_context(&audio_codec);
    avformat_close_input(&format);
    if (klass) (*env)->DeleteLocalRef(env, klass);
    if (source) (*env)->ReleaseStringUTFChars(env, path, source);
    if (!success) SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
        "FFmpeg: failed to decode or present Bink movie");
    return success;
}
#endif /* __ANDROID__ && HW_ENABLE_MOVIES */
