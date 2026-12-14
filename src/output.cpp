#include "media.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <wrl/client.h>
#include <initguid.h>
#include <functiondiscoverykeys_devpkey.h>
#include <algorithm>
#include <chrono>
#include <deque>
#include <thread>
#include <QCoreApplication>
#include <QProcess>
#include <QTemporaryFile>
#include <QFileInfo>

using Microsoft::WRL::ComPtr;
using namespace std::chrono_literals;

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
    static constexpr int rate = 48000;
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
          const std::atomic<Tuning>& tuning) {
    if (!c.media.audio) {
        do {
            auto begin = std::chrono::steady_clock::now();
            while (!stop.stop_requested()) {
                double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
                time = std::min(c.end, c.start + elapsed * c.speed);
                if (time >= c.end) break;
                std::this_thread::sleep_for(5ms);
            }
        } while (c.loop && !stop.stop_requested());
        return;
    }
    Output device(deviceId);
    // A new setting can be queued while Windows is still playing the previous one.
    struct Segment { int64_t frame; double start, speed; };
    std::deque<Segment> clock;
    auto update = [&] {
        UINT32 pending = device.queued();
        auto played = device.written - pending;
        while (clock.size()>1 && clock[1].frame<=played) clock.pop_front();
        const auto& s=clock.front();
        time = std::min(c.end, s.start + (played-s.frame)*s.speed/device.rate);
        return device.capacity - pending;
    };
    std::vector<float> cache, transition;
    Tuning active=tuning.load();
    Clip part=c;
    while (!stop.stop_requested()) {
        Tuning requested=tuning.load();
        if (requested!=active) cache.clear();
        active=requested;
        part.speed=active.percent/100.;
        part.semitones=active.cents/100.;
        int64_t first=device.written;
        clock.push_back({first,part.start,part.speed});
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
                if (transition.empty() && count>=fade && tuning.load()!=active && device.written>first) {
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
        else audioBlocks(part,device.rate,2,decode.get_token(),[&](const float* p,int n){
            if (cacheLoop) cache.insert(cache.end(),p,p+2*n);
            send(p,n);
        });
        if (stop.stop_requested()) return;
        if (device.written==first) throw std::runtime_error("No audio in this selection.");
        if (decode.stop_requested()) {
            cache.clear();
            part.start+=(device.written-first)*part.speed/device.rate;
            if (part.start<c.end-0.001) continue;
        }
        if (!c.loop) break;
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
    auto ext = dest.suffix().toLower();
    bool video = ext == "mp4";
    if ((video && !c.media.video) || (!video && (!c.media.audio || (ext != "mp3" && ext != "wav"))))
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
        if (ext == "wav") args << "pcm_s24le";
        else args << (video ? "aac" : "libmp3lame") << "-b:a" << "192k";
    }
    args << work;
    QProcess encoder;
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

