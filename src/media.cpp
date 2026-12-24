#include "media.h"
#include <QFileInfo>
#include <QLocale>
#include <SoundTouch.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <thread>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
#include <libavutil/pixdesc.h>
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
        av_dict_set(&options, "format_whitelist", "mp3,wav,flac,mov,mp4,m4a,3gp,3g2,mj2", 0);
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
        // FFmpeg needs the packet time base to advance the first timestamp
        // by the MP3 encoder delay after trimming the leading padding.
        codec->pkt_timebase=stream->time_base;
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

// Look ahead one 5 ms block. Both channels share a continuous gain envelope.
// Each block's start and end gains are bounded by its own safe peak gain.
class PeakGuard {
    const Samples& send;
    int channels, block;
    std::vector<float> pending, next;
    float gain = 1, limit = 1;
    void advance() {
        float peak=0;
        for (float x : next) peak=std::max(peak,std::abs(x));
        float nextLimit=peak>0.9999f ? 0.9999f/peak : 1.f;
        if (!pending.empty()) {
            int frames=int(pending.size())/channels;
            float end=std::min({limit,nextLimit,gain+(1-gain)*0.05f});
            if (gain!=1 || end!=1) {
                for (int i=0;i<frames;++i) {
                    float g=gain+(end-gain)*(i+1)/frames;
                    for (int ch=0;ch<channels;++ch) pending[i*channels+ch]*=g;
                }
            }
            send(pending.data(),frames);
            gain=end;
        } else gain=nextLimit;
        limit=nextLimit;
        pending.swap(next);
        next.clear();
    }
public:
    PeakGuard(const Samples& output,int rate,int ch)
        :send(output),channels(ch),block(std::max(1,rate/200)*ch) {}
    void put(const float* data,int frames) {
        int left=frames*channels;
        while (left>0) {
            int n=std::min(block-int(next.size()),left);
            next.insert(next.end(),data,data+n);
            data+=n;
            left-=n;
            if (next.size()==size_t(block)) advance();
        }
    }
    void finish() {
        if (!next.empty()) advance();
        if (!pending.empty()) advance();
    }
};

// SoundTouch flushes with silence. For a sustained periodic ending, supply
// matching in-range cycles as filter context instead. Never borrow audio from
// outside the selection or repeat a transient that has no close match.
class EndContext {
    int channels, window;
    std::vector<float> tail;
public:
    EndContext(int rate,int ch): channels(ch),window(std::max(1,rate/100)*ch) {}
    void append(const float* data,int frames) {
        int count=frames*channels;
        if (count>=5*window) tail.assign(data+count-5*window,data+count);
        else {
            if (tail.size()+count>size_t(10*window)) tail.erase(tail.begin(),tail.end()-5*window);
            tail.insert(tail.end(),data,data+count);
        }
    }
    void finish(soundtouch::SoundTouch& fx) {
        if (tail.size()<size_t(window*2)) return;
        auto end=tail.data()+tail.size();
        double power=0;
        for (int i=1;i<=window;++i) power+=end[-i]*end[-i];
        if (power<window*1e-9) return;
        double best=power*0.0025;
        int period=0;
        int maximum=std::min(4*window,int(tail.size())-window);
        for (int lag=window;lag<=maximum;lag+=channels) {
            double error=0;
            for (int i=1;i<=window && error<best;++i) {
                double d=end[-i]-end[-i-lag];
                error+=d*d;
            }
            if (error<best) { best=error; period=lag; }
        }
        if (period) for (int i=0;i<9*window;i+=period)
            fx.putSamples(end-period,period/channels);
    }
};
}

// Read source stream metadata before playback downmixing or resampling.
static CodecInfo describe(AVFormatContext* ctx,int audio,int video) {
    CodecInfo info;
    auto bitrate=[](CodecInfo::Fields& fields,const QString& label,int64_t rate){
        if (rate>0) fields.append({label,QString::number(rate/1000.,'f',1)+" kb/s"});
    };
    auto codec=[&](CodecInfo::Fields& fields,const AVCodecParameters* params){
        auto id=params->codec_id;
        QString name=QString::fromLatin1(avcodec_get_name(id)).toUpper();
        if (id==AV_CODEC_ID_H264) name="H.264 / AVC";
        else if (id==AV_CODEC_ID_HEVC) name="H.265 / HEVC";
        else if (id==AV_CODEC_ID_FLAC) name="FLAC (lossless)";
        else if (auto desc=avcodec_descriptor_get(id); desc && desc->long_name)
            name=QString::fromUtf8(desc->long_name);
        fields.append({"Codec",name});
        if (auto profile=avcodec_profile_name(id,params->profile))
            fields.append({"Profile",QString::fromUtf8(profile)});
        bitrate(fields,"Bit rate",params->bit_rate);
    };
    QString format=QString::fromLatin1(ctx->iformat->name);
    info.file.append({"Container",format.startsWith("mov,") ? QString("MP4 / QuickTime") : format.toUpper()});
    bitrate(info.file,"Overall bit rate",ctx->bit_rate);
    if (audio>=0) {
        auto p=ctx->streams[audio]->codecpar;
        codec(info.audio,p);
        info.audio.append({"Sample rate",QLocale().toString(p->sample_rate)+" Hz"});
        char layout[128]{};
        av_channel_layout_describe(&p->ch_layout,layout,sizeof layout);
        QString channels=QString::number(p->ch_layout.nb_channels);
        if (p->ch_layout.order!=AV_CHANNEL_ORDER_UNSPEC && *layout)
            channels+="  ·  "+QString::fromUtf8(layout);
        info.audio.append({"Channels",channels});
        int bits=p->bits_per_raw_sample>0 ? p->bits_per_raw_sample : av_get_bits_per_sample(p->codec_id);
        if (bits>0) info.audio.append({"Bit depth",QString::number(bits)+" bit"});
    }
    if (video>=0) {
        auto stream=ctx->streams[video];
        auto p=stream->codecpar;
        codec(info.video,p);
        if (p->width && p->height)
            info.video.append({"Resolution",QString("%1 × %2").arg(p->width).arg(p->height)});
        auto fps=stream->avg_frame_rate;
        if (fps.num>0 && fps.den>0)
            info.video.append({"Average frame rate",QString::number(av_q2d(fps),'g',6)+" fps"});
        if (auto pixel=av_get_pix_fmt_name(static_cast<AVPixelFormat>(p->format)))
            info.video.append({"Pixel format",QString::fromLatin1(pixel)});
    }
    return info;
}

Media inspect(const QString& path,CodecInfo* info) {
    if (!QFileInfo(path).isFile()) throw std::runtime_error("Choose a local MP3, WAV, FLAC or MP4 file.");
    Input in(path);
    int a = in.stream(AVMEDIA_TYPE_AUDIO), v = in.stream(AVMEDIA_TYPE_VIDEO);
    if ((a < 0 && v < 0) || in.ctx->duration <= 0)
        throw std::runtime_error("No playable audio or video with a known duration.");
    Media m{path, in.ctx->duration / 1e6, a >= 0, v >= 0};
    if (m.audio) {
        auto params = in.ctx->streams[a]->codecpar;
        m.rate = params->sample_rate;
        m.channels = std::min(2, params->ch_layout.nb_channels);
        m.bitDepth=params->bits_per_raw_sample>0 ? params->bits_per_raw_sample :
                   av_get_bits_per_sample(params->codec_id);
        const auto desc=avcodec_descriptor_get(params->codec_id);
        if (desc && (desc->props & AV_CODEC_PROP_LOSSY) && !(desc->props & AV_CODEC_PROP_LOSSLESS))
            m.lossyKbps=params->bit_rate>=1000 ? int(params->bit_rate/1000) : -1;
        if (!m.rate || !m.channels) throw std::runtime_error("Invalid audio format.");
    }
    if (info) *info=describe(in.ctx,a,v);
    return m;
}

namespace {
// Pull one decoded block at a time. A shared sample cursor lets different
// codecs, packet sizes and sample rates feed a single, bounded mix buffer.
struct AudioReader {
    Decoder decoder;
    SwrContext* converter=nullptr;
    int channels, hz;
    int64_t first, last;
    bool done=false;
    std::vector<float> samples;
    size_t used=0;
    size_t silence=0;

    AudioReader(const Media& m,const Clip& clip,int rate,int ch,double delay=0)
        : decoder(m,AVMEDIA_TYPE_AUDIO),channels(ch),hz(m.rate),
          first(std::llround((clip.start-delay)*hz)),last(std::llround((clip.end-delay)*hz)) {
        decoder.open();
        silence=size_t(std::max(0LL,std::llround(delay*rate)-std::llround(clip.start*rate)))*ch;
        if (clip.start-delay>1) decoder.seek(clip.start-delay-1);
        AVChannelLayout layout{};
        av_channel_layout_default(&layout,ch);
        auto codec=decoder.codec;
        check(swr_alloc_set_opts2(&converter,&layout,AV_SAMPLE_FMT_FLT,rate,
            &codec->ch_layout,codec->sample_fmt,codec->sample_rate,0,nullptr));
        int result=swr_init(converter);
        if (result<0) swr_free(&converter);
        check(result);
    }
    ~AudioReader() { swr_free(&converter); }

    bool convert(const uint8_t** data,int frames) {
        int size=swr_get_out_samples(converter,frames);
        check(size);
        samples.resize(size_t(size+1)*channels);
        auto out=reinterpret_cast<uint8_t*>(samples.data());
        int n=swr_convert(converter,&out,size+1,data,frames);
        check(n);
        samples.resize(size_t(n)*channels);
        used=0;
        return n>0;
    }
    bool next(std::stop_token stop) {
        if (done) return false;
        while (!stop.stop_requested() && decoder.next()) {
            auto f=decoder.frame;
            auto base=std::llround(decoder.pts*hz);
            if (base>=last) break;
            int skip=int(std::max<int64_t>(0,first-base));
            int count=int(std::min<int64_t>(f->nb_samples,last-base))-skip;
            if (count<=0) continue;
            auto codec=decoder.codec;
            bool planar=av_sample_fmt_is_planar(codec->sample_fmt);
            int ch=codec->ch_layout.nb_channels;
            int offset=skip*av_get_bytes_per_sample(codec->sample_fmt)*(planar ? 1 : ch);
            const uint8_t* planes[64]{};
            if (ch>64) throw std::runtime_error("Too many channels.");
            for (int i=0;i<(planar ? ch : 1);++i) planes[i]=f->extended_data[i]+offset;
            if (convert(planes,count)) return true;
        }
        done=true;
        return !stop.stop_requested() && convert(nullptr,0);
    }
    void add(float* output,size_t remaining,float gain,std::stop_token stop) {
        auto skip=std::min(silence,remaining);
        silence-=skip;
        output+=skip;
        remaining-=skip;
        while (remaining) {
            if (used==samples.size() && !next(stop)) return;
            size_t n=std::min(remaining,samples.size()-used);
            for (size_t i=0;i<n;++i) output[i]+=samples[used+i]*gain;
            used+=n;
            output+=n;
            remaining-=n;
        }
    }
};

void mixBlocks(const Clip& c,int rate,int channels,std::stop_token stop,const Samples& send) {
    std::vector<std::unique_ptr<AudioReader>> readers;
    for (const auto& input : *c.mix)
        readers.push_back(std::make_unique<AudioReader>(input.source,c,rate,channels,input.delaySeconds));
    auto left=std::llround(c.end*rate)-std::llround(c.start*rate);
    std::vector<float> sum(1024*channels);
    while (left>0 && !stop.stop_requested()) {
        int n=int(std::min<int64_t>(1024,left));
        std::fill_n(sum.data(),n*channels,0.f);
        for (size_t i=0;i<readers.size();++i)
            readers[i]->add(sum.data(),size_t(n)*channels,c.mix->at(i).gain,stop);
        if (!stop.stop_requested()) send(sum.data(),n);
        left-=n;
    }
}
}

void audioBlocks(const Clip& c, int rate, int channels, std::stop_token stop, const Samples& send) {
    AVChannelLayout layout{};
    av_channel_layout_default(&layout,channels);
    auto release=[](SwrContext* p){ swr_free(&p); };
    // Stretch without changing pitch, then apply a band-limited rate change.
    // Compensate tempo using the same rational ratio as the resampler.
    PeakGuard guard(send,rate,channels);
    EndContext context(rate,channels);
    auto ratio = av_d2q(std::exp2(c.semitones/12),250000);
    SwrContext* pitch = nullptr;
    if (c.semitones!=0) {
        int mult=std::max(1,rate/ratio.den);
        check(swr_alloc_set_opts2(&pitch,&layout,AV_SAMPLE_FMT_FLT,ratio.den*mult,
            &layout,AV_SAMPLE_FMT_FLT,ratio.num*mult,0,nullptr));
    }
    std::unique_ptr<SwrContext, decltype(release)> transposer(pitch, release);
    if (pitch) {
        check(av_opt_set_int(pitch,"filter_size",64,0));
        check(swr_init(pitch));
    }
    std::vector<float> shifted;
    int64_t inputCount=0,outputCount=0;
    auto deliver = [&](const float* data,int count){
        int64_t remaining=std::llround(inputCount/c.speed)-outputCount;
        int n=int(std::min<int64_t>(count,remaining));
        if (n>0) { guard.put(data,n); outputCount+=n; }
    };
    auto transpose = [&](const float* data,int count){
        if (!pitch) {
            deliver(data,count);
            return;
        }
        int size=swr_get_out_samples(pitch,count);
        check(size);
        shifted.resize(size_t(size+1)*channels);
        auto out=reinterpret_cast<uint8_t*>(shifted.data());
        auto in=reinterpret_cast<const uint8_t*>(data);
        int n=swr_convert(pitch,&out,size+1,data ? &in : nullptr,count);
        check(n);
        deliver(shifted.data(),n);
    };
    soundtouch::SoundTouch fx;
    if (c.changed()) {
        fx.setSampleRate(rate);
        fx.setChannels(channels);
        fx.setTempo(c.speed/av_q2d(ratio));
        fx.setSetting(SETTING_SEEKWINDOW_MS,40);
        fx.setSetting(SETTING_SEQUENCE_MS,90);
        fx.setSetting(SETTING_OVERLAP_MS,10);
        // SoundTouch's rate stays at unity. The pitch resampler filters instead.
        fx.setSetting(SETTING_USE_AA_FILTER,0);
    }
    std::vector<float> processed(4096 * channels);
    auto emitSamples = [&](const float* data, int count) {
        if (!c.changed()) {
            if (count && c.mix) guard.put(data,count);
            else if (count) send(data, count);
            return;
        }
        inputCount+=count;
        if (count) {
            context.append(data,count);
            fx.putSamples(data,count);
        } else {
            context.finish(fx);
            fx.flush();
        }
        while (auto n = fx.receiveSamples(processed.data(), 4096)) transpose(processed.data(), n);
        if (!count) transpose(nullptr,0);
    };
    if (c.mix) mixBlocks(c,rate,channels,stop,emitSamples);
    else {
        AudioReader reader(c.media,c,rate,channels);
        while (reader.next(stop)) emitSamples(reader.samples.data(),int(reader.samples.size()/channels));
    }
    if (!stop.stop_requested()) {
        emitSamples(nullptr,0);
        guard.finish();
    }
}

void waveform(const Clip& clip, std::stop_token stop, std::function<void(Peaks)> publish, bool progressive) {
    const auto& m = clip.media;
    auto frames = std::llround(clip.end*m.rate) - std::llround(clip.start*m.rate);
    if (frames <= 0) return;
    Peaks peaks(size_t(std::min(8192LL,frames)));
    double scale = double(peaks.size()) / frames;
    int64_t sample = 0;
    auto next = std::chrono::steady_clock::now();
    audioBlocks(clip, m.rate, m.channels, stop, [&](const float* p, int n) {
        for (int i = 0; i < n; ++i, ++sample) {
            auto& peak = peaks[std::min(peaks.size() - 1, size_t(sample * scale))];
            for (int j = 0; j < m.channels; ++j, ++p) {
                peak.low = std::min(peak.low,*p);
                peak.high = std::max(peak.high,*p);
            }
        }
        auto now = std::chrono::steady_clock::now();
        if (progressive && now >= next) {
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
