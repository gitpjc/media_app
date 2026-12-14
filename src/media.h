#pragma once
#include <QImage>
#include <QString>
#include <atomic>
#include <functional>
#include <stop_token>
#include <vector>

struct Media {
    QString path;
    double duration = 0;
    bool audio = false, video = false;
    int rate = 0, channels = 0;
};

struct Clip {
    Media media;
    double start, end;
    double speed = 1, semitones = 0;
    bool loop = false;
    bool changed() const { return speed != 1 || semitones != 0; }
};

using Samples = std::function<void(const float*, int)>;
using Peaks = std::vector<float>;
Media inspect(const QString& path);
void audioBlocks(const Clip& clip, int rate, int channels, std::stop_token stop, const Samples& send);
void waveform(const Media&, std::stop_token, std::function<void(Peaks)> publish);
void videoFrames(const Media&, std::stop_token, const std::atomic<double>& time,
                 std::function<void(QImage)> display);
struct AudioDevice { QString id, name; };
std::vector<AudioDevice> audioDevices();
void play(const Clip&, std::stop_token, std::atomic<double>& time,
          const std::atomic<float>& volume, const QString& deviceId);
void saveClip(const Clip&, const QString& path, std::stop_token);
