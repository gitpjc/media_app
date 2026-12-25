#include "timeline.h"
#include <QtWidgets>
#include "history.h"
#include "drill.h"
#include "configuration.h"
#include "mixer.h"
#include "stemdialogs.h"
#include "stemjob.h"
#include "session.h"
#include <SoundTouch.h>
extern "C" {
#include <libavutil/avutil.h>
}
#include <thread>
#include <windows.h>

// Use the same embedded Windows resource for Explorer and Qt windows.
static QIcon cueMarksIcon() {
    QIcon icon;
    for (int size : {16,20,24,32,40,48,64,96,128,256}) {
        auto handle = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
            MAKEINTRESOURCEW(1), IMAGE_ICON, size, size, LR_DEFAULTCOLOR));
        if (handle) {
            icon.addPixmap(QPixmap::fromImage(QImage::fromHICON(handle)));
            DestroyIcon(handle);
        }
    }
    return icon;
}

class OutputPicker : public Rounded<QComboBox> {
public:
    void reload(QString id, QString name) {
        QSignalBlocker block(this);
        clear();
        addItem("Windows default", QString());
        try {
            for (const auto& device : audioDevices()) addItem(device.name, device.id);
        } catch (const std::exception&) {
            setToolTip("Could not list Windows playback devices. Reopen to retry.");
        }
        int index = id.isEmpty() ? 0 : findData(id);
        if (index < 0) {
            index = count();
            addItem(name.remove(" (unavailable)") + " (unavailable)", id);
        }
        setCurrentIndex(index);
        view()->setMinimumWidth(qBound(280, view()->sizeHintForColumn(0)+36, 600));
    }
    void showPopup() override {
        reload(currentData().toString(), currentText());
        QComboBox::showPopup();
    }
};

class ExportCheckBox : public Rounded<QCheckBox> {
public:
    ExportCheckBox() : Rounded("Apply speed and pitch on save") {
        setObjectName("exportEffects");
        setCursor(Qt::PointingHandCursor);
    }
protected:
    void paintEvent(QPaintEvent* event) override {
        Rounded::paintEvent(event);
        QStyleOptionButton option;
        initStyleOption(&option);
        auto box=style()->subElementRect(QStyle::SE_CheckBoxIndicator,&option,this);
        QPainter p(this);
        drawOutline(p,box,palette().highlight().color(),5);
        if (!isChecked()) return;
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(box.topLeft());
        p.scale(box.width()/22.,box.height()/22.);
        p.setPen(QPen(palette().window().color(),2.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{5,11},{9,15},{17,7}});
    }
};

class Window : public QMainWindow {
public:
    Timeline* line = new Timeline;
    stems::Mixer* mixer=new stems::Mixer(line);
    QToolButton* stemsButton=new Rounded<QToolButton>;
    QAction *importTracks, *saveTracks, *showTracks;
    QAction *generateTracks, *cacheTracks;
    separation::Engine engine=separation::localEngine();
    QString stemCache=separation::cacheRoot();
    std::jthread stemWorker;
    QProgressDialog* jobProgress=nullptr;
    Media media;
    CodecInfo codecInfo;
    QAction* codecAction;
    QLabel *name = new QLabel("CueSlice"), *clock = new QLabel, *length = new QLabel;
    QLabel *status = new QLabel("Open a file to begin"), *duration = new QLabel;
    QPushButton *playButton, *loop, *save, *saveFile, *once, *cancel;
    QPushButton *drillButton, *copyRange;
    QFrame* drillBanner=new QFrame;
    QLabel *drillProgress=new QLabel, *drillRep=new QLabel, *drillTarget=new QLabel;
    QLabel *drillState=new QLabel, *speedLabel=new QLabel;
    QProgressBar* drillSteps=new QProgressBar;
    DrillSession drill;
    bool drilling=false;
    int shownPass=-1;
    QAction *fileExport, *selectionExport, *saveConfig;
    QAction *saveSessionAction, *saveSessionAsAction, *restoreSession;
    QString sessionPath;
    enum class Scope { EntireFile, Selection };
    QDoubleSpinBox *speed, *pitch, *cents;
    QTimeEdit *in, *out;
    QCheckBox* effects;
    QToolButton* theme = new QToolButton;
    OutputPicker* output = new OutputPicker;
    QDialog* shortcutDialog = nullptr;
    QAction* rememberSize;
    QMenu* recentMenu;
    QStringList recentFiles;
    static constexpr int recentLimit = 10;
    QSettings* windowSettings = nullptr;
    QTimer refresh, adjust, detailDelay;
    QPushButton *zoomIn, *zoomOut, *fit;
    QLabel* zoomLabel=new QLabel("<b>Zoom</b>");
    QFrame* zoomDivider=new QFrame;
    QLabel* zoomLevel = new QLabel;
    bool testMode;
    std::atomic<double> position{0};
    std::atomic<float> volume{1};
    std::atomic<Tuning> tuning{Tuning{100,0}};
    std::atomic<bool> pendingFrame{false};
    std::jthread player, scan, video, exporter, detailScan;
    int viewId = 0;
    bool panInProgress=false;
    double cachedViewSpan = 0;
    int generation = 0, run = 0;
    bool playing = false, selectionOnly = false, exporting = false;

    explicit Window(bool testing = false) : testMode(testing) {
        setWindowTitle("CueSlice");
        setAcceptDrops(true);
        resize(1080, 730);
        auto file = menuBar()->addMenu("&File");
        file->addAction("&Open…", QKeySequence::Open, this, &Window::browse);
        recentMenu = file->addMenu("&Recent Files");
        recentMenu->setToolTipsVisible(true);
        connect(recentMenu,&QMenu::aboutToShow,this,&Window::populateRecentFiles);
        codecAction=file->addAction("Codec &information…",QKeySequence(Qt::CTRL | Qt::Key_I),
                                    this,&Window::showCodecInfo);
        codecAction->setEnabled(false);
        file->addSeparator();
        fileExport=file->addAction("Save entire &file…",QKeySequence::Save,this,
                                   [this]{ exportAudioVideo(Scope::EntireFile); });
        selectionExport=file->addAction("&Save selection…",QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S),this,
                                        [this]{ exportAudioVideo(Scope::Selection); });
        saveConfig=file->addAction("Save &configuration",this,&Window::saveConfiguration);
        saveConfig->setEnabled(false);
        importTracks=file->addAction("Import existing stems…",this,&Window::importStems);
        saveTracks=file->addAction("Save stems…",this,&Window::saveStems);
        file->addSeparator();
        file->addAction("Open session…",this,[this]{
            auto path=QFileDialog::getOpenFileName(this,"Open session",{},"CueSlice sessions (*-CueSlice-session.json)");
            if (!path.isEmpty()) load(path);
        });
        saveSessionAction=file->addAction("Save session…",this,[this]{saveSession(false);});
        saveSessionAsAction=file->addAction("Save session as…",this,[this]{saveSession(true);});
        saveSessionAction->setEnabled(false);
        saveSessionAsAction->setEnabled(false);
        restoreSession=file->addAction("Restore last session on startup");
        restoreSession->setCheckable(true);
        connect(restoreSession,&QAction::toggled,this,[this](bool enabled){
            if (windowSettings) windowSettings->setValue("sessions/restore",enabled);
        });
        file->addSeparator();
        file->addAction("E&xit", this, &QWidget::close);
        auto view = menuBar()->addMenu("&View");
        rememberSize = view->addAction("Remember window size");
        rememberSize->setCheckable(true);
        showTracks=view->addAction("Show Stem Mixer",QKeySequence(Qt::Key_M),this,[this]{
            showMixer(!mixer->state.visible);
        });
        showTracks->setCheckable(true);
        auto help = menuBar()->addMenu("&Help");
        help->addAction("&Keyboard shortcuts…", QKeySequence(Qt::Key_F1), this, &Window::showShortcuts);
        help->addAction("Version History",this,[this]{ showVersionHistory(this); })->setObjectName("historyAction");
        help->addSeparator();
        help->addAction("About CueSlice",this,&Window::showAbout)->setObjectName("aboutAction");
        theme->setCheckable(true);
        theme->setChecked(true);
        theme->setCursor(Qt::PointingHandCursor);
        theme->setIconSize(QSize(20,20));
        theme->setFixedSize(34,28);
        menuBar()->setCornerWidget(theme,Qt::TopRightCorner);
        auto body = new QWidget;
        setCentralWidget(body);
        auto layout = new QVBoxLayout(body);
        layout->setContentsMargins(24,14,24,18);
        layout->setSpacing(14);
        auto row = [&] {
            auto r = new QHBoxLayout;
            r->setSpacing(10);
            layout->addLayout(r);
            return r;
        };
        auto button = [&](QHBoxLayout* r, QString text, auto action) {
            auto b = new Rounded<QPushButton>(text);
            b->setCursor(Qt::PointingHandCursor);
            connect(b,&QPushButton::clicked,this,action);
            r->addWidget(b);
            return b;
        };
        auto header = row();
        auto brand = new QLabel("CueSlice");
        brand->setObjectName("brand");
        header->addWidget(brand);
        name->setText("No file open");
        name->setTextFormat(Qt::PlainText);
        name->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        header->addWidget(name,1);
        auto stemMenu=new QMenu(stemsButton);
        stemMenu->setObjectName("stemsMenu");
        stemMenu->setToolTipsVisible(true);
        generateTracks=stemMenu->addAction("Generate stems…",this,&Window::generateStems);
        stemMenu->addAction(importTracks);
        stemMenu->addSeparator();
        stemMenu->addAction(showTracks);
        stemMenu->addSeparator();
        stemMenu->addAction(saveTracks);
        cacheTracks=stemMenu->addAction("Manage cached stems…",this,[this]{
            separation::manage(this,stemCache,mixer->state,media);
        });
        stemsButton->setObjectName("stems");
        stemsButton->setText("Stems");
        stemsButton->setAccessibleName("Stem mixer");
        stemsButton->setMenu(stemMenu);
        stemsButton->setPopupMode(QToolButton::MenuButtonPopup);
        stemsButton->setCursor(Qt::PointingHandCursor);
        stemsButton->setCheckable(true);
        connect(stemsButton,&QToolButton::clicked,this,[this]{
            showMixer(!mixer->state.visible);
        });
        connect(mixer->importButton,&QPushButton::clicked,importTracks,&QAction::trigger);
        connect(mixer->generateButton,&QPushButton::clicked,generateTracks,&QAction::trigger);
        connect(mixer->saveButton,&QPushButton::clicked,saveTracks,&QAction::trigger);
        mixer->toggle=[this](bool on){ showMixer(on); };
        mixer->onChange=[this]{ updateStemControls(); };
        mixer->failed=[this](QString error){ status->setText(error); };
        header->addWidget(stemsButton);
        header->addWidget(zoomLabel);
        zoomOut=button(header,"−",[this]{ line->zoom(0.5,line->cursor); });
        zoomLevel->setAlignment(Qt::AlignCenter);
        zoomLevel->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Preferred);
        header->addWidget(zoomLevel);
        zoomIn=button(header,"+",[this]{ line->zoom(2,line->cursor); });
        fit=button(header,"Fit",[this]{ line->setView(0,media.duration); });
        zoomDivider->setObjectName("zoomDivider");
        zoomDivider->setFixedSize(1,26);
        header->addWidget(zoomDivider,0,Qt::AlignVCenter);
        zoomOut->setAccessibleName("Zoom out");
        zoomIn->setAccessibleName("Zoom in");
        zoomOut->setToolTip("Zoom out");
        zoomIn->setToolTip("Zoom in");
        fit->setToolTip("Fit the entire waveform");
        line->viewChanged=[this]{ updateWaveView(); };
        line->prepareZoom=[this](bool scrolling){
            // The scrollbar keeps moving while one decode runs. Retain only
            // its newest destination instead of restarting for every pixel.
            if (scrolling && panInProgress) return;
            if (scrolling && detailCovers(line->pendingLeft)) {
                line->setView(line->pendingLeft,line->visible);
                return;
            }
            panInProgress=scrolling;
            ++viewId;
            cachedViewSpan=0;
            detailScan.request_stop();
            detailDelay.start(scrolling ? 0 : 25);
            zoomIn->setEnabled(line->pendingSpan>line->minimumSpan());
            zoomOut->setEnabled(true);
            fit->setEnabled(true);
        };
        detailDelay.setSingleShot(true);
        connect(&detailDelay,&QTimer::timeout,this,&Window::loadDetail);
        updateWaveView();
        button(header,"Open file…",[this]{ browse(); });
        saveFile = button(header,"Save entire file…",[this]{ fileExport->trigger(); });
        save = button(header,"Save selection…",[this]{ selectionExport->trigger(); });
        save->setObjectName("primary");
        layout->addWidget(mixer,1);
        drillBanner->setObjectName("drillBanner");
        auto progress=new QHBoxLayout(drillBanner);
        progress->setContentsMargins(16,8,16,8);
        progress->setSpacing(16);
        drillProgress->setObjectName("liveSpeed");
        drillRep->setObjectName("liveRep");
        drillSteps->setTextVisible(false);
        drillSteps->setAccessibleName("Speed steps reached");
        drillSteps->setFixedHeight(8);
        progress->addWidget(drillState);
        progress->addWidget(drillProgress);
        progress->addWidget(drillRep);
        progress->addWidget(drillSteps,1);
        progress->addWidget(drillTarget);
        layout->addWidget(drillBanner);
        drillBanner->hide();
        auto transport = row();
        button(transport,"|◀  Start",[this]{ seek(0); });
        playButton = button(transport,"▶  Play",[this]{ toggle(); });
        playButton->setObjectName("primary");
        playButton->setMinimumWidth(110);
        button(transport,"End  ▶|",[this]{ seek(media.duration); });
        transport->addStretch();
        clock->setObjectName("clock");
        transport->addWidget(clock);
        transport->addWidget(duration);
        transport->addStretch();
        once = button(transport,"Play selection",[this]{ stopDrill(); start(true); });
        loop = button(transport,"↻  Loop",[this]{ if (playing) start(loop->isChecked()); });
        loop->setCheckable(true);
        drillButton=button(transport,"Drill…",[this]{
            if (drilling) stopDrill();
            else configureDrill();
        });
        auto range = row();
        range->addWidget(new QLabel("<b>Selection</b>"));
        auto field = [&](QString title, bool first) {
            button(range,title,[this,first]{ mark(first); });
            auto box = new QTimeEdit;
            box->setButtonSymbols(QAbstractSpinBox::PlusMinus);
            box->setDisplayFormat("HH:mm:ss.zzz");
            box->setCurrentSection(QDateTimeEdit::SecondSection);
            box->setAccessibleName(title);
            range->addWidget(box);
            connect(box,&QTimeEdit::timeChanged,this,[this,first](QTime value){
                double t=value.msecsSinceStartOfDay()/1000.;
                if (first) setRange(t,line->end==0 ? media.duration : line->end);
                else setRange(std::min(line->start,t),t);
                line->showBoundary(first);
            });
            return box;
        };
        in = field("Set start  [S]",true);
        out = field("Set end  [E]",false);
        button(range,"Clear Selection",[this]{ setRange(0,0); });
        copyRange=button(range,"Copy range",[this]{
            const auto text=rangeText(line->start,line->end);
            QApplication::clipboard()->setText(text);
            status->setText("Copied "+text);
            status->setToolTip(status->text());
        });
        copyRange->setToolTip("Copy the selection start and end times to the clipboard");
        range->addStretch();
        range->addWidget(length);
        auto tuningRow = row();
        auto control = [&](QString title,double low,double high,double value,double step,QString suffix = {}) {
            auto label=title=="Speed" ? speedLabel : new QLabel;
            label->setText(title=="Speed" ? "<b>Speed</b>" : title);
            tuningRow->addWidget(label);
            auto box = new QDoubleSpinBox;
            box->setButtonSymbols(QAbstractSpinBox::PlusMinus);
            box->setDecimals(step<1 ? 2 : 0);
            box->setRange(low,high);
            box->setSingleStep(step);
            box->setValue(value);
            box->setSuffix(suffix);
            box->setAccessibleName(title);
            box->setKeyboardTracking(false);
            tuningRow->addWidget(box);
            auto reset = button(tuningRow,"Reset",[box,value]{ box->setValue(value); });
            reset->setObjectName("reset"+title);
            reset->setAccessibleName("Reset "+title);
            reset->setToolTip("Reset "+title+" to "+box->text());
            connect(box,&QDoubleSpinBox::valueChanged,this,[this]{ if (playing) adjust.start(100); });
            return box;
        };
        speed = control("Speed",0.5,2,1,0.05," ×");
        pitch = control("Semitones",-12,12,0,1);
        cents = control("Cents",-99,99,0,1);
        button(tuningRow,"Reset all",[this]{ speed->setValue(1); pitch->setValue(0); cents->setValue(0); })
            ->setObjectName("resetAll");
        tuningRow->addStretch();
        effects = new ExportCheckBox;
        tuningRow->addWidget(effects);
        auto bottom = row();
        status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        status->setTextFormat(Qt::PlainText);
        bottom->addWidget(status,1);
        cancel = button(bottom,"Cancel export",[this]{ exporter.request_stop(); });
        cancel->hide();
        bottom->addWidget(new QLabel("Output"));
        output->setAccessibleName("Audio output device");
        output->setFixedWidth(245);
        bottom->addWidget(output);
        bottom->addWidget(new QLabel("Volume"));
        auto level = new QSlider(Qt::Horizontal);
        level->setAccessibleName("Playback volume");
        level->setRange(0,100);
        level->setValue(100);
        level->setFixedWidth(100);
        bottom->addWidget(level);
        connect(level,&QSlider::valueChanged,this,[this](int v){ volume=v/100.f; });
        QString deviceId, deviceName;
        if (!testing) {
            auto prefs = new QSettings(qApp->applicationDirPath()+"/CueSlice.ini",QSettings::IniFormat,this);
            restorePreferences(prefs);
            deviceId=prefs->value("outputId").toString();
            deviceName=prefs->value("outputName").toString();
            connect(output,&QComboBox::currentIndexChanged,this,[this,prefs]{
                prefs->setValue("outputId",output->currentData());
                prefs->setValue("outputName",output->currentText());
            });
            level->setValue(prefs->value("volume",100).toInt());
            restoreTheme(prefs);
            connect(level,&QSlider::valueChanged,this,[prefs](int v){ prefs->setValue("volume",v); });
        }
        output->reload(deviceId,deviceName);
        output->setToolTip(output->currentText());
        connect(output,&QComboBox::currentIndexChanged,this,[this]{
            output->setToolTip(output->currentText());
            status->setText("Output: "+output->currentText());
            if (playing && media.audio) start(selectionOnly,true);
        });
        bottom->addWidget(new QLabel("WASAPI Shared&nbsp;&nbsp; • &nbsp;&nbsp;<b>v" APP_VERSION "</b>"));
        line->seek = [this](double t){ seek(t); };
        line->select = [this](double a,double b){ setRange(a,b); };
        line->open = [this]{ browse(); };
        auto shortcut = [&](QKeySequence key,QString description,auto action){
            auto binding = new QShortcut(key,this,action);
            binding->setWhatsThis(description);
        };
        shortcut(Qt::Key_Space,"Play or pause",[this]{ toggle(); });
        shortcut(Qt::Key_Home,"Jump to file start",[this]{ seek(0); });
        shortcut(Qt::Key_End,"Jump to file end",[this]{ seek(media.duration); });
        shortcut(Qt::Key_S,"Set selection start",[this]{ mark(true); });
        shortcut(Qt::Key_E,"Set selection end",[this]{ mark(false); });
        shortcut(Qt::Key_A,"Listen to mixer source A",[this]{ mixer->compare(0); });
        shortcut(Qt::Key_B,"Listen to mixer source B",[this]{ mixer->compare(1); });
        shortcut(Qt::Key_C,"Listen to mixer source C",[this]{ mixer->compare(2); });
        connect(theme,&QToolButton::toggled,this,[this]{ styleWindow(); });
        connect(&refresh,&QTimer::timeout,this,[this]{ repaintTime(); });
        adjust.setSingleShot(true);
        connect(&adjust,&QTimer::timeout,this,[this]{
            if (!playing) return;
            if (media.audio) updateTuning();
            else start(selectionOnly,true);
        });
        refresh.start(16);
        setRange(0,0);
        styleWindow();
        repaintTime();
    }
    void restorePreferences(QSettings* prefs) {
        windowSettings = prefs;
        restoreSession->setChecked(prefs->value("sessions/restore",false).toBool());
        recentFiles = prefs->value("recentFiles").toStringList().mid(0,recentLimit);
        rememberSize->setChecked(prefs->value("window/rememberSize",false).toBool());
        if (!rememberSize->isChecked()) return;
        QSize saved = prefs->value("window/size").toSize();
        if (!saved.isEmpty()) resize(saved.boundedTo(screen()->availableGeometry().size()));
        if (prefs->value("window/maximized",false).toBool())
            setWindowState(Qt::WindowMaximized);
    }
    void closeEvent(QCloseEvent* event) override {
        QMainWindow::closeEvent(event);
        if (!event->isAccepted()) return;
        stopWorkers();
        if (!windowSettings) return;
        windowSettings->setValue("window/rememberSize",rememberSize->isChecked());
        if (rememberSize->isChecked()) {
            QSize normal = normalGeometry().size();
            windowSettings->setValue("window/size",normal.isEmpty() ? size() : normal);
            windowSettings->setValue("window/maximized",isMaximized());
        } else {
            windowSettings->remove("window/size");
            windowSettings->remove("window/maximized");
        }
        windowSettings->sync();
    }
    void stopWorkers() {
        refresh.stop();
        adjust.stop();
        detailDelay.stop();
        ++run;
        ++generation;
        ++viewId;
        const auto workers={&stemWorker,&player,&scan,&video,&exporter,&detailScan};
        for (auto worker : workers) worker->request_stop();
        if (jobProgress) jobProgress->hide();
        mixer->stopScans();
        for (auto worker : workers) if (worker->joinable()) worker->join();
    }
    ~Window() override { stopWorkers(); }
    void showCodecInfo() {
        if (media.path.isEmpty()) return;
        QDialog dialog(this);
        dialog.setWindowTitle("Codec information");
        auto body=new QVBoxLayout(&dialog);
        body->setContentsMargins(22,18,22,18);
        body->setSpacing(10);
        QFileInfo file(media.path);
        auto title=new QLabel;
        title->setObjectName("historyTitle");
        title->setTextFormat(Qt::PlainText);
        title->setText(file.fileName());
        title->setToolTip(QDir::toNativeSeparators(file.absoluteFilePath()));
        title->setWordWrap(true);
        title->setTextInteractionFlags(Qt::TextSelectableByMouse);
        title->setFixedWidth(440);
        body->addWidget(title);
        auto section=[&](const QString& heading,const CodecInfo::Fields& fields){
            if (fields.isEmpty()) return;
            auto label=new QLabel(heading);
            label->setObjectName("shortcutHeading");
            body->addWidget(label);
            auto rows=new QGridLayout;
            rows->setColumnMinimumWidth(0,145);
            rows->setColumnStretch(1,1);
            rows->setVerticalSpacing(5);
            int row=0;
            for (const auto& [key,value] : fields) {
                auto text=new QLabel;
                text->setTextFormat(Qt::PlainText);
                text->setTextInteractionFlags(Qt::TextSelectableByMouse);
                text->setText(value);
                text->setWordWrap(true);
                rows->addWidget(new QLabel(key),row,0,Qt::AlignTop);
                rows->addWidget(text,row++,1);
            }
            body->addLayout(rows);
        };
        auto details=codecInfo.file;
        details.append({"Duration",stamp(media.duration)});
        details.append({"File size",QLocale().formattedDataSize(file.size(),2)});
        section("Original file",details);
        section("Audio",codecInfo.audio);
        section("Video",codecInfo.video);
        dialog.exec();
    }
    void showAbout() {
        auto dialog = new QDialog(this);
        dialog->setObjectName("aboutDialog");
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle("About CueSlice");
        auto layout = new QVBoxLayout(dialog);
        layout->setContentsMargins(24,22,24,24);
        layout->setSpacing(16);
        auto header = new QHBoxLayout;
        header->setSpacing(16);
        auto icon = new QLabel;
        icon->setPixmap(windowIcon().pixmap(QSize(64,64),devicePixelRatioF()));
        header->addWidget(icon);
        auto identity = new QVBoxLayout;
        identity->setSpacing(2);
        auto nameLabel = new QLabel(qApp->applicationName());
        nameLabel->setObjectName("brand");
        identity->addWidget(nameLabel);
        auto version = new QLabel("Version " + qApp->applicationVersion());
        version->setObjectName("aboutVersion");
        version->setTextInteractionFlags(Qt::TextSelectableByMouse);
        identity->addWidget(version);
        header->addLayout(identity);
        header->addStretch();
        layout->addLayout(header);
        auto description = new QLabel("Play, loop and extract audio and video clips. Adjust speed and pitch independently.");
        description->setWordWrap(true);
        description->setMinimumWidth(360);
        layout->addWidget(description);
        auto details = new QGridLayout;
        details->setHorizontalSpacing(24);
        details->setVerticalSpacing(8);
        auto row = [&](int index, QString title, QString value) {
            details->addWidget(new QLabel("<b>"+title+"</b>"),index,0);
            auto text = new QLabel(value);
            text->setTextInteractionFlags(Qt::TextSelectableByMouse);
            details->addWidget(text,index,1);
        };
        row(0,"Platform","Windows 11 (x64)");
        row(1,"Formats","MP3, WAV, FLAC and MP4");
        row(2,"Audio output","WASAPI Shared");
        row(3,"Interface",QString("Qt %1").arg(qVersion()));
        row(4,"Media engine",QString("FFmpeg %1").arg(QString::fromUtf8(av_version_info()).section('-',0,0)));
        row(5,"Speed and pitch",QString("SoundTouch %1").arg(soundtouch::SoundTouch::getVersionString()));
        details->setColumnStretch(1,1);
        layout->addLayout(details);
        dialog->open();
    }
    void showShortcuts() {
        if (!shortcutDialog) {
            shortcutDialog = new QDialog(this);
            shortcutDialog->setWindowTitle("Keyboard shortcuts");
            auto grid = new QGridLayout(shortcutDialog);
            grid->setContentsMargins(22,16,22,16);
            grid->setHorizontalSpacing(40);
            grid->setVerticalSpacing(6);
            int row = 0;
            auto heading = [&](QString title) {
                auto label = new QLabel(title);
                label->setObjectName("shortcutHeading");
                grid->addWidget(label,row++,0,1,2);
            };
            auto entry = [&](QString description,QString keys) {
                auto key = new Rounded<QLabel>(keys);
                key->setObjectName("shortcutKey");
                key->setAlignment(Qt::AlignCenter);
                grid->addWidget(new QLabel(description),row,0);
                grid->addWidget(key,row++,1,Qt::AlignRight);
            };
            heading("Playback and selection");
            for (auto binding : findChildren<QShortcut*>(Qt::FindDirectChildrenOnly))
                entry(binding->whatsThis(),binding->key().toString(QKeySequence::NativeText));
            heading("File and help");
            for (auto top : menuBar()->actions()) {
                if (!top->menu()) continue;
                for (auto action : top->menu()->actions()) {
                    for (const auto& key : action->shortcuts())
                        entry(action->text().remove('&').remove(QChar(0x2026)),key.toString(QKeySequence::NativeText));
                }
            }
            entry("Exit CueSlice","Alt+F4");
            heading("Navigation");
            entry("Open File, View or Help","Alt+F / Alt+V / Alt+H");
            entry("Next or previous control","Tab / Shift+Tab");
            entry("Adjust a focused value","↑ / ↓");
            entry("Close this dialog","Esc");
        }
        shortcutDialog->show();
        shortcutDialog->raise();
        shortcutDialog->activateWindow();
    }
    void restoreTheme(QSettings* prefs) {
        // Resolve the old System option once, keeping existing Dark and Light values.
        int saved = prefs->value("theme",1).toInt();
        if (saved==0) {
            saved = qApp->styleHints()->colorScheme()==Qt::ColorScheme::Dark ? 1 : 2;
            prefs->setValue("theme",saved);
        }
        theme->setChecked(saved==1);
        connect(theme,&QToolButton::toggled,prefs,[prefs](bool dark){
            prefs->setValue("theme",dark ? 1 : 2);
        });
    }
    void updateThemeIcon(bool dark) {
        QPixmap icon(60,60);
        icon.fill(Qt::transparent);
        QPainter p(&icon);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(3,3);
        p.translate(10,10);
        if (dark) {
            p.setPen(QPen(QColor("#ffce72"),1.6,Qt::SolidLine,Qt::RoundCap));
            p.drawEllipse(QPointF(),4,4);
            for (int i=0;i<8;++i) {
                p.drawLine(QPointF(0,6.5),QPointF(0,8.5));
                p.rotate(45);
            }
        } else {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#285073"));
            p.drawEllipse(QPointF(),8,8);
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.drawEllipse(QPointF(4,-4),7.5,7.5);
        }
        p.end();
        theme->setIcon(QIcon(icon));
        theme->setToolTip(dark ? "Switch to light mode" : "Switch to dark mode");
        theme->setAccessibleName(theme->toolTip());
    }
    void styleWindow() {
        bool dark = theme->isChecked();
        updateThemeIcon(dark);
        line->dark = dark;
        mixer->sync();
        mixer->picture->update();
        line->update();
        QPalette pal = QApplication::style()->standardPalette();
        if (dark) {
            pal.setColor(QPalette::Button,"#22333f");
            pal.setColor(QPalette::ButtonText,"#eaf1f6");
            pal.setColor(QPalette::Text,"#eaf1f6");
            pal.setColor(QPalette::Base,"#22333f");
            pal.setColor(QPalette::Window,"#18242e");
            pal.setColor(QPalette::WindowText,"#eaf1f6");
        }
        setPalette(pal);
        setStyleSheet(QString(R"(
            QWidget { color:%1; background:%2; font: 10pt "Segoe UI"; }
            QMenuBar { padding:2px 12px; }
            QPushButton,QComboBox,QCheckBox,QLabel#shortcutKey,QToolButton#stems {
                selection-background-color:%5; alternate-background-color:%4;
            }
            QMenuBar QToolButton { border:none; border-radius:9px; background:transparent; }
            QMenuBar QToolButton:hover, QMenuBar QToolButton:focus { background:%3; }
            QMenu::item { padding:7px 22px; }
            QMenu::item:disabled { color:%6; }
            QMenu#stemsMenu::separator { height:1px; background:%4; margin:3px 9px; }
            QPushButton,QComboBox { background:%3; border:1px solid transparent;
                border-radius:9px; padding:7px 11px; min-height:20px; }
            QComboBox { padding-right:20px; combobox-popup:0; }
            QComboBox QAbstractItemView {
                background:%3; color:%1; border:1px solid %4; padding:0; margin:0;
                selection-background-color:%5; selection-color:%2; outline:none;
            }
            QComboBox QAbstractItemView::item { padding:5px 8px; }
            QComboBox QAbstractItemView::item:selected { background:%5; color:%2; }
            QFrame#zoomDivider { background:%6; border:none; }
            QToolButton#stems { padding:7px 17px 7px 10px; min-height:20px; border:1px solid transparent;
                background:%3; border-radius:9px; }
            QToolButton#stems:checked,QToolButton#stems:hover { color:%5; }
            QToolButton#stems:disabled { color:%6; }
            QToolButton#stems::menu-button { width:17px; border-left:1px solid %4; margin:5px 0; }
            QCheckBox#stemCheck { spacing:7px; }
            QCheckBox#stemCheck:disabled { color:%6; }
            QCheckBox#stemCheck::indicator { width:18px; height:18px; border:none; background:transparent; }
            QWidget#mixBar,QFrame#instrument { background:%3; border-radius:7px; }
            QWidget#mixBar QLabel,QWidget#mixBar QCheckBox,QFrame#instrument QWidget { background:transparent; }
            QWidget#mixBar QPushButton { padding:4px 9px; }
            QWidget#mixBar QPushButton#listenMode { min-width:68px; font-weight:600; }
            QFrame#instrument QPushButton {
                padding:0; min-height:22px; font-weight:bold; alternate-background-color:%6;
            }
            QFrame#instrument QPushButton:checked { background:%5; color:%2; }
            QWidget#compareBar QPushButton { padding:3px 8px; }
            QFrame#instrument QRadioButton { font-size:9pt; spacing:5px; padding:0; }
            QFrame#instrument QRadioButton::indicator {
                width:10px; height:10px; border-radius:6px; border:1px solid %6; background:transparent; }
            QFrame#instrument QRadioButton::indicator:checked { background:%5; border-color:%5; }
            QFrame#instrument QRadioButton#sourceB::indicator:checked { background:%7; border-color:%7; }
            QFrame#instrument QRadioButton#sourceC::indicator:checked { background:#b184e8; border-color:#b184e8; }
            QPushButton#sourceC:checked { background:#ccabff; color:#10232b; }
            QFrame#instrument QRadioButton:hover { color:%8; }
            QPushButton#sourceA:checked {
                background:#51e1bf; color:#10232b; }
            QPushButton#sourceB:checked {
                background:#78c4ff; color:#10232b; }
            QFrame#instrument QPushButton#mute:checked { background:#fa927c; color:#152330; }
            QSplitter#mixSplit::handle:vertical { background:%4; margin:3px 0; }
            QSplitter#mixSplit::handle:vertical:hover { background:%7; }
            QLineEdit#stemPath { padding:6px; border:1px solid %4; background:%3; border-radius:5px; }
            QFrame#drillBanner { background:%3; border-radius:9px; }
            QFrame#drillBanner QLabel { background:transparent; font:600 11pt "Segoe UI"; }
            QFrame#drillBanner QLabel#liveSpeed { color:%5; font:bold 21pt "Consolas"; }
            QFrame#drillBanner QLabel#liveRep { font:bold 16pt "Segoe UI"; }
            QFrame#drillBanner QProgressBar { background:%4; border:none; border-radius:4px; }
            QFrame#drillBanner QProgressBar::chunk { background:%5; border-radius:4px; }
            QAbstractSpinBox { background:%3; min-height:34px; }
            QCheckBox#exportEffects {
                background:%3; border:1px solid transparent; border-radius:9px;
                spacing:9px; padding:6px 10px; font-weight:600;
            }
            QCheckBox#exportEffects::indicator {
                width:18px; height:18px; border:2px solid transparent; border-radius:5px; background:%2;
            }
            QCheckBox#exportEffects::indicator:checked { background:%5; }
            QMenu::item:selected { border:1px solid %5; }
            QPushButton#primary,QPushButton:checked { background:%5; color:%2; font-weight:600; }
            QPushButton#clearRecent { color:%5; font-weight:600; padding:5px 18px; }
            QPushButton#clearRecent:hover,QPushButton#clearRecent:focus { background:%5; color:%2; }
            QPushButton:disabled,QPushButton#primary:disabled { background:%3; color:%6; }
            QLabel#brand { color:%5; font: bold 17pt "Segoe UI"; padding-right:12px; }
            QLabel#clock { font: bold 16pt "Consolas"; }
            QLabel#shortcutHeading { color:%5; font-weight:bold; padding:6px 0 2px; }
            QLabel#historyTitle { font: bold 15pt "Segoe UI"; }
            QScrollBar#historyScroll:vertical {
                background:transparent; border:none; width:12px; margin:0;
            }
            QScrollBar#wavePan:horizontal { background:%3; border:0; border-radius:7px; margin:0; }
            QScrollBar#wavePan::handle:horizontal { background:%7; min-width:32px; border-radius:5px; margin:3px 0; }
            QScrollBar#wavePan::handle:horizontal:hover { background:%8; }
            QScrollBar#wavePan::add-line:horizontal, QScrollBar#wavePan::sub-line:horizontal {
                width:0; background:transparent;
            }
            QScrollBar#wavePan::add-page:horizontal, QScrollBar#wavePan::sub-page:horizontal {
                background:transparent;
            }
            QScrollBar#historyScroll::handle:vertical {
                background:%7; margin:0 3px; border-radius:3px; min-height:32px;
            }
            QScrollBar#historyScroll::handle:vertical:hover { background:%8; }
            QScrollBar#historyScroll::add-line:vertical, QScrollBar#historyScroll::sub-line:vertical {
                height:0; border:none; background:transparent;
            }
            QScrollBar#historyScroll::add-page:vertical, QScrollBar#historyScroll::sub-page:vertical {
                background:transparent;
            }
            QPushButton#releaseCard { background:%3; border-radius:9px; padding:0; }
            QPushButton#releaseCard QLabel { background:transparent; }
            QLabel#releaseHeading { font-weight:bold; }
            QLabel#releaseArrow { color:%5; font: 16pt "Segoe UI"; }
            QLabel#shortcutKey { background:%3; border:1px solid transparent; border-radius:4px;
                min-width:40px; padding:2px 8px; font-weight:600; }
        )").arg(dark?"#eaf1f6":"#162836",dark?"#18242e":"#f1f5f8",dark?"#22333f":"#ffffff",
                dark?"#374954":"#d4dee6",dark?"#51e1bf":"#007864",dark?"#8495a2":"#748696",
                dark?"#38a6cd":"#187fa4",dark?"#64c8eb":"#0c6285"));
        auto fitField = [](QAbstractSpinBox* box, const QString& text) {
            box->ensurePolished();
            QStyleOptionSpinBox opt;
            opt.initFrom(box);
            opt.frame = box->hasFrame();
            opt.buttonSymbols = box->buttonSymbols();
            auto editor = box->style()->subControlRect(QStyle::CC_SpinBox, &opt,
                                                       QStyle::SC_SpinBoxEditField, box);
            int controls = opt.rect.width() - editor.width();
            box->setFixedWidth(controls + box->fontMetrics().horizontalAdvance(text) + 8);
        };
        for (auto box : {in,out}) fitField(box,box->maximumTime().toString(box->displayFormat()));
        for (auto box : {speed,pitch,cents}) {
            auto text = box->locale().toString(box->minimum(),'f',box->decimals());
            fitField(box,text+box->suffix());
        }
    }
    bool detailCovers(double left) const {
        if (line->visible!=cachedViewSpan) return false;
        auto covers=[&](const Timeline* wave) {
            return !wave->detail.empty() && left>=wave->detailStart &&
                   left+line->visible<=wave->detailEnd+1e-9;
        };
        if (!covers(line)) return false;
        if (mixer->state.visible) {
            for (int i=0;i<stems::trackCount;++i)
                if (mixer->state.tracks[i].media.audio && !covers(mixer->rows[i].wave)) return false;
        }
        return true;
    }
    void updateWaveView() {
        panInProgress=false;
        line->pendingSpan=0;
        mixer->viewChanged();
        bool audio=media.audio && !line->video;
        updateZoomControls();
        if (audio && line->zoomed() && detailCovers(line->offset)) return;
        ++viewId;
        detailScan.request_stop();
        detailDelay.stop();
        line->detail.clear();
        for (auto& row : mixer->rows) row.wave->detail.clear();
        if (audio && line->zoomed()) detailDelay.start(playing || line->peaks.empty() ? 0 : 75);
    }
    void updateZoomControls() {
        bool audio=media.audio && !line->video;
        for (auto b : {zoomIn,zoomOut,fit}) b->setVisible(audio);
        zoomLevel->setVisible(audio);
        zoomLabel->setVisible(audio);
        zoomDivider->setVisible(audio);
        if (!audio) return;
        zoomIn->setEnabled(line->visible>line->minimumSpan());
        zoomOut->setEnabled(line->zoomed());
        fit->setEnabled(line->zoomed());
        double factor=media.duration/line->visible;
        zoomLevel->setText(QString::number(factor,'f',factor<10 && factor!=std::round(factor) ? 1 : 0)+"×");
    }
    void loadDetail() {
        // Decode ahead during playback so short views can share one block.
        double left=line->pendingSpan ? line->pendingLeft : line->offset;
        double seconds=line->pendingSpan ? line->pendingSpan : line->visible;
        double span=playing ? qBound(seconds,0.5,seconds*6) : seconds;
        double first=left;
        // Reuse a strip of detailed peaks across successive drag ticks in either direction.
        if (double step=line->edgeStep()) {
            double extra=std::min(seconds,2.);
            first=step<0 ? std::max(0.,left-extra) : left;
            span=seconds+(step>0 ? extra : 0.);
        }
        double end=std::min(media.duration,left+span);
        std::vector<std::pair<Timeline*,Clip>> views;
        views.emplace_back(line,Clip{media,first,end});
        if (mixer->state.visible) {
            for (int i=0;i<stems::trackCount;++i) {
                const auto& track=mixer->state.tracks[i];
                if (track.media.audio)
                    views.emplace_back(mixer->rows[i].wave,stems::Mixer::waveClip(track,first,end));
            }
        }
        detailScan=std::jthread([this,id=viewId,views=std::move(views),first,left,end,seconds](std::stop_token stop){
            try {
                // Only complete, aligned peak sets are handed to the UI thread.
                std::vector<std::pair<Timeline*,Peaks>> ready;
                for (const auto& [wave,clip] : views) {
                    waveform(clip,stop,[&](Peaks p){ ready.emplace_back(wave,std::move(p)); },false);
                    if (stop.stop_requested()) return;
                }
                QMetaObject::invokeMethod(this,[this,id,first,left,end,seconds,ready=std::move(ready)]() mutable {
                    if (viewId!=id) return;
                    for (auto& [wave,peaks] : ready) {
                        wave->detailStart=first;
                        wave->detailEnd=end;
                        wave->detail=std::move(peaks);
                        wave->update();
                    }
                    cachedViewSpan=seconds;
                    if (line->pendingSpan) {
                        if (panInProgress && line->pendingLeft!=left) {
                            // Show a complete intermediate frame without moving
                            // the thumb back from the user's latest position.
                            line->offset=left;
                            line->update();
                            mixer->sync();
                            detailDelay.start(0);
                            return;
                        }
                        panInProgress=false;
                        line->applyView(left,seconds);
                        mixer->viewChanged();
                        updateZoomControls();
                    }
                });
            } catch (const std::exception& e) {
                QMetaObject::invokeMethod(this,[this,id,error=QString::fromUtf8(e.what())]{
                    if (viewId==id) {
                        panInProgress=false;
                        line->applyView(line->offset,line->visible);
                        updateZoomControls();
                        status->setText(error);
                    }
                });
            }
        });
    }
    void configureDrill() {
        if (!once->isEnabled() || drilling) return;
        auto dialog=new DrillDialog(this,drill.settings);
        connect(dialog,&QDialog::accepted,this,[this,dialog]{
            drill.settings=dialog->settings();
            if (!dialog->startRequested || !once->isEnabled()) return;
            pause();
            drill.audiblePass=0;
            drill.countFrame=0;
            shownPass=-5;
            setDrilling(true);
            start(true);
        });
        dialog->open();
    }
    void setDrilling(bool active) {
        drilling=active;
        drillButton->setText(active ? "Stop drill" : "Drill…");
        drillButton->setToolTip(active ? "End this practice session" : "Practise a selection at increasing speeds");
        loop->setEnabled(!active && once->isEnabled());
        speed->setEnabled(!active);
        findChild<QPushButton*>("resetSpeed")->setEnabled(!active);
        findChild<QPushButton*>("resetAll")->setEnabled(!active);
        speedLabel->setText(active ? "<b>Normal speed</b>" : "<b>Speed</b>");
        drillBanner->setVisible(active);
    }
    void stopDrill() {
        if (!drilling) return;
        pause();
        setDrilling(false);
        status->setText("Drill stopped");
    }
    void repaintTime() {
        int pass=drill.audiblePass.load();
        int beat=CountIn{drill.settings.bpm}.beatAt(drill.countFrame.load());
        if (drilling && beat && shownPass!=(beat<0 ? -6 : -beat)) {
            shownPass=beat<0 ? -6 : -beat;
            drillState->setText("Count-in");
            drillProgress->setText(beat<0 ? "Get ready" : QString("Beat %1 of 4").arg(beat));
            drillRep->setText(QString("%1 BPM").arg(drill.settings.bpm));
            drillTarget->setText("Start  "+speedText(drill.settings.initial));
            drillSteps->setRange(0,4);
            drillSteps->setValue(std::max(0,beat));
        } else if (drilling && !beat && shownPass!=pass) {
            shownPass=pass;
            drillState->setText("Drill speed");
            const auto& s=drill.settings;
            drillProgress->setText(speedText(s.speedAt(pass)));
            drillRep->setText(QString("Rep %1 of %2").arg(pass%s.repeats+1).arg(s.repeats));
            drillTarget->setText("Target  "+speedText(s.target));
            drillSteps->setRange(0,1+s.targetPass()/s.repeats);
            drillSteps->setValue(1+pass/s.repeats);
        }
        double t = position.load();
        if (!clock->text().isEmpty() && t==line->cursor) return;
        clock->setText(stamp(t));
        if (playing && line->zoomed() && !line->selecting() && !line->pendingSpan && line->containsTime(line->cursor) &&
            !line->containsTime(t) && !line->pan->isSliderDown()) {
            double left=qBound(0.,t-line->visible*0.1,media.duration-line->visible);
            line->panTo(left);
        }
        line->cursor = t;
        mixer->sync();
        line->update();
    }
    void setRange(double a,double b) {
        stopDrill();
        if (playing && selectionOnly) pause();
        a = qBound(0.,a,media.duration);
        b = qBound(a,b,media.duration);
        line->start = a;
        line->end = b;
        line->boundaryTimer.stop();
        // Updating the fields from a drag must not feed rounded times back into the range.
        auto syncField = [](QTimeEdit* box,double seconds) {
            QTime time=QTime::fromMSecsSinceStartOfDay(qRound(seconds*1000));
            if (box->time()==time) return;
            QSignalBlocker block(box);
            box->setTime(time);
        };
        syncField(in,a);
        syncField(out,b);
        bool valid = b-a>=0.000999;
        if (!valid) loop->setChecked(false);
        loop->setEnabled(valid);
        once->setEnabled(valid);
        copyRange->setEnabled(valid);
        drillButton->setEnabled(valid);
        drillButton->setToolTip(valid ? "Practise a selection at increasing speeds" : "Select a range to start a drill");
        updateSaveControls();
        length->setText("Duration   "+stamp(b-a));
        mixer->sync();
        line->update();
    }
    void mark(bool first) {
        double t = position.load();
        if (first) setRange(t,line->end>t ? line->end : media.duration);
        else setRange(line->start<t ? line->start : 0,t);
    }
    void pause() {
        ++run;
        adjust.stop();
        player.request_stop();
        if (player.joinable()) player.join();
        playing=false;
        if (drilling) drillState->setText("Drill paused");
        playButton->setText("▶  Play");
    }
    void seek(double t) {
        if (drilling && (t<line->start || t>=line->end)) stopDrill();
        bool resume = playing && t<media.duration;
        pause();
        position=t;
        line->reveal(t);
        if (t<line->start || t>=line->end) loop->setChecked(false);
        if (resume) start(drilling || loop->isChecked(),true);
        repaintTime();
    }
    void updateTuning() {
        tuning.store({qRound(speed->value()*100),qRound(pitch->value()*100+cents->value())});
    }
    Clip clip(bool apply) const {
        return {media,line->start,line->end,apply ? speed->value() : 1,
                apply ? pitch->value()+cents->value()/100 : 0,loop->isChecked(),mixer->live.load()};
    }
    void toggle() {
        if (playing) pause();
        else start(drilling || loop->isChecked(),true);
    }
    void start(bool range, bool resume=false) {
        if (!media.duration) return;
        pause();
        auto c = clip(true);
        updateTuning();
        if (!range) { c.start=0; c.end=media.duration; c.loop=false; }
        double t = position.load();
        if (drilling) c.loop=true;
        if (resume && !c.loop && t>=c.start && t<c.end) c.start=t;
        position=c.loop && resume && t>=c.start && t<c.end-0.001 ? t : c.start;
        line->reveal(position.load());
        playing=true;
        if (drilling) {
            drillState->setText(drill.countFrame>=0 ? "Count-in" : "Drill speed");
            repaintTime();
        }
        selectionOnly=range;
        playButton->setText("Ⅱ  Pause");
        player=std::jthread([this,c,id=run,deviceId=output->currentData().toString(),
                             session=drilling ? &drill : nullptr](std::stop_token token){
            QString error;
            try { play(c,token,position,volume,deviceId,tuning,session,&mixer->live); }
            catch (std::exception& e) { error=e.what(); }
            QMetaObject::invokeMethod(this,[this,id,error]{
                if (id!=run) return;
                pause();
                if (drilling) {
                    setDrilling(false);
                    status->setText("Drill complete at "+speedText(drill.settings.target));
                }
                if (!error.isEmpty()) status->setText(error);
            });
        });
    }
    void rememberFile(const QString& path) {
        QString fullPath=QFileInfo(path).absoluteFilePath();
        recentFiles.removeIf([&](const QString& saved){
            return saved.compare(fullPath,Qt::CaseInsensitive)==0;
        });
        recentFiles.prepend(fullPath);
        if (recentFiles.size()>recentLimit) recentFiles.removeLast();
        if (windowSettings) windowSettings->setValue("recentFiles",recentFiles);
    }
    void populateRecentFiles() {
        recentMenu->clear();
        if (recentFiles.isEmpty()) {
            recentMenu->addAction("No recent files")->setEnabled(false);
            return;
        }
        for (const auto& path : recentFiles) {
            QFileInfo info(path);
            auto folder=QDir::toNativeSeparators(info.absolutePath());
            auto label=info.fileName()+"    —    "+recentMenu->fontMetrics().elidedText(folder,Qt::ElideMiddle,260);
            label=recentMenu->fontMetrics().elidedText(label,Qt::ElideMiddle,560);
            auto item=recentMenu->addAction(label.replace("&","&&"),this,[this,path]{ load(path); });
            item->setToolTip(QDir::toNativeSeparators(path));
        }
        recentMenu->addSeparator();
        auto clearAction = new QWidgetAction(recentMenu);
        clearAction->setText("&Clear Recent Files");
        auto footer = new QWidget;
        auto layout = new QHBoxLayout(footer);
        layout->setContentsMargins(12,8,12,10);
        auto clear = new Rounded<QPushButton>("Clear Recent Files");
        clear->setObjectName("clearRecent");
        clear->setCursor(Qt::PointingHandCursor);
        layout->addWidget(clear,0,Qt::AlignCenter);
        footer->setFocusProxy(clear);
        clearAction->setDefaultWidget(footer);
        connect(clear,&QPushButton::clicked,clearAction,&QAction::trigger);
        connect(clearAction,&QAction::triggered,this,[this]{
            recentFiles.clear();
            if (windowSettings) windowSettings->remove("recentFiles");
        });
        recentMenu->addAction(clearAction);
    }
    void browse() {
        auto path = QFileDialog::getOpenFileName(this,"Open recording, configuration or session",{},
            "Media and configurations (*.mp3 *.wav *.wave *.flac *.mp4 *-CueSplice.json *-CueSlice-session.json);;"
            "CueSlice sessions (*-CueSlice-session.json);;"
            "FLAC audio (*.flac);;"
            "CueSlice configurations (*-CueSplice.json *-CueSplice.json.mp3 *-CueSplice.json.wav *-CueSplice.json.wave *-CueSplice.json.flac *-CueSplice.json.mp4)");
        if (!path.isEmpty()) load(path);
    }
    QJsonObject currentConfiguration() const {
        return config::document(media.path,{speed->value(),line->start,line->end,qRound(pitch->value()),
            qRound(cents->value()),loop->isChecked(),effects->isChecked(),drill.settings});
    }
    void saveConfiguration() {
        if (media.path.isEmpty()) return;
        const QString path=config::pathFor(media.path);
        if (QFileInfo::exists(path) && QMessageBox::question(this,"Replace configuration?",
                "Replace the existing configuration with settings for "+QFileInfo(media.path).fileName()+"?\n\n"+
                QDir::toNativeSeparators(path),
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        try {
            config::writeJson(path,currentConfiguration());
            rememberFile(path);
            status->setText("Saved "+QFileInfo(path).fileName());
            status->setToolTip(QDir::toNativeSeparators(path));
            QMessageBox::information(this,"Configuration saved",
                "Configuration saved for "+QFileInfo(media.path).fileName()+"\n\n"+QDir::toNativeSeparators(path));
        } catch (const std::exception& e) {
            if (testMode) throw;
            QMessageBox::warning(this,"Cannot save configuration",QString::fromUtf8(e.what()));
        }
    }
    void rememberSession(const QString& path) {
        sessionPath=path;
        if (!path.isEmpty() && windowSettings) windowSettings->setValue("sessions/last",path);
        setWindowTitle(path.isEmpty() ? "CueSlice" : QFileInfo(path).fileName().chopped(sessions::suffix.size())+" — CueSlice");
    }
    void resumeLastSession() {
        if (!windowSettings || !restoreSession->isChecked()) return;
        auto path=windowSettings->value("sessions/last").toString();
        if (!sessions::isSession(path)) return;
        if (QFileInfo(path).isFile()) load(path);
        else status->setText("Last session moved. Use File → Open session… to locate it.");
    }
    sessions::Snapshot sessionSnapshot() const {
        sessions::Snapshot s;
        s.practice=currentConfiguration();
        s.original=media;
        s.mixer=mixer->state;
        s.position=position.load();
        s.offset=line->pendingSpan ? line->pendingLeft : line->offset;
        s.span=line->pendingSpan ? line->pendingSpan : line->visible;
        s.scroll=mixer->list->verticalScrollBar()->value();
        s.split=mixer->sizes();
        if (drilling) {
            s.pass=drill.audiblePass.load();
            s.countFrame=drill.countFrame.load();
        }
        return s;
    }
    // Keep disk copies and validation off the UI thread. Finish validation before replacing the current session.
    void sessionTask(QString title,const std::function<void(const sessions::Progress&,const sessions::Locate&,std::stop_token)>& task) {
        QProgressDialog progress(title,"Cancel",0,0,this);
        progress.setWindowTitle(title);
        progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumWidth(400);
        progress.setMinimumDuration(0);
        progress.setValue(0);
        QEventLoop done;
        std::exception_ptr failure;
        std::jthread worker([&](std::stop_token stop){
            QString last;
            auto report=[&](QString file){
                if (stop.stop_requested()) throw sessions::Cancelled{};
                if (last==file) return;
                last=file;
                QMetaObject::invokeMethod(&progress,[&,file]{progress.setLabelText(title+"\n"+file);},Qt::QueuedConnection);
            };
            auto locate=[&](QString file){
                QString replacement;
                QMetaObject::invokeMethod(&progress,[&]{
                    if (!testMode && !stop.stop_requested())
                        replacement=QFileDialog::getOpenFileName(&progress,"Locate missing session file — "+file,{},
                            "Media (*.wav *.wave *.mp3 *.flac *.mp4)");
                },Qt::BlockingQueuedConnection);
                return replacement;
            };
            try { task(report,locate,stop); }
            catch (...) { failure=std::current_exception(); }
            QMetaObject::invokeMethod(&done,&QEventLoop::quit,Qt::QueuedConnection);
        });
        connect(&progress,&QProgressDialog::canceled,this,[&]{worker.request_stop();});
        done.exec();
        worker.join();
        if (failure) std::rethrow_exception(failure);
    }
    QString newSessionPath() {
        QDialog dialog(this);
        dialog.setWindowTitle("Save session as");
        auto layout=new QVBoxLayout(&dialog);
        layout->setContentsMargins(20,18,20,18);
        layout->setSpacing(9);
        layout->addWidget(new QLabel("<b>Session name</b>"));
        auto title=new QLineEdit(sessionPath.isEmpty() ? QFileInfo(media.path).completeBaseName() :
            QFileInfo(sessionPath).fileName().chopped(sessions::suffix.size())+" copy");
        layout->addWidget(title);
        layout->addWidget(new QLabel("<b>Save in</b>"));
        auto row=new QHBoxLayout;
        auto folder=new QLineEdit(QDir::toNativeSeparators(sessionPath.isEmpty() ?
            QFileInfo(media.path).absolutePath() : QDir::cleanPath(QFileInfo(sessionPath).absoluteDir().absoluteFilePath(".."))));
        title->setObjectName("stemPath");
        folder->setObjectName("stemPath");
        row->addWidget(folder,1);
        auto browseFolder=new Rounded<QPushButton>("Browse…");
        row->addWidget(browseFolder);
        layout->addLayout(row);
        connect(browseFolder,&QPushButton::clicked,&dialog,[&]{
            auto dir=QFileDialog::getExistingDirectory(&dialog,"Choose parent folder",folder->text());
            if (!dir.isEmpty()) folder->setText(QDir::toNativeSeparators(dir));
        });
        qint64 bytes=QFileInfo(media.path).size();
        for (const auto& t : mixer->state.tracks) if (t.media.audio) bytes+=QFileInfo(t.media.path).size();
        auto contents=QString("The folder will include the original recording");
        int tracks=mixer->state.size();
        if (tracks) contents+=QString(" and %1 %2").arg(tracks).arg(tracks==1 ? "stem" : "stems");
        auto details=new QLabel(contents+".\nSource files total "+QLocale().formattedDataSize(bytes)+
            ". Generated stems use FLAC where supported.\nMove or share the whole folder to keep the files together.");
        details->setObjectName("sessionDetails");
        details->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
        layout->addWidget(details);
        layout->addSpacing(4);
        layout->addWidget(new QLabel("<b>Session file</b>"));
        // Reserve space even when the initial name only shows a one-line validation message.
        auto preview=new QPlainTextEdit;
        preview->setAccessibleName("Session file");
        preview->setReadOnly(true);
        preview->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        preview->setFrameShape(QFrame::NoFrame);
        preview->document()->setDocumentMargin(0);
        preview->verticalScrollBar()->setObjectName("historyScroll");
        layout->addWidget(preview,1);
        preview->ensurePolished();
        preview->setMinimumHeight(4*preview->fontMetrics().lineSpacing()+6);
        preview->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Ignored);
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        QString path;
        auto refreshPath=[&]{
            auto base=title->text().trimmed();
            if (base.endsWith(sessions::folderSuffix,Qt::CaseInsensitive)) base.chop(sessions::folderSuffix.size());
            auto parent=QDir::fromNativeSeparators(folder->text().trimmed());
            auto dir=QDir(parent).filePath(base+sessions::folderSuffix);
            path=QDir(dir).filePath(base+sessions::suffix);
            QString error;
            if (base.isEmpty() || base.endsWith('.') || base.contains(QRegularExpression(R"([<>:"/\\|?*])")))
                error="Enter a valid session name.";
            else if (!QDir::isAbsolutePath(parent) || !QDir(parent).exists()) error="Choose an existing parent folder.";
            else if (QFileInfo::exists(dir)) error="This folder already exists. Choose a new name.";
            preview->setPlainText(error.isEmpty() ? QDir::toNativeSeparators(path) : error);
            buttons->button(QDialogButtonBox::Save)->setEnabled(error.isEmpty());
        };
        connect(title,&QLineEdit::textChanged,&dialog,refreshPath);
        connect(folder,&QLineEdit::textChanged,&dialog,refreshPath);
        connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        refreshPath();
        title->selectAll();
        dialog.resize(640,dialog.minimumSizeHint().height());
        return dialog.exec()==QDialog::Accepted ? path : QString();
    }
    void saveSession(bool saveAs) {
        if (!saveSessionAction->isEnabled()) return;
        bool create=saveAs || sessionPath.isEmpty();
        auto path=create ? newSessionPath() : sessionPath;
        if (path.isEmpty()) return;
        try {
            auto snapshot=sessionSnapshot();
            sessionTask("Saving session…",[&](const auto& report,const auto&,std::stop_token stop){
                sessions::save(path,snapshot,create,report,stop);
            });
            rememberSession(path);
            rememberFile(path);
            status->setText("Saved "+QFileInfo(path).fileName());
            status->setToolTip(QDir::toNativeSeparators(path));
        } catch (sessions::Cancelled&) { status->setText("Session save cancelled"); }
        catch (const std::exception& e) {
            if (testMode) throw;
            QMessageBox::warning(this,"Cannot save session",QString::fromUtf8(e.what()));
        }
    }
    void load(QString path) {
        Media next;
        CodecInfo nextInfo;
        config::Settings settings;
        const bool isConfig=config::isConfiguration(path);
        const bool isSession=sessions::isSession(path);
        sessions::Snapshot restored;
        try {
            if (isSession) {
                sessionTask("Opening session…",[&](const auto& report,const auto& locate,std::stop_token){
                    restored=sessions::read(path,nextInfo,locate,report);
                });
                next=restored.original;
                settings=config::settings(restored.practice,next.duration);
            } else if (isConfig) {
                auto root=config::read(path);
                next=inspect(config::mediaFor(path,root),&nextInfo);
                settings=config::settings(root,next.duration);
            } else next=inspect(path,&nextInfo);
        }
        catch (sessions::Cancelled&) { return; }
        catch (std::exception& e) {
            if (testMode) throw;
            QMessageBox::warning(this,isSession ? "Cannot open session" : isConfig ? "Cannot open configuration" : "Cannot open file",
                                 QString::fromUtf8(e.what()));
            return;
        }
        rememberFile(path);
        rememberSession(isSession ? path : QString());
        saveConfig->setEnabled(true);
        stemWorker.request_stop();
        pause();
        ++generation;
        scan.request_stop();
        video.request_stop();
        scan={}; video={};
        pendingFrame=false;
        line->cancelSelectionDrag();
        media=next;
        codecInfo=std::move(nextInfo);
        codecAction->setEnabled(true);
        position=0;
        line->duration=media.duration;
        line->video=media.video;
        line->cursor=0;
        clock->setText(stamp(0));
        line->detail.clear();
        line->applyView(isConfig ? settings.start : 0,
                        media.video || isSession ? media.duration : media.duration/Timeline::openingZoom);
        line->image={};
        line->peaks.clear();
        mixer->install(restored.mixer,media.video);
        updateWaveView();
        setRange(settings.start,settings.end);
        selectionOnly=false;
        speed->setValue(settings.speed);
        pitch->setValue(settings.semitones);
        cents->setValue(settings.cents);
        updateTuning();
        effects->setChecked(settings.applyOnSave);
        loop->setChecked(settings.loop);
        drill.settings=settings.drill;
        name->setText(QFileInfo(media.path).fileName());
        name->setToolTip(media.path);
        duration->setText("/  "+stamp(media.duration));
        status->setText(media.video ? "Drag to select   ·   Click to seek   ·   Space to play or pause"
                                    : "Drag to select   ·   Click to seek   ·   Scroll to zoom");
        status->setToolTip({});
        if (isSession) {
            line->setView(restored.offset,restored.span);
            if (media.video && restored.mixer.visible) mixer->setSizes(restored.split);
            QTimer::singleShot(0,this,[this,id=generation,scroll=restored.scroll]{
                if (generation==id) mixer->list->verticalScrollBar()->setValue(scroll);
            });
            if (restored.pass>=0) {
                drill.audiblePass=restored.pass;
                drill.countFrame=restored.countFrame;
                shownPass=-5;
                setDrilling(true);
            }
        }
        if (isConfig || isSession) {
            position=isSession ? restored.position : settings.start;
            repaintTime();
            if (drilling) drillState->setText("Drill paused");
            status->setText("Loaded "+QFileInfo(path).fileName());
            status->setToolTip(QDir::toNativeSeparators(path));
        }
        auto report = [this,id=generation](QString error){
            QMetaObject::invokeMethod(this,[this,id,error]{ if (generation==id) status->setText(error); });
        };
        if (media.audio) scan=std::jthread([this,id=generation,report](std::stop_token stop){
            try {
                waveform({media,0,media.duration},stop,[this,id](Peaks peaks){
                    QMetaObject::invokeMethod(this,[this,id,p=std::move(peaks)]() mutable {
                        if (generation==id) { line->peaks=std::move(p); line->update(); }
                    });
                });
            } catch (std::exception& e) { report(e.what()); }
        });
        if (media.video) video=std::jthread([this,id=generation,report](std::stop_token stop){
            try {
                videoFrames(media,stop,position,[this,id,stop](QImage image){
                    while (pendingFrame && !stop.stop_requested()) std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    if (stop.stop_requested()) return;
                    pendingFrame=true;
                    QMetaObject::invokeMethod(this,[this,id,image]{
                        if (generation==id) {
                            line->image=image;
                            if (mixer->state.visible) mixer->picture->update();
                            else line->update();
                            pendingFrame=false;
                        }
                    });
                });
            } catch (std::exception& e) { report(e.what()); }
        });
    }
    void updateSaveControls() {
        updateStemControls();
        fileExport->setEnabled(media.duration>0 && !exporting);
        selectionExport->setEnabled(once->isEnabled() && !exporting);
        saveFile->setEnabled(fileExport->isEnabled());
        save->setEnabled(selectionExport->isEnabled());
    }
    void updateStemControls() {
        const auto& state=mixer->state;
        bool populated=state.size()!=0;
        importTracks->setEnabled(media.audio && !jobProgress);
        mixer->importButton->setEnabled(importTracks->isEnabled());
        generateTracks->setEnabled(media.audio && engine.available() && !jobProgress);
        generateTracks->setToolTip(engine.available() ? "Separate the original audio" : "Local separation engine unavailable");
        mixer->generateButton->setEnabled(generateTracks->isEnabled());
        mixer->generateButton->setToolTip(generateTracks->toolTip());
        cacheTracks->setEnabled(!jobProgress && !exporting);
        saveTracks->setEnabled(populated && !exporting);
        saveSessionAction->setEnabled(media.duration>0 && !jobProgress && !exporting);
        saveSessionAsAction->setEnabled(saveSessionAction->isEnabled());
        mixer->saveButton->setEnabled(saveTracks->isEnabled());
        showTracks->setEnabled(media.audio);
        showTracks->setChecked(state.visible);
        stemsButton->setEnabled(media.audio);
        stemsButton->setChecked(state.visible);
        stemsButton->setText(!state.visible && state.active ? "Stems · Mix" : "Stems");
        stemsButton->setToolTip(state.visible ? "Hide mixer (M)" : "Show mixer (M)");
    }
    void showMixer(bool visible) {
        mixer->display(visible && media.audio,media.video);
        updateWaveView();
    }
    void generateStems() {
        if (!generateTracks->isEnabled()) return;
        separation::Request req{media};
        if (!separation::choose(this,req,line->start,line->end,engine.roles,engine.alternatives,mixer->state)) return;
        int base=req.bank*stems::count;
        QStringList replaced;
        for (int i : req.roles) if (mixer->state.tracks[base+i].media.audio) replaced<<stems::names[i];
        if (req.roles.contains(stems::combinedGuitar)) {
            for (int i : {0,1}) if (mixer->state.tracks[base+i].media.audio) replaced<<stems::names[i];
        }
        if (!replaced.isEmpty() && QMessageBox::question(this,"Replace mixer tracks?",
            "Replace these tracks in source "+stems::bankName(req.bank)+"? Existing files will be kept.\n\n"+replaced.join("\n"),
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        startGeneration(req);
    }
    void startGeneration(const separation::Request& req) {
        if (jobProgress) return;
        jobProgress=new QProgressDialog("Starting…","Cancel",0,100,this);
        jobProgress->setWindowTitle("Generate stems");
        jobProgress->setMinimumWidth(420);
        jobProgress->setAutoClose(false);
        jobProgress->setMinimumDuration(0);
        jobProgress->setValue(0);
        jobProgress->show();
        connect(jobProgress,&QProgressDialog::canceled,this,[this]{stemWorker.request_stop();});
        updateStemControls();
        stemWorker=std::jthread([this,id=generation,req,backend=engine,root=stemCache,
                                 prior=mixer->state](std::stop_token stop) mutable {
            auto progress=[this,id](int percent,QString text){
                QMetaObject::invokeMethod(this,[this,id,percent,text]{
                    if (id!=generation || !jobProgress || jobProgress->wasCanceled()) return;
                    jobProgress->setLabelText(text);
                    jobProgress->setValue(percent);
                });
            };
            QString error;
            separation::Result result;
            try {
                result=separation::render(req,backend,root,stop,progress);
                for (int i : req.roles) {
                    prior.tracks[req.bank*stems::count+i]={result.outputs[i]};
                    if (!prior.paired(req.bank*stems::count+i) || stop.stop_requested()) continue;
                    progress(99,"Checking comparison levels…");
                    stems::alignment::matchLevels(prior,i,stop);
                }
            }
            catch (const std::exception& e) { error=QString::fromUtf8(e.what()); }
            QMetaObject::invokeMethod(this,[this,id,req,result,error,stop,prior]{
                jobProgress->hide();
                jobProgress->deleteLater();
                jobProgress=nullptr;
                updateStemControls();
                if (id!=generation) return;
                if (stop.stop_requested()) { status->setText("Generation cancelled"); return; }
                if (!error.isEmpty()) {
                    status->setText(error);
                    if (!testMode) QMessageBox::warning(this,"Cannot generate stems",error);
                    return;
                }
                auto next=mixer->state;
                int base=req.bank*stems::count;
                if (req.roles.contains(stems::combinedGuitar)) {
                    next.tracks[base]={};
                    next.tracks[base+1]={};
                }
                for (int i : req.roles) {
                    auto& track=next.tracks[base+i];
                    track={result.outputs[i]};
                    track.generated=true;
                    track.model=separation::modelName(req.models[i]);
                    for (int k=i;k<stems::trackCount;k+=stems::count) {
                        next.tracks[k].solo=false;
                        next.tracks[k].matchGain=prior.tracks[k].matchGain;
                    }
                }
                next.side=req.bank;
                next.visible=next.active=true;
                mixer->install(std::move(next),media.video);
                updateWaveView();
                status->setText((result.reused ? QString("Loaded cached stems") : QString("Generated stems"))+
                                (req.partial() ? " · Selection only" : ""));
            });
        });
    }
    void importStems() {
        if (!media.audio) return;
        auto tracks=mixer->state;
        if (!stems::importDialog(this,media,tracks)) return;
        mixer->install(std::move(tracks),media.video);
        updateWaveView();
        status->setText(mixer->state.size() ? "Stems loaded  ·  M toggles mixer" : "Original audio");
    }
    bool isInput(const QString& path) const {
        QFileInfo dest(path);
        if (dest==QFileInfo(media.path)) return true;
        for (auto& t : mixer->state.tracks)
            if (t.media.audio && dest==QFileInfo(t.media.path)) return true;
        return false;
    }
    struct ExportRequest { Clip clip; QString path,model; };
    ExportRequest prepareExport(Scope scope,QString label={}) const {
        bool whole=scope==Scope::EntireFile;
        bool apply=effects->isChecked();
        Clip c=clip(apply);
        if (c.mix) c.mix=mixer->state.mix(false);
        c.loop=false;
        if (whole) {
            c.start=0;
            c.end=media.duration;
        }
        QFileInfo source(media.path);
        QString ext=source.suffix().toLower();
        if (media.video) ext="mp4";
        else if (ext!="mp3" && ext!="flac") ext="wav";
        QString stem=source.completeBaseName();
        if (label.isEmpty() && c.mix) label="Mix";
        if (!label.isEmpty()) stem+="-"+label;
        if (c.mix) for (const auto& part : *c.mix)
            c.media.channels=std::max(c.media.channels,part.source.channels);
        if (!whole) stem+="-clip";
        if (apply) {
            auto withSign=[](int n){ return (n>0 ? "+" : "")+QString::number(n); };
            stem+=QString("_SP%1,ST%2,CT%3").arg(QString::number(c.speed,'f',2),
                withSign(qRound(pitch->value())),withSign(qRound(cents->value())));
        } else if (whole && label.isEmpty()) stem+="-copy";
        return {c,source.absolutePath()+"/"+stem+"."+ext};
    }
    std::vector<ExportRequest> stemExports(const stems::SaveOptions& options) const {
        std::vector<ExportRequest> jobs;
        auto scope=options.selection ? Scope::Selection : Scope::EntireFile;
        for (int row=0;row<=stems::trackCount;++row) {
            int i=row==stems::trackCount ? row : stems::rowIndex(row);
            bool mix=i==stems::trackCount;
            if (mix ? !options.mix : !options.individual[i]) continue;
            auto job=prepareExport(scope,mix ? QString("Mix") : "stem-"+mixer->state.label(i));
            auto& c=job.clip;
            if (mix) {
                auto state=mixer->state;
                state.active=true;
                c.mix=state.mix(false);
                for (const auto& part : *c.mix)
                    c.media.channels=std::max(c.media.channels,part.source.channels);
            } else {
                const auto& track=mixer->state.tracks[i].media;
                job.model=mixer->state.tracks[i].model;
                c.media.channels=track.channels;
                c.mix=std::make_shared<Mix>(Mix{{track,1.f,mixer->state.tracks[i].offsetMs/1000}});
            }
            stems::ExportLimits limits;
            limits.include(media);
            for (const auto& input : *c.mix) limits.include(input.source);
            c.media.rate=limits.rate;
            c.exportBits=limits.bits;
            if (options.extension=="mp3") {
                c.media.rate=stems::mp3Rate(limits.rate);
                limits.kbps=std::min(limits.kbps,options.mp3Kbps);
                c.mp3Kbps=limits.mp3Limit();
            }
            auto base=QFileInfo(job.path).completeBaseName();
            job.path=QDir(options.folder).filePath(base+"."+options.extension);
            if (isInput(job.path))
                job.path=QDir(options.folder).filePath(base+"-copy."+options.extension);
            jobs.push_back(std::move(job));
        }
        return jobs;
    }
    struct StemRecord { QString path; QJsonObject data; };
    StemRecord stemRecord(const stems::SaveOptions& options) const {
        auto snapshot=currentConfiguration();
        snapshot["mixer"]=mixer->state.exportSettings();
        snapshot["appVersion"]=APP_VERSION;
        snapshot["sourceFile"]=QFileInfo(media.path).fileName();
        snapshot["sourceDurationSeconds"]=media.duration;
        snapshot["exportRange"]=QJsonObject{
            {"scope",options.selection ? "selection" : "entireRecording"},
            {"startSeconds",options.selection ? line->start : 0.0},
            {"endSeconds",options.selection ? line->end : media.duration}
        };
        return {QDir(options.folder).filePath(stems::recordName(media)),snapshot};
    }
    void saveStems() {
        if (exporting || !mixer->state.size()) return;
        stems::SaveOptions options;
        auto filenames=[this](const stems::SaveOptions& choices) {
            QStringList files;
            for (const auto& job : stemExports(choices)) files<<QFileInfo(job.path).fileName();
            return files;
        };
        if (!stems::saveDialog(this,media,mixer->state,once->isEnabled(),effects->isChecked(),options,filenames)) return;
        auto jobs=stemExports(options);
        auto record=stemRecord(options);
        QStringList existing;
        for (auto& job : jobs) if (QFileInfo::exists(job.path)) existing<<QFileInfo(job.path).fileName();
        if (QFileInfo::exists(record.path)) existing<<QFileInfo(record.path).fileName();
        if (!existing.isEmpty() && QMessageBox::question(this,"Replace exported files?",
                "Replace these existing files?\n\n"+existing.join("\n"),
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        startExport(std::move(jobs),"Saving stems…",std::move(record));
    }
    QStringList exportFilters(const QString& suggested) const {
        QStringList filters;
        if (media.video) filters<<"Video (*.mp4)";
        if (media.audio) filters<<"Wave (*.wav)"<<"MP3 (*.mp3)"<<"FLAC (*.flac)";
        auto suffix="(*."+QFileInfo(suggested).suffix()+")";
        for (int i=1;i<filters.size();++i)
            if (filters[i].endsWith(suffix)) { filters.move(i,0); break; }
        return filters;
    }
    void exportAudioVideo(Scope scope) {
        if (exporting || !media.duration || (scope==Scope::Selection && !save->isEnabled())) return;
        auto job=prepareExport(scope);
        auto& c=job.clip;
        const auto& suggested=job.path;
        bool whole=scope==Scope::EntireFile;
        auto filters=exportFilters(suggested);
        QString title=whole ? "Save entire file" : "Save selection";
        QString path=QFileDialog::getSaveFileName(this,title+"  ·  "+stamp((c.end-c.start)/c.speed),
            suggested,filters.join(";;"));
        if (path.isEmpty()) return;
        if (config::isConfiguration(path) || sessions::isSession(path)) {
            QMessageBox::warning(this,"Reserved filename","Choose a different filename. This name is reserved for a configuration or session.");
            return;
        }
        if (path.endsWith(".flac",Qt::CaseInsensitive)) {
            stems::ExportLimits limits;
            limits.include(media);
            if (c.mix) for (const auto& part : *c.mix) limits.include(part.source);
            c.media.rate=limits.rate;
            c.exportBits=std::max(16,limits.bits);
        }
        startExport({{c,path}},whole ? "Saving entire file…" : "Saving selection…");
    }
    void startExport(std::vector<ExportRequest> jobs,const QString& title,StemRecord record={}) {
        for (auto& job : jobs) if (isInput(job.path) || config::isConfiguration(job.path)) {
            QMessageBox::warning(this,"Choose another destination","Cannot overwrite a source or configuration file.");
            return;
        }
        exporting=true;
        updateSaveControls();
        cancel->show();
        status->setText(title);
        exporter=std::jthread([this,jobs=std::move(jobs),record=std::move(record)](std::stop_token stop) mutable {
            QString message;
            int saved=0;
            try {
                QJsonArray files;
                auto localTime=[](QDateTime time) {
                    return time.toOffsetFromUtc(time.offsetFromUtc()).toString(Qt::ISODateWithMs);
                };
                for (const auto& job : jobs) {
                    if (stop.stop_requested()) break;
                    saveClip(job.clip,job.path,stop);
                    if (stop.stop_requested()) break;
                    ++saved;
                    if (!record.path.isEmpty()) {
                        QFileInfo file(job.path);
                        QJsonObject output{{"fileName",file.fileName()},
                            {"createdAtLocal",localTime(file.lastModified())},
                            {"sampleRateHz",job.clip.media.rate}};
                        if (!job.model.isEmpty()) output["model"]=job.model;
                        if (file.suffix()=="mp3") output["bitrateKbps"]=job.clip.mp3Kbps;
                        else output["bitDepth"]=job.clip.exportBits;
                        files.append(output);
                    }
                }
                if (stop.stop_requested()) message=QString("Export cancelled · %1 saved").arg(saved);
                else if (!record.path.isEmpty()) {
                    record.data["createdAtLocal"]=localTime(QDateTime::currentDateTime());
                    record.data["exportedFiles"]=files;
                    config::writeJson(record.path,record.data);
                    message=QString("Saved %1 files in %2").arg(saved+1).arg(QFileInfo(record.path).absolutePath());
                }
                else if (jobs.size()==1) message="Saved "+jobs.front().path;
                else message=QString("Saved %1 files in %2").arg(saved).arg(QFileInfo(jobs.front().path).absolutePath());
            } catch (std::exception& e) {
                message=QString("Export failed after %1 saved: %2").arg(saved).arg(QString::fromUtf8(e.what()));
            }
            QMetaObject::invokeMethod(this,[this,message]{
                exporting=false;
                updateSaveControls();
                cancel->hide();
                status->setText(message);
                status->setToolTip(message);
            });
        });
    }
    void dragEnterEvent(QDragEnterEvent* e) override {
        auto urls=e->mimeData()->urls();
        if (urls.size()==1 && urls.first().isLocalFile()) e->acceptProposedAction();
    }
    void dropEvent(QDropEvent* e) override {
        load(e->mimeData()->urls().first().toLocalFile());
        e->acceptProposedAction();
    }
};

#include "tests.h"
int main(int argc,char** argv) {
    QApplication app(argc,argv);
    app.setApplicationName("CueSlice");
    app.setApplicationVersion(APP_VERSION);
    app.setWindowIcon(cueMarksIcon());
    app.setStyle("Fusion");
    auto args=app.arguments();
    bool testing=args.size()==2 && args[1]=="--test";
    bool inspectBorders=args.size()==2 && args[1]=="--check-borders";
    bool inspectDrill=args.size()==2 && args[1]=="--check-drill";
    bool inspectShutdown=args.size()==2 && args[1]=="--check-shutdown";
    Window window(testing || inspectBorders || inspectDrill || inspectShutdown);
    if (testing) return testApp(window,app.applicationDirPath()+"/../build/native/fixtures");
    if (inspectShutdown) return checkShutdown(window);
    window.show();
    if (inspectBorders) return checkLiveBorders(window);
    if (inspectDrill) return checkLiveDrill(window);
    if (args.size()==2) window.load(args[1]);
    else window.resumeLastSession();
    return app.exec();
}
