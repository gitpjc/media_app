#pragma once
#include "media.h"
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QWidget>
#include <cmath>

inline QString stamp(double seconds) {
    auto ms = qRound64(seconds * 1000);
    return QString("%1:%2:%3.%4").arg(ms / 3600000, 2, 10, QChar('0'))
        .arg(ms / 60000 % 60, 2, 10, QChar('0')).arg(ms / 1000 % 60, 2, 10, QChar('0'))
        .arg(ms % 1000, 3, 10, QChar('0'));
}

class Timeline : public QWidget {
public:
    double duration = 0, start = 0, end = 0, cursor = 0;
    Peaks peaks;
    QImage image;
    bool video = false, dark = true;
    QTimer boundaryTimer;
    bool editingStart = false;
    std::function<void(double)> seek;
    std::function<void(double, double)> select;
    std::function<void()> open;
    Timeline() {
        setMinimumSize(520, 230);
        setMouseTracking(true);
        setAccessibleName("Media timeline");
        boundaryTimer.setSingleShot(true);
        connect(&boundaryTimer,&QTimer::timeout,this,[this]{ update(); });
    }
    void showBoundary(bool first) {
        editingStart=first;
        boundaryTimer.start(1500);
        update();
    }
    int ruler() const { return video ? height() - 96 : 0; }
    int x(double t) const { return 18 + qRound((width() - 36) * t / duration); }
    double at(int px) const { return duration * qBound(0., (px - 18.) / (width() - 36), 1.); }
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
            p.drawText(0, cy+42, width(), 26, Qt::AlignCenter, "MP3, WAV or MP4    ·    Click to browse");
            return;
        }
        int top = ruler();
        if (video && !image.isNull()) {
            QSize size = image.size().scaled(width(), top, Qt::KeepAspectRatio);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(QRect((width()-size.width())/2, (top-size.height())/2, size.width(), size.height()), image);
        }
        p.setFont(QFont("Consolas", 9));
        int mid = (top+30+height())/2;
        int ticks = width()/115;
        for (int i=0; i<=ticks; ++i) {
            double t = duration*i/ticks;
            p.setPen(grid);
            p.drawLine(x(t), top+25, x(t), height()-9);
            p.setPen(muted);
            QString label = stamp(t);
            if (duration < 3600) label.remove(0,3);
            p.drawText(qBound(4,x(t)-45,width()-94), top,90,25,Qt::AlignCenter,label);
        }
        p.setPen(grid);
        p.drawLine(18,mid,width()-18,mid);
        int span = width()-36;
        for (int i=0; !peaks.empty() && i<span; ++i) {
            float peak = 0;
            for (size_t j=i*peaks.size()/span; j<(i+1)*peaks.size()/span; ++j)
                peak = std::max(peak, peaks[j]);
            int h = std::max(1,qRound(std::min(1.f,peak)*(height()-mid-10)));
            p.setPen(i+18 < x(cursor) ? accent : QColor(dark ? "#7297b3" : "#60819e"));
            p.drawLine(i+18,mid-h,i+18,mid+h);
        }
        if (end > start) {
            QColor tint = accent;
            tint.setAlpha(42);
            p.fillRect(x(start),top+25,x(end)-x(start),height()-top-34,tint);
            for (double edge : {start,end}) {
                p.fillRect(x(edge)-1,top+25,2,height()-top-34,accent);
                p.fillRect(x(edge)-4,top+25,8,13,accent);
            }
        }
        p.fillRect(x(cursor)-1,top+21,2,height()-top-26,QColor("#ff9560"));
        // A millisecond step can be smaller than one pixel on the overview.
        if (boundaryTimer.isActive()) {
            double edge=editingStart ? start : end;
            QString text=(editingStart ? "Start " : "End ")+stamp(edge);
            int w=p.fontMetrics().horizontalAdvance(text)+16;
            QRect tag(qBound(4,x(edge)-w/2,width()-w-4),top+26,w,22);
            p.fillRect(tag,accent);
            p.setPen(base);
            p.drawText(tag,Qt::AlignCenter,text);
        }
    }
private:
    int pressed = 0;
    double anchor = 0;
    bool dragging = false;
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button()!=Qt::LeftButton) return;
        if (!duration) { open(); return; }
        if (e->position().y()<ruler()) return;
        pressed = qRound(e->position().x());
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
        if (!pressed || !(e->buttons() & Qt::LeftButton)) return;
        if (std::abs(px-pressed)>2) dragging=true;
        if (dragging) select(std::min(anchor,at(px)),std::max(anchor,at(px)));
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (pressed && !dragging) seek(at(qRound(e->position().x())));
        pressed=0;
    }
};
