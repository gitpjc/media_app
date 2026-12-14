#pragma once
#include <QtWidgets>

// Fill the band between two concentric curves. A two-pixel band leaves a
// solid centre even when the inner and outer edges fall between pixels.
inline void drawOutline(QPainter& p,QRectF rect,QColor color,double radius) {
    const auto transform=p.deviceTransform();
    auto bounds=transform.mapRect(rect).toRect();
    double scale=transform.m11();
    double inset=qRound(2*scale)/scale;
    rect=transform.inverted().mapRect(QRectF(bounds));
    QPainterPath band;
    band.setFillRule(Qt::OddEvenFill);
    band.addRoundedRect(rect,radius,radius);
    band.addRoundedRect(rect.adjusted(inset,inset,-inset,-inset),radius-inset,radius-inset);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillPath(band,color);
}

template<class Base>
class Rounded : public Base {
public:
    using Base::Base;
protected:
    void paintEvent(QPaintEvent* event) override {
        Base::paintEvent(event);
        bool interactive=!std::is_same_v<Base,QLabel>;
        bool hot=interactive && this->isEnabled() && (this->underMouse() || this->hasFocus());
        auto id=this->objectName();
        if constexpr (std::is_same_v<Base,QToolButton>) {
            if (!hot) return;
        }
        if constexpr (std::is_same_v<Base,QPushButton>) {
            if (this->isEnabled() && (id=="primary" || this->isChecked())) return;
        }
        QPainter p(this);
        auto colors=this->palette();
        auto border=hot || id=="clearRecent" ? colors.highlight() : colors.alternateBase();
        int radius=id=="shortcutKey" ? 4 : 9;
        drawOutline(p,this->rect(),border.color(),radius);
    }
};
