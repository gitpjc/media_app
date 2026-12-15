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
inline constexpr int count=8;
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
    std::array<Track,count> tracks{};
    bool visible=false, originalWave=true, active=false;
    int size() const {
        int n=0;
        for (const auto& t : tracks) if (t.media.audio) ++n;
        return n;
    }
    MixSnapshot mix() const {
        if (!active) return {};
        bool solo=false;
        for (const auto& t : tracks) if (t.media.audio && t.solo) solo=true;
        auto result=std::make_shared<Mix>();
        for (const auto& t : tracks)
            if (t.media.audio && !t.mute && t.level && (!solo || t.solo))
                result->push_back({t.media,t.level/100.f});
        return result;
    }
    QJsonObject json(const QString& source) const {
        QDir dir=QFileInfo(source).absoluteDir();
        QJsonObject files;
        for (int i=0;i<count;++i) {
            const auto& t=tracks[i];
            if (!t.media.audio) continue;
            files.insert(names[i],QJsonObject{{"file",dir.relativeFilePath(QFileInfo(t.media.path).absoluteFilePath())},
                {"levelPercent",t.level},{"solo",t.solo},{"mute",t.mute}});
        }
        return {{"tracks",files},{"visible",visible},{"showOriginalWaveform",originalWave},{"activeMix",active}};
    }
};

[[noreturn]] inline void error(QString message) { throw std::runtime_error(message.toUtf8().constData()); }

inline Media validate(const QString& path,const Media& source) {
    QFileInfo file(path);
    auto ext=file.suffix().toLower();
    if (!source.audio || (ext!="wav" && ext!="wave" && ext!="mp3" && ext!="flac") ||
        file.absoluteFilePath().startsWith("//") || !file.isFile() || file==QFileInfo(source.path))
        error("Choose a separate local WAV, FLAC or MP3 stem.\n"+QDir::toNativeSeparators(path));
    Media m;
    try { m=inspect(file.absoluteFilePath()); }
    catch (const std::exception& e) { error(file.fileName()+"\n"+QString::fromUtf8(e.what())); }
    if (!m.audio || m.video || std::abs(m.duration-source.duration)>0.10)
        error(QString("%1 must be an aligned audio stem.\nExpected %2 s, found %3 s. "
                      "Use the full recording with its leading silence intact.")
              .arg(file.fileName()).arg(source.duration,0,'f',3).arg(m.duration,0,'f',3));
    return m;
}

inline State restore(const QJsonObject& root,const Media& source) {
    State result;
    if (!root.contains("mixer")) return result;
    auto obj=root["mixer"].toObject();
    auto files=obj["tracks"].toObject();
    auto flag=[](QJsonValue v){
        if (!v.isBool()) error("Invalid mixer flag.");
        return v.toBool();
    };
    result.visible=flag(obj["visible"]);
    result.originalWave=flag(obj["showOriginalWaveform"]);
    result.active=flag(obj["activeMix"]);
    for (int i=0;i<count;++i) {
        if (!files.contains(names[i])) continue;
        auto item=files[names[i]].toObject();
        QString path=QDir::fromNativeSeparators(item["file"].toString());
        if (path.isEmpty() || path.startsWith("//")) error("Invalid stem path.");
        auto& t=result.tracks[i];
        t.media=validate(QFileInfo(source.path).absoluteDir().absoluteFilePath(path),source);
        for (int j=0;j<i;++j)
            if (QFileInfo(result.tracks[j].media.path)==QFileInfo(t.media.path)) error("Duplicate stem in configuration.");
        t.level=item["levelPercent"].toInt(-1);
        if (t.level<0 || t.level>100) error("Stem levels must be between 0 and 100.");
        t.solo=flag(item["solo"]);
        t.mute=flag(item["mute"]);
    }
    if (!result.size() || files.size()!=result.size()) error("Missing or unrecognised mixer tracks.");
    return result;
}
}
