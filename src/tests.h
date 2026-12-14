#pragma once
// Build verification uses only local, synthetic test signals.
int testApp(Window& window, const QString& folder) {
    QDir().mkpath(folder);
    QFile log(folder+"/results.txt");
    if (!log.open(QIODevice::WriteOnly|QIODevice::Truncate)) return 2;
    QTextStream result(&log);
    auto require = [&](bool ok,const char* message) {
        if (!ok) throw std::runtime_error(message);
        result<<"PASS "<<message<<Qt::endl;
    };
    auto fixture = [&](QString name,QStringList options) {
        QString path=folder+"/"+name;
        QStringList args{"-loglevel","error","-y"};
        args<<options<<path;
        require(QProcess::execute(QCoreApplication::applicationDirPath()+"/ffmpeg.exe",args)==0,"Generate fixture");
        return path;
    };
    try {
        const auto icon = window.windowIcon();
        require(icon.availableSizes().size()==10,"Window inherits all ten embedded icon sizes");
        for (int size : {16,32,256}) {
            auto image=icon.pixmap(QSize(size,size),1.0).toImage();
            require(image.size()==QSize(size,size) && image.pixelColor(0,0).alpha()==0 &&
                    image.pixelColor(size/2,size/2).red()>190 &&
                    image.pixelColor(size*18/100,size/2).green()>170,"Cue Marks colours and transparent corners");
            image.save(folder+QString("/icon-%1.png").arg(size));
        }
        QStringList audio{"-f","lavfi","-i","sine=frequency=440:duration=3:sample_rate=48000"};
        QStringList video{"-f","lavfi","-i","testsrc2=size=320x180:rate=25:duration=3"};
        QString wave=fixture("source.wav",audio);
        QString mp3=fixture("source.mp3",audio);
        QString silent=fixture("silent.mp4",video);
        QString movie=fixture("media.mp4",video+audio);
        window.resize(1080,730);
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();
        QCoreApplication::processEvents();
        require(window.menuBar()->cornerWidget(Qt::TopRightCorner)==window.theme &&
                !window.theme->icon().isNull() &&
                window.theme->geometry().right() >= window.menuBar()->width()-24,
                "Theme icon at right of menu bar");
        QTemporaryDir settings(folder+"/theme-XXXXXX");
        require(settings.isValid(),"Temporary theme settings");
        auto ini=settings.filePath("test.ini");
        {
            QSettings prefs(ini,QSettings::IniFormat);
            window.restoreTheme(&prefs);
            window.theme->click();
            require(!window.line->dark,"Sun switches to light mode");
        }
        window.theme->setChecked(true);
        {
            QSettings prefs(ini,QSettings::IniFormat);
            window.restoreTheme(&prefs);
            require(!window.line->dark,"Restore saved light mode");
            window.theme->click();
            require(window.line->dark && prefs.value("theme").toInt()==1,"Moon restores dark mode");
        }
        window.grab().save(folder+"/empty.png");
        auto help = window.menuBar()->actions().last()->menu();
        require(help && help->title()=="&Help","Help menu");
        auto shortcuts = help->actions().first();
        require(shortcuts->shortcut()==QKeySequence(Qt::Key_F1),"Keyboard shortcuts action uses F1");
        shortcuts->trigger();
        auto dialog = window.shortcutDialog;
        require(dialog && dialog->isVisible(),"Keyboard shortcuts dialog opens");
        require(!dialog->findChild<QDialogButtonBox*>(),"Keyboard shortcuts has no button row");
        QStringList keys;
        for (auto key : dialog->findChildren<QLabel*>("shortcutKey")) keys << key->text();
        require(!keys.contains("I"),"Removed former Set start shortcut");
        require(!keys.contains("O"),"Removed former Set end shortcut");
        for (auto key : {"Space","Home","End","S","E","Ctrl+O","Ctrl+Shift+S","F1","Esc"})
            require(keys.contains(key),qPrintable(QString("Listed shortcut ")+key));
        dialog->grab().save(folder+"/shortcuts.png");
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(dialog,&escape);
        require(!dialog->isVisible(),"Escape closes shortcut dialog");
        auto historyAction = help->findChild<QAction*>("historyAction");
        require(historyAction && historyAction->text()=="Version History","Version History menu item");
        historyAction->trigger();
        QDialog* history=nullptr;
        for (auto child : window.findChildren<QDialog*>(Qt::FindDirectChildrenOnly))
            if (child->windowTitle()=="Version History") history=child;
        require(history && history->isVisible(),"History opens");
        require(history->findChildren<QDialogButtonBox*>(Qt::FindDirectChildrenOnly).isEmpty(),
                "History has no button row");
        QFile source(folder+"/../../../assets/version_history.json");
        require(source.open(QIODevice::ReadOnly),"Read project version history");
        auto releases=QJsonDocument::fromJson(source.readAll()).array();
        auto cards=history->findChildren<QPushButton*>("releaseCard");
        require(!cards.isEmpty() && cards.size()==releases.size(),"One card per release");
        require(cards.first()->accessibleName().startsWith("Version " APP_VERSION),"Newest release first");
        require(localReleaseTime("2026-12-14T19:54:59+11:00")==localReleaseTime("2026-12-14T08:54:59Z"),
                "Equivalent offsets give the same local time");
        QCoreApplication::processEvents();
        history->grab().save(folder+"/history-dark.png");
        window.theme->setChecked(false);
        history->resize(410,550);
        QCoreApplication::processEvents();
        history->grab().save(folder+"/history-light.png");
        require(history->findChild<QScrollArea*>()->verticalScrollBar()->maximum()>0,"History scrolls");
        for (int i=0;i<cards.size();++i) {
            const auto release=releases[i].toObject();
            require(cards[i]->height()>=cards[i]->layout()->heightForWidth(cards[i]->width()),
                    "Card fits wrapped summary");
            require(cards[i]->accessibleName().contains(release["summary"].toString()),"Release summary");
            cards[i]->click();
            auto detail=history->findChildren<QDialog*>(Qt::FindDirectChildrenOnly).last();
            auto labels=detail->findChildren<QLabel*>();
            require(detail->isVisible() && labels.last()->text()==release["details"].toString(),"Release details");
            if (release["version"].toString()=="0.1.0") detail->grab().save(folder+"/history-detail.png");
            detail->reject();
        }
        QApplication::sendEvent(history,&escape);
        require(!history->isVisible(),"Escape closes Version History");
        auto aboutAction=help->findChild<QAction*>("aboutAction");
        require(aboutAction && aboutAction->text()=="About CueSlice","About menu item");
        aboutAction->trigger();
        auto about=window.findChild<QDialog*>("aboutDialog");
        require(about && about->isVisible(),"About dialog opens");
        auto version=about->findChild<QLabel*>("aboutVersion");
        require(version && version->text()=="Version " APP_VERSION,"About shows current build version");
        about->grab().save(folder+"/about-light.png");
        window.theme->setChecked(true);
        about->grab().save(folder+"/about-dark.png");
        QApplication::sendEvent(about,&escape);
        require(!about->isVisible(),"Escape closes About");
        {
            QSignalBlocker blockStart(window.in), blockEnd(window.out);
            window.in->setTime(QTime(22,59,59,999));
            window.out->setTime(QTime(23,59,59,999));
            window.speed->setValue(window.speed->maximum());
            window.pitch->setValue(window.pitch->minimum());
            window.cents->setValue(window.cents->minimum());
            window.grab().save(folder+"/field-widths.png");
            for (auto box : window.findChildren<QAbstractSpinBox*>()) {
                auto edit=box->findChild<QLineEdit*>();
                require(edit && edit->width()>=edit->fontMetrics().horizontalAdvance(edit->text())+4,
                        qPrintable("Fits "+box->accessibleName()));
            }
            window.setRange(0,0);
        }
        auto checkReset = [&](QString target,double speed,double semitones,double cents) {
            window.speed->setValue(1.5);
            window.pitch->setValue(-3);
            window.cents->setValue(25);
            auto reset=window.findChild<QPushButton*>("reset"+target);
            if (!reset) throw std::runtime_error("Missing reset button");
            reset->click();
            require(window.speed->value()==speed && window.pitch->value()==semitones &&
                    window.cents->value()==cents, qPrintable("Reset "+target));
        };
        checkReset("Speed",1,-3,25);
        checkReset("Semitones",1.5,0,25);
        checkReset("Cents",1.5,-3,0);
        checkReset("All",1,0,0);
        require(window.pitch->suffix().isEmpty() && window.cents->suffix().isEmpty(),"Numeric pitch fields");
        window.load(wave);
        window.in->setCurrentSection(QDateTimeEdit::SecondSection);
        window.in->stepUp();
        require(window.line->start==1 && window.line->end==window.media.duration,
                "Start step immediately creates a visible selection");
        window.out->setCurrentSection(QDateTimeEdit::SecondSection);
        window.out->stepDown();
        require(window.line->end==2 && window.line->start==1,"End step immediately moves the end marker");
        window.in->setCurrentSection(QDateTimeEdit::MSecSection);
        window.in->stepUp();
        require(window.line->start==1.001 && window.line->end==2 && window.line->boundaryTimer.isActive()
                && window.length->text().endsWith("00:00:00.999"),"Millisecond edit updates marker and duration");
        window.out->stepUp();
        require(window.line->end==3 && window.line->start==1.001,"End increment preserves start");
        window.setRange(1,2);
        require(window.save->isEnabled() && window.loop->isEnabled(),"Enable selection controls");
        auto c=window.clip(false);
        auto waitUntil = [](auto done) {
            QElapsedTimer timer;
            timer.start();
            while (!done() && timer.elapsed()<3000) {
                QCoreApplication::processEvents();
                QThread::msleep(5);
            }
            return done();
        };
        require(waitUntil([&]{ return !window.line->peaks.empty(); }),"Waveform");
        window.grab().save(folder+"/wave.png");
        auto measure = [&](Clip clip) {
            int samples=0, crossings=0, first=-1, last=-1;
            float previous=0;
            audioBlocks(clip,48000,1,{},[&](const float* p,int n){
                for (int i=0;i<n;++i) {
                    if (previous<=0 && p[i]>0 && samples+i>=9600 && samples+i<38400) {
                        if (first<0) first=samples+i;
                        last=samples+i;
                        ++crossings;
                    }
                    previous=p[i];
                }
                samples+=n;
            });
            double hz=crossings>1 ? 48000.0*(crossings-1)/(last-first) : 0.;
            result<<samples<<" samples";
            if (hz>0) result<<", steady frequency "<<hz<<" Hz";
            result<<Qt::endl;
            return std::pair(samples,hz);
        };
        require(measure(c).first==48000,"Exact PCM sample count");
        bool refused=false;
        try { saveClip(c,wave,{}); } catch (const std::exception&) { refused=true; }
        require(refused && inspect(wave).duration==3,"Protect the original file");
        std::stop_source cancelled;
        cancelled.request_stop();
        saveClip(c,folder+"/cancelled.wav",cancelled.get_token());
        require(!QFile::exists(folder+"/cancelled.wav"),"Cancelled export leaves no destination");
        saveClip({c.media,1.25,1.375},folder+"/短い clip.wav",{});
        require(measure({inspect(folder+"/短い clip.wav"),0,0.125}).first==6000,"Fractional seek and Unicode filename");
        saveClip(c,folder+"/cut.wav",{});
        require(measure({inspect(folder+"/cut.wav"),0,1}).first==48000,"Reopen WAV export");
        c.speed=0.5;
        auto [count,hz]=measure(c);
        require(std::abs(count-96000)<100 && std::abs(hz-440)<1.27,"Half speed retains pitch");
        c.speed=1;
        c.semitones=0.5;
        require(std::abs(measure(c).second-452.893)<1.31,"50 cent shift");
        c.semitones=12;
        require(std::abs(measure(c).second-880)<2.54,"Octave shift");
        c.media=inspect(mp3);
        saveClip(c,folder+"/cut.mp3",{});
        require(std::abs(inspect(folder+"/cut.mp3").duration-1)<0.1,"MP3 round trip");
        window.load(movie);
        require(waitUntil([&]{ return !window.line->image.isNull(); }),"Video preview");
        auto initial=window.line->image.cacheKey();
        window.seek(2.25);
        require(waitUntil([&]{ return window.line->image.cacheKey()!=initial; }),"Seek to a non-keyframe");
        window.theme->setChecked(false);
        window.grab().save(folder+"/video.png");
        c={inspect(movie),0.4,2.4,2};
        saveClip(c,folder+"/cut.mp4",{});
        auto out=inspect(folder+"/cut.mp4");
        require(out.video && out.audio && std::abs(out.duration-1)<0.08,"Retimed MP4 with audio");
        c={inspect(silent),0.4,1.4};
        saveClip(c,folder+"/silent-cut.mp4",{});
        require(!inspect(folder+"/silent-cut.mp4").audio,"Silent MP4 export");
        window.load(silent);
        window.setRange(0.1,0.3);
        window.start(true);
        require(waitUntil([&]{ return !window.playing; }) && window.position==0.3,"Silent playback stops at selection end");
        auto quiet=fixture("quiet.wav",{"-f","lavfi","-i","anullsrc=r=48000:cl=stereo:d=1"});
        window.load(quiet);
        require(window.output->count()>1 && window.output->currentIndex()==0,"Default and active WASAPI outputs listed");
        window.output->reload("missing-test-id","Test output");
        require(window.output->currentText().contains("unavailable"),"Missing output is identified");
        window.output->setCurrentIndex(0);
        window.start(false);
        require(waitUntil([&]{ return window.position>0.05; }),"Default playback starts");
        double before=window.position.load();
        window.output->setCurrentIndex(1);
        require(!window.output->currentData().toString().isEmpty() && window.position>=before &&
                waitUntil([&]{ return window.position>before+0.05 || !window.playing; }) && window.playing,
                "Switch to a named output during silent playback");
        window.pause();
        window.output->setCurrentIndex(0);
        window.setRange(0.1,0.3);
        window.loop->setChecked(true);
        window.start(true);
        int loops=0;
        double last=0;
        waitUntil([&]{
            double t=window.position;
            if (t<last-0.05) ++loops;
            last=t;
            return loops>=3 || !window.playing;
        });
        window.pause();
        result<<window.status->text()<<Qt::endl;
        require(loops>=3,"WASAPI shared output with three silent loop wraps");
        window.loop->setChecked(false);
        window.speed->setValue(1.25);
        window.pitch->setValue(-2);
        window.start(true);
        require(waitUntil([&]{ return !window.playing; }) && window.position==0.3,"Processed WASAPI playback stops at selection end");
        return 0;
    } catch (std::exception& e) {
        result<<"FAIL "<<e.what()<<Qt::endl;
        return 1;
    }
}
