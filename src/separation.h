#pragma once
#include "stems.h"
#include "timeline.h"
#include "rounded.h"
#include <QtWidgets>

namespace separation {
inline const QList<int> demucsRoles{stems::combinedGuitar,stems::bass,stems::drums,
                                    stems::vocals,stems::keyboards,stems::otherInstruments};
enum class Model { Demucs, Guard, Kim, Mega, StringsGuard };
inline Model defaultModel(int role) {
    return role==stems::strings ? Model::Mega : Model::Demucs;
}
inline QString modelName(Model model) {
    if (model==Model::Guard) return "SC Guitar Guard";
    if (model==Model::Kim) return "Mel-Band RoFormer (Kim)";
    if (model==Model::Mega) return "MVSep Mega 53";
    if (model==Model::StringsGuard) return "Adaptive Pre-Guard 2";
    return "HTDemucs 6s";
}
using Models=std::array<Model,stems::count>;
struct Request {
    Media source;
    double start=0,end=0;
    QList<int> roles;
    Models models{};
    int bank=0;
    bool partial() const { return start>0 || end<source.duration; }
    QString span() const {
        return partial() ? stamp(start)+" – "+stamp(end) : QString("Entire recording");
    }
};

inline bool choose(QWidget* owner,Request& request,double start,double end,const QList<int>& available,
                   const Models& alternatives,const stems::State& mixer) {
    QDialog dialog(owner);
    dialog.setWindowTitle("Generate stems");
    auto layout=new QVBoxLayout(&dialog);
    layout->setContentsMargins(22,18,22,18);
    layout->setSpacing(12);
    auto title=new QLabel("Generate instrument stems");
    title->setObjectName("historyTitle");
    layout->addWidget(title);
    auto file=new QLabel;
    file->setTextFormat(Qt::PlainText);
    file->setToolTip(QDir::toNativeSeparators(request.source.path));
    file->setText(file->fontMetrics().elidedText(QFileInfo(request.source.path).fileName(),Qt::ElideMiddle,450));
    layout->addWidget(file);
    auto range=new QComboBox;
    range->setAccessibleName("Processing range");
    range->addItem("Entire recording");
    if (end-start>=0.000999) range->addItem("Current selection   "+stamp(start)+" – "+stamp(end));
    layout->addWidget(range);
    auto instruments=new QGridLayout;
    instruments->setVerticalSpacing(10);
    instruments->setHorizontalSpacing(20);
    layout->addLayout(instruments);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto run=buttons->addButton("Generate stems",QDialogButtonBox::AcceptRole);
    run->setObjectName("primary");
    run->setEnabled(false);
    std::array<QCheckBox*,stems::count> boxes{};
    auto changed=[&]{
        run->setEnabled(std::any_of(available.begin(),available.end(),[&](int i){return boxes[i]->isChecked();}));
    };
    instruments->addWidget(new QLabel("<b>Instrument</b>"),0,0);
    instruments->addWidget(new QLabel("<b>Separation model</b>"),0,1);
    instruments->setColumnStretch(1,1);
    std::array<QComboBox*,stems::count> choices{};
    int index=0;
    auto roles=demucsRoles;
    roles.insert(roles.indexOf(stems::otherInstruments),stems::strings);
    for (int i : roles+QList<int>{0,1}) {
        auto b=new StemCheckBox(stems::names[i]);
        boxes[i]=b;
        b->setEnabled(available.contains(i));
        if (!b->isEnabled()) b->setToolTip("This instrument is unavailable with the installed model.");
        if (index<roles.size()) {
            instruments->addWidget(b,index+1,0);
            if (i==stems::bass || i==stems::vocals || i==stems::keyboards || i==stems::strings) {
                auto box=choices[i]=new QComboBox;
                box->setObjectName(stems::labels[i]+"Model");
                box->setAccessibleName(stems::names[i]+" separation model");
                box->addItem(modelName(defaultModel(i)));
                if (alternatives[i]!=Model::Demucs) box->addItem(modelName(alternatives[i]));
                else box->setToolTip("No alternative model is installed for this instrument.");
                box->setEnabled(b->isEnabled() && box->count()>1);
                instruments->addWidget(box,index+1,1);
            } else {
                auto label=new QLabel(modelName(defaultModel(i)));
                label->setEnabled(b->isEnabled());
                label->setIndent(10);
                instruments->addWidget(label,index+1,1);
            }
        } else instruments->addWidget(b,roles.size()+1,i);
        ++index;
        QObject::connect(b,&QCheckBox::toggled,&dialog,changed);
    }
    auto actions=new QHBoxLayout;
    for (bool all : {true,false}) {
        auto b=new Rounded<QPushButton>(all ? "Select all" : "Clear all");
        actions->addWidget(b);
        QObject::connect(b,&QPushButton::clicked,&dialog,[&,all]{for (int i : available) boxes[i]->setChecked(all);});
    }
    actions->addStretch();
    layout->addLayout(actions);
    auto reset=new Rounded<QPushButton>("Reset models");
    actions->addWidget(reset);
    QObject::connect(reset,&QPushButton::clicked,&dialog,[&]{
        for (auto box : choices) if (box) box->setCurrentIndex(0);
    });
    if (mixer.size()) {
        auto destination=new QComboBox;
        destination->setAccessibleName("Mixer destination");
        for (int bank=0;bank<stems::banks;++bank)
            destination->addItem("Generate into source "+stems::bankName(bank));
        for (int i=0;i<stems::count;++i)
            if (mixer.tracks[i].model=="Moises AI") request.bank=mixer.has(1) && !mixer.has(2) ? 2 : 1;
        destination->setCurrentIndex(request.bank);
        QObject::connect(destination,&QComboBox::currentIndexChanged,&dialog,[&](int bank){request.bank=bank;});
        layout->addWidget(destination);
    }
    auto note=new QLabel;
    note->setTextFormat(Qt::PlainText);
    note->setMinimumWidth(440);
    note->setWordWrap(true);
    auto explain=[&]{
        QString scope=range->currentIndex() ? "New stems are silent outside the selected range." :
                                              "New stems cover the entire original recording.";
        const QString keys=choices[stems::keyboards]->currentIndex()==1
            ? "Mega 53 extracts keyboards, including organ."
            : "HTDemucs uses the piano stem for Keyboards.";
        const QString strings=choices[stems::strings]->currentIndex()==1
            ? "Experimental guitar reduction uses Mega 53 and HTDemucs 6s. Some string notes may sound softer."
            : "Strings targets bowed instruments. Some sounds may also appear in Guitar or Other instruments.";
        note->setText(scope+"\n"+keys+"\n"+strings+
                            "\nLocal processing  ·  Full precision  ·  GPU or CPU");
    };
    QObject::connect(range,&QComboBox::currentIndexChanged,&dialog,explain);
    QObject::connect(choices[stems::keyboards],&QComboBox::currentIndexChanged,&dialog,explain);
    QObject::connect(choices[stems::strings],&QComboBox::currentIndexChanged,&dialog,explain);
    explain();
    layout->addWidget(note);
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if (dialog.exec()!=QDialog::Accepted) return false;
    request.start=range->currentIndex() ? start : 0;
    request.end=range->currentIndex() ? end : request.source.duration;
    for (int i : available) if (boxes[i]->isChecked()) {
        request.roles.append(i);
        request.models[i]=choices[i] && choices[i]->currentIndex()==1 ? alternatives[i] : defaultModel(i);
    }
    return !request.roles.isEmpty();
}

inline QString cacheRoot() { return QCoreApplication::applicationDirPath()+"/cache/stems"; }

inline QString cachePath(const QString& folder,int i) { return folder+"/"+stems::labels[i]+".wav"; }

inline void manage(QWidget* parent,const QString& root,const stems::State& state,const Media& media) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Manage cached stems");
    auto layout=new QVBoxLayout(&dialog);
    layout->setContentsMargins(18,16,18,16);
    auto list=new QTreeWidget;
    list->setStyleSheet("QTreeWidget::item {padding:6px;} QHeaderView::section {padding:6px;}");
    list->setRootIsDecorated(false);
    list->setHeaderLabels({"Recording","Range","Stems","Size","Status","Model"});
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->setMinimumSize(730,240);
    list->header()->setSectionResizeMode(0,QHeaderView::Stretch);
    for (int i=1;i<6;++i) list->header()->setSectionResizeMode(i,QHeaderView::ResizeToContents);
    layout->addWidget(list);
    auto message=new QLabel;
    layout->addWidget(message);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Close);
    auto remove=buttons->addButton("Delete selected",QDialogButtonBox::DestructiveRole);
    layout->addWidget(buttons);
    auto reload=[&]{
        list->clear();
        qint64 total=0;
        for (const auto& entry : QDir(root).entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks)) {
            if (!QRegularExpression("^[a-f0-9]{64}$").match(entry.fileName()).hasMatch()) continue;
            QString folder=entry.absoluteFilePath();
            QFile file(folder+"/manifest.json");
            if (!file.open(QIODevice::ReadOnly) || file.size()>16384) continue;
            auto meta=QJsonDocument::fromJson(file.readAll()).object();
            if (meta["cacheKey"].toString()!=entry.fileName()) continue;
            int n=0;
            qint64 size=0;
            bool used=false;
            for (int i=0;i<stems::count;++i) {
                QFileInfo audio(cachePath(folder,i));
                if (!audio.isFile() || audio.isSymLink()) continue;
                ++n;
                size+=audio.size();
                used|=audio==QFileInfo(media.path);
                for (const auto& t : state.tracks) if (t.media.audio && audio==QFileInfo(t.media.path)) used=true;
            }
            total+=size;
            auto item=new QTreeWidgetItem(list,{meta["name"].toString(),meta["range"].toString(),
                QString::number(n),QLocale().formattedDataSize(size),used ? "In use" : "Cached",
                meta["model"].toString(modelName(Model::Demucs))});
            item->setData(0,Qt::UserRole,folder);
            if (used) item->setFlags(item->flags() & ~Qt::ItemIsSelectable);
        }
        message->setText(list->topLevelItemCount() ? QLocale().formattedDataSize(total)+" in use on disk. Open tracks are protected." :
                                                     "No generated stems are cached.");
        remove->setEnabled(false);
    };
    QObject::connect(list,&QTreeWidget::itemSelectionChanged,&dialog,[&]{remove->setEnabled(!list->selectedItems().isEmpty());});
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{
        if (QMessageBox::question(&dialog,"Delete cached stems?",
            "Delete the selected cached results? You can generate these stems again later.",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        bool failed=false;
        for (auto item : list->selectedItems()) {
            QString folder=item->data(0,Qt::UserRole).toString();
            if (QFileInfo(folder).isSymLink()) continue;
            QLockFile lock(folder+".lock");
            if (!lock.tryLock()) { failed=true; continue; }
            // Only remove known cache files. Never recursively remove a directory.
            bool ok=true;
            for (int i=0;i<stems::count;++i) {
                QString path=cachePath(folder,i);
                if (QFileInfo::exists(path) && !QFile::remove(path)) ok=false;
            }
            if (!ok || !QFile::remove(folder+"/manifest.json") || !QDir().rmdir(folder)) failed=true;
        }
        reload();
        if (failed) QMessageBox::warning(&dialog,"Cache","Some files were in use or could not be removed.");
    });
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    reload();
    dialog.exec();
}
}
