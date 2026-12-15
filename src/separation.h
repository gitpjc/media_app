#pragma once
#include "stems.h"
#include "timeline.h"
#include "rounded.h"
#include <QtWidgets>

namespace separation {
struct Request {
    Media source;
    double start=0,end=0;
    QList<int> roles;
    bool partial() const { return start>0 || end<source.duration; }
    QString span() const {
        return partial() ? stamp(start)+" – "+stamp(end) : QString("Entire recording");
    }
};

inline bool choose(QWidget* owner,Request& request,double start,double end,const QList<int>& available,
                   const QString& engine) {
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
    int index=0;
    for (int i : {stems::combinedGuitar,2,3,4,0,1,5,6}) {
        auto b=new StemCheckBox(stems::names[i]);
        boxes[i]=b;
        b->setEnabled(available.contains(i));
        if (!b->isEnabled()) b->setToolTip("This instrument is unavailable with the installed model.");
        instruments->addWidget(b,index/2,index%2);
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
    auto note=new QLabel;
    note->setTextFormat(Qt::PlainText);
    note->setMinimumWidth(440);
    note->setWordWrap(true);
    auto explain=[&]{
        QString scope=range->currentIndex() ? "New stems are silent outside the selected range." :
                                              "New stems cover the entire original recording.";
        note->setText(engine+"\n"+scope+"\nCombined guitar includes lead and rhythm together.");
    };
    QObject::connect(range,&QComboBox::currentIndexChanged,&dialog,explain);
    explain();
    layout->addWidget(note);
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if (dialog.exec()!=QDialog::Accepted) return false;
    request.start=range->currentIndex() ? start : 0;
    request.end=range->currentIndex() ? end : request.source.duration;
    for (int i : available) if (boxes[i]->isChecked()) request.roles.append(i);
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
    list->setHeaderLabels({"Recording","Range","Stems","Size","Status"});
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->setMinimumSize(730,240);
    list->header()->setSectionResizeMode(0,QHeaderView::Stretch);
    for (int i=1;i<5;++i) list->header()->setSectionResizeMode(i,QHeaderView::ResizeToContents);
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
                QString::number(n),QLocale().formattedDataSize(size),used ? "In use" : "Cached"});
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
            "Saved configurations referencing these stems will need the files regenerated. Delete the selected cached results?",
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
