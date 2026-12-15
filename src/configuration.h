#pragma once
#include "media.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <cmath>
#include <stdexcept>

namespace config {
inline const QString marker = "-CueSplice.json";

inline bool supportedExtension(QString ext) {
    ext=ext.toLower();
    return ext=="mp3" || ext=="wav" || ext=="wave" || ext=="flac" || ext=="mp4";
}

inline bool isConfiguration(const QString& path) {
    QFileInfo file(path);
    return path.endsWith(marker,Qt::CaseInsensitive) ||
           (supportedExtension(file.suffix()) && file.completeBaseName().endsWith(marker,Qt::CaseInsensitive));
}

inline QString pathFor(const QString& mediaPath) {
    QFileInfo file(mediaPath);
    return file.absoluteDir().filePath(file.completeBaseName()+marker);
}

[[noreturn]] inline void fail(const QString& message) {
    throw std::runtime_error(message.toUtf8().constData());
}

// Only accept a known extension from JSON. The recording stays beside the configuration.
inline QString mediaFor(const QString& path,const QJsonObject& root) {
    QFileInfo file(path);
    bool legacy=supportedExtension(file.suffix());
    QString stem=(legacy ? file.completeBaseName() : file.fileName()).chopped(marker.size());
    if (stem.isEmpty()) fail("The configuration filename needs a recording name.");
    QString ext=legacy ? file.suffix() : root["mediaExtension"].toString();
    if (!supportedExtension(ext)) fail("Missing or invalid mediaExtension. Expected mp3, wav, wave, flac or mp4.");
    QString media=file.absoluteDir().filePath(stem+"."+ext);
    if (!QFileInfo(media).isFile())
        fail("The recording for this configuration is missing.\n\nExpected file:\n"+
             QDir::toNativeSeparators(media)+"\n\nPlace the recording beside the configuration and try again.");
    return media;
}

struct Settings {
    double speed=1, start=0, end=0;
    int semitones=0, cents=0;
    bool loop=false, applyOnSave=false;
    DrillSettings drill{};
};

inline QJsonObject document(const QString& mediaPath,const Settings& s,const QJsonObject& mixer={}) {
    const QString ext=QFileInfo(mediaPath).suffix();
    if (!supportedExtension(ext)) fail("Unsupported recording extension.");
    const auto& d=s.drill;
    QJsonObject root{
        {"formatVersion","2.0.0"},
        {"mediaExtension",ext},
        {"playback",QJsonObject{{"speed",s.speed},{"semitones",s.semitones},{"cents",s.cents},
                                {"applySpeedAndPitchOnSave",s.applyOnSave}}},
        {"selection",QJsonObject{{"startSeconds",s.start},{"endSeconds",s.end},{"loop",s.loop}}},
        {"drill",QJsonObject{{"startingSpeed",d.initial/100.},{"targetSpeed",d.target/100.},
                             {"speedIncrease",d.step/100.},{"repeatsPerSpeed",d.repeats},
                             {"keepLoopingAtTarget",d.keepLooping},{"countInBpm",d.bpm}}}
    };
    if (!mixer.isEmpty()) root.insert("mixer",mixer);
    return root;
}

inline void writeJson(const QString& path,const QJsonObject& root) {
    auto bytes=QJsonDocument(root).toJson(QJsonDocument::Indented);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes)!=bytes.size() || !file.commit())
        fail("Cannot save "+QDir::toNativeSeparators(path)+"\n"+file.errorString());
}

inline void write(const QString& mediaPath,const Settings& s,const QJsonObject& mixer={}) {
    writeJson(pathFor(mediaPath),document(mediaPath,s,mixer));
}

inline QJsonObject read(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) fail(file.errorString());
    if (file.size()>65536) fail("This configuration exceeds 64 KiB. Check that it is a CueSlice JSON file.");
    QJsonParseError error;
    auto root=QJsonDocument::fromJson(file.readAll(),&error).object();
    if (error.error!=QJsonParseError::NoError) fail("Invalid configuration JSON. "+error.errorString());
    if (root["formatVersion"]!="1.0.0" && root["formatVersion"]!="2.0.0")
        fail("Unrecognised CueSlice configuration version.");
    return root;
}

inline Settings settings(const QJsonObject& root,double duration) {
    auto playback=root["playback"].toObject();
    auto range=root["selection"].toObject();
    auto drill=root["drill"].toObject();
    auto number=[](const QJsonObject& group,QString key,double low,double high) {
        auto value=group.value(key);
        if (!value.isDouble() || value.toDouble()<low || value.toDouble()>high)
            fail(QString("Expected %1 between %2 and %3.").arg(key).arg(low).arg(high));
        return value.toDouble();
    };
    auto integer=[&](const QJsonObject& group,QString key,int low,int high,int factor=1) {
        double value=number(group,key,double(low)/factor,double(high)/factor)*factor;
        if (std::abs(value-std::round(value))>1e-8) fail("Invalid precision for "+key+".");
        return qRound(value);
    };
    auto flag=[](const QJsonObject& group,QString key) {
        if (!group.value(key).isBool()) fail("Expected true or false for "+key+".");
        return group.value(key).toBool();
    };
    Settings s{};
    s.speed=integer(playback,"speed",50,200,100)/100.;
    s.semitones=integer(playback,"semitones",-12,12);
    s.cents=integer(playback,"cents",-99,99);
    s.applyOnSave=flag(playback,"applySpeedAndPitchOnSave");
    s.start=number(range,"startSeconds",0,duration);
    s.end=number(range,"endSeconds",s.start,duration);
    s.loop=flag(range,"loop");
    if (s.loop && s.end-s.start<0.000999) fail("Looping requires a non-empty selection.");
    auto& d=s.drill;
    d.initial=integer(drill,"startingSpeed",50,199,100);
    d.target=integer(drill,"targetSpeed",d.initial+1,200,100);
    d.step=integer(drill,"speedIncrease",1,150,100);
    d.repeats=integer(drill,"repeatsPerSpeed",1,999);
    d.keepLooping=flag(drill,"keepLoopingAtTarget");
    d.bpm=integer(drill,"countInBpm",30,240);
    return s;
}
}
