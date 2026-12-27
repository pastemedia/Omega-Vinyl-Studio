#pragma once
#include "lettering.h"
namespace lettering {
struct Dialog:QDialog {
    QPlainTextEdit text;
    QFontComboBox family;
    QCheckBox bold{"Bold"},italic{"Italic"};
    QComboBox mode,alignment;
    QDoubleSpinBox sizeMM,tracking,leading,radius,angle,amount,outline,dx,dy;
    QPushButton edgeColour,shadeColour;
    QLabel status;
    QGraphicsScene scene;
    QGraphicsView view{&scene};
    QDialogButtonBox buttons{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    QTimer timer;
    QColor ink;
    Style value;
    Result result;
    Dialog(Style style,QColor paint,QWidget *parent=nullptr):QDialog(parent),ink(paint),value(style){
        setWindowTitle("Lettering   /   Omega Vinyl Studio");resize(1030,735);
        auto *grid=new QGridLayout(this);grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        text.setPlainText(value.text);text.setPlaceholderText("Enter your lettering");text.setMaximumHeight(110);
        grid->addWidget(&text,0,0);
        view.setBackgroundBrush(Qt::white);view.setRenderHint(QPainter::Antialiasing);
        view.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);view.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        grid->addWidget(&view,1,0);status.setWordWrap(true);grid->addWidget(&status,2,0);
        auto *panel=new QWidget;
        auto *form=new QFormLayout(panel);form->setVerticalSpacing(5);
        auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setWidget(panel);scroll->setMinimumWidth(350);
        grid->addWidget(scroll,0,1,3,1);grid->addWidget(&buttons,3,0,1,2);
        auto title=[&](QString name){
            auto *label=new QLabel(name);label->setStyleSheet("color:white;background:#19334c;padding:6px;font-weight:bold;");
            form->addRow(label);
        };
        title("TYPE");
        family.setFontFilters(QFontComboBox::ScalableFonts);
        family.setMinimumContentsLength(16);family.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        if(!value.family.isEmpty())family.setCurrentFont(QFont(value.family));
        form->addRow(&family);
        auto *mayek=new QPushButton("Use Meetei Mayek font");
        form->addRow(mayek);
        connect(mayek,&QPushButton::clicked,this,[this]{family.setCurrentFont(QFont("Noto Sans Meetei Mayek"));text.setFocus();});
        bold.setChecked(value.bold);italic.setChecked(value.italic);form->addRow(&bold,&italic);
        auto field=[&](QString label,QDoubleSpinBox &box,double v,double min,double max,double step,QString suffix=" mm"){
            box.setRange(min,max);box.setSingleStep(step);box.setValue(v);box.setSuffix(suffix);
            box.setKeyboardTracking(false);form->addRow(label,&box);
            connect(&box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        };
        field("Type size",sizeMM,value.size,1,1000,1);
        field("Tracking",tracking,value.tracking,-25,100,.25);
        field("Line spacing",leading,value.leading,.2,5,.1," x");
        alignment.addItems({"Left","Centre","Right"});alignment.setCurrentIndex(value.alignment);form->addRow("Align",&alignment);
        title("BASELINE AND ENVELOPE");
        mode.addItems({"Straight","Arch up","Arch down","Full circle","Selected path","Wave","Envelope"});
        mode.setCurrentIndex(value.mode);form->addRow("Style",&mode);
        field("Radius",radius,value.radius,1,10000,5);
        field("Start angle",angle,value.angle,-360,360,5," deg");
        field("Distortion",amount,value.amount,-90,150,5," %");
        title("VINYL LAYERS");
        field("Outline width",outline,value.outline,0,30,.25);
        field("Shadow X",dx,value.dx,-100,100,.5);
        field("Shadow Y",dy,value.dy,-100,100,.5);
        form->addRow(&edgeColour,&shadeColour);
        auto swatch=[this](QPushButton *button,QColor *colour,QString label){
            auto update=[=]{
                button->setText(label+" "+colour->name());
                button->setStyleSheet(QString("background:%1;color:%2;padding:6px;").arg(colour->name(),colour->lightness()>140?"black":"white"));
            };
            update();
            connect(button,&QPushButton::clicked,this,[=]{
                auto c=QColorDialog::getColor(*colour,this);if(!c.isValid())return;
                *colour=c;update();schedule();
            });
        };
        swatch(&edgeColour,&value.border,"Outline");swatch(&shadeColour,&value.shadow,"Shadow");
        connect(&buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(&text,&QPlainTextEdit::textChanged,this,[this]{schedule();});
        connect(&family,&QFontComboBox::currentFontChanged,this,[this]{schedule();});
        for(auto *check:{&bold,&italic})connect(check,&QCheckBox::toggled,this,[this]{schedule();});
        for(auto *c:{&mode,&alignment})connect(c,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{schedule();});
        timer.setSingleShot(true);
        connect(&timer,&QTimer::timeout,this,[this]{refresh();});
        refresh();text.setFocus();
    }
    void schedule(){buttons.button(QDialogButtonBox::Ok)->setEnabled(false);timer.start(160);}
    void fit(){if(!scene.items().isEmpty())view.fitInView(scene.itemsBoundingRect(),Qt::KeepAspectRatio);}
    void resizeEvent(QResizeEvent *e) override{QDialog::resizeEvent(e);QTimer::singleShot(0,this,[this]{fit();});}
    void refresh(){
        timer.stop();
        auto &v=value;
        v.family=family.currentFont().family();v.text=text.toPlainText();
        v.mode=mode.currentIndex();v.bold=bold.isChecked();v.italic=italic.isChecked();v.alignment=alignment.currentIndex();
        v.size=sizeMM.value();v.tracking=tracking.value();v.leading=leading.value();
        v.radius=radius.value();v.angle=angle.value();v.amount=amount.value();
        v.outline=outline.value();v.dx=dx.value();v.dy=dy.value();
        radius.setEnabled(v.mode==Arch||v.mode==ReverseArch);
        angle.setEnabled(v.mode>=Arch&&v.mode<=Circle);
        amount.setEnabled(v.mode==Wave||v.mode==Envelope);
        leading.setEnabled(v.mode==Straight||v.mode>=Wave);
        alignment.setEnabled(leading.isEnabled()||v.mode==Follow);
        QFont display=family.currentFont();display.setPixelSize(22);if(text.font()!=display){QSignalBlocker block(text);text.setFont(display);}
        result=lettering::render(v);
        scene.clear();
        if(v.mode==Follow&&!v.guide.isEmpty())scene.addPath(v.guide,QPen(QColor("#83aabc"),0,Qt::DashLine));
        buttons.button(QDialogButtonBox::Ok)->setEnabled(result.error.isEmpty());
        if(!result.error.isEmpty()){status.setText(result.error);fit();return;}
        for(const auto &part:result.object.layers(ink))scene.addPath(part.path,QPen(Qt::NoPen),QBrush(part.colour));
        auto box=result.object.footprint().boundingRect();
        QString note=QString("%1 x %2 mm   /   %3   /   %4 vinyl layers").arg(box.width(),0,'f',2)
            .arg(box.height(),0,'f',2).arg(v.family).arg(result.object.layers(ink).size());
        if(v.mode==Follow)note+=". Guide copied into lettering. Source guide stays hidden.";
        status.setText(note);fit();
    }
};
} // namespace lettering
