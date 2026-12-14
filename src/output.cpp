#include "media.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <wrl/client.h>
#include <initguid.h>
#include <functiondiscoverykeys_devpkey.h>
#include <algorithm>
#include <chrono>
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
    void write(const float* data, UINT32 count, float volume) {
        BYTE* buffer;
        verify(renderer->GetBuffer(count, &buffer));
        auto samples = reinterpret_cast<float*>(buffer);
        for (UINT32 i=0; i<count*2; ++i) samples[i]=data[i]*volume;
        verify(renderer->ReleaseBuffer(count, 0));
        if (!written) verify(client->Start());
        written += count;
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
          const std::atomic<float>& volume, const QString& deviceId) {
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
    int64_t cycle = 0;
    auto update = [&] {
        UINT32 pending = device.queued();
        auto played = device.written - pending;
        if (cycle) played %= cycle;
        time = std::min(c.end, c.start + played * c.speed / device.rate);
        return device.capacity - pending;
    };
    auto send = [&](const float* data, int count) {
        while (count && !stop.stop_requested()) {
            int n = std::min<int>(count, update());
            if (!n) {
                WaitForSingleObject(device.event, 25);
                continue;
            }
            device.write(data, n, volume.load());
            data += n * 2;
            count -= n;
        }
    };
    // Retain at most four seconds of processed stereo for short repeated selections.
    std::vector<float> cache;
    bool cacheLoop = c.loop && (c.end - c.start) / c.speed <= 4;
    do {
        if (cycle && cacheLoop) send(cache.data(), int(cache.size() / 2));
        else audioBlocks(c, device.rate, 2, stop, [&](const float* p, int n) {
            if (cacheLoop) cache.insert(cache.end(), p, p + 2 * n);
            send(p, n);
        });
        if (!device.written && !stop.stop_requested()) throw std::runtime_error("No audio in this selection.");
        if (c.loop && !cycle) cycle = device.written;
    } while (c.loop && !stop.stop_requested());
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

