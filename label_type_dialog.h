#pragma once
#include "composition.h"

namespace printstudio {
struct TypePreview:QGraphicsView {
    QGraphicsScene scene;
    TypePreview(){
        setScene(&scene);setRenderHint(QPainter::Antialiasing);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setBackgroundBrush(QColor("#dce6ee"));
    }
    void fit(){fitInView(sceneRect(),Qt::KeepAspectRatio);}
    void resizeEvent(QResizeEvent *e)override{QGraphicsView::resizeEvent(e);fit();}
    void draw(const material::Art &art,QColor background){
        scene.clear();
        auto box=material::bounds(art);
        double pad=qMax(box.width(),box.height())*.08;
        box.adjust(-pad,-pad,pad,pad);
        setSceneRect(box.adjusted(-pad/2,-pad/2,pad/2,pad/2));
        scene.addRect(box,Qt::NoPen,background);
        for(auto &part:art)scene.addPath(part.path,Qt::NoPen,part.colour);
        fit();
    }
};
struct TypeEditor:QDialog {
    Layer draft;
    const layoutjob::Table &csv;
    int row;
    QColor paper;
    TypePreview preview;
    QPlainTextEdit content;
    QFontComboBox family;
    QComboBox mode,alignment;
    QCheckBox bold{"Bold"},italic{"Italic"},underline{"Underline"};
    QDoubleSpinBox width,height,tracking,leading,radius,outline,dx,dy;
    QPushButton apply{"Apply typography"};
    QLabel status;
    QTimer delay;
    void schedule(){
        apply.setEnabled(false);delay.start(110);
    }
    void refresh(){
        delay.stop();
        draft.value=content.toPlainText();draft.width=width.value();
        auto &f=draft.font;
        f.enabled=true;f.family=family.currentFont().family();f.bold=bold.isChecked();
        f.italic=italic.isChecked();f.underline=underline.isChecked();
        f.mode=mode.currentIndex();f.alignment=alignment.currentIndex();
        f.height=height.value();f.tracking=tracking.value();f.leading=leading.value();
        f.radius=radius.value();f.outline=outline.value();f.dx=dx.value();f.dy=dy.value();
        radius.setEnabled(f.mode==lettering::Arch||f.mode==lettering::ReverseArch);
        leading.setEnabled(!f.mode);alignment.setEnabled(!f.mode);
        try{
            if(draft.value.size()>512)throw QString("Use up to 512 characters.");
            auto expanded=labelsheet::expand(draft.value,csv,row,{});
            auto art=f.draw(expanded,draft.width);
            preview.draw(art,paper);
            auto box=material::bounds(art);
            status.setText(QString("Printed size   %1 × %2 mm    /    %3").arg(box.width(),0,'f',2)
                .arg(box.height(),0,'f',2).arg(csv.rows.isEmpty()?"Text preview":QString("Record %1").arg(row+1)));
            status.setStyleSheet("background:#dcf5ef;color:#00695f;padding:8px;");
            apply.setEnabled(true);
        }catch(const QString &error){
            preview.scene.clear();apply.setEnabled(false);
            status.setText(error);status.setStyleSheet("background:#ffe9d7;color:#903812;padding:8px;");
        }
    }
    TypeEditor(const Layer &layer,const layoutjob::Table &data,int index,QColor background,QWidget *parent)
        :QDialog(parent),draft(layer),csv(data),row(index),paper(background){
        setWindowTitle("Label typography");resize(1000,670);
        auto &f=draft.font;
        auto *root=new QHBoxLayout(this);
        auto *panel=new QWidget;panel->setFixedWidth(326);
        auto *form=new QFormLayout(panel);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto *scroll=new QScrollArea;scroll->setWidget(panel);scroll->setWidgetResizable(true);
        scroll->setFixedWidth(350);root->addWidget(scroll);
        auto section=[form](QString text){
            auto *label=new QLabel(text);
            label->setStyleSheet("background:#193955;color:white;font-weight:bold;padding:7px;");form->addRow(label);
        };
        section("01    TYPEFACE");
        family.setFontFilters(QFontComboBox::ScalableFonts);family.setCurrentFont(QFont(f.family));
        family.setEditable(false);family.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        form->addRow(&family);
        auto *styles=new QHBoxLayout;
        bold.setChecked(f.bold);italic.setChecked(f.italic);underline.setChecked(f.underline);
        for(auto *check:{&bold,&italic,&underline}){
            styles->addWidget(check);connect(check,&QCheckBox::toggled,this,[this]{schedule();});
        }
        form->addRow(styles);
        mode.addItems({"Straight","Arch","Reverse arch","Circle"});mode.setCurrentIndex(f.mode);
        alignment.addItems({"Left","Centre","Right"});alignment.setCurrentIndex(f.alignment);
        form->addRow("Baseline",&mode);form->addRow("Align lines",&alignment);
        section("02    SIZE AND SPACING");
        auto spin=[this,form](QString name,QDoubleSpinBox &box,double v,double lo,double hi,bool mm=false){
            box.setRange(lo,hi);box.setValue(v);box.setSuffix(mm?" mm":" %");
            box.setSingleStep(mm?.5:1);box.setKeyboardTracking(false);
            form->addRow(name,&box);
            connect(&box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        };
        spin("Max width",width,layer.width,1,1000,true);
        spin("Max height",height,f.height,1,1000,true);
        spin("Letter spacing",tracking,f.tracking,-15,100);
        spin("Line spacing",leading,f.leading,70,300);
        spin("Arch radius",radius,f.radius,100,2000);
        section("03    COLOUR AND EFFECTS");
        auto *colours=new QHBoxLayout;
        auto swatch=[this,colours](QString name,QColor *c){
            auto *button=new QPushButton(name);colours->addWidget(button);
            auto paint=[button,c]{
                QPixmap chip(14,14);chip.fill(*c);button->setIcon(QIcon(chip));
                button->setToolTip(c->name());
            };
            paint();
            connect(button,&QPushButton::clicked,this,[this,c,paint,name]{
                auto chosen=QColorDialog::getColor(*c,this,name);
                if(chosen.isValid()){*c=chosen;paint();schedule();}
            });
        };
        swatch("Text",&f.ink);swatch("Edge",&f.border);swatch("Shadow",&f.shadow);form->addRow(colours);
        spin("Outline width",outline,f.outline,0,25);
        spin("Shadow X",dx,f.dx,-100,100);spin("Shadow Y",dy,f.dy,-100,100);
        auto *right=new QVBoxLayout;root->addLayout(right,1);
        auto *head=new QHBoxLayout;right->addLayout(head);
        head->addWidget(new QLabel("Text and CSV fields"));head->addStretch();
        auto *field=new QPushButton("Insert field");head->addWidget(field);
        auto *menu=new QMenu(field);field->setMenu(menu);
        QStringList keys{"number"};keys+=csv.fields;
        for(auto key:keys)menu->addAction(QString(key).replace("&","&&"),this,[this,key]{
            content.insertPlainText("{"+key+"}");content.setFocus();
        });
        content.setPlainText(layer.value);content.setFixedHeight(94);
        content.setLineWrapMode(QPlainTextEdit::NoWrap);right->addWidget(&content);
        right->addWidget(&preview,1);
        status.setWordWrap(true);status.setTextFormat(Qt::PlainText);right->addWidget(&status);
        auto *hint=new QLabel("Percentages use the font size. Curved text uses one line. Set both shadow offsets to zero to remove the shadow.");
        hint->setWordWrap(true);right->addWidget(hint);
        auto *actions=new QHBoxLayout;right->addLayout(actions);actions->addStretch();
        auto *cancel=new QPushButton("Cancel");actions->addWidget(cancel);actions->addWidget(&apply);
        apply.setStyleSheet("QPushButton:enabled{background:#007973;color:white;font-weight:bold;padding:9px;}");
        for(auto *b:findChildren<QPushButton*>())b->setAutoDefault(false);
        delay.setSingleShot(true);connect(&delay,&QTimer::timeout,this,[this]{refresh();});
        connect(&content,&QPlainTextEdit::textChanged,this,[this]{schedule();});
        connect(&family,&QFontComboBox::currentFontChanged,this,[this]{schedule();});
        for(auto *combo:{&mode,&alignment})connect(combo,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{schedule();});
        connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
        connect(&apply,&QPushButton::clicked,this,[this]{refresh();if(apply.isEnabled())accept();});
        refresh();
    }
};
}
