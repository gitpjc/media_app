#include "media.h"
#include "loopedges.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <wrl/client.h>
#include <initguid.h>
#include <functiondiscoverykeys_devpkey.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <deque>
#include <thread>
#include <QCoreApplication>
#include <QFile>
#include <QtEndian>
#include "workerprocess.h"
#include <QTemporaryFile>
#include <QFileInfo>

using Microsoft::WRL::ComPtr;
using namespace std::chrono_literals;

void CountIn::render(float* stereo,int start,int frames) const {
    // Druminfected's CC0 woodblock click, 48 kHz mono, signed 16-bit PCM.
    static const auto tick=[] {
        QFile file(":/assets/metronome.pcm");
        if (!file.open(QIODevice::ReadOnly)) throw std::runtime_error("Cannot load metronome sound.");
        auto bytes=file.readAll();
        std::vector<float> samples(bytes.size()/2);
        for (size_t i=0;i<samples.size();++i)
            samples[i]=qFromLittleEndian<qint16>(bytes.constData()+2*i)/32768.f;
        return samples;
    }();
    std::fill_n(stereo,2*frames,0.f);
    for (int beat=0;beat<4;++beat) {
        int onset=frame(beat);
        int end=std::min(frames,onset+int(tick.size())-start);
        for (int i=std::max(0,onset-start);i<end;++i)
            stereo[2*i]=stereo[2*i+1]=(beat==0 ? 1.f : 0.82f)*tick[start+i-onset];
    }
}

namespace {
void verify(HRESULT result) {
    if (FAILED(result)) throw std::runtime_error("Audio output unavailable. Choose another output device.");
}

struct Apartment {
    explicit Apartment(DWORD mode = COINIT_MULTITHREADED) { verify(CoInitializeEx(nullptr, mode)); }
    ~Apartment() { CoUninitialize(); }
};

struct Output {
    Apartment apartment;
    ComPtr<IAudioClient> client;
    ComPtr<IAudioRenderClient> renderer;
    UINT32 capacity = 0;
    HANDLE event = nullptr;
    int64_t written = 0;
    bool started = false;
    static constexpr int rate = CountIn::rate;
    explicit Output(const QString& id) {
        ComPtr<IMMDeviceEnumerator> devices;
        ComPtr<IMMDevice> device;
        verify(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices)));
        if (id.isEmpty()) verify(devices->GetDefaultAudioEndpoint(eRender, eMultimedia, &device));
        else verify(devices->GetDevice(id.toStdWString().c_str(), &device));
        verify(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &client));
        WAVEFORMATEX format{WAVE_FORMAT_IEEE_FLOAT, 2, rate, rate * 8, 8, 32, 0};
        DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                      AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        verify(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 800000, 0, &format, nullptr));
        verify(client->GetBufferSize(&capacity));
        verify(client->GetService(IID_PPV_ARGS(&renderer)));
        event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        HRESULT status = client->SetEventHandle(event);
        if (FAILED(status)) CloseHandle(event);
        verify(status);
    }
    ~Output() {
        client->Stop();
        CloseHandle(event);
    }
    UINT32 queued() {
        UINT32 frames;
        verify(client->GetCurrentPadding(&frames));
        return frames;
    }
    void start() {
        if (started) return;
        verify(client->Start());
        started=true;
    }
    void write(const float* data, UINT32 count, float volume) {
        BYTE* buffer;
        verify(renderer->GetBuffer(count, &buffer));
        auto samples = reinterpret_cast<float*>(buffer);
        for (UINT32 i=0; i<count*2; ++i) samples[i]=data[i]*volume;
        verify(renderer->ReleaseBuffer(count, 0));
        written += count;
        // Prime the endpoint before starting, including for small DSP blocks.
        if (!started && written>=std::min<UINT32>(capacity,rate/50)) start();
    }
    void countIn(DrillSession& drill,std::stop_token stop,const std::atomic<float>& volume,bool drain) {
        CountIn clicks{drill.settings.bpm};
        const int offset=drill.countFrame.load();
        std::array<float,1024> buffer;
        while (!stop.stop_requested()) {
            int pending=int(queued());
            int current=offset+int(written);
            int heard=current-pending;
            drill.countFrame=heard>=clicks.frame(4) ? -1 : heard;
            if (current>=clicks.frame(4) && (!drain || !pending)) return;
            int n=std::min({int(capacity)-pending,clicks.frame(4)-current,512});
            if (n>0) {
                clicks.render(buffer.data(),current,n);
                write(buffer.data(),n,volume.load());
            } else {
                if (!started) start();
                WaitForSingleObject(event,25);
            }
        }
    }
};
}

std::vector<AudioDevice> audioDevices() {
    Apartment apartment(COINIT_APARTMENTTHREADED);
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDeviceCollection> list;
    verify(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator)));
    verify(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &list));
    UINT count = 0;
    verify(list->GetCount(&count));
    std::vector<AudioDevice> result;
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        ComPtr<IPropertyStore> properties;
        LPWSTR id = nullptr;
        if (FAILED(list->Item(i, &device)) ||
            FAILED(device->OpenPropertyStore(STGM_READ, &properties)) ||
            FAILED(device->GetId(&id))) continue;
        PROPVARIANT value{};
        if (SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName, &value)) && value.vt == VT_LPWSTR)
            result.push_back({QString::fromWCharArray(id), QString::fromWCharArray(value.pwszVal)});
        PropVariantClear(&value);
        CoTaskMemFree(id);
    }
    return result;
}

void play(const Clip& c, std::stop_token stop, std::atomic<double>& time,
          const std::atomic<float>& volume, const QString& deviceId,
          const std::atomic<Tuning>& tuning, DrillSession* drill, const LiveMix* live) {
    int pass=drill ? drill->audiblePass.load() : 0;
    auto nextPass=[&]{ return drill ? drill->settings.advance(pass) : c.loop; };
    // Resume at the paused playhead once, then loop from the selection start.
    double from=c.loop || drill ? time.load() : c.start;
    int countStart=drill ? drill->countFrame.load() : -1;
    if (!c.media.audio) {
        if (countStart>=0) Output(deviceId).countIn(*drill,stop,volume,true);
        do {
            if (drill) drill->audiblePass=pass;
            double speed=drill ? drill->settings.speedAt(pass)/100. : c.speed;
            auto begin = std::chrono::steady_clock::now();
            while (!stop.stop_requested()) {
                double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
                time = std::min(c.end, from + elapsed * speed);
                if (time >= c.end) break;
                std::this_thread::sleep_for(5ms);
            }
            from=c.start;
        } while (!stop.stop_requested() && nextPass());
        return;
    }
    Output device(deviceId);
    if (countStart>=0) device.countIn(*drill,stop,volume,false);
    if (stop.stop_requested()) return;
    const auto mediaStart=device.written;
    // A new setting can be queued while Windows is still playing the previous one.
    struct Segment { int64_t frame; double start, speed; int pass; };
    std::deque<Segment> clock;
    auto update = [&] {
        UINT32 pending = device.queued();
        auto played = device.written - pending;
        // The final click interval and first rep share the same audio queue.
        if (drill && played<mediaStart) {
            drill->countFrame=countStart+int(played);
            return device.capacity-pending;
        }
        if (drill && drill->countFrame>=0) drill->countFrame=-1;
        while (clock.size()>1 && clock[1].frame<=played) clock.pop_front();
        const auto& s=clock.front();
        if (drill) drill->audiblePass=s.pass;
        time = std::min(c.end, s.start + (played-s.frame)*s.speed/device.rate);
        return device.capacity - pending;
    };
    std::vector<float> cache, transition;
    auto settingsForPass=[&] {
        auto settings=tuning.load();
        if (drill) settings.percent=drill->settings.speedAt(pass);
        return settings;
    };
    Tuning active=settingsForPass();
    Clip part=c;
    part.start=from;
    while (!stop.stop_requested()) {
        Tuning requested=settingsForPass();
        auto mix=live ? live->load() : c.mix;
        if (requested!=active || mix!=part.mix) cache.clear();
        part.mix=mix;
        active=requested;
        part.speed=active.percent/100.;
        part.semitones=active.cents/100.;
        int64_t first=device.written;
        clock.push_back({first,part.start,part.speed,pass});
        std::stop_source decode;
        std::stop_callback cancel(stop,[&]{ decode.request_stop(); });
        bool cacheLoop=c.loop && part.start==c.start && (c.end-c.start)/part.speed<=4;
        // Keep the device open. Blend the next 5 ms of the old render with
        // the new one at the same source position, before writing to WASAPI.
        constexpr int fade=Output::rate/200;
        auto send = [&](const float* data,int count) {
            while (count && !decode.stop_requested()) {
                int n=std::min<int>(count,update());
                if (!n) {
                    WaitForSingleObject(device.event,25);
                    continue;
                }
                bool remix=live && live->load()!=part.mix;
                if (transition.empty() && count>=fade && (settingsForPass()!=active || remix) && device.written>first) {
                    transition.assign(data,data+2*fade);
                    decode.request_stop();
                    return;
                }
                if (!transition.empty()) {
                    int index=int(device.written-first);
                    int total=int(transition.size()/2);
                    n=std::min(n,total-index);
                    float* mix=transition.data()+2*index;
                    for (int i=0;i<n*2;++i) {
                        float weight=float(index+i/2+1)/total;
                        mix[i]+=weight*(data[i]-mix[i]);
                    }
                    device.write(mix,n,volume.load());
                    if (index+n==total) transition.clear();
                } else device.write(data,n,volume.load());
                data+=n*2;
                count-=n;
            }
        };
        if (!cache.empty()) send(cache.data(),int(cache.size()/2));
        else if (!c.loop && !drill) audioBlocks(part,device.rate,2,decode.get_token(),send);
        else {
            LoopEdges edges(part.start==c.start);
            auto deliver = [&](const float* p,int n) {
                if (cacheLoop) cache.insert(cache.end(),p,p+2*n);
                send(p,n);
            };
            audioBlocks(part,device.rate,2,decode.get_token(),[&](const float* p,int n){
                edges.push(p,n,deliver);
            });
            if (!decode.stop_requested()) edges.finish(deliver);
        }
        if (stop.stop_requested()) return;
        if (device.written==first) throw std::runtime_error("No audio in this selection.");
        if (decode.stop_requested()) {
            cache.clear();
            part.start+=(device.written-first)*part.speed/device.rate;
            if (part.start<c.end-0.001) continue;
        }
        if (!nextPass()) break;
        transition.clear();
        part.start=c.start;
    }
    if (!stop.stop_requested()) device.start();
    while (!stop.stop_requested() && update() < device.capacity) WaitForSingleObject(device.event, 20);
    if (!stop.stop_requested()) time = c.end;
}

void saveClip(const Clip& c, const QString& path, std::stop_token stop) {
    QFileInfo dest(path);
    if (dest == QFileInfo(c.media.path)) throw std::runtime_error("Choose a different file from the source.");
    if (c.mix) for (const auto& input : *c.mix)
        if (dest==QFileInfo(input.source.path)) throw std::runtime_error("Choose a different file from the imported stem.");
    auto ext = dest.suffix().toLower();
    bool video = ext == "mp4";
    if ((video && !c.media.video) || (!video && (!c.media.audio || (ext != "mp3" && ext != "wav" && ext != "flac"))))
        throw std::runtime_error("Choose a supported file extension.");
    QString work;
    {
        QTemporaryFile temp(dest.absolutePath() + "/.cueslice-XXXXXX." + ext);
        if (!temp.open()) throw std::runtime_error("Cannot create output file.");
        work = temp.fileName();
        temp.setAutoRemove(false);
    }
    auto cleanup = qScopeGuard([&]{ QFile::remove(work); });
    auto number = [](double x){ return QString::number(x, 'f', 9); };
    QStringList args{"-hide_banner", "-loglevel", "error", "-y", "-nostdin"};
    if (video) args << "-ss" << number(c.start) << "-t" << number(c.end - c.start) << "-i" << c.media.path;
    if (c.media.audio)
        args << "-f" << "f32le" << "-ar" << QString::number(c.media.rate)
             << "-ac" << QString::number(c.media.channels) << "-i" << "pipe:0";
    if (video)
        args << "-map" << "0:v:0" << "-vf" << "setpts=(PTS-STARTPTS)/" + number(c.speed)
             << "-fps_mode" << "vfr" << "-enc_time_base" << "1:90000"
             << "-c:v" << "libx264" << "-threads" << "3" << "-preset" << "veryfast"
             << "-crf" << "18" << "-movflags" << "+faststart";
    if (c.media.audio) {
        args << "-map" << (video ? "1:a:0" : "0:a:0") << "-c:a";
        if (ext == "wav") args << (c.exportBits==8 ? "pcm_u8" : c.exportBits==16 ? "pcm_s16le" : "pcm_s24le");
        else if (ext == "flac") {
            if (c.exportBits<16) throw std::runtime_error("Use WAV to preserve 8-bit audio.");
            args << "flac" << "-sample_fmt" << (c.exportBits==16 ? "s16" : "s32")
                 << "-bits_per_raw_sample" << QString::number(c.exportBits);
        }
        else if (video) args << "aac" << "-b:a" << "192k";
        else {
            if (!c.mp3Kbps) throw std::runtime_error("MP3 is unavailable at this source quality. Choose WAV.");
            args << "libmp3lame" << "-b:a" << QString::number(c.mp3Kbps)+"k";
        }
    }
    args << work;
    WorkerProcess encoder;
    encoder.start(QCoreApplication::applicationDirPath() + "/ffmpeg.exe", args);
    if (!encoder.waitForStarted()) throw std::runtime_error("Cannot start bundled FFmpeg.");
    auto fail = [&] {
        auto error = encoder.readAllStandardError().right(600);
        throw std::runtime_error(error.isEmpty() ? "Export failed." : error.constData());
    };
    if (c.media.audio) {
        audioBlocks(c, c.media.rate, c.media.channels, stop, [&](const float* data, int n) {
            if (encoder.write(reinterpret_cast<const char*>(data), qint64(n) * c.media.channels * 4) < 0) fail();
            while (encoder.bytesToWrite() > 262144 && !stop.stop_requested()) {
                encoder.waitForBytesWritten(100);
                if (encoder.state() == QProcess::NotRunning) fail();
            }
        });
    }
    encoder.closeWriteChannel();
    while (encoder.state() != QProcess::NotRunning) {
        if (stop.stop_requested()) encoder.kill();
        encoder.waitForFinished(100);
    }
    if (stop.stop_requested()) return;
    if (encoder.exitStatus() != QProcess::NormalExit || encoder.exitCode()) fail();
    inspect(work);
    if (!MoveFileExW(work.toStdWString().c_str(), path.toStdWString().c_str(), MOVEFILE_REPLACE_EXISTING))
        throw std::runtime_error("Could not replace destination. Check whether it is in use.");
    cleanup.dismiss();
}

