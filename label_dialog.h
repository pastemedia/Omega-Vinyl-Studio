#pragma once
#include "label_sheet.h"

namespace labelsheet {
struct View:QGraphicsView {
    using QGraphicsView::QGraphicsView;
    void fit(){fitInView(sceneRect(),Qt::KeepAspectRatio);}
    void resizeEvent(QResizeEvent *e)override{QGraphicsView::resizeEvent(e);fit();}
    void wheelEvent(QWheelEvent *e)override{
        double k=e->angleDelta().y()>0?1.2:1/1.2;
        if(transform().m11()*k>.01&&transform().m11()*k<200)scale(k,k);
    }
};
struct Dialog:QDialog {
    layoutjob::Table csv;
    Batch batch;
    QSettings templates;
    QGraphicsScene scene;
    View view{&scene};
    QTimer delay;
    QComboBox kind,sheet,preset,source;
    QSpinBox count,start,step,digits,page;
    QDoubleSpinBox w,h,paperW,paperH,margin,gap;
    QLineEdit title{"OMEGA"},value{"ID-{number}"};
    QCheckBox marks{"Print crop marks"},cuts{"Show cut outlines"};
    QLabel status,fields,info;
    QPushButton exportAll{"Export PDF + SVG set..."},open{"Open cuts in new tab"},load{"Import CSV..."};
    Settings settings()const{
        Settings s;
        s.paper={paperW.value(),paperH.value()};s.label={w.value(),h.value()};
        s.start=start.value();s.step=step.value();s.digits=digits.value();s.count=count.value();
        s.title=title.text();s.value=value.text();s.marks=marks.isChecked();
        s.margin=margin.value();s.gap=gap.value();
        s.kind=kind.currentIndex()==0?codes::Text:kind.currentIndex()==1?codes::Code128:codes::Ean13;
        return s;
    }
    void draw(){
        scene.clear();
        if(batch.sheets.isEmpty())return;
        auto &current=batch.sheets.at(page.value()-1);
        auto rect=QRectF(QPointF(),current.print.mm);
        scene.setSceneRect(rect.adjusted(-5,-5,5,5));
        scene.addRect(rect,QPen(QColor("#c1ccd7"),0),Qt::white);
        for(auto &layer:current.print.layers)
            scene.addPath(layer.path,exporting::linePen(layer,current.print.pen),exporting::fill(layer));
        if(cuts.isChecked())for(auto &edge:current.cut.layers)
            scene.addPath(edge.path,QPen(QColor("#008d89"),0,Qt::DashLine));
        info.setText(QString("%1 × %2 grid     /     %3 labels on sheet     /     %4 total")
            .arg(batch.columns).arg(batch.rows).arg(current.labels).arg(batch.total));
    }
    void schedule(){
        exportAll.setEnabled(false);open.setEnabled(false);page.setEnabled(false);
        status.setText("Updating sheets…");delay.start(220);
    }
    void calculate(){
        delay.stop();
        auto table=source.currentIndex()?csv:layoutjob::Table{};
        if(source.currentIndex()&&table.rows.isEmpty()&&table.error.isEmpty())table.error="Import a CSV file first.";
        batch=compose(settings(),table);
        bool valid=batch.error.isEmpty()&&!batch.sheets.isEmpty();
        page.setEnabled(valid);open.setEnabled(valid);exportAll.setEnabled(valid);
        {QSignalBlocker lock(page);page.setRange(1,qMax(1,batch.sheets.size()));
            page.setSuffix(QString(" of %1").arg(batch.sheets.size()));}
        if(!valid)info.clear();
        draw();view.fit();
        bool smallModule=batch.minimum<.5;
        status.setStyleSheet(valid&&!smallModule?"background:#ddf5ed;color:#085d50;padding:7px;":"background:#fff0da;color:#834525;padding:7px;");
        status.setText(!valid?batch.error:QString("Smallest module %1 mm    /    %2")
            .arg(batch.minimum,0,'f',3).arg(smallModule?"Fine detail. Enlarge or test before production.":"Print at 100% and scan a sample."));
    }
    void importCsv(QByteArray data){
        csv=layoutjob::parseCsv(data);source.setCurrentIndex(1);
        if(csv.error.isEmpty()){
            if(!preset.currentIndex()&&title.text()=="OMEGA")title.setText("{"+csv.fields.first()+"}");
            if(!preset.currentIndex()&&value.text()=="ID-{number}")value.setText("{"+csv.fields.last()+"}");
        }
        updateFields();schedule();
    }
    void updateFields(){
        bool use=source.currentIndex()==1;
        count.setEnabled(!use);
        fields.setText(use&&!csv.rows.isEmpty()?QString("%1 records    {number}    {").arg(csv.rows.size())+csv.fields.join("}  {")+"}":
            "Use {number} in either line. Import CSV for more fields.");
    }
    QHBoxLayout *fieldRow(QLineEdit *line){
        auto *row=new QHBoxLayout;
        auto *picker=new QToolButton;
        picker->setText("Field");picker->setPopupMode(QToolButton::InstantPopup);
        auto *menu=new QMenu(picker);picker->setMenu(menu);
        connect(menu,&QMenu::aboutToShow,this,[this,line,menu]{
            menu->clear();
            QStringList names{"number"};
            if(source.currentIndex()&&csv.error.isEmpty())names+=csv.fields;
            for(auto name:names){
                auto token="{"+name+"}";
                menu->addAction(QString(token).replace("&","&&"),this,[line,token]{
                    line->insert(token);line->setFocus();
                });
            }
        });
        row->addWidget(line,1);row->addWidget(picker);return row;
    }
    QMap<QString,QWidget*> controls(){
        return {{"kind",&kind},{"sheet",&sheet},{"source",&source},{"width",&w},{"height",&h},
            {"paperW",&paperW},{"paperH",&paperH},{"margin",&margin},{"gap",&gap},{"marks",&marks},
            {"count",&count},{"start",&start},{"digits",&digits},{"step",&step},{"title",&title},{"value",&value}};
    }
    void store(QString name){
        QVariantMap values;auto list=controls();
        for(auto it=list.begin();it!=list.end();++it){
            auto *widget=it.value();
            if(auto *combo=qobject_cast<QComboBox*>(widget))values[it.key()]=combo->currentIndex();
            else values[it.key()]=widget->metaObject()->userProperty().read(widget);
        }
        templates.setValue(name,values);templates.sync();
        if(preset.findText(name)<0)preset.addItem(name);
        preset.setCurrentText(name);
    }
    void restore(QString name){
        auto values=templates.value(name).toMap();auto list=controls();
        for(auto it=list.begin();it!=list.end();++it){
            if(!values.contains(it.key()))continue;
            auto *widget=it.value();
            if(auto *combo=qobject_cast<QComboBox*>(widget))combo->setCurrentIndex(values[it.key()].toInt());
            else widget->metaObject()->userProperty().write(widget,values[it.key()]);
        }
        schedule();
    }
    Dialog(QWidget *parent,QString file):QDialog(parent),templates(file,QSettings::IniFormat){
        setWindowTitle("Label Designer");resize(1010,700);
        setStyleSheet("QPushButton#export:enabled{background:#007973;color:white;border-color:#006b64;}"
                      "QPushButton:disabled{color:#8799aa;background:#e9eff5;}");
        auto *layout=new QVBoxLayout(this);
        auto *top=new QHBoxLayout;layout->addLayout(top);
        auto *save=new QPushButton("Save template...");
        auto *fit=new QPushButton("Fit sheet");
        preset.addItem("Load template...");preset.addItems(templates.childKeys());
        preset.setMinimumWidth(180);top->addWidget(&preset);top->addWidget(save);
        top->addStretch();cuts.setChecked(true);top->addWidget(&cuts);top->addWidget(fit);
        top->addWidget(new QLabel("Sheet"));top->addWidget(&page);
        auto *body=new QHBoxLayout;layout->addLayout(body,1);
        auto *panel=new QWidget;panel->setFixedWidth(332);body->addWidget(panel);
        auto *side=new QVBoxLayout(panel);side->setContentsMargins(0,0,6,0);
        auto heading=[side](QString text){
            auto *label=new QLabel(text);label->setStyleSheet("font-weight:bold;color:#14685f;padding:4px 0;");
            side->addWidget(label);
        };
        heading("LABEL CONTENT");
        auto *row=new QHBoxLayout;side->addLayout(row);
        source.addItems({"Numbered","CSV records"});row->addWidget(&source,1);row->addWidget(&load);
        kind.addItems({"QR code","Code 128 B","EAN-13"});
        auto *content=new QFormLayout;side->addLayout(content);
        content->addRow("Symbol",&kind);content->addRow("Heading",fieldRow(&title));content->addRow("Code value",fieldRow(&value));
        fields.setWordWrap(true);fields.setTextFormat(Qt::PlainText);fields.setMaximumHeight(52);
        fields.setStyleSheet("color:#426683;background:#eaf1f6;padding:5px;");side->addWidget(&fields);
        auto *numbers=new QGridLayout;side->addLayout(numbers);
        count.setRange(1,500);count.setValue(12);start.setRange(0,999999999);start.setValue(1);
        step.setRange(1,999999);digits.setRange(1,13);digits.setValue(4);
        int i=0;
        for(auto *spin:{&count,&start,&step,&digits}){
            numbers->addWidget(new QLabel(QStringList{"Count","First","Step","Digits"}.at(i)),i/2,(i%2)*2);
            numbers->addWidget(spin,i/2,(i%2)*2+1);++i;
            connect(spin,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{schedule();});
        }
        heading("SHEET AND SPACING");
        sheet.addItems({"A4   210 × 297 mm","A3   297 × 420 mm","Custom sheet"});side->addWidget(&sheet);
        auto *grid=new QGridLayout;side->addLayout(grid);
        auto sizes=[this,grid](int r,QString label,QDoubleSpinBox &a,QDoubleSpinBox &b,double x,double y){
            grid->addWidget(new QLabel(label),r,0);
            for(auto *spin:{&a,&b}){
                spin->setRange(r==2?0:1,2000);spin->setSuffix(" mm");spin->setKeyboardTracking(false);
                spin->setValue(spin==&a?x:y);grid->addWidget(spin,r,spin==&a?1:2);
                connect(spin,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
            }
        };
        sizes(0,"Page W / H",paperW,paperH,210,297);sizes(1,"Label W / H",w,h,88,40);
        sizes(2,"Margin / gap",margin,gap,10,4);
        paperW.setEnabled(false);paperH.setEnabled(false);
        marks.setChecked(true);side->addWidget(&marks);side->addStretch();
        auto *right=new QVBoxLayout;body->addLayout(right,1);
        view.setBackgroundBrush(QColor("#e0e8ef"));view.setRenderHint(QPainter::Antialiasing);
        view.setDragMode(QGraphicsView::ScrollHandDrag);view.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        right->addWidget(&view,1);right->addWidget(&info);
        info.setAlignment(Qt::AlignCenter);info.setStyleSheet("background:#193955;color:white;padding:7px;");
        auto *bottom=new QHBoxLayout;layout->addLayout(bottom);
        status.setWordWrap(true);status.setTextFormat(Qt::PlainText);bottom->addWidget(&status,1);
        auto *close=new QPushButton("Close");exportAll.setObjectName("export");
        bottom->addWidget(&open);bottom->addWidget(&exportAll);bottom->addWidget(close);
        for(auto *b:{save,fit,&load,&open,&exportAll,close})b->setAutoDefault(false);
        delay.setSingleShot(true);connect(&delay,&QTimer::timeout,this,[this]{calculate();});
        connect(fit,&QPushButton::clicked,this,[this]{view.fit();});
        connect(&page,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{draw();});
        connect(&cuts,&QCheckBox::toggled,this,[this]{draw();});
        connect(&marks,&QCheckBox::toggled,this,[this]{schedule();});
        connect(&source,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{updateFields();schedule();});
        connect(&kind,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{schedule();});
        connect(&sheet,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int index){
            paperW.setEnabled(index==2);paperH.setEnabled(index==2);
            if(index!=2){paperW.setValue(index?297:210);paperH.setValue(index?420:297);}
            schedule();
        });
        for(auto *input:{&title,&value})connect(input,&QLineEdit::textChanged,this,[this]{schedule();});
        connect(&load,&QPushButton::clicked,this,[this]{
            QFile f(QFileDialog::getOpenFileName(this,"Import UTF-8 records",{},"CSV (*.csv);;All files (*)"));
            if(f.fileName().isEmpty())return;
            if(!f.open(QIODevice::ReadOnly)||f.size()>2097152){QMessageBox::warning(this,"CSV","Choose a readable CSV up to 2 MB.");return;}
            importCsv(f.readAll());
        });
        connect(save,&QPushButton::clicked,this,[this]{
            auto name=QInputDialog::getText(this,"Save template","Template name").trimmed();
            if(name.isEmpty())return;
            if(name.contains('/')||name.contains('\\')||name==preset.itemText(0)){QMessageBox::warning(this,"Template","Choose a different template name.");return;}
            if(templates.contains(name)&&QMessageBox::question(this,"Template","Replace this template?")!=QMessageBox::Yes)return;
            store(name);
            if(templates.status()!=QSettings::NoError)QMessageBox::warning(this,"Template","Could not save template.");
        });
        connect(&preset,QOverload<int>::of(&QComboBox::activated),this,[this](int i){if(i)restore(preset.itemText(i));});
        connect(&open,&QPushButton::clicked,this,&QDialog::accept);
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&exportAll,&QPushButton::clicked,this,[this]{
            auto root=QFileDialog::getExistingDirectory(this,"Choose a parent folder for the label set");
            if(root.isEmpty())return;
            try{
                auto path=exportSet(batch,root);
                QMessageBox::information(this,"Label set saved",QDir::toNativeSeparators(path));
            }catch(const QString &message){QMessageBox::warning(this,"Export",message);}
        });
        updateFields();calculate();
    }
};
}
