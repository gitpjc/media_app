#pragma once
#include "separation.h"
#include "workerprocess.h"
#include <QCryptographicHash>
#include <QTemporaryDir>
#include <QSaveFile>
#include <cstring>
#include <stop_token>

namespace separation {
using Progress=std::function<void(int,QString)>;
constexpr int rate=44100;
constexpr int frameBytes=2*sizeof(float);
inline qint64 frame(double time) { return qRound64(rate*time); }

struct Engine {
    QString name,revision;
    QList<int> roles;
    // Input and output are stereo 44.1 kHz float blocks on disk.
    std::function<void(const QString&,const QList<int>&,const Models&,std::stop_token,const Progress&)> run;
    Models alternatives{};
    bool available() const { return run && !roles.isEmpty() && !revision.isEmpty(); }
};

inline void checkCancel(std::stop_token stop) {
    if (stop.stop_requested()) stems::error("Generation cancelled.");
}

inline Engine localEngine() {
    const auto app=QCoreApplication::applicationDirPath();
    const auto python=app+"/runtime/python.exe";
    const auto worker=app+"/separate.py";
    for (auto path : {python,worker,app+"/models/5c90dfd2-34c22ccb.th",
                      app+"/runtime/packages/torch/__init__.py",app+"/runtime/packages/demucs/htdemucs.py"})
        if (!QFileInfo(path).isFile()) return {};
    Engine engine;
    engine.name="HTDemucs 6s  ·  Full precision  ·  Local GPU or CPU";
    engine.revision="htdemucs-5c90dfd2-34c22ccb-fp32-ola75-v1";
    engine.roles=demucsRoles;
    auto installed=[&](QStringList files) {
        if (!QFileInfo(app+"/alternatives.py").isFile()) return false;
        for (const auto& file : files)
            if (!QFileInfo(app+"/models/"+file).isFile()) return false;
        return true;
    };
    if (installed({"d12395a8-e57c48e6.th","model.ckpt","model.yaml","scnet_roformer.py"}) &&
        QFileInfo(app+"/bass_guard.py").isFile()) engine.alternatives[stems::bass]=Model::Guard;
    if (installed({"mel.ckpt","mel.py","attend.py","rotary_embedding_torch.py"}))
        engine.alternatives[stems::vocals]=Model::Kim;
    if (installed({"mega.ckpt","mega.yaml","bs_roformer.py","attend.py","rotary_embedding_torch.py"})) {
        engine.alternatives[stems::keyboards]=Model::Mega;
        engine.roles.append(stems::strings);
        if (QFileInfo(app+"/strings_guard.py").isFile())
            engine.alternatives[stems::strings]=Model::StringsGuard;
    }
    engine.run=[app,python,worker](const QString& folder,const QList<int>& roles,const Models& models,
                                   std::stop_token stop,const Progress& report){
        WorkerProcess process;
        process.setWorkingDirectory(folder);
        auto env=QProcessEnvironment::systemEnvironment();
        env.insert("TMP",folder);
        env.insert("TEMP",folder);
        env.insert("TORCH_HOME",folder);
        env.insert("CUDA_CACHE_PATH",app+"/runtime/cuda-cache");
        process.setProcessEnvironment(env);
        QStringList args{"-I","-B","-X","utf8",worker};
        for (int role : roles) {
            auto arg=stems::labels[role];
            if (models[role]==Model::Guard) arg+=":guard";
            if (models[role]==Model::Kim) arg+=":kim";
            if (models[role]==Model::Mega) arg+=":mega";
            if (models[role]==Model::StringsGuard) arg+=":guard";
            args<<arg;
        }
        process.start(python,args,QIODevice::ReadOnly);
        if (!process.waitForStarted(10000)) stems::error("Cannot start local Python. "+process.errorString());
        QString errors;
        auto read=[&]{
            errors=(errors+QString::fromUtf8(process.readAllStandardError())).right(1200);
            while (process.canReadLine()) {
                auto line=QString::fromUtf8(process.readLine()).trimmed();
                bool ok=false;
                auto percent=line.section(' ',0,0).toInt(&ok);
                if (ok) report(qBound(5,percent,96),line.section(' ',1));
            }
        };
        while (process.state()!=QProcess::NotRunning) {
            if (stop.stop_requested()) {
                process.kill();
                process.waitForFinished();
                return;
            }
            process.waitForReadyRead(100);
            read();
        }
        read();
        if (process.exitStatus()!=QProcess::NormalExit || process.exitCode()!=0)
            stems::error("Local separation failed.\n"+errors.trimmed());
    };
    return engine;
}

inline QString keyFor(const Request& request,const QString& revision,std::stop_token stop) {
    QFile source(request.source.path);
    if (!source.open(QIODevice::ReadOnly)) stems::error(source.errorString());
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(revision.toUtf8()+":"+QByteArray::number(frame(request.start))+":"+
                 QByteArray::number(frame(request.end))+":");
    while (!source.atEnd()) {
        checkCancel(stop);
        auto bytes=source.read(1024*1024);
        if (bytes.isEmpty()) stems::error("Could not read the original recording.");
        hash.addData(bytes);
    }
    return QString::fromLatin1(hash.result().toHex());
}

// Keep the original time origin for the mixer, selection exports and video.
// Seeking over the silent sections avoids allocating a full recording in RAM.
inline void alignedWave(const QString& raw,const QString& path,const Request& req,
                        qint64 contextStart,std::stop_token stop) {
    QFile input(raw);
    qint64 first=frame(req.start), last=frame(req.end), bytes=frame(req.source.duration)*frameBytes;
    if (!input.open(QIODevice::ReadOnly) || !input.seek((first-contextStart)*frameBytes))
        stems::error("Missing output from the separation engine.");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) stems::error(file.errorString());
    QDataStream header(&file);
    header.setByteOrder(QDataStream::LittleEndian);
    header.writeRawData("RIFF",4);
    header<<quint32(bytes+36);
    header.writeRawData("WAVEfmt ",8);
    header<<quint32(16)<<quint16(3)<<quint16(2)<<quint32(rate)<<quint32(rate*frameBytes)
          <<quint16(frameBytes)<<quint16(32);
    header.writeRawData("data",4);
    header<<quint32(bytes);
    if (header.status()!=QDataStream::Ok || !file.resize(bytes+44) || !file.seek(44+first*frameBytes))
        stems::error("Unable to allocate the stem file. Check free disk space.");
    qint64 remaining=(last-first)*frameBytes;
    while (remaining>0) {
        checkCancel(stop);
        auto data=input.read(std::min<qint64>(remaining,262144));
        if (data.isEmpty() || data.size()%frameBytes) stems::error("Incomplete separated audio.");
        for (qsizetype i=0;i<data.size();i+=sizeof(float)) {
            float value;
            std::memcpy(&value,data.constData()+i,sizeof(value));
            if (!std::isfinite(value)) stems::error("The separated audio contains invalid samples.");
        }
        if (file.write(data)!=data.size()) stems::error(file.errorString());
        remaining-=data.size();
    }
    if (!file.commit()) stems::error(file.errorString());
}

struct Result {
    std::array<Media,stems::count> outputs;
    bool reused=false;
};

inline Result render(const Request& req,const Engine& engine,const QString& root,
                     std::stop_token stop,const Progress& report) {
    if (!engine.available() || req.roles.isEmpty() || req.start<0 || req.end>req.source.duration ||
        frame(req.end)<=frame(req.start)) stems::error("Choose an available instrument and range.");
    for (int i : req.roles) {
        if (i<0 || i>=stems::count || !engine.roles.contains(i)) stems::error("Instrument unavailable.");
        if (req.models[i]!=defaultModel(i) &&
            (engine.alternatives[i]==Model::Demucs || req.models[i]!=engine.alternatives[i]))
            stems::error("The selected model is unavailable.");
    }
    if (frame(req.source.duration)*frameBytes>0xffffffffLL-36)
        stems::error("This recording exceeds the 4 GB WAV limit per stem.");
    report(1,"Checking cache…");
    const QFileInfo before(req.source.path);
    auto modified=before.lastModified();
    // Hash the recording once. Preserve existing 6s folders and cache each
    // specialist independently of the other instruments in the request.
    auto base=keyFor(req,engine.revision,stop);
    auto revision=[&](Model model) {
        if (model==Model::Guard) return engine.revision+"-sc-34e1d657-ft-e57c48e6-guard-v1";
        if (model==Model::Kim) return QString("mel-kim-87201f4d-ola75-v1");
        if (model==Model::Mega) return QString("mega53-c6282089-keys-v1");
        if (model==Model::StringsGuard) return QString("mega53-c6282089-strings-ht6s-adaptive-v2");
        return engine.revision;
    };
    auto folderFor=[&](Model model) {
        auto key=model==Model::Demucs ? base : QString::fromLatin1(
            QCryptographicHash::hash((base+":"+revision(model)).toUtf8(),QCryptographicHash::Sha256).toHex());
        return root+"/"+key;
    };
    QMap<Model,QString> folders;
    std::vector<std::unique_ptr<QLockFile>> locks;
    for (int i : req.roles) {
        auto model=req.models[i];
        if (folders.contains(model)) continue;
        auto folder=folderFor(model);
        if (QFileInfo(root).isSymLink() || QFileInfo(folder).isSymLink() || !QDir().mkpath(folder))
            stems::error("Cannot create the stem cache.");
        locks.push_back(std::make_unique<QLockFile>(folder+".lock"));
        if (!locks.back()->tryLock()) stems::error("Another job is using this recording. Please retry.");
        folders.insert(model,folder);
    }
    Result result;
    QList<int> missing;
    for (int i : req.roles) {
        auto path=cachePath(folders.value(req.models[i]),i);
        if (!QFileInfo::exists(path)) { missing.append(i); continue; }
        auto cached=stems::validate(path,req.source);
        if (cached.rate!=rate || cached.channels!=2 ||
            QFileInfo(path).size()!=44+frame(req.source.duration)*frameBytes)
            stems::error("Damaged cached stem. Remove it in Manage cached stems and try again.");
        result.outputs[i]=cached;
    }
    if (missing.isEmpty()) { result.reused=true; return result; }
    QTemporaryDir work(root+"/job-XXXXXX");
    if (!work.isValid()) stems::error(work.errorString());
    Clip segment{req.source,std::max(0.,req.start-10),std::min(req.source.duration,req.end+10)};
    auto length=frame(segment.end)-frame(segment.start);
    QStorageInfo storage(root);
    int extra=missing.contains(stems::bass) && req.models[stems::bass]==Model::Guard ? 3 : 0;
    bool guardStrings=missing.contains(stems::strings) && req.models[stems::strings]==Model::StringsGuard;
    if (guardStrings) extra+=4; // Guitar, bowed strings and two refinement buffers.
    qint64 estimate=frameBytes*(length*(missing.size()+1+extra)+frame(req.source.duration)*missing.size());
    if (storage.isValid() && storage.bytesAvailable()<estimate+64*1024*1024)
        stems::error("Not enough free space for the requested stems.");
    report(3,"Reading original audio…");
    QFile raw(work.filePath("input.f32"));
    if (!raw.open(QIODevice::WriteOnly)) stems::error(raw.errorString());
    audioBlocks(segment,rate,2,stop,[&](const float* p,int n){
        qint64 bytes=qint64(n)*frameBytes;
        if (raw.write(reinterpret_cast<const char*>(p),bytes)!=bytes) stems::error(raw.errorString());
    });
    checkCancel(stop);
    if (!raw.size() || !raw.resize(length*frameBytes) || !raw.flush()) stems::error("Cannot prepare the selected audio.");
    raw.close();
    // A partial cache lacks context outside the selected range. Only reuse full tracks.
    if (guardStrings && !req.partial()) {
        for (int role : {stems::combinedGuitar,stems::strings}) {
            auto path=cachePath(folderFor(defaultModel(role)),role);
            QFileInfo file(path);
            if (!file.isFile() || file.isSymLink() || QFileInfo(file.absolutePath()).isSymLink() ||
                file.size()!=44+length*frameBytes) continue;
            auto input=stems::validate(path,req.source);
            if (input.rate==rate && input.channels==2 && input.bitDepth==32 &&
                !QFile::copy(path,work.filePath(stems::labels[role]+".wav")))
                stems::error("Cannot stage cached guitar reduction inputs.");
            checkCancel(stop);
        }
    }
    engine.run(work.path(),missing,req.models,stop,report);
    checkCancel(stop);
    if (QFileInfo(req.source.path).lastModified()!=modified) stems::error("The recording changed during processing.");
    report(97,"Checking results…");
    for (int i : missing) {
        QString path=cachePath(work.path(),i);
        alignedWave(work.filePath(stems::labels[i]+".f32"),path,req,frame(segment.start),stop);
        result.outputs[i]=stems::validate(path,req.source);
    }
    checkCancel(stop);
    for (auto [model,folder] : folders.asKeyValueRange()) {
        if (std::none_of(missing.begin(),missing.end(),[&](int i){ return req.models[i]==model; })) continue;
        QJsonObject meta{{"cacheKey",QFileInfo(folder).fileName()},{"name",before.fileName()},
            {"range",req.span()},{"engine",revision(model)},{"model",modelName(model)}};
        QSaveFile manifest(folder+"/manifest.json");
        auto json=QJsonDocument(meta).toJson();
        if (!manifest.open(QIODevice::WriteOnly) || manifest.write(json)!=json.size() || !manifest.commit())
            stems::error("Could not write the cache index.");
    }
    for (int i : missing) {
        auto& file=result.outputs[i].path;
        auto target=cachePath(folders.value(req.models[i]),i);
        if (!QFile::rename(file,target)) stems::error("Could not publish the generated stem.");
        file=target;
    }
    return result;
}
}
