#pragma once
#include "layout_engine.h"

namespace layoutjob {
struct Dialog:QDialog {
    Art design;
    QColor ink;
    Settings media;
    Table csv;
    Plan plan;
    QSettings templates;
    QComboBox source,mode,page,colour,preset;
    QSpinBox count,cols,rows,first,step,digits;
    QDoubleSpinBox size,margin,gap,vertical,radius;
    QCheckBox turn{"Allow quarter turns"},radial{"Rotate around centre"},mirror{"Mirror each piece"};
    QLineEdit pattern{"No. {number}"};
    QFontComboBox family;
    QLabel summary,info,fields,records;
    QFormLayout *form;
    QGraphicsScene scene;
    QGraphicsView view{&scene};
    QPushButton preview{"Preview cut"},batch{"Export PLT set"},place{"Open page in new tab"},load{"Import CSV…"};
    QTimer delay;
    std::function<void(const Plan&,int,QString,bool)> output;
    Dialog(Art art,QColor colourInk,Settings initial,double minimum,QString path,QWidget *parent):
        QDialog(parent),design(art),ink(colourInk),media(initial),templates(path,QSettings::IniFormat){
        setWindowTitle("Production layout   /   Omega Vinyl Studio");
        resize(1020,665);
        auto *grid=new QGridLayout(this);
        grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        auto *bar=new QHBoxLayout;
        bar->addWidget(&page);bar->addWidget(&colour);
        bar->addStretch();bar->addWidget(new QLabel(QString("Media   %1 × %2 mm").arg(media.width).arg(media.height)));
        grid->addLayout(bar,0,0);
        view.setRenderHint(QPainter::Antialiasing);
        view.setBackgroundBrush(QColor("#d6dfe7"));
        view.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        grid->addWidget(&view,1,0);
        info.setWordWrap(true);info.setTextFormat(Qt::PlainText);grid->addWidget(&info,2,0);
        summary.setStyleSheet("background:#19334c;color:white;padding:12px;font-weight:bold;");
        grid->addWidget(&summary,3,0);
        auto *right=new QVBoxLayout;
        grid->addLayout(right,0,1,4,1);
        auto *saved=new QHBoxLayout;
        preset.addItem("Load template…");preset.addItems(templates.childKeys());
        preset.setMinimumContentsLength(14);preset.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        auto *save=new QPushButton("Save as…");
        saved->addWidget(&preset,1);saved->addWidget(save);right->addLayout(saved);
        auto *tabs=new QTabWidget;
        right->addWidget(tabs);
        auto *basic=new QWidget,*dataTab=new QWidget;
        tabs->addTab(basic,"Layout");tabs->addTab(dataTab,"Label data");
        form=new QFormLayout(basic);auto *dataForm=new QFormLayout(dataTab);
        source.addItems({"Artwork","Numbered labels","CSV labels"});
        if(design.isEmpty())source.setCurrentIndex(1);
        mode.addItems({"Automatic nesting","Step and repeat","Rectangular array","Circular array"});
        form->addRow("Source",&source);form->addRow("Arrange",&mode);
        auto integer=[&](QSpinBox &box,int low,int high,int value){
            box.setRange(low,high);box.setValue(value);box.setKeyboardTracking(false);
            connect(&box,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{schedule();});
        };
        auto mm=[&](QDoubleSpinBox &box,double low,double value){
            box.setDecimals(3);box.setRange(low,50000);box.setValue(value);
            box.setSuffix(" mm");box.setKeyboardTracking(false);
            connect(&box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        };
        integer(count,1,500,initial.copies>1?initial.copies:8);
        integer(cols,1,500,3);integer(rows,1,500,2);
        mm(margin,minimum,initial.margin);mm(gap,0,initial.gap);mm(vertical,0,initial.gap);mm(radius,.1,85);
        form->addRow("Pieces",&count);form->addRow("CSV records",&records);form->addRow("Margin",&margin);form->addRow("Gap",&gap);
        form->addRow("Row gap",&vertical);form->addRow("Columns",&cols);form->addRow("Max rows / page",&rows);
        form->addRow("Radius",&radius);form->addRow(&turn);form->addRow(&radial);form->addRow(&mirror);
        turn.setChecked(true);radial.setChecked(true);mirror.setChecked(initial.mirror);
        form->addRow(new QLabel("Artwork repeats the selection as one piece,\nor all visible paths if nothing is selected."));
        integer(first,0,999999999,1);integer(step,1,1000000,1);integer(digits,1,12,3);
        mm(size,1,20);size.setMaximum(500);
        fields.setTextFormat(Qt::PlainText);fields.setWordWrap(true);fields.setMaximumWidth(280);
        auto *scroll=new QScrollArea;scroll->setWidget(&fields);scroll->setWidgetResizable(true);scroll->setFixedHeight(95);
        fields.setText("Use {number} for the running number.\nImport UTF-8 CSV to add fields.");
        family.setMaximumWidth(205);pattern.setMaxLength(1024);
        dataForm->addRow(&load);dataForm->addRow(scroll);
        dataForm->addRow("Pattern",&pattern);dataForm->addRow("First",&first);dataForm->addRow("Increment",&step);
        dataForm->addRow("Min digits",&digits);dataForm->addRow("Font",&family);dataForm->addRow("Type size",&size);
        auto *numbers=new QPushButton("Use numbered labels");
        dataForm->addRow(numbers);
        connect(numbers,&QPushButton::clicked,this,[this]{source.setCurrentIndex(1);pattern.setText("No. {number}");});
        auto *actions=new QHBoxLayout;
        auto *close=new QPushButton("Close");
        for(auto *button:{close,save,numbers,&place,&load,&batch,&preview})button->setAutoDefault(false);
        actions->addWidget(close);actions->addStretch();
        for(auto *button:{&place,&batch,&preview})actions->addWidget(button);
        preview.setStyleSheet("background:#087870;color:white;padding:8px;");
        grid->addLayout(actions,4,0,1,2);
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&place,&QPushButton::clicked,this,&QDialog::accept);
        for(auto *button:{&preview,&batch})connect(button,&QPushButton::clicked,this,[this,button]{
            if(output)output(plan,page.currentIndex(),colour.currentData().toString(),button==&batch);
        });
        connect(&load,&QPushButton::clicked,this,[this]{
            QFile f(QFileDialog::getOpenFileName(this,"Load UTF-8 records",{},"CSV (*.csv);;All files (*)"));
            if(f.fileName().isEmpty())return;
            if(!f.open(QIODevice::ReadOnly)||f.size()>2097152){QMessageBox::warning(this,"CSV","Choose a readable file up to 2 MB.");return;}
            importCsv(f.readAll());
        });
        connect(save,&QPushButton::clicked,this,[this]{
            QString name=QInputDialog::getText(this,"Save template","Template name").trimmed();
            if(name.isEmpty())return;
            if(name.size()>48||name.contains('/')||name.contains('\\')){
                QMessageBox::warning(this,"Template","Use up to 48 characters without slashes.");return;
            }
            if(templates.contains(name)&&QMessageBox::question(this,"Template","Replace existing template?")!=QMessageBox::Yes)return;
            store(name);
            if(templates.status()!=QSettings::NoError)QMessageBox::warning(this,"Template","Could not write template.");
            else preset.setCurrentIndex(preset.findText(name));
        });
        connect(&preset,QOverload<int>::of(&QComboBox::activated),this,[this](int i){if(i)restore(preset.itemText(i));});
        for(auto *box:{&source,&mode})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{schedule();});
        for(auto *box:{&turn,&mirror,&radial})connect(box,&QCheckBox::toggled,this,[this]{schedule();});
        connect(&pattern,&QLineEdit::textChanged,this,[this]{schedule();});
        connect(&family,&QFontComboBox::currentFontChanged,this,[this]{schedule();});
        for(auto *box:{&page,&colour})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{draw();});
        delay.setSingleShot(true);connect(&delay,&QTimer::timeout,this,[this]{calculate();});
        calculate();
    }
    void importCsv(QByteArray bytes){
        csv=parseCsv(bytes);source.setCurrentIndex(2);
        fields.setText(csv.error.isEmpty()?QString("%1 records   /   {number}\n{").arg(csv.rows.size())+csv.fields.join("}  {")+"}":csv.error);
        if(csv.error.isEmpty()&&pattern.text()=="No. {number}")pattern.setText("{"+csv.fields.first()+"}  {number}");
        schedule();
    }
    QMap<QString,QWidget*> controls(){
        return {{"source",&source},{"mode",&mode},{"count",&count},{"cols",&cols},{"rows",&rows},{"margin",&margin},
            {"gap",&gap},{"vertical",&vertical},{"radius",&radius},{"turn",&turn},{"mirror",&mirror},{"radial",&radial},
            {"pattern",&pattern},{"family",&family},{"first",&first},{"step",&step},{"digits",&digits},{"size",&size}};
    }
    void store(QString name){
        QVariantMap values;
        auto map=controls();
        for(auto it=map.begin();it!=map.end();++it){
            auto *w=it.value();
            if(w==&source||w==&mode){values[it.key()]=static_cast<QComboBox*>(w)->currentIndex();continue;}
            values[it.key()]=w==&family?QVariant(family.currentFont().family()):w->metaObject()->userProperty().read(w);
        }
        templates.setValue(name,values);templates.sync();
        if(preset.findText(name)<0)preset.addItem(name);
    }
    void restore(QString name){
        auto values=templates.value(name).toMap();
        auto map=controls();
        for(auto it=map.begin();it!=map.end();++it){
            auto *w=it.value();
            if(w==&source||w==&mode){static_cast<QComboBox*>(w)->setCurrentIndex(values[it.key()].toInt());continue;}
            if(w==&family)family.setCurrentFont(QFont(values[it.key()].toString()));
            else w->metaObject()->userProperty().write(w,values[it.key()]);
        }
        schedule();
    }
    void schedule(){
        for(auto *b:{&place,&batch,&preview})b->setEnabled(false);
        delay.start(180);
    }
    void calculate(){
        delay.stop();
        int kind=mode.currentIndex(),src=source.currentIndex();
        auto showRow=[&](QWidget *widget,bool show){
            widget->setVisible(show);
            if(auto *label=form->labelForField(widget))label->setVisible(show);
        };
        records.setText(QString::number(csv.rows.size()));
        showRow(&records,src==2);showRow(&count,src!=2);
        showRow(&cols,kind==Grid);showRow(&rows,kind==Grid);showRow(&vertical,kind==Grid||kind==Repeat);
        showRow(&radius,kind==Ring);radial.setVisible(kind==Ring);turn.setVisible(kind==Nest);
        media.margin=margin.value();media.gap=gap.value();media.rotate=turn.isChecked();media.mirror=mirror.isChecked();
        Options o{media,kind,cols.value(),rows.value(),vertical.value(),radius.value(),radial.isChecked()};
        QVector<Unit> units;
        QString error;
        if(!src&&!design.isEmpty())units.fill(Unit{design,bounds(design)},count.value());
        else if(src==2&&csv.rows.isEmpty())error=csv.error.isEmpty()?"Import a CSV file under Label data.":csv.error;
        else if(src)error=labels(src==2?csv:Table{},Labels{pattern.text(),family.currentFont().family(),first.value(),
                step.value(),digits.value(),size.value(),ink},count.value(),units);
        plan=error.isEmpty()?arrange(units,o):failure(error);
        QSignalBlocker p(page),c(colour);
        auto pass=colour.currentData();colour.clear();colour.addItem("All colours",QString());
        page.clear();
        for(auto &sheet:plan.sheets){
            page.addItem(QString("%1 of %2  /  %3 mm").arg(sheet.label).arg(plan.sheets.size()).arg(sheet.length));
            for(auto &part:sheet.art)if(colour.findData(part.colour.name())<0){
                QPixmap chip(14,14);chip.fill(part.colour);colour.addItem(QIcon(chip),part.colour.name(),part.colour.name());
            }
        }
        colour.setCurrentIndex(qMax(0,colour.findData(pass)));
        summary.setText("No layout");
        if(!plan.sheets.isEmpty()){
            o.mode=kind==Nest?Repeat:Nest;
            auto other=arrange(units,o);
            QString comparison=kind==Nest?"Step and repeat":"Automatic nesting";
            comparison+=other.sheets.isEmpty()?" cannot fit":QString("   %1 mm     /     %2 mm %3")
                .arg(other.length()).arg(qAbs(other.length()-plan.length()),0,'f',2).arg(other.length()>=plan.length()?"saved here":"extra here");
            summary.setText(QString("%1 piece%6    /    %2 page%7    /    %3 mm feed    /    %4 m² per full pass\n%5")
                .arg(units.size()).arg(plan.sheets.size()).arg(plan.length()).arg(plan.length()*media.width/1e6,0,'f',4).arg(comparison).arg(units.size()==1?"":"s").arg(plan.sheets.size()==1?"":"s"));
        }
        draw();
    }
    void draw(){
        if(delay.isActive())return;
        scene.clear();
        bool valid=page.currentIndex()>=0;
        place.setEnabled(valid);batch.setEnabled(valid);preview.setEnabled(valid);
        if(!valid){info.setText(plan.error);return;}
        auto &s=plan.sheets[page.currentIndex()];
        scene.setSceneRect(0,0,media.width,s.length);
        scene.addRect(scene.sceneRect(),QPen(Qt::gray,0),Qt::white);
        for(auto b:s.boxes)scene.addRect(b,QPen(QColor("#8199ad"),0,Qt::DashLine));
        for(auto &p:s.art){
            auto item=scene.addPath(p.path,QPen(p.stroke?p.colour:QColor("#21364c"),0),p.stroke?QBrush(Qt::NoBrush):QBrush(p.colour));
            if(colour.currentIndex()>0&&p.colour.name()!=colour.currentData().toString())item->setOpacity(.1);
        }
        info.setText(QString("Pieces on page   %1   /   Dashed boxes are guides. New tabs include all colours.").arg(s.boxes.size()));
        QTimer::singleShot(0,this,[this]{view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);});
    }
    void resizeEvent(QResizeEvent *e) override{QDialog::resizeEvent(e);view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);}
};
}
