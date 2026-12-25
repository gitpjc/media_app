#pragma once
#include "stems.h"
#include "timeline.h"
#include "rounded.h"
#include <thread>

namespace stems {
class Picture : public QWidget {
    Timeline* source;
public:
    explicit Picture(Timeline* t):source(t) { setMinimumHeight(80); }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(),source->dark ? QColor("#0a1117") : QColor("#dde5eb"));
        if (source->image.isNull()) return;
        auto size=source->image.size().scaled(this->size(),Qt::KeepAspectRatio);
        QRect dest(QPoint(),size);
        dest.moveCenter(rect().center());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(dest,source->image);
    }
};

class GainSlider : public QSlider {
public:
    GainSlider():QSlider(Qt::Horizontal) { setRange(0,100); }
    // Scroll the list without inadvertently changing a track gain.
    void wheelEvent(QWheelEvent* e) override { e->ignore(); }
    void mouseDoubleClickEvent(QMouseEvent*) override { setValue(100); }
};

class Mixer : public QSplitter {
    struct Row {
        QFrame* strip=new QFrame;
        QWidget* controlsBox=new QWidget;
        QLabel* name=new QLabel;
        QPushButton *solo=new Rounded<QPushButton>("S"), *mute=new Rounded<QPushButton>("M");
        GainSlider* level=new GainSlider;
        QLabel* value=new QLabel;
        QRadioButton* source=new QRadioButton;
        QLabel *origin=new QLabel, *marker=new QLabel, *model=new QLabel;
        Timeline* wave=new Timeline;
    };
    Timeline* line;
    QWidget *bar=new QWidget, *caption=new QWidget;
    QLabel *title=new QLabel, *sourceLabel=new QLabel, *originalLabel=new QLabel("<b>Original audio</b>");
    QPushButton *original=new Rounded<QPushButton>("Original"), *active=new Rounded<QPushButton>("Active mix");
    QPushButton* reset=new Rounded<QPushButton>("Reset mix");
    QWidget* empty=new QWidget;
    QWidget* comparison=new QWidget;
    QPushButton *aButton=new Rounded<QPushButton>("A"), *bButton=new Rounded<QPushButton>("B");
    QPushButton *cButton=new Rounded<QPushButton>("C");
    QPushButton *custom=new Rounded<QPushButton>("Custom"), *timing=new Rounded<QPushButton>("Timing…");
    QCheckBox* match=new StemCheckBox("Match loudness");
    QLabel* hint=new QLabel;
    QHBoxLayout* rulerRow;
    std::jthread scan;
    int revision=0;
    bool syncing=false;
    static constexpr int buttonWidth=28, sliderWidth=104, percentWidth=37;
    static constexpr int labelWidth=306+buttonWidth, labelInsets=10+4+6+8;

    void showTrackControls(bool expanded) {
        // In compact mode the listening buttons already indicate the active source.
        sourceLabel->setVisible(expanded && !line->rulerOnly);
        int width=expanded ? labelWidth : originalLabel->sizeHint().width()+20;
        for (auto& r : rows) {
            r.level->setVisible(expanded);
            r.value->setVisible(expanded);
            r.solo->setVisible(expanded);
            r.mute->setVisible(expanded);
            r.model->setWordWrap(!expanded);
            if (r.strip->isHidden()) continue;
            // Include scrolled-off rows, but never reserve space for unloaded stems.
            auto textWidth=r.name->sizeHint().width();
            if (!r.source->isHidden()) textWidth=std::max(textWidth,r.source->sizeHint().width());
            width=std::max(width,expanded ? r.controlsBox->layout()->sizeHint().width()
                                          : textWidth+labelInsets);
        }
        caption->setFixedWidth(width);
        for (auto& r : rows) {
            r.controlsBox->setFixedWidth(width);
            if (r.strip->isHidden()) continue;
            int height=62;
            if (!expanded && !r.model->isHidden()) {
                auto sourceHeight=r.source->isHidden() ? r.origin->sizeHint().height() : r.source->sizeHint().height();
                height=std::max(height,6+r.name->sizeHint().height()+sourceHeight+
                                r.model->heightForWidth(width-labelInsets));
            }
            r.strip->setMinimumHeight(height);
        }
        alignRuler();
    }

    void scanWaves() {
        auto sources=state.tracks;
        auto id=revision;
        scan=std::jthread([this,sources,id,end=line->duration](std::stop_token stop){
            for (int i=0;i<trackCount && !stop.stop_requested();++i) {
                if (!sources[i].media.audio) continue;
                try {
                    auto lane=waveClip(sources[i],0,end);
                    waveform(lane,stop,[=,this](Peaks peaks){
                        QMetaObject::invokeMethod(this,[=,this,p=std::move(peaks)]() mutable {
                            if (id!=revision) return;
                            auto wave=rows[i].wave;
                            wave->peaks=std::move(p);
                            wave->update();
                        });
                    });
                } catch (const std::exception& e) {
                    QMetaObject::invokeMethod(this,[this,id,i,message=QString::fromUtf8(e.what())]{
                        if (id==revision) failed(names[i%stems::count]+": "+message);
                    });
                }
            }
        });
    }
    void controls(bool refreshLabels=false) {
        syncing=true;
        int n=state.size();
        title->setText(QString("<b>Stem Mixer</b>　%1 %2").arg(n).arg(n==1 ? "stem" : "stems"));
        empty->setVisible(!n);
        showControls->setVisible(n>0);
        active->setEnabled(n>0);
        reset->setEnabled(n>0);
        original->setChecked(!state.active);
        active->setChecked(state.active);
        showWave->setChecked(state.originalWave);
        sourceLabel->setText(state.active ? "" : "Listening");
        bool comparing=int(state.has(0))+state.has(1)+state.has(2)>1;
        comparison->setVisible(state.visible && n>0);
        bool pairs=false;
        for (int i=0;i<stems::count;++i) pairs|=state.paired(i);
        QPushButton* buttons[]={aButton,bButton,cButton};
        for (int bank=0;bank<banks;++bank) {
            auto button=buttons[bank];
            button->setVisible(comparing && state.has(bank));
            button->setChecked(state.active && state.side==bank);
            QString bankTitle;
            for (int i=bank*stems::count;i<(bank+1)*stems::count;++i) {
                const auto& track=state.tracks[i];
                if (!track.media.audio) continue;
                auto text=track.model.isEmpty() ? state.source(i) : track.model;
                if (bankTitle.isEmpty()) bankTitle=text;
                else if (bankTitle!=text) { bankTitle="Mixed"; break; }
            }
            auto captionText=button->fontMetrics().elidedText(bankTitle,Qt::ElideRight,144);
            button->setText(bankName(bank)+"   "+captionText);
            button->setToolTip(bankTitle);
        }
        custom->setVisible(comparing);
        custom->setChecked(state.active && state.side==customMode);
        match->setVisible(pairs);
        match->setChecked(state.match);
        timing->setText("Timing…");
        hint->setText(comparing ? "Choose a source per instrument for a custom mix" :
                             "Choose Stems → Import existing stems… to compare another source");
        bool anySolo=false;
        for (auto& t : state.tracks) anySolo|=t.solo && t.media.audio;
        bool audible=false;
        for (int i=0;i<trackCount;++i) {
            const auto& t=state.tracks[i];
            auto& r=rows[i];
            r.strip->setVisible(t.media.audio);
            if (!t.media.audio) continue;
            if (t.uncertain) timing->setText("Check timing…");
            r.source->setVisible(comparing);
            r.origin->setVisible(!comparing);
            if (refreshLabels) {
                r.model->setText(t.generated && t.model.isEmpty() ? "Model not recorded" : t.model);
                r.model->setVisible(!r.model->text().isEmpty());
                r.model->setToolTip(r.model->text());
                r.model->setStyleSheet(line->dark ? "font: 9pt 'Segoe UI'; color:#bed1df;" :
                                                   "font: 9pt 'Segoe UI'; color:#425b6e;");
                r.origin->setText(state.source(i));
                auto accent=t.generated ? "#51e1bf" : "#78c4ff";
                r.marker->setStyleSheet(QString("background:%1;border-radius:2px;").arg(r.wave->trackColor.name()));
                auto originColor=t.generated ? "#08745e" : "#125e9a";
                r.origin->setStyleSheet(QString("font: 9pt 'Segoe UI'; color:%1;").arg(line->dark ? accent : originColor));
            }
            r.source->setChecked(state.active && state.selected(i));
            auto sourceName=state.source(i);
            if (state.has(2) || state.duplicateOrigin(i)) sourceName=bankName(i/stems::count)+"   "+sourceName;
            r.source->setText(sourceName);
            r.source->setAccessibleName(names[i%stems::count]+" "+sourceName);
            r.source->setToolTip(QString("Use this source in the custom mix  ·  %1 ms").arg(t.offsetMs));
            r.strip->setToolTip(QDir::toNativeSeparators(t.media.path));
            r.solo->setChecked(t.solo);
            r.mute->setChecked(t.mute);
            r.level->setValue(t.level);
            r.value->setText(QString::number(t.level)+"%");
            r.wave->dim=!state.selected(i) || t.mute || !t.level || (anySolo && !t.solo);
            audible|=!r.wave->dim;
            r.wave->update();
        }
        if (refreshLabels) showTrackControls(showControls->isChecked());
        if (state.active && !audible && n) hint->setText("No audible tracks here. Check source, solo and mute.");
        syncing=false;
    }
    void changed() {
        controls();
        live.store(state.mix());
        onChange();
    }
    void alignRuler() {
        int inset=state.visible ? std::max(0,list->width()-list->viewport()->width()) : 0;
        rulerRow->setContentsMargins(0,0,inset,0);
    }
public:
    State state;
    static Clip waveClip(const Track& track,double start,double end) {
        Clip lane{track.media,start,end};
        lane.mix=std::make_shared<Mix>(Mix{{track.media,1.f,track.offsetMs/1000}});
        return lane;
    }
    LiveMix live{};
    Picture* picture;
    QPushButton* importButton=new Rounded<QPushButton>("Import existing stems…");
    QPushButton* generateButton=new Rounded<QPushButton>("Generate stems…");
    QPushButton* saveButton=new Rounded<QPushButton>("Save stems…");
    QCheckBox* showWave=new StemCheckBox("Show original waveform");
    QCheckBox* showControls=new StemCheckBox("Show controls");
    QScrollArea* list=new QScrollArea;
    std::array<Row,trackCount> rows;
    std::function<void()> onChange;
    std::function<void(QString)> failed;
    std::function<void(bool)> toggle;

    explicit Mixer(Timeline* t):QSplitter(Qt::Vertical),line(t),picture(new Picture(t)) {
        setObjectName("mixSplit");
        setChildrenCollapsible(false);
        setHandleWidth(9);
        addWidget(picture);
        picture->hide();
        auto panel=new QWidget;
        addWidget(panel);
        auto layout=new QVBoxLayout(panel);
        layout->setContentsMargins(0,0,0,0);
        layout->setSpacing(0);
        layout->addWidget(bar);
        layout->addWidget(comparison);
        comparison->hide();
        comparison->setObjectName("compareBar");
        auto compareLayout=new QHBoxLayout(comparison);
        compareLayout->setContentsMargins(10,2,6,2);
        compareLayout->setSpacing(8);
        for (auto b : {aButton,bButton,cButton,custom}) {
            b->setCheckable(true);
            b->setMinimumWidth(b==custom ? 80 : 106);
            compareLayout->addWidget(b);
        }
        aButton->setObjectName("sourceA");
        bButton->setObjectName("sourceB");
        connect(aButton,&QPushButton::clicked,this,[this]{ compare(0); });
        connect(bButton,&QPushButton::clicked,this,[this]{ compare(1); });
        cButton->setObjectName("sourceC");
        connect(cButton,&QPushButton::clicked,this,[this]{ compare(2); });
        connect(custom,&QPushButton::clicked,this,[this]{ compare(customMode); });
        compareLayout->addWidget(match);
        match->setObjectName("matchLoudness");
        match->setToolTip("Match each instrument to its quietest source during playback only. Exports keep the original levels.");
        connect(match,&QCheckBox::clicked,this,[this](bool checked){state.match=checked; changed();});
        hint->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        compareLayout->addWidget(hint,1);
        compareLayout->addWidget(timing);
        connect(timing,&QPushButton::clicked,this,[this]{ adjustTiming(); });
        bar->setObjectName("mixBar");
        auto tools=new QHBoxLayout(bar);
        tools->setContentsMargins(10,5,6,5);
        tools->setSpacing(8);
        tools->addWidget(title);
        tools->addSpacing(12);
        tools->addWidget(showWave);
        showControls->setChecked(true);
        showControls->setToolTip("Show or hide level, solo and mute controls without hiding the waveforms");
        tools->addWidget(showControls);
        tools->addStretch();
        tools->addWidget(new QLabel("Listen to"));
        auto hideButton=new Rounded<QPushButton>("Hide mixer  ▾");
        for (auto b : {original,active,reset,saveButton,static_cast<QPushButton*>(hideButton)}) {
            tools->addWidget(b);
            b->setCursor(Qt::PointingHandCursor);
        }
        for (auto button : {original,active}) {
            button->setObjectName("listenMode");
            button->setCheckable(true);
        }
        connect(original,&QPushButton::clicked,this,[this]{ listen(false); });
        connect(active,&QPushButton::clicked,this,[this]{ listen(true); });
        connect(hideButton,&QPushButton::clicked,this,[this]{ toggle(false); });
        connect(reset,&QPushButton::clicked,this,[this]{
            for (auto& t : state.tracks) { t.solo=false; t.mute=false; t.level=100; }
            changed();
        });
        connect(showWave,&QCheckBox::toggled,this,[this](bool on){
            if (syncing) return;
            state.originalWave=on;
            setWaveHeight();
        });
        rulerRow=new QHBoxLayout;
        rulerRow->setSpacing(0);
        layout->addLayout(rulerRow);
        caption->setFixedWidth(labelWidth);
        auto captions=new QVBoxLayout(caption);
        captions->setContentsMargins(12,0,8,0);
        captions->setSpacing(0);
        auto headings=new QHBoxLayout;
        headings->setSpacing(6);
        auto instrumentHeading=new QLabel("Instrument / Source");
        headings->addWidget(instrumentHeading,1);
        auto levelHeading=new QLabel("Level");
        levelHeading->setFixedWidth(sliderWidth+6+percentWidth);
        levelHeading->setAlignment(Qt::AlignCenter);
        headings->addWidget(levelHeading);
        auto controlsHeading=new QLabel("S/M");
        controlsHeading->setToolTip("Solo / Mute");
        controlsHeading->setFixedWidth(buttonWidth);
        controlsHeading->setAlignment(Qt::AlignCenter);
        headings->addWidget(controlsHeading);
        connect(showControls,&QCheckBox::toggled,this,[this,instrumentHeading,levelHeading,controlsHeading](bool expanded){
            instrumentHeading->setText(expanded ? "Instrument / Source" : "Instrument");
            levelHeading->setVisible(expanded);
            controlsHeading->setVisible(expanded);
            showTrackControls(expanded);
        });
        captions->addLayout(headings);
        auto source=new QHBoxLayout;
        source->addWidget(originalLabel,1);
        source->addWidget(sourceLabel);
        captions->addLayout(source);
        rulerRow->addWidget(caption);
        rulerRow->addWidget(line,1);
        list->setFrameShape(QFrame::NoFrame);
        list->setWidgetResizable(true);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->verticalScrollBar()->setObjectName("historyScroll");
        list->setMinimumHeight(54);
        list->viewport()->installEventFilter(this);
        auto body=new QWidget;
        auto lanes=new QVBoxLayout(body);
        lanes->setContentsMargins(0,0,0,0);
        lanes->setSpacing(2);
        auto prompt=new QHBoxLayout(empty);
        prompt->setContentsMargins(12,6,12,6);
        prompt->addStretch();
        prompt->addWidget(new QLabel("No stems loaded."));
        prompt->addSpacing(12);
        generateButton->setObjectName("primary");
        generateButton->setCursor(Qt::PointingHandCursor);
        prompt->addWidget(generateButton);
        importButton->setCursor(Qt::PointingHandCursor);
        prompt->addWidget(importButton);
        prompt->addStretch();
        lanes->addWidget(empty);
        const char* colors[stems::count]={"#51e1bf","#63bafa","#c599fc","#efb861","#fa927c","#70d6ea","#bdce82","#51e1bf","#f29bce"};
        for (int row=0;row<trackCount;++row) {
            int role=row/banks;
            int i=rowIndex(row);
            auto& r=rows[i];
            if (row%banks==0) {
                auto pair=new QVBoxLayout;
                pair->setSpacing(1);
                lanes->addLayout(pair);
                for (int k=role;k<trackCount;k+=stems::count) pair->addWidget(rows[k].strip,1);
            }
            r.strip->setObjectName("instrument");
            auto strip=new QHBoxLayout(r.strip);
            strip->setContentsMargins(0,0,0,0);
            strip->setSpacing(0);
            auto controlsBox=r.controlsBox;
            controlsBox->setFixedWidth(labelWidth);
            auto box=new QHBoxLayout(controlsBox);
            box->setContentsMargins(10,3,8,3);
            box->setSpacing(6);
            r.marker->setFixedSize(4,30);
            box->addWidget(r.marker);
            auto instrument=new QVBoxLayout;
            instrument->setSpacing(0);
            instrument->addStretch();
            r.name->setText("<b>"+names[role]+"</b>");
            instrument->addWidget(r.name);
            r.model->setTextFormat(Qt::PlainText);
            r.model->setMaximumWidth(169);
            instrument->addWidget(r.model);
            instrument->addWidget(r.origin);
            r.source->setAutoExclusive(false);
            r.source->setObjectName("source"+bankName(i/stems::count));
            r.source->setCursor(Qt::PointingHandCursor);
            instrument->addWidget(r.source);
            instrument->addStretch();
            box->addLayout(instrument,1);
            connect(r.source,&QRadioButton::clicked,this,[this,i]{
                if (state.side!=customMode) state.preferred.fill(state.side);
                state.preferred[i%stems::count]=i/stems::count;
                compare(customMode);
            });
            auto buttons=new QVBoxLayout;
            buttons->setSpacing(3);
            buttons->setAlignment(Qt::AlignVCenter);
            for (auto b : {r.solo,r.mute}) {
                bool solo=b==r.solo;
                b->setObjectName(solo ? "solo" : "mute");
                b->setFixedSize(buttonWidth,26);
                b->setCheckable(true);
                b->setCursor(Qt::PointingHandCursor);
                b->setToolTip((solo ? "Solo " : "Mute ")+names[role]);
                b->setAccessibleName(b->toolTip());
                buttons->addWidget(b);
                connect(b,&QPushButton::clicked,this,[this,i,solo](bool on){
                    auto& t=state.tracks[i];
                    (solo ? t.solo : t.mute)=on;
                    if (on) (solo ? t.mute : t.solo)=false;
                    if (solo && on && !state.selected(i)) {
                        if (state.side==customMode) state.preferred[i%stems::count]=i/stems::count;
                        else state.side=i/stems::count;
                    }
                    for (int k=i%stems::count;k<trackCount;k+=stems::count) {
                        auto& partner=state.tracks[k];
                        if (k==i || !partner.media.audio) continue;
                        partner.solo=t.solo;
                        if (solo && on) partner.mute=false;
                    }
                    listen(true);
                });
            }
            r.level->setFixedWidth(sliderWidth);
            r.level->setAccessibleName(names[role]+" volume");
            r.level->setToolTip("Double-click to restore 100%");
            r.level->setStyleSheet(QString("QSlider::groove:horizontal {height:4px;background:#567185;}"
                "QSlider::sub-page:horizontal {background:%1;} QSlider::handle:horizontal {width:12px;"
                " margin:-4px 0;border-radius:6px;background:#dae9f3;border:1px solid #567185;}").arg(colors[role]));
            connect(r.level,&QSlider::valueChanged,this,[this,i](int n){
                if (syncing) return;
                state.tracks[i].level=n;
                listen(true);
            });
            box->addWidget(r.level);
            r.value->setFixedWidth(percentWidth);
            r.value->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
            box->addWidget(r.value);
            box->addLayout(buttons);
            strip->addWidget(controlsBox);
            auto w=r.wave;
            w->setMinimumSize(120,36);
            w->lane=true;
            w->master=line;
            w->trackColor=QColor(colors[role]);
            w->setAccessibleName(names[role]+" waveform");
            w->seek=[this](double pos){ line->seek(pos); };
            w->select=[this](double a,double b){ line->select(a,b); };
            strip->addWidget(w,1);
        }
        list->setWidget(body);
        layout->addWidget(list,1);
        bar->hide(); caption->hide(); list->hide();
    }
    bool eventFilter(QObject* obj,QEvent* e) override {
        if (obj==list->viewport() && e->type()==QEvent::Resize)
            QTimer::singleShot(0,this,[this]{alignRuler();});
        return QSplitter::eventFilter(obj,e);
    }
    void listen(bool useMix) {
        state.active=useMix && state.size();
        changed();
    }
    void compare(int side) {
        if (side<0 || side>customMode || (side!=customMode && (!state.has(side) ||
            int(state.has(0))+state.has(1)+state.has(2)<2))) return;
        state.side=side;
        listen(true);
    }
    void adjustTiming() {
        QDialog dialog(this);
        dialog.setWindowTitle("Stem timing");
        auto layout=new QVBoxLayout(&dialog);
        layout->addWidget(new QLabel("Positive values delay a track. Negative values advance it.\n"
                                     "Check any uncertain offsets by ear. Audio files stay unchanged."));
        auto grid=new QGridLayout;
        layout->addLayout(grid);
        std::array<QDoubleSpinBox*,trackCount> edits{};
        for (int i=0;i<trackCount;++i) {
            const auto& t=state.tracks[i];
            if (!t.media.audio) continue;
            int row=i%stems::count,col=1+i/stems::count;
            if (!grid->itemAtPosition(row,0)) grid->addWidget(new QLabel(names[row]),row,0);
            auto edit=edits[i]=new QDoubleSpinBox;
            edit->setRange(-10000,10000);
            edit->setDecimals(3);
            edit->setKeyboardTracking(false);
            edit->setPrefix(bankName(i/stems::count)+"   "+(t.uncertain ? "Check   " : ""));
            edit->setSuffix(" ms");
            edit->setValue(t.offsetMs);
            edit->setAccessibleName(state.label(i)+" timing");
            grid->addWidget(edit,row,col);
        }
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        if (!dialog.exec()) return;
        for (int i=0;i<trackCount;++i) if (edits[i]) {
            state.tracks[i].offsetMs=edits[i]->value();
            state.tracks[i].uncertain=false;
        }
        auto scroll=list->verticalScrollBar()->value();
        install(state,picture->isVisible());
        line->viewChanged();
        list->verticalScrollBar()->setValue(scroll);
    }
    void setWaveHeight() {
        line->rulerOnly=state.visible && !state.originalWave;
        int h=line->rulerOnly ? 26 : 68;
        if (line->zoomed()) h+=17;
        caption->setVisible(state.visible);
        // Keep the time ruler aligned even when the original lane is hidden.
        originalLabel->setVisible(!line->rulerOnly);
        sourceLabel->setVisible(showControls->isChecked() && !line->rulerOnly);
        line->setMinimumHeight(state.visible ? h : 230);
        line->setMaximumHeight(state.visible ? h : QWIDGETSIZE_MAX);
        line->update();
    }
    void display(bool visible,bool video) {
        state.visible=visible;
        picture->setVisible(video && state.visible);
        line->video=video && !state.visible;
        bar->setVisible(state.visible);
        comparison->setVisible(state.visible && state.size());
        list->setVisible(state.visible);
        setWaveHeight();
        alignRuler();
        if (picture->isVisible()) setSizes({height()*2/5,height()*3/5});
        if (line->video && line->zoomed()) line->setView(0,line->duration);
        onChange();
    }
    void stopScans() {
        ++revision;
        scan.request_stop();
        if (scan.joinable()) scan.join();
    }
    void install(State next,bool video) {
        ++revision;
        scan.request_stop();
        for (auto& r : rows) { r.wave->peaks.clear(); r.wave->detail.clear(); }
        state=std::move(next);
        controls(true);
        live.store(state.mix());
        display(state.visible,video);
        list->verticalScrollBar()->setValue(0);
        if (state.size()) scanWaves();
    }
    void viewChanged() {
        if (!state.visible) return;
        setWaveHeight();
        sync();
    }
    void sync() {
        if (!state.visible) return;
        if (rows.front().wave->dark!=line->dark) controls(true);
        for (auto& r : rows) {
            auto w=r.wave;
            w->dark=line->dark;
            w->duration=line->duration;
            w->cursor=line->cursor;
            w->start=line->start;
            w->end=line->end;
            w->offset=line->offset;
            w->visible=line->visible;
            w->update();
        }
    }
};
}
