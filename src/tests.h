#pragma once
// Inspect real top-level windows without including any neighbouring desktop pixels.
int checkLiveBorders(Window& window) {
    QString folder=qApp->applicationDirPath()+"/../build/native/fixtures/";
    QDir().mkpath(folder);
    auto capture=[folder](QWidget* widget,QString name) {
        QWidget* top=widget->window();
        HWND handle=reinterpret_cast<HWND>(top->winId());
        RECT rect{};
        GetClientRect(handle,&rect);
        HDC dc=GetDC(handle);
        HDC memory=CreateCompatibleDC(dc);
        HBITMAP bitmap=CreateCompatibleBitmap(dc,rect.right,rect.bottom);
        auto original=SelectObject(memory,bitmap);
        bool ok=PrintWindow(handle,memory,PW_CLIENTONLY | PW_RENDERFULLCONTENT);
        SelectObject(memory,original);
        auto frame=QImage::fromHBITMAP(bitmap);
        DeleteObject(bitmap);
        DeleteDC(memory);
        ReleaseDC(handle,dc);
        if (!ok || frame.isNull()) { qApp->exit(2); return; }
        double scale=top->devicePixelRatioF();
        QRect crop(widget->mapTo(top,QPoint())*scale,widget->size()*scale);
        auto image=frame.copy(crop.adjusted(-5,-5,5,5).intersected(frame.rect()));
        image.save(folder+name+".png");
        image.scaledToWidth(image.width()*5,Qt::FastTransformation).save(folder+name+"-5x.png");
    };
    window.activateWindow();
    window.effects->setFocus();
    QTimer::singleShot(600,&window,[&]{
        capture(window.effects,"live-effects");
        window.rememberFile(folder+"source.wav");
        window.recentMenu->popup(window.mapToGlobal(QPoint(30,60)));
    });
    QTimer::singleShot(1200,&window,[&]{
        auto button=window.recentMenu->findChild<QPushButton*>("clearRecent");
        if (!button || !button->isVisible()) { qApp->exit(3); return; }
        capture(button,"live-recent");
        window.recentMenu->close();
        window.close();
    });
    return qApp->exec();
}
int checkLiveDrill(Window& window) {
    QString folder=qApp->applicationDirPath()+"/../build/native/fixtures/";
    if (!QFileInfo::exists(folder+"quiet.wav")) return 2;
    window.load(folder+"quiet.wav");
    window.setRange(0.1,0.5);
    window.drill.settings={60,70,5,2,false};
    window.drillButton->click();
    auto dialog=static_cast<DrillDialog*>(window.findChild<QDialog*>());
    QTimer::singleShot(300,dialog,[=]{ dialog->finish->showPopup(); });
    QTimer::singleShot(700,dialog,[=]{
        dialog->finish->view()->window()->grab().save(folder+"drill-menu-dark.png");
        dialog->finish->hidePopup();
        dialog->begin->click();
    });
    QTimer::singleShot(1750,&window,[&]{ window.drillBanner->grab().save(folder+"count-in.png"); });
    QTimer::singleShot(4350,&window,[&]{ window.grab().save(folder+"drill-live.png"); });
    QTimer::singleShot(5150,&window,[&]{
        window.drillBanner->grab().save(folder+"drill-next.png");
        window.stopDrill();
        window.theme->setChecked(false);
        window.drillButton->click();
    });
    QTimer::singleShot(5450,&window,[&]{
        auto setup=static_cast<DrillDialog*>(window.findChild<QDialog*>());
        setup->finish->setCurrentIndex(1);
        setup->finish->showPopup();
    });
    QTimer::singleShot(5750,&window,[&]{
        auto setup=static_cast<DrillDialog*>(window.findChild<QDialog*>());
        setup->finish->view()->window()->grab().save(folder+"drill-menu-light.png");
        setup->finish->hidePopup();
        setup->reject();
        window.close();
    });
    return qApp->exec();
}
// Opt-in shutdown check with the synthetic video from the smoke test.
int checkShutdown(Window& window) {
    auto folder=qApp->applicationDirPath()+"/../build/native/fixtures/";
    QTemporaryDir cache(folder+"shutdown-XXXXXX");
    if (!cache.isValid() || !window.engine.available() || !QFileInfo::exists(folder+"media.mp4")) return 2;
    window.setAttribute(Qt::WA_DontShowOnScreen);
    window.show();
    window.stemCache=cache.path();
    window.load(folder+"media.mp4");
    window.volume=0.f;
    window.setRange(0.25,2.5);
    window.loop->setChecked(true);
    window.start(true);
    window.startGeneration({window.media,0,window.media.duration,{2,3,4,stems::combinedGuitar}});
    window.jobProgress->setAttribute(Qt::WA_DontShowOnScreen);
    bool closed=false;
    QTimer monitor;
    QObject::connect(&monitor,&QTimer::timeout,&window,[&]{
        if (!window.jobProgress) { qApp->exit(3); return; }
        int percent=window.jobProgress->value();
        if (percent<30 || percent>=96) return;
        monitor.stop();
        QFile log(folder+"shutdown-check.txt");
        if (!log.open(QIODevice::WriteOnly|QIODevice::Truncate)) { qApp->exit(4); return; }
        QTextStream result(&log);
        result<<window.jobProgress->labelText()<<Qt::endl;
        QElapsedTimer timer;
        timer.start();
        closed=window.close() && !window.stemWorker.joinable() && !window.player.joinable() &&
               !window.video.joinable() && !window.scan.joinable() && !window.detailScan.joinable() &&
               !window.exporter.joinable() && QDir(cache.path()).entryList({"job-*","*.lock"},QDir::AllEntries).isEmpty();
        result<<(closed ? "PASS" : "FAIL")<<" cleanup on close in "<<timer.elapsed()<<" ms"<<Qt::endl;
    });
    monitor.start(10);
    QTimer::singleShot(90000,&window,[]{qApp->exit(5);});
    int code=qApp->exec();
    return closed ? code : 6;
}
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
    auto checkCorners = [&](QWidget* widget,QString name) {
        for (int percent : {100,125,150,200}) {
            double scale=percent/100.;
            QImage image(widget->size()*scale,QImage::Format_ARGB32_Premultiplied);
            image.setDevicePixelRatio(scale);
            image.fill(widget->window()->palette().window().color());
            widget->render(&image);
            // Sample each corner along the arc, allowing for antialiasing.
            const double radius=9*scale;
            const double center=radius-0.5*qRound(2*scale);
            const int accent=widget->palette().highlight().color().green();
            bool continuous=true;
            for (int step=0;step<=16;++step) {
                double angle=step*std::acos(-1.)/32;
                double x=radius-center*std::cos(angle);
                double y=radius-center*std::sin(angle);
                for (bool right : {false,true}) for (bool bottom : {false,true}) {
                    int closest=255;
                    for (int i=int(x)-1;i<=int(x)+1;++i) for (int j=int(y)-1;j<=int(y)+1;++j) {
                        if (i<0 || j<0 || std::hypot(i+0.5-x,j+0.5-y)>1.1) continue;
                        int px=right ? image.width()-1-i : i;
                        int py=bottom ? image.height()-1-j : j;
                        closest=std::min(closest,std::abs(image.pixelColor(px,py).green()-accent));
                    }
                    continuous &= closest<24;
                }
            }
            require(continuous,qPrintable(name+" continuous corners at "+QString::number(percent)+"%"));
            auto corner=image.copy(0,0,12*percent/100,12*percent/100);
            corner.scaled(192,192,Qt::IgnoreAspectRatio,Qt::FastTransformation)
                .save(folder+"/"+name+QString::number(percent)+".png");
        }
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
        QString flac=fixture("source.flac",audio+QStringList{"-c:a","flac","-sample_fmt","s32","-ac","2"});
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
            Window editor(true);
            require(!editor.codecAction->isEnabled(),"Codec information requires an open recording");
            require(!editor.saveConfig->isEnabled(),"Configuration save requires an open recording");
            const auto fileMenu=editor.menuBar()->actions().first()->menu()->actions();
            require(fileMenu.indexOf(editor.saveConfig)==fileMenu.indexOf(editor.selectionExport)+1,
                    "Save configuration follows Save selection");
            for (const auto& original : {wave,mp3,flac,movie}) {
                auto ext=QFileInfo(original).suffix();
                auto base=settings.filePath("Lesson 2.練習 "+ext);
                auto recording=base+"."+ext;
                auto path=base+"-CueSplice.json";
                require(QFile::copy(original,recording),"Create isolated configuration fixture");
                editor.load(recording);
                require(editor.codecAction->isEnabled() && !editor.codecInfo.audio.isEmpty() &&
                        editor.codecInfo.video.isEmpty()==(ext!="mp4"),"Source stream details follow loaded file");
                if (ext=="flac" || ext=="mp4") {
                    QStringList values;
                    editor.theme->setChecked(ext=="flac");
                    QTimer::singleShot(35,&editor,[&]{
                        auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                        if (!dialog) return;
                        for (auto label : dialog->findChildren<QLabel*>()) values.append(label->text());
                        dialog->grab().save(folder+"/codec-"+ext+".png");
                        dialog->accept();
                    });
                    editor.codecAction->trigger();
                    require(values.contains(QFileInfo(recording).fileName()) && values.contains("Audio") &&
                            (ext=="flac" ? values.contains("FLAC (lossless)") && values.contains("24 bit") && !values.contains("Video")
                                         : values.contains("Video") && values.contains("320 × 180") && values.contains("25 fps")),
                            "Codec dialog displays source details");
                }
                editor.speed->setValue(0.85);
                editor.pitch->setValue(-3);
                editor.cents->setValue(17);
                editor.effects->setChecked(true);
                editor.setRange(0.125,1.875);
                editor.loop->setChecked(true);
                editor.drill.settings={55,105,7,4,true,137};
                bool confirmed=false;
                QTimer::singleShot(50,&editor,[&]{
                    auto message=editor.findChild<QMessageBox*>();
                    if (!message) return;
                    confirmed=message->windowTitle()=="Configuration saved" &&
                              message->text().contains(QDir::toNativeSeparators(path)) && QFileInfo::exists(path);
                    if (ext=="mp3") message->grab().save(folder+"/configuration-saved.png");
                    message->accept();
                });
                editor.saveConfig->trigger();
                require(confirmed,"Save confirmation displays the committed JSON path");
                require(QFileInfo::exists(path) && editor.recentFiles.first()==path,
                        "Configuration filename ends in -CueSplice.json");
                auto root=config::read(path);
                require(root["mediaExtension"].toString()==ext && !QFileInfo::exists(path+"."+ext),
                        "Media extension stored inside JSON only");
                editor.speed->setValue(1);
                editor.pitch->setValue(0);
                editor.cents->setValue(0);
                editor.effects->setChecked(false);
                editor.setRange(0,0);
                editor.drill.settings={};
                editor.load(path);
                const auto& d=editor.drill.settings;
                require(editor.media.path==recording && editor.speed->value()==0.85 &&
                        editor.pitch->value()==-3 && editor.cents->value()==17 && editor.effects->isChecked() &&
                        editor.line->start==0.125 && editor.line->end==1.875 && editor.loop->isChecked() &&
                        !editor.playing && editor.position==0.125 && editor.drillButton->isEnabled() &&
                        d.initial==55 && d.target==105 && d.step==7 && d.repeats==4 && d.keepLooping && d.bpm==137,
                        "Restore recording, controls, selection and drill");
                if (ext=="mp3") config::write(mp3,config::settings(root,editor.media.duration));
                editor.load(recording);
                require(editor.speed->value()==1 && editor.pitch->value()==0 && editor.cents->value()==0 &&
                        editor.tuning.load()==Tuning{100,0} && !editor.effects->isChecked() &&
                        !editor.playing && editor.position==0 && !editor.loop->isChecked() &&
                        editor.line->start==0 && editor.line->end==0 && !editor.drillButton->isEnabled() &&
                        d.initial==60 && d.target==100 && d.step==5 && d.repeats==3 && !d.keepLooping && d.bpm==120,
                        "Opening the same recording after its configuration restores all media defaults");
                root["mediaExtension"]="../outside.mp3";
                bool invalid=false;
                try { config::mediaFor(path,root); } catch (const std::exception&) { invalid=true; }
                require(invalid,"Reject paths in mediaExtension");
                root.remove("mediaExtension");
                root["formatVersion"]="1.0.0";
                QFile legacy(path+"."+ext);
                require(legacy.open(QIODevice::WriteOnly),"Create previous format fixture");
                legacy.write(QJsonDocument(root).toJson());
                legacy.close();
                editor.load(legacy.fileName());
                require(editor.media.path==recording && editor.speed->value()==0.85,"Open legacy configuration");
                auto orphan=settings.filePath(ext+"-missing-CueSplice.json");
                require(QFile::copy(path,orphan),"Create orphan configuration");
                bool missing=false;
                try { editor.load(orphan); }
                catch (const std::exception& e) { missing=QString::fromUtf8(e.what()).contains("missing."+ext); }
                require(missing && editor.media.path==recording && editor.line->end==1.875,
                        "Missing recording identified without changing selection");
                if (ext=="mp3") {
                    bool warned=false;
                    QTimer::singleShot(50,&editor,[&]{
                        auto warning=editor.findChild<QMessageBox*>();
                        if (!warning) return;
                        warned=warning->windowTitle()=="Cannot open configuration" &&
                               warning->text().contains("missing.mp3");
                        warning->grab().save(folder+"/missing-recording.png");
                        warning->accept();
                    });
                    editor.testMode=false;
                    editor.load(orphan);
                    editor.testMode=true;
                    require(warned,"Missing recording dialog displays the expected file");
                }
                config::write(recording,{1,0,99,0,0,false,false,{}});
                bool rejected=false;
                try { editor.load(path); }
                catch (const std::exception& e) { rejected=QString::fromUtf8(e.what()).contains("endSeconds"); }
                require(rejected && editor.speed->value()==0.85,"Reject out-of-range configuration before applying it");
                config::write(recording,{1,0,0,0,0,false,false,{}});
                editor.load(path);
                require(!editor.loop->isChecked() && !editor.drillButton->isEnabled(),"Restore empty selection");
            }
        }
        auto sizeIni=settings.filePath("window.ini");
        {
            QSettings prefs(sizeIni,QSettings::IniFormat);
            Window first(true);
            first.setAttribute(Qt::WA_DontShowOnScreen);
            first.restorePreferences(&prefs);
            auto view=first.menuBar()->actions().at(1)->menu();
            require(view && view->title()=="&View" && view->actions().contains(first.rememberSize)
                    && !first.rememberSize->isChecked(),"Remember window size is opt-in under View");
            first.show();
            first.rememberSize->trigger();
            first.resize(1024,680);
            first.close();
        }
        {
            QSettings prefs(sizeIni,QSettings::IniFormat);
            Window next(true);
            next.setAttribute(Qt::WA_DontShowOnScreen);
            next.restorePreferences(&prefs);
            next.show();
            require(next.rememberSize->isChecked() && next.size()==QSize(1024,680),"Restore last closed window size");
            next.showMaximized();
            next.close();
        }
        {
            QSettings prefs(sizeIni,QSettings::IniFormat);
            Window maximized(true);
            maximized.setAttribute(Qt::WA_DontShowOnScreen);
            maximized.restorePreferences(&prefs);
            maximized.show();
            require(maximized.isMaximized(),"Reopen maximized");
            maximized.rememberSize->trigger();
            maximized.close();
        }
        {
            QSettings prefs(sizeIni,QSettings::IniFormat);
            Window reset(true);
            reset.restorePreferences(&prefs);
            require(!reset.rememberSize->isChecked() && !reset.isMaximized() && reset.size()==QSize(1080,730),
                    "Disabling size memory restores default on next launch");
        }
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
        for (bool dark : {true,false}) {
            window.theme->setChecked(dark);
            QString prefix=folder+(dark ? "/effects-dark" : "/effects-light");
            window.effects->setAttribute(Qt::WA_UnderMouse,true);
            checkCorners(window.effects,dark ? "effects-dark" : "effects-light");
            auto off=window.effects->grab();
            off.save(prefix+"-off.png");
            window.effects->click();
            auto on=window.effects->grab();
            on.save(prefix+"-on.png");
            require(window.effects->isChecked() && off.toImage()!=on.toImage(),"Export checkbox visibly toggles");
            window.effects->setAttribute(Qt::WA_UnderMouse,false);
            window.effects->click();
        }
        window.theme->setChecked(true);
        auto recentIni=settings.filePath("recent.ini");
        {
            QSettings prefs(recentIni,QSettings::IniFormat);
            Window first(true);
            first.restorePreferences(&prefs);
            first.populateRecentFiles();
            require(!first.recentMenu->actions().first()->isEnabled(),"Empty recent files menu");
            first.load(wave);
            first.load(movie);
            first.load(mp3);
            first.load(wave);
            require(first.recentFiles.size()==3 && first.recentFiles.first()==QFileInfo(wave).absoluteFilePath(),
                    "Recent files are distinct and newest first");
        }
        {
            QSettings prefs(recentIni,QSettings::IniFormat);
            Window next(true);
            next.restorePreferences(&prefs);
            next.populateRecentFiles();
            require(next.recentFiles.size()==3,"Recent files persist across windows");
            next.recentMenu->actions().at(1)->trigger();
            require(next.media.path==QFileInfo(mp3).absoluteFilePath() && next.media.path==next.recentFiles.first(),
                    "Recent menu reopens and promotes a file");
            next.recentMenu->setAttribute(Qt::WA_DontShowOnScreen);
            next.recentMenu->popup(QPoint(0,0));
            QCoreApplication::processEvents();
            auto clear=next.recentMenu->findChild<QPushButton*>("clearRecent");
            require(clear && clear->isVisible(),"Clear Recent Files button is visible");
            checkCorners(clear,"clear-dark");
            next.recentMenu->grab().save(folder+"/recent-dark.png");
            next.theme->setChecked(false);
            checkCorners(clear,"clear-light");
            next.recentMenu->grab().save(folder+"/recent-light.png");
            clear->click();
            require(!next.recentMenu->isVisible(),"Clear button closes recent menu");
            require(next.recentFiles.isEmpty() && !prefs.contains("recentFiles") && QFileInfo::exists(mp3),
                    "Clear recent files leaves recordings intact");
            for (int i=0;i<12;++i) next.rememberFile(folder+QString("/clip%1.wav").arg(i));
            require(next.recentFiles.size()==10 && next.recentFiles.last().endsWith("/clip2.wav"),
                    "Recent files limited to ten");
        }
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
        for (auto key : {"Space","Home","End","S","E","Ctrl+O","Ctrl+I","Ctrl+S","Ctrl+Shift+S","F1","Esc"})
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
        using Scope=Window::Scope;
        require(!window.saveFile->isEnabled() && !window.fileExport->isEnabled(),"Full export requires a file");
        window.load(wave);
        require(!window.copyRange->isEnabled() && rangeText(19.827,22.407)=="19.827 => 22.407" &&
                rangeText(33.503,34.068)=="33.503 => 34.068" && rangeText(41.659,42.750)=="41.659 => 42.750" &&
                rangeText(0,65.572)=="0.000 => 1:05.572" && rangeText(3599.9996,3661.099)=="1:00:00.000 => 1:01:01.099",
                "Copy range uses compact times with milliseconds and handles hour boundaries");
        require(window.saveFile->isEnabled() && window.fileExport->isEnabled() && !window.save->isEnabled(),
                "Full export available without selection");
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
        require(window.copyRange->isEnabled(),"Valid range enables copy");
        window.setRange(0,0);
        require(!window.copyRange->isEnabled(),"Clearing a range disables copy");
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
        {
            Window practice(true);
            require(!practice.showTracks->isEnabled() && !practice.importTracks->isEnabled() &&
                    !practice.saveTracks->isEnabled() && !practice.stemsButton->isEnabled(),
                    "Stem commands unavailable before loading audio");
            practice.setAttribute(Qt::WA_DontShowOnScreen);
            practice.resize(1280,900);
            practice.show();
            auto base=settings.filePath("Session.wav");
            require(QFile::copy(wave,base),"Isolated practice recording");
            practice.load(base);
            auto firstView=practice.line;
            require(practice.zoomLevel->text()=="71×" && firstView->offset==0 &&
                    waitUntil([&]{return !firstView->detail.empty();}),"Audio opens with detailed 71x waveform");
            auto plot=firstView->rect().adjusted(0,0,0,-24);
            auto beforePan=firstView->grab(plot).toImage();
            for (int i=1;i<=8;++i) firstView->pan->setValue(i*250);
            require(firstView->pendingSpan && firstView->grab(plot).toImage()==beforePan,
                    "Horizontal scrolling holds the complete detailed waveform while loading");
            require(waitUntil([&]{return !firstView->pendingSpan;}) && !firstView->detail.empty() &&
                    firstView->detailStart==firstView->offset && firstView->pan->value()==2000,
                    "Rapid scrolling settles on the latest detailed position");
            practice.grab().save(folder+"/pan-71x.png");
            auto mouse=[](Timeline* lane,QEvent::Type type,int x){
                QPointF pos(x,lane->height()/2);
                QMouseEvent event(type,pos,lane->mapToGlobal(pos),
                    type==QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                    type==QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton,Qt::NoModifier);
                QApplication::sendEvent(lane,&event);
            };
            int center=firstView->width()/2;
            double origin=firstView->at(center);
            double right=firstView->offset+firstView->visible;
            mouse(firstView,QEvent::MouseButtonPress,center);
            mouse(firstView,QEvent::MouseMove,firstView->width()+60);
            require(waitUntil([&]{return firstView->offset>right;}) && firstView->start==origin &&
                    firstView->end==firstView->offset+firstView->visible && !firstView->detail.empty(),
                    "Holding past the right edge selects beyond a full 71x view without moving the anchor");
            mouse(firstView,QEvent::MouseMove,center);
            require(!firstView->edgeStep() && firstView->end==firstView->at(center),
                    "Returning inside stops edge scrolling and positions the selection precisely");
            mouse(firstView,QEvent::MouseButtonRelease,center);
            practice.setRange(0,0);
            practice.fit->click();
            auto mixer=practice.mixer;
            require(!mixer->state.visible && !practice.clip(true).mix,"Original recording bypasses mixer");
            auto menu=practice.stemsButton->menu();
            QStringList choices;
            for (auto action : menu->actions()) choices<<(action->isSeparator() ? "-" : action->text());
            require(choices==QStringList{"Generate stems…","Import existing stems…","-","Show Stem Mixer",
                                         "-","Save stems…","Manage cached stems…"} &&
                    menu->actions().first()->isEnabled()==practice.engine.available() && practice.cacheTracks->isEnabled(),
                    "Stems menu order, separators and unavailable actions");
            auto chooseMixer=[&]{
                menu->setAttribute(Qt::WA_DontShowOnScreen);
                menu->popup(QPoint(0,0));
                menu->setActiveAction(practice.showTracks);
                if (!mixer->state.size()) menu->grab().save(folder+"/stems-menu.png");
                QKeyEvent enter(QEvent::KeyPress,Qt::Key_Return,Qt::NoModifier);
                QApplication::sendEvent(menu,&enter);
                QCoreApplication::processEvents();
            };
            chooseMixer();
            require(mixer->importButton->isVisible() && practice.showTracks->isChecked() &&
                    !practice.saveTracks->isEnabled() && !practice.clip(true).mix,
                    "Stems menu opens empty mixer with original audio selected");
            require(waitUntil([&]{return !practice.line->peaks.empty();}),"Original waveform loads before importing stems");
            practice.grab().save(folder+"/stem-empty.png");
            practice.stemsButton->click();
            require(!mixer->state.visible && !practice.showTracks->isChecked(),"Stems button hides empty mixer");
            practice.stemsButton->click();
            stems::State tracks;
            tracks.active=tracks.visible=true;
            auto secondRate=fixture("alternate.wav",{"-f","lavfi","-i","sine=frequency=667:duration=3:sample_rate=44100","-ac","2"});
            for (int i=0;i<stems::combinedGuitar;++i) {
                QString input=i==1 ? mp3 : i==2 ? secondRate : wave;
                QString path=settings.filePath(stems::labels[i]+"."+QFileInfo(input).suffix());
                require(QFile::copy(input,path),"Copy aligned stem");
                tracks.tracks[i].media=stems::validate(path,practice.media);
                tracks.tracks[i].level=100-i*10;
            }
            require(stems::guessRole("Song - Solo Guitars.wav")==0 && stems::guessRole("rhythm_guitar.mp3")==1 &&
                    stems::guessRole("Bass solo-Guitar (Combined)-stem.wav")==stems::combinedGuitar &&
                    stems::guessRole("Bass solo-stem-Guitar (Combined)-clip_SP0.75,ST-1,CT+5.wav")==stems::combinedGuitar &&
                    stems::guessRole("Strings.flac")==stems::strings &&
                    stems::guessRole("Song-stem-Strings-clip.wav")==stems::strings &&
                    stems::guessRole("unknown.wav")==-1,"Match common instrument filenames without guessing unknown roles");
            bool assigned=false;
            QTimer::singleShot(35,&practice,[&]{
                auto dialog=practice.findChild<QDialog*>();
                if (!dialog) return;
                auto fields=dialog->findChildren<QLineEdit*>("stemPath");
                if (fields.size()!=stems::count) { dialog->reject(); return; }
                for (int i=0;i<stems::count;++i) fields[i]->setText(tracks.tracks[i].media.path);
                dialog->grab().save(folder+"/stem-import.png");
                assigned=true;
                dialog->findChild<QPushButton*>("primary")->click();
            });
            mixer->importButton->click();
            require(assigned && mixer->state.size()==7 && mixer->state.active,"Apply seven files through import dialog");
            require(practice.saveTracks->isEnabled() && practice.cacheTracks->isEnabled(),"Import enables export");
            for (int i=0;i<stems::combinedGuitar;++i) mixer->rows[i].level->setValue(tracks.tracks[i].level);
            bool mismatch=false;
            try { stems::validate(mp3,Media{base,1,true}); } catch (const std::exception&) { mismatch=true; }
            require(mismatch,"Reject wrong length before changing tracks");
            practice.setRange(0.8,1.6);
            practice.seek(1.2);
            require(waitUntil([&]{ return !mixer->rows[6].wave->peaks.empty(); }),"Seven asynchronous stem waveforms");
            require(mixer->rows[0].wave->cursor==1.2 && mixer->rows[6].wave->end==1.6,"Shared playhead and range");
            auto& lead=mixer->rows[0];
            require(lead.solo->text()=="S" && lead.mute->text()=="M" &&
                    lead.solo->font().bold() && lead.mute->font().bold() &&
                    lead.solo->toolTip().startsWith("Solo ") && lead.mute->accessibleName().startsWith("Mute "),
                    "Bold S and M buttons retain descriptive action names");
            lead.solo->click();
            lead.level->setValue(50);
            auto render=[](const Clip& sample){
                std::vector<float> out;
                audioBlocks(sample,48000,1,{},[&](const float* data,int n){out.insert(out.end(),data,data+n);});
                return out;
            };
            auto single=render(practice.clip(false));
            Clip allMp3{tracks.tracks[1].media,0,3};
            auto mp3Data=render(allMp3);
            require(mp3Data.size()==144000,"MP3 encoder delay preserves the full source sample count");
            mixer->listen(false);
            auto dry=render(practice.clip(false));
            require(single.size()==38400 && single.size()==dry.size() &&
                    std::equal(single.begin(),single.end(),dry.begin(),[](float a,float b){return a==b*0.5f;}),
                    "Solo gain is accurate on every selected sample");
            mixer->listen(true);
            auto snapshot=practice.clip(false);
            lead.mute->click();
            require(practice.clip(false).mix->size()==6 && snapshot.mix->size()==1,"Mute and frozen export mix");
            auto mixed=render(practice.clip(false));
            require(mixed.size()==dry.size() && mixed!=single,"Mixed rates and MP3 share one output length");
            for (int i=1;i<stems::combinedGuitar;++i) mixer->rows[i].mute->click();
            auto muted=render(practice.clip(false));
            require(muted.size()==dry.size() && std::all_of(muted.begin(),muted.end(),[](float x){return x==0;}),
                    "Muting all stems preserves length without original bleed");
            for (int i=1;i<stems::combinedGuitar;++i) mixer->rows[i].mute->click();
            lead.mute->click();
            mixer->rows[4].mute->click();
            practice.loop->setChecked(true);
            practice.speed->setValue(0.75);
            practice.effects->setChecked(true);
            practice.grab().save(folder+"/stem-audio.png");
            require(lead.solo->width()==28 && lead.mute->width()==28 && lead.level->width()==104 &&
                    lead.level->geometry().right()<lead.value->x() &&
                    lead.value->geometry().right()<lead.solo->x() &&
                    lead.solo->x()==lead.mute->x() && lead.solo->geometry().bottom()<lead.mute->y(),
                    "Level and percentage precede vertically stacked Solo and Mute");
            auto expandedWidth=lead.wave->width();
            auto sound=mixer->state.exportSettings();
            mixer->showControls->click();
            require(waitUntil([&]{return lead.wave->width()>expandedWidth &&
                    lead.wave->width()==practice.line->width();}) && mixer->state.visible &&
                    lead.origin->isVisible() && lead.wave->isVisible() && !lead.level->isVisible() &&
                    !lead.solo->isVisible() && !lead.mute->isVisible() && !lead.value->isVisible() &&
                    sound==mixer->state.exportSettings(),"Hide controls keeps labelled waveforms, alignment and mix");
            practice.grab().save(folder+"/stem-controls-hidden.png");
            mixer->showControls->click();
            require(waitUntil([&]{return lead.wave->width()==expandedWidth;}) && lead.solo->isVisible() &&
                    lead.level->value()==50 && mixer->rows[4].mute->isChecked(),"Restore mixer controls without resetting values");
            QTimer::singleShot(35,&practice,[&]{
                if (auto dialog=practice.findChild<QDialog*>()) {
                    dialog->grab().save(folder+"/stem-export.png");
                    dialog->reject();
                }
            });
            practice.saveTracks->trigger();
            practice.resize(1060,610);
            QCoreApplication::processEvents();
            auto scroll=mixer->list->verticalScrollBar();
            require(scroll->maximum()>0,"Only instrument tracks scroll in compact view");
            auto fixed=practice.line->mapTo(&practice,QPoint());
            scroll->setValue(scroll->maximum());
            practice.grab().save(folder+"/stem-compact.png");
            require(waitUntil([&]{return lead.wave->width()==practice.line->width();}) &&
                    fixed==practice.line->mapTo(&practice,QPoint()),"Pinned original matches scrolled waveform width");
            practice.zoomIn->click();
            require(waitUntil([&]{return !lead.wave->detail.empty();}) &&
                    lead.wave->visible==practice.line->visible,"Stem zoom updates aligned detail");
            for (int i=0;i<4;++i) practice.zoomIn->click();
            require(waitUntil([&]{return !practice.line->pendingSpan;}) &&
                    lead.wave->visible==practice.line->visible &&
                    lead.wave->detailStart==practice.line->offset &&
                    mixer->rows[6].wave->detailEnd==practice.line->detailEnd,
                    "Deep zoom updates all seven lanes with the ruler");
            practice.line->pan->setValue(practice.line->pan->maximum());
            require(!lead.wave->detail.empty() && waitUntil([&]{return !practice.line->pendingSpan;}) &&
                    lead.wave->offset==practice.line->offset && lead.wave->detailStart==lead.wave->offset &&
                    mixer->rows[6].wave->detailEnd==practice.line->duration,
                    "Horizontal pan preserves aligned detail on all stem lanes");
            auto lane=mixer->rows[6].wave;
            double left=lane->offset;
            practice.setRange(lane->at(lane->width()/3),lane->duration);
            mouse(lane,QEvent::MouseButtonPress,lane->x(lane->start));
            mouse(lane,QEvent::MouseMove,0);
            require(waitUntil([&]{return lane->offset<left && !firstView->pendingSpan;}) &&
                    firstView->offset==lane->offset && lead.wave->start==lane->offset && lane->end==lane->duration,
                    "Dragging a stem handle left scrolls the ruler and all lanes with a fixed end");
            mouse(lane,QEvent::MouseButtonRelease,0);
            require(!firstView->edgeStep() && !firstView->selecting(),"Releasing a stem drag stops scrolling");
            practice.setRange(0.8,1.6);
            practice.fit->click();
            practice.zoomIn->click();
            mixer->showWave->click();
            chooseMixer();
            require(!mixer->state.visible && practice.clip(true).mix && practice.line->zoomed() &&
                    !practice.line->rulerOnly,"Hiding mixer preserves sound and zoom");
            chooseMixer();
            require(practice.line->rulerOnly,"Restore hidden original lane with ruler");
            auto savedMixer=mixer->state;
            auto configPath=config::pathFor(base);
            config::writeJson(configPath,practice.currentConfiguration());
            require(!config::read(configPath).contains("mixer"),"Practice configuration omits loaded stems");
            practice.load(base);
            require(!mixer->state.size() && !practice.clip(false).mix && !mixer->list->isVisible(),
                    "Direct recording clears all stem state");
            practice.load(configPath);
            require(!mixer->state.size() && !practice.clip(true).mix && practice.speed->value()==0.75 &&
                    practice.line->start==0.8 && practice.line->end==1.6,"Configuration restores practice settings only");
            mixer->install(savedMixer,false);
            stems::SaveOptions options;
            options.folder=settings.path();
            options.extension="wav";
            options.mix=options.selection=options.individual[4]=true;
            auto jobs=practice.stemExports(options);
            require(jobs.size()==2 && jobs[0].path.endsWith("Session-stem-Vocals-clip_SP0.75,ST0,CT0.wav") &&
                    jobs[0].clip.mix->at(0).gain==1 && jobs[1].clip.mix->size()==6,"Export muted individual dry and adjusted mix");
            auto record=practice.stemRecord(options);
            practice.startExport(jobs,"Saving stems…",record);
            practice.speed->setValue(1.0);
            require(waitUntil([&]{return !practice.exporting;}) && std::abs(inspect(jobs[0].path).duration-0.8/0.75)<0.001 &&
                    inspect(jobs[1].path).channels==2,"Batch WAV export transforms selection once and preserves stereo");
            practice.speed->setValue(0.75);
            auto report=config::read(record.path);
            auto recordedTracks=report["mixer"].toObject()["tracks"].toObject();
            require(recordedTracks.size()==7 && recordedTracks["Vocals"].toObject()["mute"].toBool() &&
                    recordedTracks["Guitar (Lead)"].toObject()["levelPercent"].toInt()==50,
                    "Stem export retains instrument names, levels and mute");
            for (auto track : recordedTracks)
                require(!track.toObject().contains("file"),"Stem export omits track paths");
            auto outputs=report["exportedFiles"].toArray();
            auto rangeInfo=report["exportRange"].toObject();
            auto created=QDateTime::fromString(report["createdAtLocal"].toString(),Qt::ISODateWithMs);
            require(record.path.endsWith("Session-stem.json") && report["sourceFile"]=="Session.wav" &&
                    report["appVersion"]==APP_VERSION && created.isValid() &&
                    created.offsetFromUtc()==QDateTime::currentDateTime().offsetFromUtc() &&
                    rangeInfo["scope"]=="selection" && rangeInfo["startSeconds"].toDouble()==0.8 &&
                    rangeInfo["endSeconds"].toDouble()==1.6 && outputs.size()==2 &&
                    outputs[0].toObject()["fileName"]==QFileInfo(jobs[0].path).fileName() &&
                    outputs[1].toObject()["fileName"]==QFileInfo(jobs[1].path).fileName(),
                    "Stem JSON includes local export time, selected range, instrument and mix filenames");
            auto snapshotSettings=practice.currentConfiguration();
            for (auto key : snapshotSettings.keys())
                require(report[key]==snapshotSettings[key],"Stem record preserves configuration at export start");
            options.extension="flac";
            auto lossless=practice.stemExports(options);
            practice.startExport(lossless,"Saving test FLAC stems");
            require(waitUntil([&]{return !practice.exporting;}),"Complete FLAC batch");
            for (size_t i=0;i<jobs.size();++i) {
                CodecInfo details;
                auto flacPart=inspect(lossless[i].path,&details);
                auto wavPart=inspect(jobs[i].path);
                require(details.file.contains({"Container","FLAC"}) && details.audio.contains({"Bit depth","16 bit"}) &&
                        flacPart.rate==wavPart.rate && flacPart.channels==wavPart.channels &&
                        render({flacPart,0,flacPart.duration})==render({wavPart,0,wavPart.duration}),
                        "Source-limited 16-bit FLAC and WAV selection decode identically");
            }
            options.mix=options.selection=false;
            options.extension="mp3";
            practice.effects->setChecked(false);
            auto mp3Job=practice.stemExports(options).front();
            saveClip(mp3Job.clip,mp3Job.path,{});
            require(mp3Job.path.endsWith("Session-stem-Vocals.mp3") && !mp3Job.clip.changed() &&
                    std::abs(inspect(mp3Job.path).duration-3)<0.1,"Full unadjusted stem MP3 export");
            practice.volume=0.f;
            practice.start(true);
            require(waitUntil([&]{return practice.position>0.9;}),"Mixed WASAPI selection starts");
            int session=practice.run;
            mixer->listen(false);
            require(waitUntil([&]{return practice.position>1.1;}) && practice.run==session,"Switch to original without restarting transport");
            lead.solo->click();
            require(waitUntil([&]{return practice.position>1.3;}) && practice.playing &&
                    practice.run==session && practice.clip(true).mix->size()==1,"Live mix changes in a cached loop");
            practice.pause();
            practice.setRange(0.2,0.42);
            practice.drill.settings={75,85,10,2,false,240};
            practice.drill.countFrame=-1;
            practice.drill.audiblePass=0;
            practice.setDrilling(true);
            practice.start(true);
            require(waitUntil([&]{return practice.drill.audiblePass==1;}),"Soloed stem drill repeats");
            lead.solo->click();
            require(waitUntil([&]{return !practice.playing;}) && practice.drill.audiblePass==3 &&
                    practice.position==0.42 && !practice.drilling,"Changing stem mix preserves drill schedule");
            practice.load(movie);
            practice.resize(1080,730);
            chooseMixer();
            require(mixer->picture->isVisible() && mixer->importButton->isVisible() &&
                    !practice.clip(true).mix,"Empty mixer preserves MP4 picture and original audio");
            mixer->install(tracks,true);
            practice.updateWaveView();
            practice.setRange(0.6,2);
            practice.theme->setChecked(false);
            menu->popup(QPoint(0,0));
            menu->grab().save(folder+"/stems-menu-light.png");
            menu->hide();
            require(waitUntil([&]{return !practice.line->image.isNull() && !mixer->rows[6].wave->peaks.empty();}) &&
                    mixer->picture->isVisible(),"Video and stems visible together");
            practice.grab().save(folder+"/stem-video.png");
            practice.zoomIn->click();
            require(practice.line->zoomed() && lead.wave->visible==practice.line->visible,"MP4 mixer waveform zoom");
            auto videoJob=practice.prepareExport(Scope::Selection);
            saveClip(videoJob.clip,settings.filePath("mix.mp4"),{});
            auto outputMedia=inspect(settings.filePath("mix.mp4"));
            require(outputMedia.audio && outputMedia.video && std::abs(outputMedia.duration-1.4)<0.08,"MP4 export keeps video with mixed audio");
            practice.showMixer(false);
            require(practice.line->video && !mixer->picture->isVisible() && !practice.zoomIn->isVisible(),
                    "Restore normal video panel without losing mix");
        }
        {
            Window studio(true);
            studio.setAttribute(Qt::WA_DontShowOnScreen);
            studio.show();
            studio.load(movie);
            studio.setRange(0.4,1.75);
            studio.stemCache=settings.filePath("cache");
            const bool useModel=qEnvironmentVariableIsSet("CUESLICE_TEST_LOCAL_ENGINE");
            const bool specialists=!useModel || qEnvironmentVariableIsSet("CUESLICE_TEST_SPECIALISTS");
            const bool mega=!useModel || qEnvironmentVariableIsSet("CUESLICE_TEST_MEGA");
            const bool guarded=!useModel || qEnvironmentVariableIsSet("CUESLICE_TEST_STRINGS_GUARD");
            const QString stringsModel=guarded ? "Adaptive Pre-Guard 2" : "MVSep Mega 53";
            if (!useModel) {
                // Exercise timing, cache and job handling on calibration PCM without installing a model.
                studio.engine={"Test PCM","test-fixture",separation::demucsRoles,
                    [](const QString& dir,const QList<int>& roles,const separation::Models&,std::stop_token,const separation::Progress&){
                        for (int i : roles)
                            if (!QFile::copy(dir+"/input.f32",dir+"/"+stems::labels[i]+".f32"))
                                stems::error("Could not copy calibration PCM");
                    }};
                studio.engine.alternatives[2]=separation::Model::Guard;
                studio.engine.alternatives[4]=separation::Model::Kim;
                studio.engine.alternatives[stems::keyboards]=separation::Model::Mega;
                studio.engine.alternatives[stems::strings]=separation::Model::StringsGuard;
                studio.engine.roles.append(stems::strings);
                studio.updateStemControls();
            }
            require(studio.generateTracks->isEnabled(),"Generation available with a local engine");
            const bool hasStrings=studio.engine.roles.contains(stems::strings);
            bool defaults=false, independent=false, independentKeys=false;
            QTimer::singleShot(40,&studio,[&]{
                auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                dialog->findChild<QComboBox*>()->setCurrentIndex(1);
                auto bass=dialog->findChild<QComboBox*>("BassModel");
                auto vocals=dialog->findChild<QComboBox*>("VocalsModel");
                auto keys=dialog->findChild<QComboBox*>("KeyboardsModel");
                auto strings=dialog->findChild<QComboBox*>("StringsModel");
                defaults=bass && vocals && keys && bass->currentText()=="HTDemucs 6s" &&
                         vocals->currentText()=="HTDemucs 6s" && keys->currentText()=="HTDemucs 6s";
                defaults &= strings && strings->currentText()=="MVSep Mega 53";
                if (guarded && defaults) strings->setCurrentIndex(1);
                if (mega && defaults) {
                    keys->setCurrentIndex(1);
                    independentKeys=keys->currentText()=="MVSep Mega 53" && bass->currentIndex()==0 && vocals->currentIndex()==0;
                    for (auto button : dialog->findChildren<QPushButton*>())
                        if (button->text()=="Reset models") button->click();
                    independentKeys &= keys->currentIndex()==0 && strings->currentText()=="MVSep Mega 53";
                    keys->setCurrentIndex(1);
                    if (guarded) strings->setCurrentIndex(1);
                }
                if (specialists && defaults) {
                    bass->setCurrentIndex(1);
                    independent=bass->currentText()=="SC Guitar Guard" && vocals->currentIndex()==0;
                    vocals->setCurrentIndex(1);
                }
                for (auto box : dialog->findChildren<QCheckBox*>()) if (box->isEnabled()) box->click();
                dialog->grab().save(folder+"/generate-stems.png");
                dialog->findChild<QPushButton*>("primary")->click();
            });
            studio.generateTracks->trigger();
            require(defaults && (!specialists || independent),"Independent model dropdowns retain original defaults");
            require(!mega || independentKeys,"MVSep Mega 53 changes independently and resets to HTDemucs 6s");
            require(studio.jobProgress && !studio.generateTracks->isEnabled(),"Generation dialog starts one background job");
            QElapsedTimer deadline;
            deadline.start();
            while (studio.jobProgress && deadline.elapsed()<90000) {
                QCoreApplication::processEvents();
                QThread::msleep(10);
            }
            result<<studio.status->text()<<Qt::endl;
            auto& state=studio.mixer->state;
            require(!studio.jobProgress && state.active && state.visible && state.size()==studio.engine.roles.size() &&
                    state.tracks[stems::keyboards].media.audio && state.tracks[stems::otherInstruments].media.audio &&
                    !state.tracks[0].media.audio && !state.tracks[1].media.audio &&
                    state.tracks[stems::combinedGuitar].media.audio && studio.mixer->picture->isVisible(),
                    "MP4 separation populates all supported roles without mislabelling guitar");
            if (hasStrings) {
                const auto& strings=state.tracks[stems::strings];
                require(strings.media.audio && strings.model==stringsModel &&
                        strings.media.path!=state.tracks[stems::keyboards].media.path,
                        "Strings model works independently of Keyboards");
                studio.mixer->rows[stems::strings].solo->click();
                auto isolated=state.mix();
                require(isolated && isolated->size()==1 && isolated->front().source.path==strings.media.path,
                        "Solo plays the dedicated Strings track");
                studio.mixer->rows[stems::strings].solo->click();
                auto path=settings.filePath("Strings check/Strings-CueSlice-session.json");
                sessions::save(path,studio.sessionSnapshot(),true,[](QString){});
                CodecInfo info;
                auto restored=sessions::read(path,info,[](QString){return QString();},[](QString){});
                const auto& savedStrings=restored.mixer.tracks[stems::strings];
                require(savedStrings.media.path.endsWith("CueSlice-Strings.flac") &&
                        savedStrings.model==stringsModel && restored.mixer.size()==state.size(),
                        "Restore Strings in a multi-instrument session");
            }
            auto generated=state.tracks[2].media;
            require(state.tracks[2].model==(specialists ? "SC Guitar Guard" : "HTDemucs 6s") &&
                    state.tracks[4].model==(specialists ? "Mel-Band RoFormer (Kim)" : "HTDemucs 6s") &&
                    state.tracks[stems::keyboards].model==(mega ? "MVSep Mega 53" : "HTDemucs 6s") &&
                    state.tracks[stems::otherInstruments].model=="HTDemucs 6s" &&
                    state.tracks[3].model=="HTDemucs 6s" && state.tracks[7].model=="HTDemucs 6s",
                    "Generated tracks identify their individual models");
            require(generated.rate==44100 && generated.channels==2 && std::abs(generated.duration-3)<0.0001,
                    "Selection output keeps original duration and float stereo timeline");
            int frames=0;
            bool aligned=true,signal=false;
            for (const auto& t : state.tracks) if (t.media.audio) {
                frames=0;
                audioBlocks({t.media,0,3},44100,2,{},[&](const float* p,int n){
                    for (int i=0;i<n;++i,++frames) {
                        float peak=std::max(std::abs(p[2*i]),std::abs(p[2*i+1]));
                        if (frames<17640 || frames>=77175) aligned&=peak==0;
                        else signal|=peak>0.0001f;
                    }
                });
                aligned&=frames==132300;
            }
            require(aligned && signal,"Exact selection bounds and silence outside generated passage");
            require(waitUntil([&]{return !studio.mixer->rows[stems::combinedGuitar].wave->peaks.empty();}),
                    "Generated stem waveforms displayed");
            require(waitUntil([&]{return studio.line->width()==studio.mixer->rows[2].wave->width();}),
                    "Original and generated waveforms share pixel positions after scrolling layout settles");
            studio.grab().save(folder+"/generated-mix.png");
            auto mixBar=studio.mixer->findChild<QWidget*>("mixBar");
            mixBar->grab().save(folder+"/active-mix.png");
            for (auto button : mixBar->findChildren<QPushButton*>("listenMode")) {
                auto font=button->font();
                font.setWeight(QFont::DemiBold);
                require(button->width()>=QFontMetrics(font).horizontalAdvance(button->text())+22,
                        "Mixer listening mode has space for the full selected label and padding");
            }
            auto namedSource=settings.filePath("Time On My Hands.mp3");
            require(QFile::copy(fixture("quality.mp3",audio+QStringList{"-b:a","320k"}),namedSource),"Create named MP3 export fixture");
            Window compare(true);
            compare.load(namedSource);
            compare.fit->click();
            auto standard=state;
            for (auto& track : standard.tracks)
                if (track.generated) track.model="HTDemucs 6s";
            compare.setAttribute(Qt::WA_DontShowOnScreen);
            compare.resize(1120,930);
            compare.show();
            compare.mixer->install(standard,false);
            compare.updateWaveView();
            auto& guitar=compare.mixer->rows[stems::combinedGuitar];
            require(waitUntil([&]{return !guitar.wave->peaks.empty() &&
                    guitar.wave->width()==compare.line->width();}),"Default stem layout aligns with the ruler");
            require(guitar.name->width()>=guitar.name->sizeHint().width() &&
                    guitar.level->x()-guitar.name->x()-guitar.name->sizeHint().width()<=14,
                    "Combined guitar fits with a compact gap before the level slider");
            compare.mixer->list->viewport()->grab().save(folder+"/default-stem-spacing.png");
            compare.mixer->showControls->click();
            QCoreApplication::processEvents();
            require(guitar.name->width()>=guitar.name->sizeHint().width() &&
                    guitar.controlsBox->width()-guitar.name->x()-guitar.name->sizeHint().width()<=10 &&
                    compare.line->width()==guitar.wave->width(),"Collapsed labels fit the longest name and align with the ruler");
            compare.mixer->list->viewport()->grab().save(folder+"/collapsed-stem-spacing.png");
            compare.mixer->showControls->click();
            compare.hide();
            compare.mixer->install(state,false);
            QStringList expected{"Time On My Hands-stem-Bass.mp3","Time On My Hands-stem-Drums.mp3",
                "Time On My Hands-stem-Vocals.mp3","Time On My Hands-stem-Keyboards.mp3",
                "Time On My Hands-stem-Other instruments.mp3","Time On My Hands-stem-Guitar (Combined).mp3"};
            if (hasStrings) expected<<"Time On My Hands-stem-Strings.mp3";
            QStringList shown;
            bool changedFormat=false,flacPreview=false,default320=false;
            QTimer::singleShot(40,&compare,[&]{
                auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                auto preview=dialog->findChild<QListWidget*>("stemFilenames");
                for (int i=0;i<preview->count();++i) shown<<preview->item(i)->text();
                dialog->grab().save(folder+"/save-individual-stems.png");
                auto formats=dialog->findChildren<QComboBox*>().last();
                default320=formats->currentData(Qt::UserRole+1).toInt()==320;
                formats->setCurrentIndex(formats->findData("flac"));
                flacPreview=preview->count()==expected.size() && preview->item(5)->text()=="Time On My Hands-stem-Guitar (Combined).flac";
                dialog->grab().save(folder+"/save-stems-flac.png");
                formats->setCurrentIndex(0);
                changedFormat=preview->count()==expected.size() && preview->item(0)->text()=="Time On My Hands-stem-Bass.wav";
                dialog->reject();
            });
            compare.mixer->saveButton->click();
            require(shown==expected && changedFormat,"Mixer preview follows MP3 source and WAV selection");
            require(default320 && flacPreview,"MP3 defaults to 320 kbps and FLAC updates filenames");
            stems::SaveOptions batch;
            batch.folder=settings.path();
            batch.extension="mp3";
            for (int i : studio.engine.roles) batch.individual[i]=true;
            compare.setRange(0.8,1.6);
            auto fullRecord=compare.stemRecord(batch);
            compare.startExport(compare.stemExports(batch),"Saving test stems",fullRecord);
            require(waitUntil([&]{return !compare.exporting;}),"Export all individual comparison files");
            auto fullReport=config::read(fullRecord.path);
            auto fullRange=fullReport["exportRange"].toObject();
            auto exported=fullReport["exportedFiles"].toArray();
            if (hasStrings) require(exported.last().toObject()["model"]==stringsModel,
                                    "Strings export identifies the selected model");
            require(exported.first().toObject()["model"]==state.tracks[2].model &&
                    exported[3].toObject()["model"]==state.tracks[stems::keyboards].model &&
                    fullReport["mixer"].toObject()["tracks"].toObject()["Vocals"].toObject()["model"]==state.tracks[4].model,
                    "Export JSON records models on files and mixer tracks");
            require(fullRecord.path.endsWith("Time On My Hands-stem.json") && exported.size()==expected.size() &&
                    fullRange["scope"]=="entireRecording" && fullRange["startSeconds"].toDouble()==0 &&
                    fullRange["endSeconds"].toDouble()==compare.media.duration &&
                    fullReport["selection"].toObject()["startSeconds"].toDouble()==0.8,
                    "Full recording export is distinct from the highlighted selection");
            for (int i=0;i<expected.size();++i) {
                auto item=exported[i].toObject();
                require(item["fileName"]==expected[i] && item["bitrateKbps"].toInt()==320 &&
                        QDateTime::fromString(item["createdAtLocal"].toString(),Qt::ISODateWithMs).isValid(),
                        "MP3 stem record contains filename, bitrate and local creation time");
            }
            for (const auto& file : expected) {
                CodecInfo info;
                auto part=inspect(settings.filePath(file),&info);
                require(info.audio.contains({"Bit rate","320.0 kb/s"}),"Verify encoded MP3 stem bit rate");
                require(part.audio && !part.video && std::abs(part.duration-3)<0.1,"Reopen named comparison MP3");
            }
            compare.load(fixture("limited.mp3",audio+QStringList{"-ar","44100","-b:a","192k"}));
            compare.mixer->install(state,false);
            bool capped=false;
            QTimer::singleShot(40,&compare,[&]{
                if (auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                    auto formats=dialog->findChildren<QComboBox*>().last();
                    capped=formats->currentData(Qt::UserRole+1).toInt()==192 && formats->findData(320,Qt::UserRole+1)<0;
                    dialog->reject();
                }
            });
            compare.mixer->saveButton->click();
            require(capped,"Hide 320 kbps for a 192 kbps MP3 source");
            auto limited=compare.stemExports(batch).front();
            saveClip(limited.clip,limited.path,{});
            auto encoded=inspect(limited.path);
            require(encoded.rate==44100 && encoded.lossyKbps==192,"Enforce source MP3 limits even when 320 requested");
            compare.load(fixture("low.wav",audio+QStringList{"-ar","22050"}));
            compare.mixer->install(state,false);
            for (QString ext : {"mp3","flac","wav"}) {
                batch.extension=ext;
                auto low=compare.stemExports(batch).front();
                saveClip(low.clip,low.path,{});
                auto lowInfo=inspect(low.path);
                require(lowInfo.rate==22050 && (ext=="mp3" ? lowInfo.lossyKbps==160 : lowInfo.bitDepth==16),
                        "Low-rate stem preserves original sample rate and respects encoder limits");
            }
            separation::Request repeat{studio.media,0.4,1.75,{2}};
            if (specialists) repeat.models[2]=separation::Model::Guard;
            if (!useModel) {
                auto alternate=separation::render({studio.media,0.4,1.75,{2}},studio.engine,studio.stemCache,{},[](int,QString){});
                require(!alternate.reused && alternate.outputs[2].path!=generated.path,"Model changes cannot reuse the wrong bass");
            }
            studio.startGeneration(repeat);
            require(waitUntil([&]{return !studio.jobProgress;}) && studio.status->text().contains("cached"),
                    "Subset of previously generated roles is reused without a worker");
            QTimer::singleShot(35,&studio,[&]{
                if (auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                    dialog->grab().save(folder+"/generated-cache.png");
                    dialog->reject();
                }
            });
            studio.cacheTracks->trigger();
            studio.startGeneration({studio.media,0,3,{2}});
            studio.stemWorker.request_stop();
            require(waitUntil([&]{return !studio.jobProgress;}) && studio.status->text().contains("cancelled") &&
                    state.tracks[2].media.path==generated.path,"Cancelled generation preserves existing mixer");
        }
        {
            Window ab(true);
            ab.setAttribute(Qt::WA_DontShowOnScreen);
            ab.resize(1221,790);
            ab.show();
            auto noise=fixture("timing.wav",{"-f","lavfi","-i","anoisesrc=d=3:r=48000:a=0.2:seed=31","-c:a","pcm_f32le"});
            auto early=fixture("Imported-Bass.flac",{"-i",noise,"-af","atrim=start=0.549,volume=0.5"});
            auto shorter=fixture("Imported-Drums.flac",{"-i",noise,"-t","2.451"});
            auto late=fixture("delayed.flac",{"-i",noise,"-af","adelay=200","-t","3"});
            ab.load(wave);
            ab.fit->click();
            auto m=ab.mixer;
            stems::State original;
            original.active=original.visible=true;
            for (int i : {2,3}) {
                original.tracks[i].media=inspect(noise);
                original.tracks[i].generated=true;
            }
            stems::Track delayed{inspect(late)};
            stems::alignment::analyse(delayed,nullptr,original.tracks[2].media,{});
            require(!delayed.uncertain && delayed.offsetMs==-200,"Detect late audio and advance it");
            stems::Track unrelated{inspect(wave)};
            stems::alignment::analyse(unrelated,nullptr,original.tracks[2].media,{});
            require(unrelated.uncertain && unrelated.offsetMs==0,"Do not apply unreliable alignment");
            auto longSource=fixture("long-reference.flac",{"-f","lavfi","-i","anoisesrc=d=249.754:r=44100:a=0.12:seed=79"});
            auto longTrim=fixture("long-trim.flac",{"-i",longSource,"-af","atrim=start=0.549"});
            stems::Track trimmed{inspect(longTrim)};
            stems::alignment::analyse(trimmed,nullptr,inspect(longSource),{});
            require(!trimmed.uncertain && std::abs(trimmed.offsetMs-549)<0.2,
                    "Consistent alignment across 249.754 s and 249.205 s at 44.1 kHz");
            QFile::remove(longSource);
            QFile::remove(longTrim);
            m->install(original,false);
            require(m->rows[2].origin->text()=="CueSlice" && m->rows[2].origin->isVisible(),
                    "Single source still identifies generated rows");
            QTimer::singleShot(25,&ab,[&]{
                auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                auto fields=dialog->findChildren<QLineEdit*>("stemPath");
                fields[2]->setText(early);
                fields[3]->setText(shorter);
                dialog->grab().save(folder+"/compare-import.png");
                dialog->findChild<QPushButton*>("primary")->click();
            });
            ab.importTracks->trigger();
            int bass=stems::count+2;
            require(m->state.size()==4 && m->state.tracks[2].media.path==noise &&
                m->state.tracks[bass].offsetMs==549 && m->state.tracks[bass+1].offsetMs==0,
                "Import B alongside A and distinguish leading and trailing 549 ms trims");
            require(waitUntil([&]{return !m->rows[bass+1].wave->peaks.empty();}),"Comparison waveforms ready");
            require(m->rows[bass].source->text().contains("Imported") && m->rows[2].source->text().contains("CueSlice"),
                    "Paired rows show generated and imported origins");
            m->rows[2].solo->click();
            m->rows[bass].wave->select(0.3,1.6);
            require(m->rows[2].wave->start==0.3 && m->rows[3].wave->end==1.6 &&
                    ab.line->end==1.6,"Dragging B selects the same range on A and the original");
            ab.loop->setChecked(true);
            ab.grab().save(folder+"/compare.png");
            m->compare(1);
            auto alignedClip=ab.clip(false);
            require(alignedClip.mix->size()==1 && QFileInfo(alignedClip.mix->front().source.path)==QFileInfo(early),
                    "Solo follows Bass across sources");
            std::vector<float> samples;
            audioBlocks(alignedClip,48000,1,{},[&](const float* p,int n){ samples.insert(samples.end(),p,p+n); });
            require(samples.size()==62400 && std::all_of(samples.begin(),samples.begin()+11952,[](float x){return x==0;})
                    && std::abs(samples[11952])>0,"Aligned selection includes only the missing leading silence");
            m->compare(0);
            m->findChild<QCheckBox*>("matchLoudness")->click();
            require(std::abs(ab.clip(false).mix->front().gain-0.5)<0.02 &&
                    ab.prepareExport(Scope::Selection).clip.mix->front().gain==1,"Loudness match only affects listening");
            m->rows[bass].source->click();
            require(m->state.side==stems::customMode && m->state.selected(bass) && m->state.selected(3),"Custom mix keeps other A roles");
            bool allSources=false;
            QTimer::singleShot(30,&ab,[&]{
                auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                auto preview=dialog->findChild<QListWidget*>("stemFilenames");
                dialog->findChild<QComboBox*>("exportRange")->setCurrentIndex(1);
                for (auto button : dialog->findChildren<QPushButton*>()) if (button->text()=="Clear") button->click();
                bool cleared=preview->count()==0;
                for (auto button : dialog->findChildren<QPushButton*>()) if (button->text()=="Select all") button->click();
                allSources=cleared && preview->count()==4 && preview->item(0)->text().contains("CueSlice-clip") &&
                    preview->item(1)->text().contains("Imported-clip");
                dialog->grab().save(folder+"/compare-save.png");
                dialog->reject();
            });
            m->saveButton->click();
            require(allSources,"One shared selection for both sources, including soloed-out instruments");
            stems::SaveOptions combinedSave;
            combinedSave.folder=settings.path();
            combinedSave.extension="flac";
            combinedSave.selection=true;
            for (int i : {2,3,bass,bass+1}) combinedSave.individual[i]=true;
            auto allJobs=ab.stemExports(combinedSave);
            ab.startExport(allJobs,"Saving both sources",ab.stemRecord(combinedSave));
            require(waitUntil([&]{return !ab.exporting;}),"Save A and B together");
            for (const auto& job : allJobs)
                require(std::abs(inspect(job.path).duration-1.3)<0.0001,"Same duration for all exported clips");
            auto beforeThird=m->state;
            require(m->findChild<QPushButton*>("sourceC")->isHidden(),"Hide C for two-source comparisons");
            QTimer::singleShot(30,&ab,[&]{
                auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                auto bank=dialog->findChild<QComboBox*>();
                bank->setCurrentIndex(3);
                dialog->findChildren<QLineEdit*>("stemPath")[2]->setText(late);
                dialog->findChild<QPushButton*>("primary")->click();
            });
            ab.importTracks->trigger();
            int third=bass+stems::count;
            require(m->state.size()==5,"Five tracks after inserting comparison");
            require(m->state.tracks[2].model=="Moises AI","Moises model label on A");
            require(QFileInfo(m->state.tracks[bass].media.path)==QFileInfo(noise) &&
                    QFileInfo(m->state.tracks[third].media.path)==QFileInfo(early),"Retain both earlier sources");
            require(waitUntil([&]{return m->findChild<QPushButton*>("sourceC")->isVisible();}),
                    "Display C for three sources");
            require(m->state.tracks[2].matchGain<0.55 && m->state.tracks[bass].matchGain<0.55 &&
                    m->state.tracks[third].matchGain==1,"Match three versions to the quietest recording");
            m->findChild<QPushButton*>("sourceC")->click();
            require(m->state.side==2 && m->state.mix()->size()==1 &&
                    QFileInfo(m->state.mix()->front().source.path)==QFileInfo(early),"Source C follows solo");
            auto threeSave=combinedSave;
            threeSave.individual[third]=true;
            threeSave.individual[3]=false;
            threeSave.individual[bass+1]=false;
            auto threeJobs=ab.stemExports(threeSave);
            require(threeJobs.size()==3 && threeJobs[0].path!=threeJobs[2].path,
                    "Three separate exports for one instrument");
            auto abcPath=settings.filePath("ABC/Comparison-CueSlice-session.json");
            sessions::save(abcPath,ab.sessionSnapshot(),true,[](QString){});
            CodecInfo abcInfo;
            auto abc=sessions::read(abcPath,abcInfo,[](QString){return QString();},[](QString){});
            require(abc.mixer.side==2 && abc.mixer.size()==5 && abc.mixer.selected(third) &&
                    abc.mixer.tracks[2].model=="Moises AI","Restore source C and all three models");
            m->rows[third].source->click();
            require(m->state.side==stems::customMode && m->state.selected(third) &&
                    m->state.selected(third+1),"Custom selects a third source");
            auto customPath=settings.filePath("CustomABC/Comparison-CueSlice-session.json");
            sessions::save(customPath,ab.sessionSnapshot(),true,[](QString){});
            auto customABC=sessions::read(customPath,abcInfo,[](QString){return QString();},[](QString){});
            require(customABC.mixer.side==stems::customMode && customABC.mixer.selected(third) &&
                    !customABC.mixer.selected(bass),"Restore Custom mix with C selected");
            ab.grab().save(folder+"/compare-abc.png");
            m->compare(0);
            ab.volume=0.f;
            ab.start(true);
            auto abcRun=ab.run;
            require(waitUntil([&]{return ab.position>0.45;}),"Three-way loop plays");
            m->findChild<QPushButton*>("sourceC")->click();
            require(ab.run==abcRun && ab.playing && m->state.side==2,"Switch to C without resetting transport");
            ab.pause();
            m->install(beforeThird,false);
            ab.start(true);
            int transport=ab.run;
            require(waitUntil([&]{return ab.position>0.45;}),"A/B loop plays");
            m->compare(0);
            require(waitUntil([&]{return ab.position>0.8;}) && ab.run==transport && ab.playing,"A/B preserves loop transport");
            ab.pause();
            ab.setRange(0.7,1.05);
            ab.drill.settings={85,95,10,2,false,240};
            ab.drill.countFrame=-1;
            ab.drill.audiblePass=0;
            ab.setDrilling(true);
            ab.start(true);
            require(waitUntil([&]{return ab.drill.audiblePass==1;}),"Comparison drill advances");
            m->compare(1);
            require(waitUntil([&]{return !ab.playing;}) && ab.drill.audiblePass==3,"Switch mid-drill without losing repeats");
            ab.theme->setChecked(false);
            ab.grab().save(folder+"/compare-light.png");
            QTimer::singleShot(30,&ab,[&]{
                auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                auto edits=dialog->findChildren<QDoubleSpinBox*>();
                for (auto edit : edits) if (edit->value()==549) edit->setValue(-10);
                dialog->grab().save(folder+"/compare-timing.png");
                dialog->accept();
            });
            m->adjustTiming();
            require(m->state.tracks[bass].offsetMs==-10 && m->state.tracks[2].offsetMs==0,
                    "Manual delay adjustment applies only to the chosen track");
            auto eight=m->state;
            for (int i : {4,stems::combinedGuitar}) {
                eight.tracks[i]=eight.tracks[3];
                eight.tracks[i+stems::count]=eight.tracks[3+stems::count];
            }
            eight.tracks[2].model="SC Guitar Guard";
            eight.tracks[3].model="HTDemucs 6s";
            eight.tracks[4].model="Mel-Band RoFormer (Kim)";
            eight.tracks[7].model="HTDemucs 6s";
            m->install(eight,false);
            require(waitUntil([&]{ return !m->rows[stems::count+stems::combinedGuitar].wave->peaks.empty(); }),"Eight mixer lanes ready");
            m->rows[2].solo->click();
            for (bool dark : {true,false}) {
                ab.theme->setChecked(dark);
                QCoreApplication::processEvents();
                auto area=m->list->viewport();
                auto model=m->rows[4].model;
                require(model->isVisible() && model->width()>=model->fontMetrics().horizontalAdvance(model->text()) &&
                        !m->rows[bass].model->isVisible(),"Full vocal model label fits and imports keep their own source");
                auto width=m->rows[2].wave->mapTo(area,QPoint()).x();
                area->grab(QRect(0,0,width,area->height())).save(folder+(dark ? "/labels-dark.png" : "/labels-light.png"));
                if (dark) {
                    ab.grab().save(folder+"/mixer-expanded.png");
                    m->showControls->click();
                    require(waitUntil([&]{return m->rows[2].wave->width()==ab.line->width() &&
                            m->rows[2].wave->mapTo(area,QPoint()).x()<width;}) &&
                            m->rows[2].source->isVisible() && m->rows[bass].source->isVisible() &&
                            model->height()>=model->heightForWidth(model->width()),
                            "Compact mixer retains A/B sources and model labels");
                    ab.grab().save(folder+"/mixer-collapsed.png");
                    m->showControls->click();
                }
                require(m->rows[2].source->height()<=22 && m->rows[2].source->text()=="CueSlice" &&
                        m->rows[bass].source->text()=="Imported","Compact source selectors in both themes");
            }
            ab.setRange(0.25,2.8);
            ab.seek(1.3);
            ab.loop->setChecked(true);
            ab.speed->setValue(0.85);
            ab.pitch->setValue(-3);
            ab.cents->setValue(14);
            ab.effects->setChecked(true);
            ab.line->setView(0.8,1.2);
            m->rows[2].source->click();
            m->rows[bass].level->setValue(47);
            m->rows[3].mute->click();
            m->rows[4].solo->click();
            m->showWave->setChecked(false);
            ab.drill.audiblePass=2;
            ab.drill.countFrame=-1;
            ab.setDrilling(true);
            auto expectedMix=m->state.exportSettings();
            auto expectedPractice=ab.currentConfiguration();
            bool readableSessionPreview=false;
            auto chooseSession=[&](QString title){
                QTimer::singleShot(30,&ab,[&,title]{
                    auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                    if (!dialog) return;
                    auto fields=dialog->findChildren<QLineEdit*>();
                    auto details=dialog->findChild<QLabel*>("sessionDetails");
                    auto preview=dialog->findChild<QPlainTextEdit*>();
                    auto save=dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save);
                    const auto parent=QDir::cleanPath(qApp->applicationDirPath()+"/../Sessions/00 - Moises AI Songs/08 - Love To Love");
                    fields[1]->setText(QDir::toNativeSeparators(QDir(parent).exists() ? parent : settings.path()));
                    fields[0]->clear();
                    const int initialY=save->mapTo(dialog,QPoint()).y();
                    const bool invalid=!save->isEnabled();
                    fields[0]->setText("08 - Love To Lovex");
                    QCoreApplication::processEvents();
                    dialog->grab().save(folder+"/save-session-renamed.png");
                    const bool fits=preview->verticalScrollBar()->maximum()==0 && save->isEnabled() &&
                        preview->toPlainText().endsWith("08 - Love To Lovex-CueSlice-session.json");
                    fields[0]->setText(QString(200,'W'));
                    QCoreApplication::processEvents();
                    dialog->grab().save(folder+"/save-session-long.png");
                    result<<"Preview "<<invalid<<" "<<fits<<" "<<details->height()<<" "<<details->sizeHint().height()
                          <<" "<<preview->horizontalScrollBar()->maximum()<<" "<<preview->verticalScrollBar()->maximum()
                          <<" "<<initialY<<" "<<save->mapTo(dialog,QPoint()).y()<<Qt::endl;
                    readableSessionPreview=invalid && fits && details->height()>=details->sizeHint().height() &&
                        preview->horizontalScrollBar()->maximum()==0 && preview->verticalScrollBar()->maximum()>0 &&
                        save->mapTo(dialog,QPoint()).y()==initialY;
                    fields[0]->setText(title);
                    fields[1]->setText(settings.path());
                    dialog->grab().save(folder+"/save-session.png");
                    dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();
                });
            };
            chooseSession("Practice");
            ab.saveSessionAction->trigger();
            require(readableSessionPreview,"Renaming wraps long paths without clipping session details or shifting Save");
            auto saved=ab.sessionPath;
            require(saved.endsWith("Practice (CueSlice Session)/Practice-CueSlice-session.json") && QFileInfo::exists(saved),
                    "First session save creates a dedicated folder with a JSON file");
            auto manifest=config::read(saved);
            auto tracksJson=manifest["mixer"].toObject()["tracks"].toArray();
            require(tracksJson.first().toObject()["model"]=="SC Guitar Guard","Session preserves bass model");
            require(tracksJson.size()==8 && !QJsonDocument(manifest).toJson().contains(settings.path().toUtf8()) &&
                    !QJsonDocument(manifest).toJson().contains("cache/"),"Eight session tracks without cache or machine paths");
            auto before=QFileInfo(saved).absoluteDir().entryList(QDir::Files);
            auto sessionFolder=QFileInfo(saved).absoluteDir();
            auto packagedBass=sessionFolder.filePath("CueSlice-Bass.flac");
            auto bassInfo=inspect(packagedBass);
            require(before.contains("CueSlice-Guitar-Combined.flac") && before.contains("Imported-Bass.flac") &&
                    before.contains("Imported-Guitar-Combined.flac") && bassInfo.bitDepth==16 &&
                    bassInfo.rate==48000 && bassInfo.duration==3 && QFileInfo(packagedBass).size()<QFileInfo(noise).size(),
                    "Session compresses full float WAV to source-limited FLAC with descriptive filenames");
            auto fingerprint=[](const QString& path){return sessions::digest(path,[](QString){});};
            require(fingerprint(sessionFolder.filePath("Imported-Bass.flac"))==fingerprint(early) &&
                    fingerprint(sessionFolder.filePath("source.wav"))==fingerprint(wave),
                    "Original and imported media are byte-identical");
            ab.saveSessionAction->trigger();
            require(before.size()==10 && before==QFileInfo(saved).absoluteDir().entryList(QDir::Files),
                    "Save session reuses unchanged full-length media");
            ab.load(silent);
            require(ab.sessionPath.isEmpty() && QDir(settings.path()).rename("Practice (CueSlice Session)","Relocated"),
                    "Move a saved session independently of its original assets");
            auto moved=settings.filePath("Relocated/Practice-CueSlice-session.json");
            QSettings startup(settings.filePath("restore.ini"),QSettings::IniFormat);
            ab.restorePreferences(&startup);
            ab.restoreSession->setChecked(true);
            ab.load(moved);
            require(ab.sessionPath==moved && ab.currentConfiguration()==expectedPractice && ab.position==1.3 &&
                    ab.line->offset==0.8 && ab.line->visible==1.2 && !ab.playing && ab.drilling &&
                    ab.drill.audiblePass==2,"Restore moved session with selection, playhead, zoom and paused drill");
            require(m->state.exportSettings()==expectedMix && m->state.match && m->state.side==stems::customMode &&
                    m->state.tracks[bass].media.path.startsWith(settings.filePath("Relocated/")) &&
                    m->state.tracks[2].media.duration==3,"Restore custom sources, alignment, levels and full tracks");
            chooseSession("Portable (CueSlice Session)");
            ab.saveSessionAsAction->trigger();
            auto portable=ab.sessionPath;
            require(portable.endsWith("Portable (CueSlice Session)/Portable-CueSlice-session.json") &&
                    fingerprint(QFileInfo(portable).absoluteDir().filePath("CueSlice-Bass.flac"))==
                    fingerprint(settings.filePath("Relocated/CueSlice-Bass.flac")),
                    "Save As avoids duplicate folder suffix and copies existing FLAC without re-encoding");
            ab.load(movie);
            ab.resumeLastSession();
            require(ab.sessionPath==portable && m->state.size()==8,"Opt-in startup reopens the last saved session");
            ab.stopDrill();
            ab.volume=0;
            ab.toggle();
            require(ab.playing && ab.position>=1.3 && waitUntil([&]{ return ab.position>1.4; }),
                    "Resume loop at the restored playhead");
            ab.pause();
            auto missingPath=QFileInfo(moved).absoluteDir().filePath(tracksJson[0].toObject()["file"].toString());
            auto relocatedFile=settings.filePath("relinked.flac");
            require(QFile::rename(missingPath,relocatedFile),"Simulate missing track");
            ab.load(moved);
            require(ab.sessionPath==portable && m->state.size()==8,"Cancel missing file recovery without changing current session");
            CodecInfo checkedInfo;
            auto recovered=sessions::read(moved,checkedInfo,[&](QString){return relocatedFile;},[](QString){});
            require(recovered.mixer.tracks[2].media.path==relocatedFile,"Locate exact missing audio by checksum");
            bool wrongFile=false;
            try { sessions::read(moved,checkedInfo,[&](QString){return shorter;},[](QString){}); }
            catch (const std::exception&) { wrongFile=true; }
            require(wrongFile,"Reject the wrong replacement file");
            auto cancelPath=settings.filePath("Cancelled/Cancelled-CueSlice-session.json");
            try { sessions::save(cancelPath,ab.sessionSnapshot(),true,[](QString){throw sessions::Cancelled{};}); }
            catch (sessions::Cancelled&) {}
            require(!QFileInfo(cancelPath).absoluteDir().exists(),"Cancelled Save As leaves no partial package");
            ab.load(movie);
            auto videoPath=settings.filePath("Video/Video-CueSlice-session.json");
            sessions::save(videoPath,ab.sessionSnapshot(),true,[](QString){});
            ab.load(videoPath);
            require(ab.media.video && ab.media.audio && !m->state.size(),"Session supports MP4 without stems");
            auto oldFolder=settings.filePath("Legacy");
            require(QDir().mkdir(oldFolder),"Prepare previous session layout");
            auto oldOriginal=oldFolder+"/source.flac";
            auto oldStem=oldFolder+"/A-Bass-123456789abc.wav";
            require(QFile::copy(flac,oldOriginal) && QFile::copy(noise,oldStem),"Copy legacy media");
            auto legacy=manifest;
            legacy["recording"]=QJsonObject{{"file","source.flac"},{"sha256",fingerprint(oldOriginal)}};
            legacy["mediaExtension"]="flac";
            auto legacyMix=legacy["mixer"].toObject();
            auto legacyBass=tracksJson[0].toObject();
            legacyBass.remove("generatedFromSha256");
            legacyBass.remove("model");
            legacyBass["file"]=QFileInfo(oldStem).fileName();
            legacyBass["sha256"]=fingerprint(oldStem);
            legacyMix["tracks"]=QJsonArray{legacyBass};
            legacy["mixer"]=legacyMix;
            auto oldPath=oldFolder+"/Legacy-CueSlice-session.json";
            config::writeJson(oldPath,legacy);
            ab.load(oldPath);
            require(m->state.size()==1 && m->state.tracks[2].generated &&
                    m->rows[2].model->text()=="Model not recorded","Open older sessions without guessing model names");
            chooseSession("Repacked");
            ab.saveSessionAsAction->trigger();
            auto repacked=QFileInfo(ab.sessionPath).absoluteDir();
            require(inspect(repacked.filePath("CueSlice-Bass.flac")).bitDepth==24 &&
                    fingerprint(repacked.filePath("source.flac"))==fingerprint(flac) &&
                    fingerprint(oldStem)==fingerprint(noise),"Repack old session in 24-bit FLAC and keep original files intact");
        }
        {
            Window lossless(true);
            lossless.load(flac);
            require(lossless.media.audio && !lossless.media.video && lossless.media.rate==48000 &&
                    lossless.media.channels==2 && waitUntil([&]{return !lossless.line->peaks.empty();}),
                    "FLAC stereo waveform and stream properties");
            require(stems::validate(flac,inspect(wave)).audio,"FLAC stem import");
            auto album=fixture("album.FLAC",{"-i",flac,"-f","lavfi","-i","color=size=32x32:duration=0.04",
                               "-map","0:a","-map","1:v","-c:a","copy","-c:v","png","-disposition:v","attached_pic"});
            auto recording=inspect(album);
            require(recording.audio && !recording.video,"FLAC cover art does not activate video mode");
            lossless.setRange(1.25,1.75);
            int frames=0;
            audioBlocks(lossless.clip(false),48000,2,{},[&](const float*,int n){ frames+=n; });
            auto section=lossless.prepareExport(Scope::Selection);
            auto entire=lossless.prepareExport(Scope::EntireFile);
            require(frames==24000 && section.path.endsWith("-clip.flac") && entire.path.endsWith("-copy.flac") &&
                    lossless.exportFilters(section.path).first()=="FLAC (*.flac)",
                    "FLAC defaults for whole and selection exports");
            for (const auto& job : {section,entire}) {
                saveClip(job.clip,job.path,{});
                CodecInfo details;
                auto saved=inspect(job.path,&details);
                require(details.file.contains({"Container","FLAC"}) && saved.bitDepth==24 &&
                        saved.rate==48000 && saved.channels==2 &&
                        std::abs(saved.duration-(job.clip.end-job.clip.start))<0.00001,
                        "Reopen 24-bit FLAC with exact exported duration");
            }
            lossless.volume=0.f;
            lossless.start(true);
            require(waitUntil([&]{return !lossless.playing;}) && lossless.position==1.75,"Play FLAC selection through WASAPI");
            lossless.load(silent);
            require(!lossless.exportFilters("silent.mp4").contains("FLAC (*.flac)"),"No FLAC for silent video");
            require(lossless.codecInfo.audio.isEmpty() && !lossless.codecInfo.video.isEmpty(),
                    "Video-only file clears previous audio details");
        }
        require(waitUntil([&]{ return !window.line->peaks.empty(); }),"Waveform");
        window.fit->click();
        window.grab().save(folder+"/wave.png");
        require(window.zoomLabel->isVisible() && window.zoomDivider->isVisible() &&
                window.zoomLabel->geometry().right()<window.zoomOut->x() &&
                window.fit->geometry().right()<window.zoomDivider->x(),"Audio zoom label and divider placement");
        const bool previousTheme=window.theme->isChecked();
        window.theme->setFocus(Qt::TabFocusReason);
        for (bool dark : {true,false}) {
            window.theme->setChecked(dark);
            window.grab(QRect(0,0,window.width(),window.fit->mapTo(&window,QPoint(0,window.fit->height())).y()+8))
                .save(folder+(dark ? "/zoom-header-dark.png" : "/zoom-header-light.png"));
        }
        window.theme->setChecked(previousTheme);
        window.theme->clearFocus();
        auto timeline=window.line;
        auto originalSize=window.size();
        window.seek(1.5);
        window.zoomIn->click();
        require(timeline->visible==1.5 && timeline->offset==0.75 && timeline->pan->isVisible(),
                "Zoom button anchors the playhead");
        require(std::abs(timeline->at(timeline->x(1.25))-1.25)<0.002,"Zoomed timeline maps time to pixels");
        timeline->pan->setValue(timeline->pan->maximum());
        require(timeline->offset==1.5 && timeline->at(timeline->width()-18)==3,"Pan reaches file end");
        window.zoomOut->click();
        require(!timeline->zoomed() && timeline->offset==0,"Zoom out restores full waveform");
        QPointF pointer(18+(timeline->width()-36)/4,60);
        double focus=timeline->at(int(pointer.x()));
        QWheelEvent wheel(pointer,pointer,{},QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QApplication::sendEvent(timeline,&wheel);
        require(timeline->zoomed() && std::abs(timeline->at(int(pointer.x()))-focus)<1e-6,
                "Wheel zoom keeps pointer time fixed");
        for (int i=0;i<3;++i) window.zoomIn->click();
        require(waitUntil([&]{ return !timeline->pendingSpan && !timeline->detail.empty(); }),
                "Rapid zoom settles with a complete detail view");
        QCoreApplication::processEvents();
        window.grab().save(folder+"/zoom-16x.png");
        require(window.zoomLevel->text()=="16×" && window.zoomLevel->width()==window.zoomLevel->sizeHint().width(),
                "Zoom label fits its text at 16x");
        auto beforeZoom=timeline->grab().toImage();
        for (int i=0;i<8 && window.zoomIn->isEnabled();++i) window.zoomIn->click();
        require(timeline->pendingSpan && beforeZoom==timeline->grab().toImage(),
                "Keep the rendered waveform intact during deep zoom");
        require(waitUntil([&]{ return !timeline->pendingSpan; }) && timeline->visible==3./71 &&
                timeline->detail.size()>=2028,"Decode the 71x minimum span of a three-second clip");
        require(window.size()==originalSize && timeline->start==1 && timeline->end==2 &&
                window.position==1.5,"Zoom preserves window, selection and playback position");
        window.grab().save(folder+"/zoom.png");
        auto deepZoom=timeline->grab().toImage();
        window.zoomOut->click();
        require(timeline->pendingSpan && deepZoom==timeline->grab().toImage(),
                "Zoom out never stretches the overview over the detailed view");
        window.zoomIn->click();
        require(waitUntil([&]{ return !timeline->pendingSpan; }) && timeline->visible==3./71 &&
                timeline->detail.size()>=2028,
                "Reversing zoom supersedes pending detail");
        window.playing=true;
        window.position=1.53;
        window.repaintTime();
        require(waitUntil([&]{ return !timeline->detail.empty() && timeline->detailEnd>1.7; }),
                "Detailed playback decodes ahead");
        int cachedView=window.viewId;
        window.position=1.59;
        window.repaintTime();
        require(window.viewId==cachedView && timeline->containsTime(1.59),"Playback reuses waveform detail");
        window.zoomOut->click();
        window.position=1.65;
        window.repaintTime();
        require(waitUntil([&]{return !timeline->pendingSpan;}) && timeline->visible==6./71 &&
                !timeline->detail.empty(),"Playback crossing an edge preserves the requested zoom");
        window.playing=false;
        window.seek(1.5);
        window.fit->click();
        require(!timeline->zoomed() && !timeline->pan->isVisible() && timeline->detail.empty() &&
                window.clip(false).start==1 && window.clip(false).end==2,"Fit preserves source selection");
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
        window.speed->setValue(0.75);
        window.pitch->setValue(-2);
        window.cents->setValue(15);
        window.loop->setChecked(true);
        auto plain=window.prepareExport(Scope::EntireFile);
        require(plain.path.endsWith("source-copy.wav") && !plain.clip.changed(),"Unchecked export omits settings");
        window.effects->setChecked(true);
        auto full=window.prepareExport(Scope::EntireFile);
        auto selection=window.prepareExport(Scope::Selection);
        require(full.path.endsWith("source_SP0.75,ST-2,CT+15.wav") && !full.clip.loop &&
                selection.path.endsWith("source-clip_SP0.75,ST-2,CT+15.wav") &&
                selection.clip.start==1 && selection.clip.end==2 && window.loop->isChecked(),
                "Export names and selection independence");
        saveClip(full.clip,full.path,{});
        auto complete=inspect(full.path);
        auto [fullFrames,fullHz]=measure({complete,0,complete.duration});
        require(fullFrames==192000 && std::abs(1200*std::log2(fullHz/(440*std::exp2(-1.85/12))))<0.5,
                "Full WAV export applies speed, semitones and cents");
        window.loop->setChecked(false);
        window.effects->setChecked(false);
        window.speed->setValue(1);
        window.pitch->setValue(0);
        window.cents->setValue(0);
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
        auto combined=c;
        combined.speed=0.8;
        combined.semitones=-3.17;
        saveClip(combined,folder+"/adjusted.wav",{});
        auto adjusted=inspect(folder+"/adjusted.wav");
        auto [adjustedFrames,adjustedHz]=measure({adjusted,0,adjusted.duration});
        double expectedHz=440*std::exp2(combined.semitones/12);
        require(adjustedFrames==60000 && std::abs(1200*std::log2(adjustedHz/expectedHz))<0.5,
                "WAV export retains combined speed and pitch");
        c.media=inspect(mp3);
        saveClip(c,folder+"/cut.mp3",{});
        require(std::abs(inspect(folder+"/cut.mp3").duration-1)<0.1,"MP3 round trip");
        window.load(mp3);
        window.effects->setChecked(true);
        require(window.prepareExport(Scope::EntireFile).path.endsWith("source_SP1.00,ST0,CT0.mp3"),
                "Neutral checked settings appear in MP3 name");
        window.speed->setValue(1.25);
        window.pitch->setValue(3);
        window.cents->setValue(-25);
        auto wholeMp3=window.prepareExport(Scope::EntireFile);
        saveClip(wholeMp3.clip,wholeMp3.path,{});
        require(wholeMp3.path.endsWith("source_SP1.25,ST+3,CT-25.mp3") &&
                std::abs(inspect(wholeMp3.path).duration-2.4)<0.06,"Full MP3 export with signed settings");
        window.zoomIn->click();
        window.load(movie);
        require(window.speed->value()==1 && window.pitch->value()==0 && window.cents->value()==0 &&
                !window.effects->isChecked(),"Changing recordings clears manually adjusted settings");
        window.effects->setChecked(true);
        window.speed->setValue(1.25);
        window.pitch->setValue(3);
        window.cents->setValue(-25);
        auto wholeMovie=window.prepareExport(Scope::EntireFile);
        require(window.exportFilters(wholeMovie.path).contains("FLAC (*.flac)"),"MP4 audio can be saved as FLAC");
        saveClip(wholeMovie.clip,wholeMovie.path,{});
        auto exportedMovie=inspect(wholeMovie.path);
        require(wholeMovie.path.endsWith("media_SP1.25,ST+3,CT-25.mp4") && exportedMovie.video &&
                exportedMovie.audio && std::abs(exportedMovie.duration-2.4)<0.08,"Full MP4 export with audio");
        window.speed->setValue(1);
        window.pitch->setValue(0);
        window.cents->setValue(0);
        window.effects->setChecked(false);
        require(!window.zoomIn->isVisible() && !window.zoomLabel->isVisible() &&
                !window.zoomDivider->isVisible() && !timeline->zoomed(),"Opening video clears audio zoom");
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
        require(!window.drillButton->isEnabled(),"Drill disabled before making selection");
        require(window.output->count()>1 && window.output->currentIndex()==0,"Default and active WASAPI outputs listed");
        window.output->reload("missing-test-id","Test output");
        require(window.output->currentText().contains("unavailable"),"Missing output is identified");
        window.output->setCurrentIndex(0);
        window.start(false);
        require(waitUntil([&]{ return window.position>0.05; }),"Default playback starts");
        int playbackRun=window.run;
        window.speed->setValue(0.75);
        window.pitch->setValue(3);
        window.cents->setValue(-21);
        require(waitUntil([&]{return window.tuning.load()==Tuning{75,279} && window.position>0.4;}) &&
                window.run==playbackRun && window.playing,"Live tuning keeps the playback session open");
        window.speed->setValue(1);
        window.pitch->setValue(0);
        window.cents->setValue(0);
        require(waitUntil([&]{return window.tuning.load()==Tuning{100,0} && window.position>0.62;}) &&
                window.run==playbackRun && window.playing,"Reset live tuning without restarting playback");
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
        for (int bpm : {30,120,137,240}) {
            CountIn clicks{bpm};
            std::vector<float> buffer(2*clicks.frame(4));
            for (int i=0;i<clicks.frame(4);i+=512)
                clicks.render(buffer.data()+2*i,i,std::min(512,clicks.frame(4)-i));
            require(clicks.beatAt(0)<0 && clicks.beatAt(clicks.frame(4))==0 &&
                    std::all_of(buffer.begin(),buffer.begin()+2*CountIn::leadIn,[](float x){return x==0;}),
                    "Silent device lead-in before beat one");
            // Simulate losing the first half second of output on a cold device.
            int attacks=0, lastAttack=-CountIn::rate;
            for (int i=CountIn::rate/2;i<clicks.frame(4);++i) {
                if (std::abs(buffer[2*i])>0.1f && i-lastAttack>CountIn::rate/5) {
                    require(attacks<4 && clicks.beatAt(i)==attacks+1,"Audible attack matches visual beat");
                    lastAttack=i;
                    ++attacks;
                }
            }
            require(attacks==4,"Four distinct clicks survive 500 ms of startup loss");
            if (bpm==120) {
                QFile preview(folder+"/count-in.f32");
                require(preview.open(QIODevice::WriteOnly|QIODevice::Truncate),"Create count-in preview");
                preview.write(reinterpret_cast<const char*>(buffer.data()),buffer.size()*sizeof(float));
            }
            for (int beat=0;beat<4;++beat) {
                int start=clicks.frame(beat);
                require(start==36000+qRound(beat*60.*48000/bpm),"Count-in tick at expected frame");
                float peak=0;
                for (int i=start;i<clicks.frame(beat+1);++i) {
                    float sample=buffer[2*i];
                    peak=std::max(peak,std::abs(sample));
                    if (std::abs(sample)>0.6f || sample!=buffer[2*i+1] || (i-start>=9600 && sample!=0))
                        throw std::runtime_error("Unexpected count-in signal");
                }
                require(beat==0 ? peak>0.5f : (peak>0.4f && peak<0.5f),"Woodblock accent and level");
            }
        }
        window.volume=0.f;
        DrillSettings schedule{60,73,5,2,false,137};
        int pass=0;
        for (int expected : {60,60,65,65,70,70,73,73}) {
            require(schedule.speedAt(pass)==expected,"Repeat each speed and clamp to target");
            bool lastPass=pass==7;
            require(schedule.advance(pass)!=lastPass,"Stop only after final set");
        }
        schedule.keepLooping=true;
        require(schedule.advance(pass) && schedule.speedAt(pass)==73,"Continue at target speed");
        window.theme->setChecked(true);
        window.drillButton->click();
        auto setup=static_cast<DrillDialog*>(window.findChildren<QDialog*>(Qt::FindDirectChildrenOnly).last());
        setup->grab().save(folder+"/speed-drill.png");
        setup->initial->setValue(1.2);
        require(!setup->begin->isEnabled(),"Reject descending speed drill");
        setup->initial->setValue(0.8);
        setup->target->setValue(0.9);
        setup->repeats->setValue(2);
        setup->tempo->setValue(240);
        setup->begin->click();
        require(window.drillProgress->text()=="Get ready" && window.position==0.1,"Ready before first click");
        for (int beat=1;beat<=4;++beat) {
            require(waitUntil([&]{return window.shownPass==-beat;}) && window.position==0.1 &&
                    window.drill.audiblePass==0,"Count-in holds the playhead and rep counter");
            if (beat==2) window.drillBanner->grab().save(folder+"/count-in.png");
        }
        require(waitUntil([&]{return window.shownPass==0;}) &&
                window.drillBanner->isVisible() && window.drillProgress->text()=="0.80×" &&
                window.drillRep->text()=="Rep 1 of 2","Drill opens with current speed and first rep");
        require(waitUntil([&]{return window.shownPass==1;}) && window.drilling &&
                window.speed->value()==1.25 && window.pitch->value()==-2,"Drill keeps normal speed and pitch settings");
        window.toggle();
        require(!window.playing && window.drilling && window.drillState->text()=="Drill paused" &&
                window.drillRep->text()=="Rep 2 of 2","Pause drill with current rep visible");
        int pausedPass=window.drill.audiblePass.load();
        window.toggle();
        require(window.drill.audiblePass==pausedPass && window.playing,"Resume at current repeat");
        require(waitUntil([&]{return window.shownPass==2;}) && window.drillProgress->text()=="0.85×" &&
                window.drillRep->text()=="Rep 1 of 2" && window.drillSteps->value()==2,
                "Raise playback speed after two completed repeats");
        window.grab().save(folder+"/drill-playback.png");
        require(waitUntil([&]{return !window.playing;}) && !window.drilling && window.speed->isEnabled() &&
                window.drill.audiblePass==5 && window.position==0.3,"Complete audio drill at target");
        window.load(silent);
        window.setRange(0.1,0.2);
        window.drill.settings={80,90,10,1,true,240};
        window.configureDrill();
        auto continuous=static_cast<DrillDialog*>(window.findChildren<QDialog*>(Qt::FindDirectChildrenOnly).last());
        continuous->begin->click();
        require(waitUntil([&]{return window.shownPass==1;}) && window.playing,"Silent video reaches target");
        window.drillButton->click();
        require(!window.drilling && !window.playing && window.loop->isEnabled(),"Stop drill restores controls");
        window.setRange(0,0);
        require(!window.drillButton->isEnabled() && !window.drillBanner->isVisible(),"Clear selection disables drill");
        return 0;
    } catch (std::exception& e) {
        result<<"FAIL "<<e.what()<<Qt::endl;
        return 1;
    }
}
