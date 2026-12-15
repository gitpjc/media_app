#include "timeline.h"
#include <QtWidgets>
#include "history.h"
#include "drill.h"
#include "configuration.h"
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
    Media media;
    QLabel *name = new QLabel("CueSlice"), *clock = new QLabel, *length = new QLabel;
    QLabel *status = new QLabel("Open a file to begin"), *duration = new QLabel;
    QPushButton *playButton, *loop, *save, *saveFile, *once, *cancel;
    QPushButton* drillButton;
    QFrame* drillBanner=new QFrame;
    QLabel *drillProgress=new QLabel, *drillRep=new QLabel, *drillTarget=new QLabel;
    QLabel *drillState=new QLabel, *speedLabel=new QLabel;
    QProgressBar* drillSteps=new QProgressBar;
    DrillSession drill;
    bool drilling=false;
    int shownPass=-1;
    QAction *fileExport, *selectionExport, *saveConfig;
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
        file->addSeparator();
        fileExport=file->addAction("Save entire &file…",QKeySequence::Save,this,
                                   [this]{ exportAudioVideo(Scope::EntireFile); });
        selectionExport=file->addAction("&Save selection…",QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S),this,
                                        [this]{ exportAudioVideo(Scope::Selection); });
        saveConfig=file->addAction("Save &configuration",this,&Window::saveConfiguration);
        saveConfig->setEnabled(false);
        file->addSeparator();
        file->addAction("E&xit", this, &QWidget::close);
        auto view = menuBar()->addMenu("&View");
        rememberSize = view->addAction("Remember window size");
        rememberSize->setCheckable(true);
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
        detailDelay.setSingleShot(true);
        connect(&detailDelay,&QTimer::timeout,this,&Window::loadDetail);
        updateWaveView();
        button(header,"Open file…",[this]{ browse(); });
        saveFile = button(header,"Save entire file…",[this]{ fileExport->trigger(); });
        save = button(header,"Save selection…",[this]{ selectionExport->trigger(); });
        save->setObjectName("primary");
        layout->addWidget(line,1);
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
        if (!event->isAccepted() || !windowSettings) return;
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
    ~Window() {
        for (auto worker : {&player,&scan,&video,&exporter,&detailScan}) worker->request_stop();
        for (auto worker : {&player,&scan,&video,&exporter,&detailScan}) if (worker->joinable()) worker->join();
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
        row(1,"Formats","MP3, WAV and MP4");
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
            QPushButton,QComboBox,QCheckBox,QLabel#shortcutKey {
                selection-background-color:%5; alternate-background-color:%4;
            }
            QMenuBar QToolButton { border:none; border-radius:9px; background:transparent; }
            QMenuBar QToolButton:hover, QMenuBar QToolButton:focus { background:%3; }
            QMenu::item { padding:7px 22px; }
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
    void updateWaveView() {
        bool audio=media.audio && !media.video;
        if (audio && playing && line->zoomed() && !line->detail.empty() &&
            line->visible==cachedViewSpan && line->offset>=line->detailStart &&
            line->offset+line->visible<=line->detailEnd) return;
        ++viewId;
        detailScan.request_stop();
        detailDelay.stop();
        line->detail.clear();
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
        if (line->zoomed()) detailDelay.start(playing ? 0 : 75);
    }
    void loadDetail() {
        // Decode ahead during playback so short views can share one block.
        double span = playing ? qBound(line->visible,0.5,line->visible*6) : line->visible;
        Clip view{media,line->offset,std::min(media.duration,line->offset+span)};
        cachedViewSpan=line->visible;
        line->detailStart=view.start;
        line->detailEnd=view.end;
        detailScan=std::jthread([this,id=viewId,view](std::stop_token stop){
            try {
                waveform(view,stop,[this,id](Peaks peaks){
                    QMetaObject::invokeMethod(this,[this,id,p=std::move(peaks)]() mutable {
                        if (viewId==id) { line->detail=std::move(p); line->update(); }
                    });
                });
            } catch (const std::exception& e) {
                QMetaObject::invokeMethod(this,[this,id,error=QString::fromUtf8(e.what())]{
                    if (viewId==id) status->setText(error);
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
        if (playing && line->zoomed() && line->containsTime(line->cursor) &&
            !line->containsTime(t) && !line->pan->isSliderDown()) {
            double left=qBound(0.,t-line->visible*0.1,media.duration-line->visible);
            line->setView(left,line->visible);
        }
        line->cursor = t;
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
        drillButton->setEnabled(valid);
        drillButton->setToolTip(valid ? "Practise a selection at increasing speeds" : "Select a range to start a drill");
        updateSaveControls();
        length->setText("Duration   "+stamp(b-a));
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
                apply ? pitch->value()+cents->value()/100 : 0,loop->isChecked()};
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
        position=drilling && resume && t>=c.start && t<c.end-0.001 ? t : c.start;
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
            try { play(c,token,position,volume,deviceId,tuning,session); }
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
        auto path = QFileDialog::getOpenFileName(this,"Open recording or configuration",{},
            "Media and configurations (*.mp3 *.wav *.wave *.mp4 *-CueSplice.json);;"
            "CueSlice configurations (*-CueSplice.json *-CueSplice.json.mp3 *-CueSplice.json.wav *-CueSplice.json.wave *-CueSplice.json.mp4)");
        if (!path.isEmpty()) load(path);
    }
    void saveConfiguration() {
        if (media.path.isEmpty()) return;
        const QString path=config::pathFor(media.path);
        if (QFileInfo::exists(path) && QMessageBox::question(this,"Replace configuration?",
                "Replace the existing configuration with settings for "+QFileInfo(media.path).fileName()+"?\n\n"+
                QDir::toNativeSeparators(path),
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        try {
            config::write(media.path,{speed->value(),line->start,line->end,qRound(pitch->value()),
                                qRound(cents->value()),loop->isChecked(),effects->isChecked(),drill.settings});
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
    void load(QString path) {
        Media next;
        config::Settings settings;
        const bool isConfig=config::isConfiguration(path);
        try {
            if (isConfig) {
                auto root=config::read(path);
                next=inspect(config::mediaFor(path,root));
                settings=config::settings(root,next.duration);
            } else next=inspect(path);
        }
        catch (std::exception& e) {
            if (testMode) throw;
            QMessageBox::warning(this,isConfig ? "Cannot open configuration" : "Cannot open file",
                                 QString::fromUtf8(e.what()));
            return;
        }
        rememberFile(path);
        saveConfig->setEnabled(true);
        pause();
        ++generation;
        scan.request_stop();
        video.request_stop();
        scan={}; video={};
        pendingFrame=false;
        media=next;
        position=0;
        line->duration=media.duration;
        line->video=media.video;
        line->cursor=0;
        clock->setText(stamp(0));
        line->setView(0,media.duration);
        line->image={};
        line->peaks.clear();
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
        if (isConfig) {
            position=settings.start;
            repaintTime();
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
                        if (generation==id) { line->image=image; line->update(); pendingFrame=false; }
                    });
                });
            } catch (std::exception& e) { report(e.what()); }
        });
    }
    void updateSaveControls() {
        fileExport->setEnabled(media.duration>0 && !exporting);
        selectionExport->setEnabled(once->isEnabled() && !exporting);
        saveFile->setEnabled(fileExport->isEnabled());
        save->setEnabled(selectionExport->isEnabled());
    }
    struct ExportRequest { Clip clip; QString path; };
    ExportRequest prepareExport(Scope scope) const {
        bool whole=scope==Scope::EntireFile;
        bool apply=effects->isChecked();
        Clip c=clip(apply);
        c.loop=false;
        if (whole) {
            c.start=0;
            c.end=media.duration;
        }
        QFileInfo source(media.path);
        QString ext=media.video?"mp4":source.suffix().toLower()=="mp3"?"mp3":"wav";
        QString stem=source.completeBaseName();
        if (!whole) stem+="-clip";
        if (apply) {
            auto withSign=[](int n){ return (n>0 ? "+" : "")+QString::number(n); };
            stem+=QString("_SP%1,ST%2,CT%3").arg(QString::number(c.speed,'f',2),
                withSign(qRound(pitch->value())),withSign(qRound(cents->value())));
        } else if (whole) stem+="-copy";
        return {c,source.absolutePath()+"/"+stem+"."+ext};
    }
    void exportAudioVideo(Scope scope) {
        if (exporting || !media.duration || (scope==Scope::Selection && !save->isEnabled())) return;
        auto [c,suggested]=prepareExport(scope);
        bool whole=scope==Scope::EntireFile;
        QStringList filters;
        if (media.video) filters<<"Video (*.mp4)";
        if (media.audio) filters<<"Wave (*.wav)"<<"MP3 (*.mp3)";
        if (suggested.endsWith(".mp3")) filters.move(1,0);
        QString title=whole ? "Save entire file" : "Save selection";
        QString path=QFileDialog::getSaveFileName(this,title+"  ·  "+stamp((c.end-c.start)/c.speed),
            suggested,filters.join(";;"));
        if (path.isEmpty()) return;
        if (config::isConfiguration(path)) {
            QMessageBox::warning(this,"Reserved filename","Choose a different filename. The -CueSplice.json suffix is reserved for configuration files.");
            return;
        }
        exporting=true;
        updateSaveControls();
        cancel->show();
        status->setText(whole ? "Saving entire file…" : "Saving selection…");
        exporter=std::jthread([this,c,path](std::stop_token stop){
            QString message;
            try {
                saveClip(c,path,stop);
                message=stop.stop_requested()?"Export cancelled":"Saved "+path;
            } catch (std::exception& e) { message="Export failed: "+QString::fromUtf8(e.what()); }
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
    Window window(testing || inspectBorders || inspectDrill);
    if (testing) return testApp(window,app.applicationDirPath()+"/../build/native/fixtures");
    window.show();
    if (inspectBorders) return checkLiveBorders(window);
    if (inspectDrill) return checkLiveDrill(window);
    if (args.size()==2) window.load(args[1]);
    return app.exec();
}
