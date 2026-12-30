#pragma once
#include <QtWidgets>
namespace desktop {
inline QString folder(){return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);}
struct Preferences {
    double width=610,length=420,gap=5;
    int pitch=10;
    bool grid=true,snap=true,splash=true;
    void load(QString path){
        QSettings settings(path,QSettings::IniFormat);
        auto value=[&](QString key,double fallback,double low){
            bool ok=false;
            double n=settings.value(key,fallback).toDouble(&ok);
            return ok&&n>=low&&n<=50000?n:fallback;
        };
        width=value("width",610,1);length=value("length",420,1);gap=value("gap",5,0);
        int p=settings.value("pitch",10).toInt();
        pitch=QList<int>{1,2,5,10,20,50}.contains(p)?p:10;
        grid=settings.value("grid",true).toBool();snap=settings.value("snap",true).toBool();
        splash=settings.value("splash",true).toBool();
    }
    bool save(QString path) const{
        QSettings settings(path,QSettings::IniFormat);
        settings.setValue("width",width);settings.setValue("length",length);settings.setValue("gap",gap);
        settings.setValue("pitch",pitch);settings.setValue("grid",grid);settings.setValue("snap",snap);
        settings.setValue("splash",splash);settings.sync();
        return settings.status()==QSettings::NoError;
    }
    bool edit(QWidget *parent,QString path){
        QDialog dlg(parent);dlg.setWindowTitle("Preferences");
        QFormLayout form(&dlg);
        QDoubleSpinBox w,h,g;
        for(auto *box:{&w,&h,&g}){box->setRange(0,50000);box->setSuffix(" mm");}
        w.setMinimum(1);h.setMinimum(1);
        w.setValue(width);h.setValue(length);g.setValue(gap);
        form.addRow("New project width",&w);form.addRow("New project length",&h);form.addRow("Copy spacing",&g);
        QCheckBox showGrid("Show grid"),snapping("Enable snapping"),startup("Show startup splash");
        showGrid.setChecked(grid);snapping.setChecked(snap);startup.setChecked(splash);
        QComboBox spacing;
        for(int n:{1,2,5,10,20,50})spacing.addItem(QString::number(n)+" mm",n);
        spacing.setCurrentIndex(spacing.findData(pitch));
        form.addRow("Grid spacing",&spacing);form.addRow(&showGrid,&snapping);form.addRow(&startup);
        form.addRow(new QLabel("Media defaults apply to new projects only."));
        QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        form.addRow(&buttons);
        QObject::connect(&buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
        QObject::connect(&buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
        if(dlg.exec()!=QDialog::Accepted)return false;
        Preferences next{w.value(),h.value(),g.value(),spacing.currentData().toInt(),
                         showGrid.isChecked(),snapping.isChecked(),startup.isChecked()};
        if(!next.save(path)){QMessageBox::warning(parent,"Preferences","Cannot save settings.");return false;}
        *this=next;return true;
    }
};

inline QPixmap splash(){
    QPixmap pix(640,310);
    pix.fill(QColor("#10253f"));
    QPainter p(&pix);
    p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    p.save();p.setClipRect(390,0,250,310);
    for(int i=0;i<15;i++){
        p.setPen(QPen(QColor(38,211,183,55+i*7),1.5));
        QPainterPath curve;curve.moveTo(408+i*9,332);
        curve.cubicTo(465+i*10,154,708-i*4,222,573+i*10,-20);p.drawPath(curve);
    }
    p.restore();
    p.drawPixmap(34,33,82,82,QPixmap(":/branding/omega.png"));
    auto label=[&](QString text,int y,int px,QColor colour,bool bold){
        QFont f=QApplication::font();f.setBold(bold);f.setPixelSize(px);p.setFont(f);p.setPen(colour);
        p.drawText(40,y,text);
    };
    label("Omega Vinyl Studio",170,35,Qt::white,true);
    label("Design, print and cut",206,19,QColor("#a8c1d9"),false);
    label("DESKTOP    /    VERSION 10.4.0",276,13,QColor("#61ebd0"),true);
    return pix;
}

inline QString read(QString name){
    QFile file(":/"+name);
    if(!file.open(QIODevice::ReadOnly))return {};
    return QString::fromUtf8(file.readAll());
}
inline void fitScreen(QWidget *w,int width,int height){
    if(auto *screen=QGuiApplication::primaryScreen()){
        const auto area=screen->availableGeometry();
        if(area.width()>300&&area.height()>300){
            width=qMin(width,area.width()-24);
            height=qMin(height,area.height()-40);
        }
    }
    w->resize(width,height);
}
inline void help(QWidget *parent,QString title,QString resource){
    QDialog dialog(parent);dialog.setWindowTitle(title);fitScreen(&dialog,850,650);
    QVBoxLayout layout(&dialog);
    auto *controls=new QHBoxLayout;
    QComboBox sections;sections.addItem("Jump to section...");
    QLineEdit search;search.setPlaceholderText("Find in this guide   /   Enter for next match");
    QPushButton next("Find next");next.setAutoDefault(false);
    QLabel matchInfo;matchInfo.setTextFormat(Qt::PlainText);
    controls->addWidget(&sections);controls->addWidget(&search,1);controls->addWidget(&next);controls->addWidget(&matchInfo);
    layout.addLayout(controls);
    QTextBrowser body;body.setOpenLinks(false);
    body.document()->setDocumentMargin(20);
    auto text=read(resource);
    text.remove(QRegularExpression("!\\[[^\\]]*\\]\\([^)]*\\)"));
    text.replace(QRegularExpression("\\[([^\\]]+)\\]\\([^)]*\\)"),"\\1");
    for(const auto &line:text.split('\n')){
        if(line.startsWith("## "))sections.addItem(line.mid(3).trimmed());
    }
    sections.setVisible(sections.count()>1);
    body.setMarkdown(text);
    layout.addWidget(&body);
    auto findNext=[&]{
        const QString query=search.text().trimmed();
        if(query.isEmpty()){matchInfo.clear();return;}
        int total=0;
        QTextCursor scan(body.document());
        while(!(scan=body.document()->find(query,scan)).isNull())++total;
        if(!total){matchInfo.setText("No matches");return;}
        if(!body.find(query)){body.moveCursor(QTextCursor::Start);body.find(query);}
        matchInfo.setText(QString("%1 match%2").arg(total).arg(total==1?"":"es"));
    };
    QObject::connect(&search,&QLineEdit::returnPressed,&dialog,findNext);
    QObject::connect(&next,&QPushButton::clicked,&dialog,findNext);
    QObject::connect(&sections,QOverload<int>::of(&QComboBox::activated),&dialog,[&](int index){
        if(index<=0)return;
        body.moveCursor(QTextCursor::Start);
        body.find(sections.itemText(index));
    });
    QDialogButtonBox buttons(QDialogButtonBox::Close);
    QObject::connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    layout.addWidget(&buttons);dialog.exec();
}
} // namespace desktop
