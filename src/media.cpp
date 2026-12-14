#include "media.h"
#include <QFileInfo>
#include <SoundTouch.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <thread>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

namespace {
void check(int result) {
    if (result >= 0) return;
    char text[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(result, text, sizeof text);
    throw std::runtime_error(text);
}

struct Input {
    AVFormatContext* ctx = nullptr;
    explicit Input(const QString& path) {
        AVDictionary* options = nullptr;
        av_dict_set(&options, "format_whitelist", "mp3,wav,mov,mp4,m4a,3gp,3g2,mj2", 0);
        av_dict_set(&options, "protocol_whitelist", "file", 0);
        int opened = avformat_open_input(&ctx, path.toUtf8().constData(), nullptr, &options);
        av_dict_free(&options);
        check(opened);
        int result = avformat_find_stream_info(ctx, nullptr);
        if (result < 0) avformat_close_input(&ctx);
        check(result);
    }
    ~Input() { avformat_close_input(&ctx); }
    int stream(AVMediaType type) const {
        int id = av_find_best_stream(ctx, type, -1, -1, nullptr, 0);
        if (id >= 0 && (ctx->streams[id]->disposition & AV_DISPOSITION_ATTACHED_PIC)) return -1;
        return id;
    }
};

struct Decoder {
    Input input;
    int id;
    AVStream* stream;
    AVCodecContext* codec = nullptr;
    AVPacket* packet = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    bool draining = false;
    double pts = 0;
    double origin;
    Decoder(const Media& media, AVMediaType type)
        : input(media.path), id(input.stream(type)), stream(id < 0 ? nullptr : input.ctx->streams[id]),
          origin(input.ctx->start_time == AV_NOPTS_VALUE ? 0 : input.ctx->start_time / 1e6) {}
    void open() {
        if (!stream || !packet || !frame) throw std::runtime_error("Cannot open media stream.");
        auto decoder = avcodec_find_decoder(stream->codecpar->codec_id);
        if (!decoder) throw std::runtime_error("Unsupported codec");
        codec = avcodec_alloc_context3(decoder);
        if (!codec) throw std::bad_alloc();
        check(avcodec_parameters_to_context(codec, stream->codecpar));
        codec->thread_count = 2;
        check(avcodec_open2(codec, decoder, nullptr));
    }
    ~Decoder() {
        av_packet_free(&packet);
        av_frame_free(&frame);
        avcodec_free_context(&codec);
    }
    void seek(double seconds) {
        auto timestamp = int64_t((seconds + origin) / av_q2d(stream->time_base));
        check(av_seek_frame(input.ctx, id, timestamp, AVSEEK_FLAG_BACKWARD));
        avcodec_flush_buffers(codec);
        draining = false;
    }
    bool next() {
        for (;;) {
            int status = avcodec_receive_frame(codec, frame);
            if (status == AVERROR_EOF) return false;
            if (status != AVERROR(EAGAIN)) {
                check(status);
                if (frame->best_effort_timestamp != AV_NOPTS_VALUE)
                    pts = frame->best_effort_timestamp * av_q2d(stream->time_base) - origin;
                return true;
            }
            if (draining) return false;
            do {
                av_packet_unref(packet);
                status = av_read_frame(input.ctx, packet);
            } while (status >= 0 && packet->stream_index != id);
            draining = status == AVERROR_EOF;
            if (!draining) check(status);
            check(avcodec_send_packet(codec, draining ? nullptr : packet));
        }
    }
};
}

Media inspect(const QString& path) {
    if (!QFileInfo(path).isFile()) throw std::runtime_error("Choose a local MP3, WAV or MP4 file.");
    Input in(path);
    int a = in.stream(AVMEDIA_TYPE_AUDIO), v = in.stream(AVMEDIA_TYPE_VIDEO);
    if ((a < 0 && v < 0) || in.ctx->duration <= 0)
        throw std::runtime_error("No playable audio or video with a known duration.");
    Media m{path, in.ctx->duration / 1e6, a >= 0, v >= 0};
    if (m.audio) {
        auto params = in.ctx->streams[a]->codecpar;
        m.rate = params->sample_rate;
        m.channels = std::min(2, params->ch_layout.nb_channels);
        if (!m.rate || !m.channels) throw std::runtime_error("Invalid audio format.");
    }
    return m;
}

void audioBlocks(const Clip& c, int rate, int channels, std::stop_token stop, const Samples& send) {
    Decoder d(c.media, AVMEDIA_TYPE_AUDIO);
    d.open();
    if (c.start > 1) d.seek(c.start - 1);
    AVChannelLayout layout{};
    av_channel_layout_default(&layout, channels);
    SwrContext* raw = nullptr;
    check(swr_alloc_set_opts2(&raw, &layout, AV_SAMPLE_FMT_FLT, rate,
        &d.codec->ch_layout, d.codec->sample_fmt, d.codec->sample_rate, 0, nullptr));
    auto release = [](SwrContext* p){ swr_free(&p); };
    std::unique_ptr<SwrContext, decltype(release)> swr(raw, release);
    check(swr_init(raw));
    soundtouch::SoundTouch fx;
    if (c.changed()) {
        fx.setSampleRate(rate);
        fx.setChannels(channels);
        fx.setTempo(c.speed);
        fx.setPitchSemiTones(c.semitones);
    }
    std::vector<float> converted, processed(4096 * channels);
    auto emitSamples = [&](const float* data, int count) {
        if (!c.changed()) {
            if (count) send(data, count);
            return;
        }
        if (count) fx.putSamples(data, count);
        else fx.flush();
        while (auto n = fx.receiveSamples(processed.data(), 4096)) send(processed.data(), n);
    };
    auto convert = [&](const uint8_t** data, int frames) {
        int size = swr_get_out_samples(raw, frames);
        check(size);
        converted.resize(size_t(size + 1) * channels);
        auto out = reinterpret_cast<uint8_t*>(converted.data());
        int n = swr_convert(raw, &out, size + 1, data, frames);
        check(n);
        if (n) emitSamples(converted.data(), n);
    };
    int hz = d.codec->sample_rate;
    auto first = std::llround(c.start * hz), last = std::llround(c.end * hz);
    while (!stop.stop_requested() && d.next()) {
        AVFrame* f = d.frame;
        auto base = std::llround(d.pts * hz);
        if (base >= last) break;
        int skip = int(std::max(0LL, first - base));
        int count = int(std::min<long long>(f->nb_samples, last - base)) - skip;
        if (count <= 0) continue;
        bool planar = av_sample_fmt_is_planar(d.codec->sample_fmt);
        int ch = d.codec->ch_layout.nb_channels;
        int offset = skip * av_get_bytes_per_sample(d.codec->sample_fmt) * (planar ? 1 : ch);
        const uint8_t* planes[64]{};
        if (ch > 64) throw std::runtime_error("Too many channels.");
        for (int i = 0; i < (planar ? ch : 1); ++i) planes[i] = f->extended_data[i] + offset;
        convert(planes, count);
    }
    if (!stop.stop_requested()) {
        convert(nullptr, 0);
        emitSamples(nullptr, 0);
    }
}

void waveform(const Media& m, std::stop_token stop, std::function<void(Peaks)> publish) {
    Peaks peaks(8192);
    int64_t sample = 0;
    auto next = std::chrono::steady_clock::now();
    audioBlocks({m, 0, m.duration}, m.rate, m.channels, stop, [&](const float* p, int n) {
        double scale = peaks.size() / (m.rate * m.duration);
        for (int i = 0; i < n; ++i, ++sample) {
            auto& peak = peaks[std::min(peaks.size() - 1, size_t(sample * scale))];
            for (int j = 0; j < m.channels; ++j) peak = std::max(peak, std::abs(*p++));
        }
        auto now = std::chrono::steady_clock::now();
        if (now >= next) {
            publish(peaks);
            next = now + std::chrono::milliseconds(250);
        }
    });
    if (!stop.stop_requested()) publish(std::move(peaks));
}

void videoFrames(const Media& m, std::stop_token stop, const std::atomic<double>& time,
                 std::function<void(QImage)> display) {
    Decoder d(m, AVMEDIA_TYPE_VIDEO);
    d.open();
    auto f = d.frame;
    std::unique_ptr<SwsContext, decltype(&sws_freeContext)> scale(nullptr, sws_freeContext);
    double last = -1;
    bool ready = false;
    while (!stop.stop_requested()) {
        double target = time.load();
        if (target < last || target > last + 1.1) {
            d.seek(std::max(0., target - 0.001));
            ready = false;
        }
        if (target == last) {
            std::this_thread::sleep_for(std::chrono::milliseconds(6));
            continue;
        }
        last = target;
        if (!ready) ready = d.next();
        QImage image;
        while (ready && !stop.stop_requested() && (d.pts <= target + 0.0001 || target == 0)) {
            double duration = f->duration * av_q2d(d.stream->time_base);
            if (duration <= 0 || d.pts + duration > target - 0.001 || target == 0) {
                int w = std::min(f->width, 1920), h = f->height * w / f->width;
                image = QImage(w, h, QImage::Format_RGB32);
                scale.reset(sws_getCachedContext(scale.release(), f->width, f->height,
                    AVPixelFormat(f->format), w, h, AV_PIX_FMT_BGRA, SWS_BILINEAR, nullptr, nullptr, nullptr));
                if (!scale || image.isNull()) throw std::runtime_error("Video conversion failed.");
                uint8_t* dst[] = {image.bits()};
                int stride[] = {int(image.bytesPerLine())};
                check(sws_scale(scale.get(), f->data, f->linesize, 0, f->height, dst, stride));
            }
            ready = d.next();
            if (!target) break;
        }
        if (!image.isNull()) display(std::move(image));
    }
}
