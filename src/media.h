#pragma once
#include <QImage>
#include <QList>
#include <QString>
#include <atomic>
#include <functional>
#include <memory>
#include <stop_token>
#include <vector>

struct Media {
    QString path;
    double duration = 0;
    bool audio = false, video = false;
    int rate = 0, channels = 0;
    int bitDepth = 0, lossyKbps = 0;
};

struct MixInput {
    Media source;
    float gain;
    double delaySeconds=0;
};
using Mix = std::vector<MixInput>;
// Null selects the original. An empty mix is intentional silence.
using MixSnapshot = std::shared_ptr<const Mix>;
using LiveMix = std::atomic<MixSnapshot>;

struct Clip {
    Media media;
    double start, end;
    double speed = 1, semitones = 0;
    bool loop = false;
    MixSnapshot mix{};
    int exportBits=24, mp3Kbps=192;
    bool changed() const { return speed != 1 || semitones != 0; }
};

using Samples = std::function<void(const float*, int)>;
struct Peak { float low = 1, high = -1; };
using Peaks = std::vector<Peak>;
struct CodecInfo {
    using Fields=QList<QPair<QString,QString>>;
    Fields file,audio,video;
};
Media inspect(const QString& path,CodecInfo* info=nullptr);
void audioBlocks(const Clip& clip, int rate, int channels, std::stop_token stop, const Samples& send);
void waveform(const Clip&, std::stop_token, std::function<void(Peaks)> publish, bool progressive=true);
void videoFrames(const Media&, std::stop_token, const std::atomic<double>& time,
                 std::function<void(QImage)> display);
struct AudioDevice { QString id, name; };
std::vector<AudioDevice> audioDevices();
struct Tuning {
    int percent, cents;
    bool operator==(const Tuning&) const = default;
};
// Speeds are integer percentages so repeated steps cannot accumulate rounding error.
struct DrillSettings {
    int initial=60, target=100, step=5, repeats=3;
    bool keepLooping=false;
    int bpm=120;
    int targetPass() const { return ((target-initial+step-1)/step)*repeats; }
    int speedAt(int pass) const {
        return pass>=targetPass() ? target : initial+(pass/repeats)*step;
    }
    bool advance(int& pass) const {
        if (pass+1<targetPass()+repeats) ++pass;
        else if (keepLooping) pass=targetPass();
        else return false;
        return true;
    }
};
struct DrillSession {
    DrillSettings settings;
    std::atomic<int> audiblePass{0};
    // Index of the next count-in frame heard, or -1 once playback has begun.
    std::atomic<int> countFrame{-1};
};
struct CountIn {
    static constexpr int rate=48000;
    // Give the output device time to start before the first transient.
    static constexpr int leadIn=rate*3/4;
    int bpm;
    int frame(int beat) const { return leadIn+(beat*60*rate+bpm/2)/bpm; }
    int beatAt(int n) const {
        if (n<0 || n>=frame(4)) return 0;
        if (n<leadIn) return -1;
        for (int beat=1;beat<=4;++beat) if (n<frame(beat)) return beat;
        return 0;
    }
    void render(float* stereo,int start,int frames) const;
};
void play(const Clip&, std::stop_token, std::atomic<double>& time,
          const std::atomic<float>& volume, const QString& deviceId,
          const std::atomic<Tuning>& tuning, DrillSession* drill=nullptr, const LiveMix* live=nullptr);
void saveClip(const Clip&, const QString& path, std::stop_token);
