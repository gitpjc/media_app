#pragma once
#include "stems.h"
#include "alignment.h"
#include <thread>
#include "rounded.h"
#include <QtWidgets>

namespace stems {
inline int guessRole(QString path) {
    QString name=QFileInfo(path).completeBaseName().toLower();
    // A song title can itself contain words such as "bass" or "drums".
    name.remove(QRegularExpression(R"((?:-clip)?(?:_sp\d+\.\d+,st[+-]?\d+,ct[+-]?\d+)?(?:-copy)?$)"));
    for (int i=0;i<count;++i) {
        const QString instrument=names[i].toLower();
        if (name.endsWith("-stem-"+instrument) || name.endsWith("-"+instrument+"-stem")) return i;
    }
    name.replace(QRegularExpression("[^a-z]+")," ");
    const char* patterns[]={"lead guitar|solo guitars?|guitars? lead","rhythm guitars?|guitars? rhythm",
        "bass","drums?","vocals?","keys|keyboards?|piano|synth|organ","other( instruments)?",
        "guitars? combined|combined guitars?|guitars?","strings|string section"};
    static_assert(std::size(patterns)==count);
    for (int i=0;i<count;++i)
        if (name.contains(QRegularExpression(QString("\\b(%1)\\b").arg(patterns[i])))) return i;
    return -1;
}

inline bool importDialog(QWidget* parent,const Media& source,State& next) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Import stems");
    auto layout=new QVBoxLayout(&dialog);
    layout->setContentsMargins(20,18,20,18);
    layout->setSpacing(12);
    auto title=new QLabel("Import stems");
    title->setObjectName("historyTitle");
    layout->addWidget(title);
    layout->addWidget(new QLabel("Use full-length WAV, FLAC or MP3 stems. Check the instrument assignments.\n"
                                "Choose a source. Moises AI goes first and moves existing A and B down."));
    bool hasMoises=false;
    for (int i=0;i<count;++i) hasMoises|=next.tracks[i].model=="Moises AI";
    auto bank=new QComboBox;
    bank->addItems({"A · Primary","B · Comparison","C · Comparison"});
    bank->addItem(hasMoises ? "Moises AI · Update A" : "Moises AI · Insert as A");
    bank->setCurrentIndex(!next.has(0) ? 0 : !next.has(1) ? 1 : 2);
    layout->addWidget(bank);
    auto choose=new Rounded<QPushButton>("Choose files…");
    layout->addWidget(choose,0,Qt::AlignLeft);
    auto grid=new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(6);
    layout->addLayout(grid);
    std::array<QLineEdit*,count> fields{};
    QString dir=QFileInfo(source.path).absolutePath();
    QString filter="Audio stems (*.wav *.wave *.flac *.mp3)";
    for (int i=0;i<count;++i) {
        grid->addWidget(new QLabel(names[i]),i,0);
        auto field=fields[i]=new QLineEdit;
        field->setObjectName("stemPath");
        field->setMinimumWidth(345);
        field->setPlaceholderText("Unassigned");
        field->setClearButtonEnabled(true);
        field->setAccessibleName(names[i]+" file");
        grid->addWidget(field,i,1);
        auto browse=new Rounded<QPushButton>("Browse…");
        grid->addWidget(browse,i,2);
        QObject::connect(browse,&QPushButton::clicked,&dialog,[&,i]{
            auto path=QFileDialog::getOpenFileName(&dialog,names[i],dir,filter);
            if (path.isEmpty()) return;
            dir=QFileInfo(path).absolutePath();
            fields[i]->setText(QDir::toNativeSeparators(path));
        });
    }
    auto populate=[&]{
        int base=bank->currentIndex()*count;
        if (base==trackCount && hasMoises) base=0;
        for (int i=0;i<count;++i)
            fields[i]->setText(base==trackCount ? QString() : QDir::toNativeSeparators(next.tracks[base+i].media.path));
    };
    QObject::connect(bank,&QComboBox::currentIndexChanged,&dialog,populate);
    populate();
    QObject::connect(choose,&QPushButton::clicked,&dialog,[&]{
        auto files=QFileDialog::getOpenFileNames(&dialog,"Choose stems",dir,filter);
        QStringList unmatched;
        for (const auto& file : files) {
            dir=QFileInfo(file).absolutePath();
            int i=guessRole(file);
            if (i<0 || !fields[i]->text().isEmpty()) unmatched<<QFileInfo(file).fileName();
            else fields[i]->setText(QDir::toNativeSeparators(file));
        }
        if (!unmatched.isEmpty()) QMessageBox::information(&dialog,"Assign manually",
            "Use Browse to assign files with unclear or duplicate roles.\n\n"+unmatched.join("\n"));
    });
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto apply=buttons->addButton("Apply stems",QDialogButtonBox::AcceptRole);
    apply->setObjectName("primary");
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        State updated=next;
        try {
            int base=bank->currentIndex()*count;
            bool moises=base==trackCount;
            if (moises) base=0;
            if (moises && !hasMoises) {
                if (next.has(2) && next.has(0)) error("Source C is occupied. Free a source before inserting Moises AI.");
                if (std::none_of(fields.begin(),fields.end(),[](auto f){return !f->text().trimmed().isEmpty();}))
                    error("Choose the Moises AI stems to import.");
                if (next.has(0)) {
                    for (int k=trackCount-1;k>=count;--k) updated.tracks[k]=next.tracks[k-count];
                    for (int i=0;i<count;++i) {
                        updated.tracks[i]={};
                        updated.preferred[i]=std::min(banks-1,next.preferred[i]+1);
                    }
                }
            }
            QList<int> analyse;
            for (int i=0;i<count;++i) {
                QString path=QDir::fromNativeSeparators(fields[i]->text().trimmed());
                auto& t=updated.tracks[base+i];
                if (path.isEmpty()) { if (t.media.audio) analyse.append(i); t={}; continue; }
                for (int j=0;j<i;++j) {
                    if (QFileInfo(path)==QFileInfo(updated.tracks[base+j].media.path))
                        error("The same file cannot be assigned to two instruments.");
                }
                if (QFileInfo(path)==QFileInfo(t.media.path)) continue;
                t={};
                t.media=validate(path,source,true);
                if (moises) t.model="Moises AI";
                analyse.append(i);
            }
            if (updated.tracks[base+combinedGuitar].media.audio &&
                (updated.tracks[base].media.audio || updated.tracks[base+1].media.audio))
                error("Choose combined guitar or separate lead and rhythm files. Clear the conflicting assignment first.");
            if (!analyse.isEmpty()) {
                QProgressDialog progress("Checking alignment and levels…","Cancel",0,0,&dialog);
                progress.setWindowTitle("Compare stems");
                QString failure;
                std::jthread worker([&](std::stop_token stop){
                    try {
                        for (int i : analyse) {
                            if (stop.stop_requested()) break;
                            auto& track=updated.tracks[base+i];
                            int other=updated.first(i,base+i);
                            if (track.media.audio && (other>=0 || base || std::abs(track.media.duration-source.duration)>0.1))
                                alignment::analyse(track,other<0 ? nullptr : &updated.tracks[other],source,stop);
                            alignment::matchLevels(updated,i,stop);
                        }
                    } catch (const std::exception& e) { failure=QString::fromUtf8(e.what()); }
                    QMetaObject::invokeMethod(&progress,&QDialog::accept,Qt::QueuedConnection);
                });
                if (progress.exec()!=QDialog::Accepted) return;
                worker.join();
                if (!failure.isEmpty()) error(failure);
                QStringList uncertain;
                for (int i : analyse) if (updated.tracks[base+i].uncertain) uncertain<<names[i];
                if (!uncertain.isEmpty() && QMessageBox::question(&dialog,"Check timing",
                    "Could not confirm a consistent offset for "+uncertain.join(", ")+
                    ".\n\nImport at 0 ms and adjust timing in the mixer? No audio will be stretched.",
                    QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
            }
            for (int i : analyse) if (updated.paired(i+base))
                updated.tracks[i+base].solo=updated.tracks[updated.first(i,i+base)].solo;
            updated.side=updated.has(0) ? 0 : updated.has(1) ? 1 : updated.has(2) ? 2 : 0;
            if (int(updated.has(0))+updated.has(1)+updated.has(2)<2) updated.match=false;
            updated.visible=updated.active=updated.size()>0;
            next=std::move(updated);
            dialog.accept();
        } catch (const std::exception& e) {
            QMessageBox::warning(&dialog,"Cannot import stems",QString::fromUtf8(e.what()));
        }
    });
    return dialog.exec()==QDialog::Accepted;
}

inline QString recordName(const Media& media) {
    return QFileInfo(media.path).completeBaseName()+"-stem.json";
}

struct SaveOptions {
    std::array<bool,trackCount> individual{};
    bool mix=false, selection=false;
    QString folder,extension;
    int mp3Kbps=320;
};
inline bool saveDialog(QWidget* parent,const Media& media,const State& state,bool selection,bool effects,
                       SaveOptions& out,const std::function<QStringList(const SaveOptions&)>& filenames) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Save stems");
    auto layout=new QVBoxLayout(&dialog);
    layout->setContentsMargins(20,18,20,18);
    layout->setSpacing(10);
    auto headingRow=new QHBoxLayout;
    layout->addLayout(headingRow);
    headingRow->addWidget(new QLabel("<b>Individual stems at their original levels</b>"),1);
    std::array<QCheckBox*,trackCount> boxes{};
    auto choices=new QWidget;
    auto stack=new QVBoxLayout(choices);
    stack->setContentsMargins(0,0,0,0);
    stack->setSpacing(5);
    for (int row=0;row<trackCount;++row) {
        int i=rowIndex(row);
        if (!state.tracks[i].media.audio) continue;
        auto label=state.label(i);
        if (state.has(2) && !state.tracks[i].model.isEmpty()) label+=" · "+state.tracks[i].model;
        boxes[i]=new StemCheckBox(label);
        boxes[i]->setChecked(true);
        stack->addWidget(boxes[i]);
    }
    for (bool all : {true,false}) {
        auto button=new Rounded<QPushButton>(all ? "Select all" : "Clear");
        button->setAutoDefault(false);
        headingRow->addWidget(button);
        QObject::connect(button,&QPushButton::clicked,&dialog,[&,all]{
            for (auto box : boxes) if (box) box->setChecked(all);
        });
    }
    if (state.size()>6) {
        auto scroll=new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->verticalScrollBar()->setObjectName("historyScroll");
        scroll->setWidget(choices);
        scroll->setFixedHeight(162);
        layout->addWidget(scroll);
    } else layout->addWidget(choices);
    auto mix=new StemCheckBox("Current mix with solo, mute and levels");
    layout->addWidget(mix);
    auto range=new QComboBox;
    range->addItem("Entire recording");
    if (selection) range->addItem("Selection only");
    range->setObjectName("exportRange");
    layout->addWidget(range);
    auto format=new QComboBox;
    format->setAccessibleName("Stem file format");
    layout->addWidget(format);
    auto quality=new QLabel;
    layout->addWidget(quality);
    layout->addWidget(new QLabel(effects ? "Speed and pitch adjustments will be applied." : "Original speed and pitch."));
    auto heading=new QLabel;
    layout->addWidget(heading);
    auto preview=new QListWidget;
    preview->setObjectName("stemFilenames");
    preview->setSelectionMode(QAbstractItemView::NoSelection);
    preview->setTextElideMode(Qt::ElideMiddle);
    preview->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    preview->setMinimumWidth(400);
    preview->verticalScrollBar()->setObjectName("historyScroll");
    layout->addWidget(preview);
    auto record=new QLabel;
    record->setTextFormat(Qt::PlainText);
    record->setWordWrap(true);
    record->setText("Export settings: "+recordName(media));
    layout->addWidget(record);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto choose=buttons->addButton("Choose folder…",QDialogButtonBox::AcceptRole);
    choose->setObjectName("primary");
    layout->addWidget(buttons);
    out.folder=QFileInfo(media.path).absolutePath();
    auto active=state;
    active.active=true;
    auto inputs=active.mix();
    int previousLimit=-1,previousBits=0;
    auto refresh=[&]{
        out.mix=mix->isChecked();
        for (int i=0;i<trackCount;++i)
            out.individual[i]=boxes[i] && boxes[i]->isChecked();
        out.selection=range->currentIndex()==1;
        ExportLimits limits;
        limits.include(media);
        for (int i=0;i<trackCount;++i)
            if (out.individual[i]) limits.include(state.tracks[i].media);
        if (out.mix) for (const auto& input : *inputs) limits.include(input.source);
        const int maximum=limits.mp3Limit();
        if (maximum!=previousLimit || limits.bits!=previousBits) {
            QSignalBlocker block(format);
            auto ext=format->count() ? format->currentData().toString() : QFileInfo(media.path).suffix().toLower();
            bool keep192=previousLimit>192 && format->currentData(Qt::UserRole+1).toInt()==192;
            format->clear();
            format->addItem("WAV","wav");
            if (limits.bits>=16) format->addItem("FLAC (lossless)","flac");
            auto addMp3=[&](int kbps){
                format->addItem(QString("MP3 (%1 kbps)").arg(kbps),"mp3");
                format->setItemData(format->count()-1,kbps,Qt::UserRole+1);
            };
            if (maximum) addMp3(maximum);
            if (maximum>192) addMp3(192);
            format->setCurrentIndex(keep192 && maximum>192 ? format->count()-1 : std::max(0,format->findData(ext)));
            previousLimit=maximum;
            previousBits=limits.bits;
        }
        out.extension=format->currentData().toString();
        if (out.extension=="mp3") out.mp3Kbps=format->currentData(Qt::UserRole+1).toInt();
        quality->setText(maximum ? QString("Source and selected stems limit MP3 to %1 kbps.").arg(maximum)
                                 : "No compatible MP3 bitrate for these sources.");
        auto files=filenames(out);
        preview->clear();
        for (const auto& file : files) {
            auto item=new QListWidgetItem(file,preview);
            item->setToolTip(file);
        }
        choose->setEnabled(!files.isEmpty());
        heading->setText(files.isEmpty() ? "Select a stem or the current mix." :
                         QString("<b>Output files (%1)</b>").arg(files.size()));
    };
    for (auto box : boxes) if (box) QObject::connect(box,&QCheckBox::toggled,&dialog,refresh);
    QObject::connect(mix,&QCheckBox::toggled,&dialog,refresh);
    QObject::connect(range,&QComboBox::currentIndexChanged,&dialog,refresh);
    QObject::connect(format,&QComboBox::currentIndexChanged,&dialog,refresh);
    refresh();
    preview->setFixedHeight(std::min(4,preview->count())*preview->sizeHintForRow(0)+10);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        out.folder=QFileDialog::getExistingDirectory(&dialog,"Save stems in",QFileInfo(media.path).absolutePath());
        if (!out.folder.isEmpty()) dialog.accept();
    });
    return dialog.exec()==QDialog::Accepted;
}
}
