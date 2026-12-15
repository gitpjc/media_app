#pragma once
#include "media.h"
#include "rounded.h"

inline QString speedText(int percent) {
    return QString::number(percent/100.,'f',2)+"×";
}

class DrillDialog : public QDialog {
public:
    QDoubleSpinBox *initial, *target, *step;
    QSpinBox *repeats, *tempo;
    QComboBox* finish;
    QPushButton* begin;
    QLabel* preview;
    bool startRequested=false;

    DrillSettings settings() const {
        return {qRound(initial->value()*100),qRound(target->value()*100),
                qRound(step->value()*100),repeats->value(),finish->currentIndex()==1,tempo->value()};
    }
    DrillDialog(QWidget* parent,const DrillSettings& saved) : QDialog(parent) {
        setWindowTitle("Speed drill");
        setAttribute(Qt::WA_DeleteOnClose);
        auto body=new QVBoxLayout(this);
        body->setContentsMargins(22,20,22,20);
        body->setSpacing(14);
        auto title=new QLabel("Speed drill");
        title->setObjectName("historyTitle");
        body->addWidget(title);
        body->addWidget(new QLabel("Repeat the selection and gradually increase its speed."));
        auto form=new QFormLayout;
        form->setHorizontalSpacing(24);
        form->setVerticalSpacing(8);
        auto field=[&](QString label,int value,int low,int high,double increment) {
            auto box=new QDoubleSpinBox;
            box->setRange(low/100.,high/100.);
            box->setSingleStep(increment);
            box->setValue(value/100.);
            box->setSuffix(" ×");
            box->setAccessibleName(label);
            box->setButtonSymbols(QAbstractSpinBox::PlusMinus);
            form->addRow(label,box);
            return box;
        };
        initial=field("Starting speed",saved.initial,50,199,0.05);
        target=field("Target speed",saved.target,51,200,0.05);
        step=field("Speed increase",saved.step,1,150,0.01);
        repeats=new QSpinBox;
        repeats->setRange(1,999);
        repeats->setValue(saved.repeats);
        repeats->setButtonSymbols(QAbstractSpinBox::PlusMinus);
        form->addRow("Repeats per speed",repeats);
        tempo=new QSpinBox;
        tempo->setRange(30,240);
        tempo->setValue(saved.bpm);
        tempo->setSuffix(" BPM");
        tempo->setButtonSymbols(QAbstractSpinBox::PlusMinus);
        tempo->setToolTip("Set the actual click tempo for the four beats before the first rep.");
        form->addRow("4-beat count-in",tempo);
        finish=new Rounded<QComboBox>;
        finish->setView(new QListView);
        finish->addItems({"Stop after final set","Keep looping at target"});
        finish->setCurrentIndex(saved.keepLooping ? 1 : 0);
        form->addRow("At target speed",finish);
        body->addLayout(form);
        preview=new QLabel;
        preview->setObjectName("shortcutHeading");
        body->addWidget(preview);
        auto buttons=new QHBoxLayout;
        auto cancel=new Rounded<QPushButton>("Cancel");
        auto save=new Rounded<QPushButton>("Save settings");
        begin=new Rounded<QPushButton>("Start drill");
        begin->setObjectName("primary");
        buttons->addWidget(cancel);
        buttons->addStretch();
        buttons->addWidget(save);
        buttons->addWidget(begin);
        body->addLayout(buttons);
        connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
        connect(save,&QPushButton::clicked,this,&QDialog::accept);
        connect(begin,&QPushButton::clicked,this,[this]{ startRequested=true; accept(); });
        auto refresh=[this,save]{
            auto s=settings();
            bool valid=s.target>s.initial;
            save->setEnabled(valid);
            begin->setEnabled(valid);
            if (!valid) {
                preview->setText("Target speed must exceed starting speed.");
                return;
            }
            int levels=1+s.targetPass()/s.repeats;
            preview->setText(QString("%1 → %2   ·   %3 speeds   ·   %4")
                .arg(speedText(s.initial),speedText(s.target)).arg(levels)
                .arg(s.keepLooping ? "Continuous" : QString("%1 passes").arg(levels*s.repeats)));
        };
        for (auto box : {initial,target,step}) connect(box,&QDoubleSpinBox::valueChanged,this,refresh);
        connect(repeats,&QSpinBox::valueChanged,this,refresh);
        connect(finish,&QComboBox::currentIndexChanged,this,refresh);
        refresh();
    }
};
