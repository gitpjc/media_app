#pragma once
#include "configuration.h"
#include "stems.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QTemporaryFile>

namespace sessions {
inline const QString suffix="-CueSlice-session.json";
inline const QString folderSuffix=" (CueSlice Session)";
inline bool isSession(const QString& path) { return path.endsWith(suffix,Qt::CaseInsensitive); }

struct Snapshot {
    QJsonObject practice;
    Media original;
    stems::State mixer;
    double position=0, offset=0, span=0;
    int scroll=0, pass=-1, countFrame=-1;
    QList<int> split;
};

struct Cancelled {};
using Progress=std::function<void(QString)>;
using Locate=std::function<QString(QString)>;

inline QString digest(const QString& path,const Progress& progress,QFile* copy=nullptr) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) config::fail("Cannot read "+path+"\n"+file.errorString());
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray buffer(1024*1024,Qt::Uninitialized);
    const auto name=QFileInfo(path).fileName();
    for (;;) {
        progress(name);
        auto n=file.read(buffer.data(),buffer.size());
        if (n<0) config::fail("Cannot read "+path);
        if (!n) break;
        hash.addData(QByteArrayView(buffer.constData(),n));
        if (copy && copy->write(buffer.constData(),n)!=n) config::fail("Cannot copy "+name+"\n"+copy->errorString());
    }
    return QString::fromLatin1(hash.result().toHex());
}

// Store only filenames. On subsequent saves reuse identical media and commit the JSON last.
inline void write(const QString& path,const Snapshot& s,const Progress& progress,std::stop_token stop) {
    QFileInfo dest(path);
    QDir folder=dest.absoluteDir();
    QJsonArray previous;
    if (dest.exists()) previous=config::read(path)["mixer"].toObject()["tracks"].toArray();
    auto asset=[&](const Media& media,QString role,bool generated=false) {
        QFileInfo input(media.path);
        if (!input.isFile()) config::fail("Missing media: "+media.path);
        auto sha=digest(media.path,progress);
        stems::ExportLimits limits;
        limits.include(s.original);
        limits.include(media);
        bool encode=generated && input.suffix().toLower()!="flac";
        auto ext=encode ? (limits.bits<16 ? QString("wav") : QString("flac")) : input.suffix().toLower();
        QString name,target;
        // A changed track must not overwrite audio referenced by the last good save.
        for (int number=1;;++number) {
            auto extra=number==1 ? QString() : QString(" (%1)").arg(number);
            name=role.isEmpty() ? input.fileName() : role+extra+"."+ext;
            target=folder.filePath(name);
            QFileInfo existing(target);
            if (existing.isSymLink()) config::fail("Choose a session folder without file links.");
            if (!existing.exists()) break;
            if (!role.isEmpty() && name.compare(QFileInfo(s.original.path).fileName(),Qt::CaseInsensitive)==0) continue;
            if (existing.isFile()) {
                if (!encode && (input==existing || digest(target,progress)==sha))
                    return QJsonObject{{"file",name},{"sha256",sha}};
                if (encode) for (auto old : previous) {
                    auto item=old.toObject();
                    if (item["file"]==name && item["generatedFromSha256"]==sha &&
                        item["sha256"]==digest(target,progress))
                        return QJsonObject{{"file",name},{"sha256",item["sha256"]},{"generatedFromSha256",sha}};
                }
            }
            if (role.isEmpty()) config::fail("A different file already uses "+name+". Choose Save session as.");
        }
        if (encode) {
            // Store the full dry track. Timing, gain and practice effects are restored separately.
            QTemporaryDir stage(folder.filePath(".encode-XXXXXX"));
            if (!stage.isValid()) config::fail("Cannot write to "+folder.path());
            auto temp=stage.filePath(name);
            Clip clip{media,0,media.duration};
            clip.mix=std::make_shared<Mix>(Mix{{media,1.f}});
            clip.media.rate=limits.rate;
            clip.exportBits=limits.bits;
            progress(name);
            saveClip(clip,temp,stop);
            if (stop.stop_requested()) throw Cancelled{};
            auto encoded=digest(temp,progress);
            if (!QFile::rename(temp,target)) config::fail("Cannot save "+name);
            return QJsonObject{{"file",name},{"sha256",encoded},{"generatedFromSha256",sha}};
        } else {
            QTemporaryFile temp(folder.filePath(".copy-XXXXXX"));
            if (!temp.open()) config::fail("Cannot write to "+folder.path());
            if (digest(media.path,progress,&temp)!=sha || !temp.flush())
                config::fail("Could not verify the copy of "+input.fileName());
            if (!temp.rename(target)) config::fail("Cannot save "+name+"\n"+temp.errorString());
            temp.setAutoRemove(false);
        }
        return QJsonObject{{"file",name},{"sha256",sha}};
    };
    auto root=s.practice;
    root["sessionVersion"]="1.0.0";
    root["appVersion"]=APP_VERSION;
    auto now=QDateTime::currentDateTime();
    root["savedAtLocal"]=now.toOffsetFromUtc(now.offsetFromUtc()).toString(Qt::ISODateWithMs);
    root["recording"]=asset(s.original,{});
    root["positionSeconds"]=s.position;
    root["drillPass"]=s.pass;
    root["countInFrame"]=s.countFrame;
    QJsonArray sizes;
    for (int size : s.split) sizes.append(size);
    root["view"]=QJsonObject{{"offsetSeconds",s.offset},{"visibleSeconds",s.span},
                             {"trackScroll",s.scroll},{"splitterSizes",sizes}};
    auto& m=s.mixer;
    QJsonArray tracks;
    QJsonObject preferred;
    for (int i=0;i<stems::trackCount;++i) {
        int role=i%stems::count;
        if (i<stems::count) preferred[stems::names[i]]=stems::bankName(m.preferred[i]);
        auto& t=m.tracks[i];
        if (!t.media.audio) continue;
        QString bank=stems::bankName(i/stems::count);
        QString label=m.source(i)+"-"+stems::labels[role];
        if (m.duplicateOrigin(i)) label+="-"+bank;
        auto item=asset(t.media,label,t.generated);
        item["bank"]=bank;
        item["instrument"]=stems::names[role];
        item["source"]=m.source(i);
        if (!t.model.isEmpty()) item["model"]=t.model;
        item["levelPercent"]=t.level;
        item["solo"]=t.solo;
        item["mute"]=t.mute;
        item["offsetMs"]=t.offsetMs;
        item["matchGain"]=t.matchGain;
        item["checkTiming"]=t.uncertain;
        tracks.append(item);
    }
    root["mixer"]=QJsonObject{{"visible",m.visible},{"activeMix",m.active},
        {"showOriginalWaveform",m.originalWave},{"matchLoudness",m.match},
        {"mode",m.side==stems::customMode ? QString("Custom") : stems::bankName(m.side)},
        {"customSources",preferred},{"tracks",tracks}};
    progress(dest.fileName());
    config::writeJson(path,root);
}

// New packages become visible as a unit. Cancelling leaves no incomplete session folder.
inline void save(const QString& path,const Snapshot& s,bool create,const Progress& progress,std::stop_token stop={}) {
    QFileInfo info(path);
    if (!create) {
        if (!info.isFile() || info.isSymLink()) config::fail("Session moved. Use Save session as.");
        write(path,s,progress,stop);
        return;
    }
    auto target=info.absolutePath();
    if (QFileInfo::exists(target)) config::fail("This folder already exists. Choose a new session name.");
    QTemporaryDir stage(QFileInfo(target).absoluteDir().filePath(".cueslice-XXXXXX"));
    if (!stage.isValid()) config::fail("Cannot create the session folder. "+stage.errorString());
    write(stage.filePath(info.fileName()),s,progress,stop);
    if (!QDir().rename(stage.path(),target)) config::fail("Cannot create "+target);
    stage.setAutoRemove(false);
}

inline double number(const QJsonObject& obj,QString key,double low,double high) {
    auto v=obj[key];
    if (!v.isDouble() || v.toDouble()<low || v.toDouble()>high) config::fail("Invalid session value: "+key);
    return v.toDouble();
}
inline int integer(const QJsonObject& obj,QString key,int low,int high) {
    double n=number(obj,key,low,high);
    if (n!=int(n)) config::fail("Expected an integer for "+key);
    return int(n);
}
inline bool flag(const QJsonObject& obj,QString key) {
    if (!obj[key].isBool()) config::fail("Invalid session flag: "+key);
    return obj[key].toBool();
}

inline Snapshot read(const QString& path,CodecInfo& info,const Locate& locate,const Progress& progress) {
    auto root=config::read(path);
    if (root["sessionVersion"]!="1.0.0") config::fail("Unrecognised CueSlice session.");
    QDir folder=QFileInfo(path).absoluteDir();
    auto resolve=[&](QJsonObject item) {
        auto name=item["file"].toString();
        if (name.contains('/') || name.contains('\\') || name.contains(':') ||
            !config::supportedExtension(QFileInfo(name).suffix()) || item["sha256"].toString().size()!=64)
            config::fail("Invalid session media filename or checksum.");
        auto local=folder.filePath(name);
        if (!QFileInfo(local).isFile() || QFileInfo(local).isSymLink()) {
            local=locate(name);
            if (local.isEmpty()) throw Cancelled{};
        }
        if (digest(local,progress)!=item["sha256"].toString())
            config::fail(name+" does not match the saved session. Restore the original file and try again.");
        return local;
    };
    Snapshot s;
    s.original=inspect(resolve(root["recording"].toObject()),&info);
    double duration=s.original.duration;
    auto settings=config::settings(root,duration);
    s.practice=config::document(s.original.path,settings);
    s.position=number(root,"positionSeconds",0,duration);
    s.pass=integer(root,"drillPass",-1,settings.drill.targetPass()+settings.drill.repeats-1);
    s.countFrame=integer(root,"countInFrame",-1,CountIn{settings.drill.bpm}.frame(4));
    if (s.pass>=0 && settings.end-settings.start<0.000999) config::fail("Missing drill selection.");
    auto view=root["view"].toObject();
    s.offset=number(view,"offsetSeconds",0,duration);
    s.span=number(view,"visibleSeconds",0,duration);
    s.scroll=integer(view,"trackScroll",0,100000);
    auto sizes=view["splitterSizes"].toArray();
    if (sizes.size()!=2) config::fail("Invalid mixer layout.");
    for (auto size : sizes) s.split.append(qBound(0,size.toInt(),100000));
    auto obj=root["mixer"].toObject();
    auto& m=s.mixer;
    m.visible=flag(obj,"visible");
    m.originalWave=flag(obj,"showOriginalWaveform");
    m.active=flag(obj,"activeMix");
    m.match=flag(obj,"matchLoudness");
    auto mode=obj["mode"].toString();
    if (mode!="A" && mode!="B" && mode!="C" && mode!="Custom") config::fail("Invalid comparison mode.");
    m.side=mode=="A" ? 0 : mode=="B" ? 1 : mode=="C" ? 2 : stems::customMode;
    auto custom=obj["customSources"].toObject();
    for (int i=0;i<stems::count;++i) m.preferred[i]=custom[stems::names[i]]=="C" ? 2 : custom[stems::names[i]]=="B";
    auto tracks=obj["tracks"].toArray();
    if (!obj["tracks"].isArray() || tracks.size()>stems::trackCount) config::fail("Invalid track list.");
    for (auto entry : tracks) {
        auto item=entry.toObject();
        auto role=std::find(stems::names.begin(),stems::names.end(),item["instrument"].toString());
        auto bank=item["bank"].toString();
        if (role==stems::names.end() || (bank!="A" && bank!="B" && bank!="C")) config::fail("Unknown instrument or source.");
        auto& track=m.tracks[size_t(role-stems::names.begin())+(bank=="C" ? 2 : bank=="B")*stems::count];
        if (track.media.audio) config::fail("Duplicate session track.");
        track.media=stems::validate(resolve(item),s.original,true);
        track.generated=item["source"]=="CueSlice";
        track.model=item["model"].toString().simplified().left(80);
        track.level=integer(item,"levelPercent",0,100);
        track.solo=flag(item,"solo");
        track.mute=flag(item,"mute");
        track.offsetMs=number(item,"offsetMs",-10000,10000);
        track.matchGain=float(number(item,"matchGain",0,1));
        track.uncertain=flag(item,"checkTiming");
    }
    if (m.active && !m.size()) config::fail("The active mix has no stems.");
    return s;
}
}
