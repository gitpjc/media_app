#pragma once
#include "media.h"
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QScrollBar>
#include <QWheelEvent>
#include <QTimer>
#include <QWidget>
#include <cmath>

inline QString stamp(double seconds) {
    auto ms = qRound64(seconds * 1000);
    return QString("%1:%2:%3.%4").arg(ms / 3600000, 2, 10, QChar('0'))
        .arg(ms / 60000 % 60, 2, 10, QChar('0')).arg(ms / 1000 % 60, 2, 10, QChar('0'))
        .arg(ms % 1000, 3, 10, QChar('0'));
}

inline QString rangeText(double start,double end) {
    auto compact=[](double seconds) {
        auto text=stamp(seconds);
        while (text.startsWith("00:")) text.remove(0,3);
        if (text.startsWith('0') && text[1]!='.') text.remove(0,1);
        return text;
    };
    return compact(start)+" => "+compact(end);
}

class Timeline : public QWidget {
public:
    double duration = 0, start = 0, end = 0, cursor = 0;
    Peaks peaks, detail;
    double offset = 0, visible = 0;
    double pendingLeft = 0, pendingSpan = 0;
    static constexpr double openingZoom=71;
    std::function<void(bool)> prepareZoom;
    double detailStart = 0, detailEnd = 0;
    QScrollBar* pan = new QScrollBar(Qt::Horizontal,this);
    std::function<void()> viewChanged;
    QImage image;
    bool video = false, dark = true;
    bool lane=false, rulerOnly=false, dim=false;
    QColor trackColor;
    Timeline* master=nullptr;
    QTimer boundaryTimer;
    bool editingStart = false;
    std::function<void(double)> seek;
    std::function<void(double, double)> select;
    std::function<void()> open;
    Timeline() {
        setMinimumSize(520, 230);
        setMouseTracking(true);
        setAccessibleName("Media timeline");
        pan->hide();
        pan->setObjectName("wavePan");
        pan->setAccessibleName("Pan waveform");
        connect(pan,&QScrollBar::valueChanged,this,[this](int value){
            if (pan->maximum()) panTo(value*(duration-visible)/pan->maximum());
        });
        boundaryTimer.setSingleShot(true);
        connect(&boundaryTimer,&QTimer::timeout,this,[this]{ update(); });
        edgeTimer.setInterval(30);
        connect(&edgeTimer,&QTimer::timeout,this,[this]{
            if (!dragSource || !zoomed()) { edgeTimer.stop(); return; }
            if (pendingSpan) return;
            const double left=qBound(0.,offset+scrollStep*visible,duration-visible);
            if (left==offset) { edgeTimer.stop(); return; }
            panTo(left);
        });
    }
    void showBoundary(bool first) {
        editingStart=first;
        reveal(first ? start : end);
        boundaryTimer.start(1500);
        update();
    }
    int ruler() const { return video ? height() - 96 : 0; }
    bool zoomed() const { return visible < duration; }
    double minimumSpan() const { return std::min(duration,qBound(0.001,duration/openingZoom,0.05)); }
    bool containsTime(double t) const { return t>=offset && t<=offset+visible+1e-9; }
    void setView(double left,double seconds) {
        applyView(left,seconds);
        if (viewChanged) viewChanged();
    }
    void applyView(double left,double seconds) {
        pendingSpan=0;
        visible = video ? duration : qBound(minimumSpan(),seconds,duration);
        offset = qBound(0.,left,duration-visible);
        QSignalBlocker block(pan);
        pan->setVisible(zoomed());
        if (zoomed()) {
            pan->setRange(0,qRound((duration-visible)*1000));
            pan->setPageStep(qRound(visible*1000));
            pan->setSingleStep(std::max(1,pan->pageStep()/10));
            pan->setValue(qRound(offset*1000));
        }
        if (dragSource && edgeTimer.isActive()) dragSource->extendSelection();
        update();
    }
    void zoom(double factor,double focus) {
        if (!duration || video) return;
        double span=pendingSpan ? pendingSpan : visible;
        double left=pendingSpan ? pendingLeft : offset;
        double seconds=qBound(minimumSpan(),span/factor,duration);
        if (seconds==span) return;
        if (focus<left || focus>left+span) focus=left+span/2;
        left=qBound(0.,focus-(focus-left)*seconds/span,duration-seconds);
        requestView(left,seconds,false);
    }
    void panTo(double left) {
        requestView(qBound(0.,left,duration-visible),visible,true);
    }
    void requestView(double left,double seconds,bool scrolling) {
        // Avoid stretching a single overview peak across multiple pixels.
        if (prepareZoom && seconds<duration && seconds*peaks.size()<duration*(width()-36)) {
            pendingLeft=left;
            pendingSpan=seconds;
            prepareZoom(scrolling);
        } else setView(left,seconds);
    }
    void reveal(double t) {
        if (zoomed() && !containsTime(t)) panTo(t-visible/2);
    }
    int x(double t) const {
        return 18 + qRound((width()-36)*qBound(-1.,(t-offset)/visible,2.));
    }
    double at(int px) const { return offset + visible * qBound(0., (px - 18.) / (width() - 36), 1.); }
    void resizeEvent(QResizeEvent*) override {
        pan->setGeometry(18,height()-20,width()-36,16);
    }
    void wheelEvent(QWheelEvent* e) override {
        if (!duration || video || !e->angleDelta().y() || (lane && !e->modifiers().testFlag(Qt::ControlModifier))) {
            e->ignore(); return;
        }
        auto target=master ? master : this;
        double fraction=qBound(0.,(e->position().x()-18)/(width()-36),1.);
        double focus=target->pendingSpan ? target->pendingLeft+fraction*target->pendingSpan : at(qRound(e->position().x()));
        target->zoom(std::exp2(e->angleDelta().y()/120.),focus);
        e->accept();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        QColor base(dark ? "#101920" : "#ffffff"), ink(dark ? "#eaf2fa" : "#142737");
        QColor grid(dark ? "#263640" : "#e0e9ef"), muted(dark ? "#93aab9" : "#506675");
        QColor accent(dark ? "#51e1bf" : "#007f6d");
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(base);
        p.drawRoundedRect(rect(), 12, 12);
        if (!duration) {
            int cx = width()/2, cy = height()/2;
            p.setPen(QPen(accent, 5, Qt::SolidLine, Qt::RoundCap));
            const int bars[]{5, 13, 24, 10, 32, 18, 8, 23, 11, 5};
            for (int i=0; i<10; ++i)
                p.drawLine(cx-45+i*10, cy-43-bars[i], cx-45+i*10, cy-43+bars[i]);
            p.setPen(ink);
            p.setFont(QFont("Segoe UI", 17, QFont::DemiBold));
            p.drawText(0, cy, width(), 40, Qt::AlignCenter, "Drop a recording here");
            p.setFont(QFont("Segoe UI", 10));
            p.setPen(muted);
            p.drawText(0, cy+42, width(), 26, Qt::AlignCenter, "MP3, WAV, FLAC or MP4    ·    Click to browse");
            return;
        }
        int top = lane ? -23 : ruler();
        if (video && !image.isNull()) {
            QSize size = image.size().scaled(width(), top, Qt::KeepAspectRatio);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(QRect((width()-size.width())/2, (top-size.height())/2, size.width(), size.height()), image);
        }
        p.setFont(QFont("Consolas", 9));
        int bottom=height()-(lane ? 3 : zoomed()?24:9);
        int mid = (top+25+bottom)/2;
        int ticks = std::max(1,width()/115);
        for (int i=0; i<=ticks; ++i) {
            double t = offset+visible*i/ticks;
            p.setPen(grid);
            if (!rulerOnly) p.drawLine(x(t),top+25,x(t),bottom);
            if (lane) continue;
            p.setPen(muted);
            QString label = stamp(t);
            if (duration < 3600) label.remove(0,3);
            p.drawText(qBound(4,x(t)-45,width()-94), top,90,25,Qt::AlignCenter,label);
        }
        if (rulerOnly) return;
        p.setPen(grid);
        p.drawLine(18,mid,width()-18,mid);
        int span = width()-36;
        const auto& bins=detail.empty() ? peaks : detail;
        double sourceSpan=detail.empty() ? duration : detailEnd-detailStart;
        double first=detail.empty() ? offset : std::max(0.,offset-detailStart);
        first=first/sourceSpan*bins.size();
        double step=bins.size()*visible/sourceSpan/span;
        QColor upcoming(dark ? "#7297b3" : "#60819e");
        if (lane) {
            upcoming=dark ? trackColor : trackColor.darker(160);
            if (dim) upcoming.setAlpha(90);
        }
        int playX=x(cursor);
        bool waiting=zoomed() && detail.empty() && step<1;
        for (int i=0; !waiting && !bins.empty() && i<span; ++i) {
            size_t begin=size_t(first+i*step);
            size_t limit=std::min(bins.size(),size_t(std::ceil(first+(i+1)*step)));
            Peak peak;
            for (size_t j=begin; j<limit; ++j) {
                peak.low=std::min(peak.low,bins[j].low);
                peak.high=std::max(peak.high,bins[j].high);
            }
            if (peak.low>peak.high) continue;
            auto y=[&](float value){ return mid-qRound(qBound(-1.f,value,1.f)*(bottom-mid-2)); };
            p.setPen(!lane && i+18 < playX ? accent : upcoming);
            p.drawLine(i+18,y(peak.high),i+18,y(peak.low)+1);
        }
        if (end > start) {
            QColor tint = accent;
            tint.setAlpha(42);
            int left=std::max(18,x(start)), right=std::min(width()-18,x(end));
            if (right>left) p.fillRect(left,top+25,right-left,bottom-top-25,tint);
            for (double edge : {start,end}) {
                if (!containsTime(edge)) continue;
                p.fillRect(x(edge)-1,top+25,2,bottom-top-25,accent);
                if (!lane) p.fillRect(x(edge)-4,top+25,8,13,accent);
            }
        }
        if (containsTime(cursor)) p.fillRect(playX-1,top+21,2,bottom-top-17,QColor("#ff9560"));
        // A millisecond step can be smaller than one pixel on the overview.
        if (boundaryTimer.isActive() && containsTime(editingStart ? start : end)) {
            double edge=editingStart ? start : end;
            QString text=(editingStart ? "Start " : "End ")+stamp(edge);
            int w=p.fontMetrics().horizontalAdvance(text)+16;
            QRect tag(qBound(4,x(edge)-w/2,width()-w-4),top+26,w,22);
            p.fillRect(tag,accent);
            p.setPen(base);
            p.drawText(tag,Qt::AlignCenter,text);
        }
    }
    bool selecting() const { return dragSource && dragSource->dragging; }
    double edgeStep() const { return edgeTimer.isActive() ? scrollStep : 0.; }
    void cancelSelectionDrag() {
        edgeTimer.stop();
        dragSource=nullptr;
    }
private:
    // The master owns scrolling so every lane advances with the same decoded view.
    QPointer<Timeline> dragSource;
    QTimer edgeTimer;
    double scrollStep=0;
    int pressed=0, dragX=0;
    double anchor = 0;
    bool dragging = false;
    Timeline* rulerTimeline() { return master ? master : this; }
    void extendSelection() {
        auto target=rulerTimeline();
        double fraction=qBound(0.,(dragX-18.)/(width()-36),1.);
        double t=target->offset+fraction*target->visible;
        select(std::min(anchor,t),std::max(anchor,t));
    }
    bool event(QEvent* e) override {
        if (e->type()==QEvent::UngrabMouse || e->type()==QEvent::WindowDeactivate || e->type()==QEvent::Hide) {
            auto target=rulerTimeline();
            if (target->dragSource==this) target->cancelSelectionDrag();
        }
        return QWidget::event(e);
    }
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button()!=Qt::LeftButton) return;
        if (!duration) { open(); return; }
        if (e->position().y()<ruler()) return;
        auto target=rulerTimeline();
        target->cancelSelectionDrag();
        target->dragSource=this;
        dragX=pressed=qRound(e->position().x());
        anchor = at(pressed);
        dragging = false;
        if (end>start && std::abs(pressed-x(start))<7) { anchor=end; dragging=true; }
        else if (end>start && std::abs(pressed-x(end))<7) { anchor=start; dragging=true; }
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        if (!duration) { setCursor(Qt::PointingHandCursor); return; }
        int px = qRound(e->position().x());
        bool handle = end>start && (std::abs(px-x(start))<7 || std::abs(px-x(end))<7);
        setCursor(e->position().y()<ruler() ? Qt::ArrowCursor : handle ? Qt::SizeHorCursor : Qt::CrossCursor);
        auto target=rulerTimeline();
        if (target->dragSource!=this) return;
        if (!(e->buttons() & Qt::LeftButton)) { target->cancelSelectionDrag(); return; }
        if (std::abs(px-pressed)>2) dragging=true;
        if (!dragging) return;
        dragX=px;
        extendSelection();
        // Start just inside the waveform, including on a maximised window.
        int edge=px<28 ? px-28 : std::max(0,px-(width()-28));
        if (!edge || !target->zoomed()) { target->edgeTimer.stop(); return; }
        target->scrollStep=qBound(-0.06,edge*0.00075,0.06);
        if (!target->edgeTimer.isActive()) target->edgeTimer.start();
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        auto target=rulerTimeline();
        if (e->button()!=Qt::LeftButton || target->dragSource!=this) return;
        target->cancelSelectionDrag();
        if (!dragging) seek(at(qRound(e->position().x())));
    }
};
