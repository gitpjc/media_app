#pragma once
#include <QtWidgets>
#include "rounded.h"

// The card's labels, rather than the empty button caption, determine its height.
class ReleaseCard : public Rounded<QPushButton> {
public:
    ReleaseCard() {
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    }
    QSize minimumSizeHint() const override { return layout()->minimumSize(); }
    QSize sizeHint() const override { return layout()->sizeHint(); }
protected:
    void resizeEvent(QResizeEvent* event) override {
        QPushButton::resizeEvent(event);
        setMinimumHeight(layout()->heightForWidth(width()));
    }
};

inline QString localReleaseTime(const QString& timestamp) {
    return QDateTime::fromString(timestamp, Qt::ISODate).toLocalTime().toString("yyyy-MM-dd HH:mm");
}

inline void showVersionHistory(QWidget* parent) {
    QFile file(":/assets/version_history.json");
    QJsonArray releases;
    if (file.open(QIODevice::ReadOnly))
        releases = QJsonDocument::fromJson(file.readAll()).array();
    if (releases.isEmpty()) {
        QMessageBox::warning(parent,"Version History","No release information is available.");
        return;
    }

    auto history = new QDialog(parent);
    history->setAttribute(Qt::WA_DeleteOnClose);
    history->setWindowTitle("Version History");
    history->resize(570,600);
    history->setMinimumSize(370,280);
    auto layout = new QVBoxLayout(history);
    layout->setContentsMargins(16,16,16,14);
    layout->setSpacing(12);
    auto title = new QLabel("Version History");
    title->setObjectName("historyTitle");
    layout->addWidget(title);
    auto scroll = new QScrollArea;
    scroll->verticalScrollBar()->setObjectName("historyScroll");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    auto content = new QWidget;
    auto list = new QVBoxLayout(content);
    list->setContentsMargins(0,1,6,1);
    list->setSpacing(8);
    list->setAlignment(Qt::AlignTop);
    for (const auto& entry : releases) {
        const auto release = entry.toObject();
        const auto version = "Version " + release["version"].toString();
        const auto date = localReleaseTime(release["changedAt"].toString());
        const auto summary = release["summary"].toString();
        auto card = new ReleaseCard;
        card->setObjectName("releaseCard");
        card->setCursor(Qt::PointingHandCursor);
        card->setAccessibleName(version + ", " + date + ". " + summary);
        auto grid = new QGridLayout(card);
        grid->setContentsMargins(14,10,14,10);
        grid->setVerticalSpacing(5);
        grid->setColumnStretch(0,1);
        auto heading = new QLabel(version + "  –  " + date);
        heading->setObjectName("releaseHeading");
        auto description = new QLabel(summary);
        description->setWordWrap(true);
        auto arrow = new QLabel("›");
        arrow->setObjectName("releaseArrow");
        for (auto label : {heading,description,arrow}) {
            label->setTextFormat(Qt::PlainText);
            label->setAttribute(Qt::WA_TransparentForMouseEvents);
        }
        grid->addWidget(heading,0,0);
        grid->addWidget(description,1,0);
        grid->addWidget(arrow,0,1,2,1);
        list->addWidget(card);
        QObject::connect(card,&QPushButton::clicked,history,[history,version,release]{
            auto detail = new QDialog(history);
            detail->setAttribute(Qt::WA_DeleteOnClose);
            detail->setWindowTitle(version);
            auto body = new QVBoxLayout(detail);
            body->setContentsMargins(22,18,22,18);
            body->setSpacing(16);
            auto heading = new QLabel(version);
            heading->setObjectName("historyTitle");
            body->addWidget(heading);
            auto text = new QLabel(release["details"].toString());
            text->setTextFormat(Qt::PlainText);
            text->setWordWrap(true);
            text->setTextInteractionFlags(Qt::TextSelectableByMouse);
            text->setMinimumWidth(340);
            body->addWidget(text);
            auto close = new QDialogButtonBox(QDialogButtonBox::Close);
            QObject::connect(close,&QDialogButtonBox::rejected,detail,&QDialog::reject);
            body->addWidget(close);
            detail->open();
        });
    }
    scroll->setWidget(content);
    layout->addWidget(scroll);
    history->open();
}
