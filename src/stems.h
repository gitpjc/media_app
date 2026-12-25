#pragma once
#include "media.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <array>
#include <cmath>
#include <stdexcept>

namespace stems {
inline constexpr int combinedGuitar=7;
inline constexpr int bass=2, vocals=4;
inline constexpr int count=8;
inline constexpr int trackCount=count*2;
inline const std::array<QString,count> names{
    "Guitar (Lead)","Guitar (Rhythm)","Bass","Drums","Vocals","Keyboards","Other instruments","Guitar (Combined)"
};
inline const std::array<QString,count> labels{
    "Guitar-Lead","Guitar-Rhythm","Bass","Drums","Vocals","Keyboards","Other-Instruments","Guitar-Combined"
};
struct Track {
    Media media;
    int level=100;
    bool solo=false, mute=false;
    double offsetMs=0;
    float matchGain=1;
    bool uncertain=false;
    bool generated=false;
    QString model;
};

// The original recording and the actual stem can have different rates
// (for example a 48 kHz recording and a 44.1 kHz model output).
inline int mp3Rate(int limit) {
    for (int hz : {48000,44100,32000,24000,22050,16000,12000,11025,8000})
        if (hz<=limit) return hz;
    return 0;
}

struct ExportLimits {
    int rate=INT_MAX, bits=24, kbps=320;
    void include(const Media& source) {
        rate=std::min(rate,source.rate);
        if (source.bitDepth>0 && source.bitDepth<24)
            bits=std::min(bits,source.bitDepth<16 ? 8 : 16);
        // Zero denotes lossless audio. Unknown lossy bitrate rules out MP3.
        if (source.lossyKbps) kbps=std::min(kbps,source.lossyKbps);
    }
    int mp3Limit() const {
        const int hz=mp3Rate(rate);
        if (!hz) return 0;
        if (hz>=32000) {
            for (int k : {320,256,224,192,160,128,112,96,80,64,56,48,40,32})
                if (k<=kbps) return k;
        } else {
            for (int k : {160,144,128,112,96,80,64,56,48,40,32,24,16,8})
                if (k<=kbps && (hz>=16000 || k<=64)) return k;
        }
        return 0;
    }
};
struct State {
    std::array<Track,trackCount> tracks{};
    int side=0; // 0 = A, 1 = B, 2 = individually chosen sources
    std::array<int,count> preferred{};
    bool match=false;
    bool visible=false, originalWave=true, active=false;
    bool has(int bank) const {
        for (int i=0;i<count;++i) if (tracks[i+bank*count].media.audio) return true;
        return false;
    }
    bool paired(int i) const { return tracks[i%count].media.audio && tracks[i%count+count].media.audio; }
    QString source(int i) const {
        return tracks[i].generated ? "CueSlice" : "Imported";
    }
    QString label(int i) const {
        QString result=names[i%count];
        if (has(1)) {
            result+=" - "+source(i);
            if (paired(i) && source(i%count)==source(i%count+count)) result+=i<count ? " A" : " B";
        }
        return result;
    }
    bool selected(int i) const {
        return side==2 ? (!paired(i) || preferred[i%count]==i/count) : i/count==side;
    }
    int size() const {
        int n=0;
        for (const auto& t : tracks) if (t.media.audio) ++n;
        return n;
    }
    MixSnapshot mix(bool listening=true) const {
        if (!active) return {};
        bool solo=false;
        for (const auto& t : tracks) if (t.media.audio && t.solo) solo=true;
        auto result=std::make_shared<Mix>();
        for (int i=0;i<trackCount;++i) {
            const auto& t=tracks[i];
            if (selected(i) && t.media.audio && !t.mute && t.level && (!solo || t.solo)) {
                float gain=t.level/100.f;
                if (listening && match && paired(i)) gain*=t.matchGain;
                result->push_back({t.media,gain,t.offsetMs/1000});
            }
        }
        return result;
    }
    QJsonObject exportSettings() const {
        QJsonObject settings;
        for (int i=0;i<trackCount;++i) {
            const auto& t=tracks[i];
            if (!t.media.audio) continue;
            QJsonObject track{
                {"source",source(i)},{"offsetMs",t.offsetMs},{"selected",selected(i)},
                {"levelPercent",t.level},{"solo",t.solo},{"mute",t.mute}};
            if (!t.model.isEmpty()) track["model"]=t.model;
            settings.insert(label(i),track);
        }
        return {{"tracks",settings},{"visible",visible},{"showOriginalWaveform",originalWave},{"activeMix",active}};
    }
};

[[noreturn]] inline void error(QString message) { throw std::runtime_error(message.toUtf8().constData()); }

inline Media validate(const QString& path,const Media& source,bool importing=false) {
    QFileInfo file(path);
    auto ext=file.suffix().toLower();
    if (!source.audio || (ext!="wav" && ext!="wave" && ext!="mp3" && ext!="flac") ||
        file.absoluteFilePath().startsWith("//") || !file.isFile() || file==QFileInfo(source.path))
        error("Choose a separate local WAV, FLAC or MP3 stem.\n"+QDir::toNativeSeparators(path));
    Media m;
    try { m=inspect(file.absoluteFilePath()); }
    catch (const std::exception& e) { error(file.fileName()+"\n"+QString::fromUtf8(e.what())); }
    double tolerance=importing ? std::min(5.,source.duration*0.25) : 0.10;
    if (!m.audio || m.video || std::abs(m.duration-source.duration)>tolerance)
        error(QString("%1 must be an aligned audio stem.\nExpected %2 s, found %3 s. "
                      "Use the full recording with its leading silence intact.")
              .arg(file.fileName()).arg(source.duration,0,'f',3).arg(m.duration,0,'f',3));
    return m;
}
}
