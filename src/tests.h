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
            require(!editor.saveConfig->isEnabled(),"Configuration save requires an open recording");
            const auto fileMenu=editor.menuBar()->actions().first()->menu()->actions();
            require(fileMenu.indexOf(editor.saveConfig)==fileMenu.indexOf(editor.selectionExport)+1,
                    "Save configuration follows Save selection");
            for (const auto& original : {wave,mp3,movie}) {
                auto ext=QFileInfo(original).suffix();
                auto base=settings.filePath("Lesson 2.練習 "+ext);
                auto recording=base+"."+ext;
                auto path=base+"-CueSplice.json";
                require(QFile::copy(original,recording),"Create isolated configuration fixture");
                editor.load(recording);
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
        for (auto key : {"Space","Home","End","S","E","Ctrl+O","Ctrl+S","Ctrl+Shift+S","F1","Esc"})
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
        QCoreApplication::processEvents();
        window.grab().save(folder+"/zoom-16x.png");
        require(window.zoomLevel->text()=="16×" && window.zoomLevel->width()==window.zoomLevel->sizeHint().width(),
                "Zoom label fits its text at 16x");
        for (int i=0;i<8 && window.zoomIn->isEnabled();++i) window.zoomIn->click();
        require(waitUntil([&]{ return timeline->detail.size()==2400; }),"Decode 50 ms of waveform detail");
        require(window.size()==originalSize && timeline->start==1 && timeline->end==2 &&
                window.position==1.5,"Zoom preserves window, selection and playback position");
        window.grab().save(folder+"/zoom.png");
        window.playing=true;
        window.position=1.53;
        window.repaintTime();
        require(waitUntil([&]{ return !timeline->detail.empty() && timeline->detailEnd>1.7; }),
                "Detailed playback decodes ahead");
        int cachedView=window.viewId;
        window.position=1.59;
        window.repaintTime();
        require(window.viewId==cachedView && timeline->containsTime(1.59),"Playback reuses waveform detail");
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
