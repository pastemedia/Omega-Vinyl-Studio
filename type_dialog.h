#pragma once
#include "desktop.h"
#include "type_library.h"
namespace lettering {
struct Dialog:QDialog {
    // The parent must outlive its child widgets during member destruction.
    QWidget pathControls;
    QPlainTextEdit text;
    QFontComboBox family;
    QCheckBox bold{"Bold"},italic{"Italic"};
    QComboBox mode,alignment,direction,presets;
    QCheckBox kerning{"Font kerning"},reverse{"Reverse guide"};
    QDoubleSpinBox wordGap,stretch,baseline,adjustment;
    QLineEdit pair;
    QSlider position{Qt::Horizontal};
    QLabel positionLabel;
    QString settingsPath;
    std::function<void()> updateEdge,updateShade;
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
    #include "glyph_controls.inc"
    Dialog(Style style,QColor paint,QWidget *parent=nullptr,QString path={}):QDialog(parent),ink(paint),value(style){
        settingsPath=path.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/typography.ini":path;
        setWindowTitle("Text Studio   /   Omega Vinyl Studio");desktop::fitScreen(this,1100,730);
        setStyleSheet(R"(
            QDialog {background:#eef3f8;}
            QLabel,QCheckBox {color:#213a52;}
            QPlainTextEdit,QGraphicsView,QScrollArea {border:1px solid #c6d3df;}
            QPushButton {border:1px solid #b8cad8;background:#fff;padding:5px 7px;color:#163952;border-radius:3px;}
            QPushButton:hover {background:#d9f2ef;}
            QPushButton:disabled {color:#929faa;}
            QPushButton#primaryType {background:#08776f;color:white;font-weight:bold;}
            QPushButton#primaryType:disabled {background:#9cb6c1;}
        )");
        buttons.button(QDialogButtonBox::Ok)->setObjectName("primaryType");
        auto *grid=new QGridLayout(this);grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        text.setPlainText(value.text);text.setPlaceholderText("Enter your lettering");text.setMaximumHeight(74);
        grid->addWidget(&text,0,0);
        view.setBackgroundBrush(Qt::white);view.setRenderHint(QPainter::Antialiasing);
        view.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);view.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        grid->addWidget(&view,1,0);status.setWordWrap(true);grid->addWidget(&status,3,0);
        auto *controls=new QHBoxLayout(&pathControls);controls->setContentsMargins(0,0,0,0);
        position.setRange(-1,100);position.setValue(qRound(value.position));
        positionLabel.setMinimumWidth(120);
        controls->addWidget(&positionLabel);controls->addWidget(&position,1);
        reverse.setChecked(value.reverse);controls->addWidget(&reverse);
        auto *reset=new QPushButton("Use alignment");controls->addWidget(reset);
        connect(reset,&QPushButton::clicked,this,[this]{position.setValue(-1);});
        connect(&position,&QSlider::valueChanged,this,[this]{schedule();timer.start(45);});
        grid->addWidget(&pathControls,2,0);
        view.viewport()->installEventFilter(this);
        auto *panel=new QWidget;
        auto *form=new QFormLayout(panel);form->setVerticalSpacing(5);
        auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setWidget(panel);scroll->setMinimumWidth(370);scroll->setSizeAdjustPolicy(QAbstractScrollArea::AdjustIgnored);
        grid->addWidget(scroll,0,1,7,1);grid->addWidget(&buttons,7,0,1,2);buildStrip(grid);
        auto title=[&](QString name){
            auto *label=new QLabel(name);label->setStyleSheet("color:white;background:#19334c;padding:6px;font-weight:bold;");
            form->addRow(label);
        };
        auto *saved=new QHBoxLayout;
        presets.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        presets.setMinimumContentsLength(12);saved->addWidget(&presets,1);
        auto *apply=new QPushButton("Apply"),*store=new QPushButton("Save..."),*remove=new QPushButton("Delete");
        saved->addWidget(apply);saved->addWidget(store);saved->addWidget(remove);form->addRow(saved);
        presets.setMinimumContentsLength(9);reloadPresets();
        connect(apply,&QPushButton::clicked,this,[this]{applyPreset();});
        connect(store,&QPushButton::clicked,this,[this]{savePreset();});
        connect(remove,&QPushButton::clicked,this,[this]{
            if(presets.currentIndex()<=0)return;
            if(QMessageBox::question(this,"Delete preset","Delete "+presets.currentText()+"?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            QSettings settings(settingsPath,QSettings::IniFormat);
            settings.remove("styles/"+presets.currentText());settings.sync();reloadPresets();
        });
        title("TYPE");
        family.setFontFilters(QFontComboBox::ScalableFonts);
        family.setMinimumContentsLength(16);family.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        if(!value.family.isEmpty())family.setCurrentFont(QFont(value.family));
        form->addRow(&family);
        auto *mayek=new QPushButton("Use Meetei Mayek font");
        auto *browse=new QPushButton("Browse fonts...");
        form->addRow(browse,mayek);
        connect(browse,&QPushButton::clicked,this,[this]{
            Browser dialog(settingsPath,family.currentFont().family(),text.toPlainText(),this);
            if(dialog.exec()==QDialog::Accepted&&!dialog.selected().isEmpty())family.setCurrentFont(QFont(dialog.selected()));
        });
        connect(mayek,&QPushButton::clicked,this,[this]{family.setCurrentFont(QFont("Noto Sans Meetei Mayek"));text.setFocus();});
        bold.setChecked(value.bold);italic.setChecked(value.italic);form->addRow(&bold,&italic);
        auto field=[&](QString label,QDoubleSpinBox &box,double v,double min,double max,double step,QString suffix=" mm"){
            box.setRange(min,max);box.setSingleStep(step);box.setValue(v);box.setSuffix(suffix);
            box.setKeyboardTracking(false);form->addRow(label,&box);
            connect(&box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        };
        field("Type size",sizeMM,value.size,1,1000,1);
        field("Tracking",tracking,value.tracking,-25,100,.25);
        field("Word spacing",wordGap,value.wordGap,-25,100,.25);
        field("Width",stretch,value.stretch,25,400,5," %");
        kerning.setChecked(value.kerning);form->addRow(&kerning);
        pair.setMaxLength(2);pair.setText(value.pair);pair.setPlaceholderText("e.g. AV");
        form->addRow("Letter pair",&pair);
        connect(&pair,&QLineEdit::textChanged,this,[this]{schedule();});
        field("Pair adjustment",adjustment,value.adjustment,-25,25,.1);
        direction.addItems({"Automatic","Left to right","Right to left"});
        direction.setCurrentIndex(value.direction);form->addRow("Direction",&direction);
        field("Line spacing",leading,value.leading,.2,5,.1," x");
        alignment.addItems({"Left","Centre","Right"});alignment.setCurrentIndex(value.alignment);form->addRow("Align",&alignment);
        title("BASELINE AND ENVELOPE");
        mode.addItems({"Straight","Arch up","Arch down","Full circle","Selected path","Wave","Envelope","Vertical stack","Taper"});
        mode.setCurrentIndex(value.mode);form->addRow("Style",&mode);
        field("Radius",radius,value.radius,1,10000,5);
        field("Start angle",angle,value.angle,-360,360,5," deg");
        field("Path offset",baseline,value.baseline,-500,500,.5);
        field("Distortion",amount,value.amount,-90,150,5," %");
        title("VINYL LAYERS");
        field("Outline width",outline,value.outline,0,30,.25);
        field("Outer outline",outer,value.outer,0,30,.25);
        field("Shadow X",dx,value.dx,-100,100,.5);
        field("Shadow Y",dy,value.dy,-100,100,.5);
        form->addRow(&edgeColour,&rimColour);form->addRow(&shadeColour);
        auto swatch=[this](QPushButton *button,QColor *colour,QString label){
            auto update=[=]{
                button->setText(label+" "+colour->name());
                button->setStyleSheet(QString("background:%1;color:%2;padding:6px;").arg(colour->name(),colour->lightness()>140?"black":"white"));
            };
            update();
            if(button==&edgeColour)updateEdge=update;else if(button==&rimColour)updateRim=update;else updateShade=update;
            connect(button,&QPushButton::clicked,this,[=]{
                auto c=QColorDialog::getColor(*colour,this);if(!c.isValid())return;
                *colour=c;update();schedule();
            });
        };
        swatch(&rimColour,&value.rim,"Outer");
        swatch(&edgeColour,&value.border,"Outline");swatch(&shadeColour,&value.shadow,"Shadow");
        connect(&buttons,&QDialogButtonBox::accepted,this,[this]{
            refresh();if(!result.error.isEmpty())return;
            QSettings prefs(settingsPath,QSettings::IniFormat);rememberFont(prefs,value.family);accept();
        });
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(&text,&QPlainTextEdit::textChanged,this,[this]{schedule();});
        connect(&family,&QFontComboBox::currentFontChanged,this,[this]{schedule();});
        for(auto *check:{&bold,&italic,&kerning,&reverse})connect(check,&QCheckBox::toggled,this,[this]{schedule();});
        for(auto *c:{&mode,&alignment,&direction})connect(c,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{schedule();});
        timer.setSingleShot(true);
        connect(&timer,&QTimer::timeout,this,[this]{refresh();});
        scroll->setMinimumWidth(qMax(370,panel->minimumSizeHint().width()+scroll->verticalScrollBar()->sizeHint().width()+6));
        status.setTextFormat(Qt::PlainText);
        refresh();text.setFocus();
    }
    ~Dialog() override{view.viewport()->removeEventFilter(this);}
    #include "type_controls.inc"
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
        v.pair=pair.text();v.adjustment=adjustment.value();
        pair.setEnabled(v.mode!=Vertical);adjustment.setEnabled(v.mode!=Vertical);
        v.direction=direction.currentIndex();v.kerning=kerning.isChecked();v.wordGap=wordGap.value();
        v.stretch=stretch.value();v.baseline=baseline.value();v.position=position.value();v.reverse=reverse.isChecked();
        positionLabel.setText(v.position<0?"Use alignment":QString("Position   %1%").arg(v.position));
        pathControls.setVisible(v.mode==Follow);baseline.setEnabled(v.mode==Follow);
        direction.setEnabled(v.mode!=Vertical);kerning.setEnabled(v.mode!=Vertical);
        v.weld=weld.isChecked();v.outer=outer.value();
        v.outline=outline.value();v.dx=dx.value();v.dy=dy.value();
        radius.setEnabled(v.mode==Arch||v.mode==ReverseArch);
        angle.setEnabled(v.mode>=Arch&&v.mode<=Circle);
        amount.setEnabled(v.mode==Wave||v.mode==Envelope||v.mode==Taper);
        leading.setEnabled(v.mode==Straight||v.mode>=Wave);
        alignment.setEnabled((leading.isEnabled()&&v.mode!=Vertical)||(v.mode==Follow&&v.position<0));
        QFont display=family.currentFont();display.setPixelSize(22);if(text.font()!=display){QSignalBlocker block(text);text.setFont(display);}
        result=lettering::render(v);
        if(result.error.isEmpty()){
            auto end=v.edits.lowerBound(result.glyphs.size());
            while(end!=v.edits.end())end=v.edits.erase(end);
            result.object.style.edits=v.edits;
        }
        refreshStrip();
        scene.clear();
        if(v.mode==Follow&&!v.guide.isEmpty())scene.addPath(v.guide,QPen(QColor("#83aabc"),0,Qt::DashLine));
        buttons.button(QDialogButtonBox::Ok)->setEnabled(result.error.isEmpty());
        if(!result.error.isEmpty()){status.setText(result.error);fit();return;}
        for(const auto &part:result.object.layers(ink)){
            if(wire.isChecked())scene.addPath(part.path,QPen(part.colour.lightness()>215?QColor("#687e90"):part.colour,0));
            else scene.addPath(part.path,QPen(Qt::NoPen),QBrush(part.colour));
        }
        auto box=result.object.footprint().boundingRect();
        QString note=QString("%1 x %2 mm   /   %3   /   Layers %4").arg(box.width(),0,'f',2)
            .arg(box.height(),0,'f',2).arg(v.family).arg(result.object.layers(ink).size());
        if(v.mode==Follow){
            auto path=v.reverse?v.guide.toReversed():v.guide;
            auto pt=path.pointAtPercent(path.percentAtLength(qBound(0.,result.guideStart,path.length())));
            auto *dot=scene.addEllipse(-5,-5,10,10,QPen(Qt::white,0),QBrush(QColor("#da6334")));
            dot->setFlag(QGraphicsItem::ItemIgnoresTransformations);dot->setPos(pt);
            note+=". Drag along the guide to position the start.";
        }
        if(v.mode==Vertical)note+=". Upright clusters, best for independent characters.";
        if(result.fonts.size()>1||(!result.fonts.isEmpty()&&result.fonts.first()!=v.family))
            note+="  /  Rendered fonts: "+result.fonts.join(", ");
        status.setText(note);fit();
    }
};
} // namespace lettering
