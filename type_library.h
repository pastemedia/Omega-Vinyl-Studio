#pragma once
#include "lettering.h"
namespace lettering {
// A preset is a style only. Never store the user's text, glyph outlines or guide.
inline QByteArray presetData(const Style &s){
    QByteArray data;QDataStream out(&data,QIODevice::WriteOnly);out.setVersion(QDataStream::Qt_5_13);
    out<<quint32(2)<<s.family<<s.bold<<s.italic<<s.mode<<s.alignment
       <<s.size<<s.tracking<<s.leading<<s.radius<<s.angle<<s.amount
       <<s.outline<<s.dx<<s.dy<<s.border<<s.shadow;
    s.writeExtras(out);out<<s.weld<<s.outer<<s.rim;return data;
}
inline bool readPreset(const QByteArray &data,Style &style){
    if(data.isEmpty()||data.size()>8192)return false;
    QDataStream in(data);in.setVersion(QDataStream::Qt_5_13);
    Style s=style;quint32 version=0;
    in>>version>>s.family>>s.bold>>s.italic>>s.mode>>s.alignment
      >>s.size>>s.tracking>>s.leading>>s.radius>>s.angle>>s.amount
      >>s.outline>>s.dx>>s.dy>>s.border>>s.shadow;
    if((version!=1&&version!=2)||!s.readExtras(in)||s.family.isEmpty()||s.mode<0||s.mode>Taper||
       s.alignment<0||s.alignment>2||!s.border.isValid()||!s.shadow.isValid())return false;
    s.weld=false;s.outer=0;s.rim=Style().rim;
    if(version==2)in>>s.weld>>s.outer>>s.rim;
    if(in.status()!=QDataStream::Ok||!(s.outer>=0&&s.outer<=30)||!s.rim.isValid())return false;
    style=s;return true;
}
inline void rememberFont(QSettings &settings,QString name){
    auto recent=settings.value("recent").toStringList();
    recent.removeAll(name);recent.prepend(name);
    settings.setValue("recent",QStringList(recent.mid(0,12)));
}

struct Samples:QStyledItemDelegate {
    using QStyledItemDelegate::QStyledItemDelegate;
    QString sample;
    QSize sizeHint(const QStyleOptionViewItem &,const QModelIndex &) const override{return {420,76};}
    void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const override{
        auto family=index.data().toString();
        bool selected=opt.state&QStyle::State_Selected;
        p->save();p->setClipRect(opt.rect);
        p->fillRect(opt.rect,selected?QColor("#d6f4f0"):Qt::white);
        auto rect=opt.rect.adjusted(14,4,-12,-4);
        QFont label=opt.font;label.setPixelSize(13);label.setBold(true);p->setFont(label);
        p->setPen(QColor("#126b71"));
        p->drawText(rect,Qt::AlignLeft|Qt::AlignTop,family);
        if(index.data(Qt::UserRole).toBool())p->drawText(rect,Qt::AlignRight|Qt::AlignTop,"Favourite");
        QFont font(family);font.setPixelSize(28);p->setFont(font);
        p->setPen(QColor("#172e45"));
        p->drawText(rect.adjusted(0,17,0,0),Qt::AlignVCenter|Qt::TextSingleLine,sample);
        p->setPen(QColor("#d8e2ed"));p->drawLine(opt.rect.bottomLeft(),opt.rect.bottomRight());
        p->restore();
    }
};
struct Browser:QDialog {
    QLineEdit search,sample;
    QComboBox filter;
    Samples delegate;
    QListWidget list;
    QPushButton favourite;
    QDialogButtonBox buttons{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    QStringList available,stars,recent;
    QString file;
    Browser(QString path,QString name,QString text,QWidget *parent):QDialog(parent),file(path){
        setWindowTitle("Font browser");resize(685,580);
        QSettings prefs(file,QSettings::IniFormat);
        stars=prefs.value("favourites").toStringList();recent=prefs.value("recent").toStringList();
        QFontDatabase fonts;
        for(auto family:fonts.families())if(fonts.isScalable(family)&&!fonts.isPrivateFamily(family))available<<family;
        auto *column=new QVBoxLayout;
        auto *row=new QHBoxLayout;
        search.setPlaceholderText("Search font families");row->addWidget(&search,1);
        filter.addItems({"All fonts","Favourites","Recently used"});row->addWidget(&filter);
        column->addLayout(row);
        sample.setText(text.simplified().left(100));sample.setPlaceholderText("Type a sample to compare fonts");
        column->addWidget(&sample);
        list.setItemDelegate(&delegate);list.setUniformItemSizes(true);list.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        column->addWidget(&list,1);
        auto *bottom=new QHBoxLayout;bottom->addWidget(&favourite);bottom->addStretch();bottom->addWidget(&buttons);
        column->addLayout(bottom);
        setLayout(column);
        connect(&buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(&list,&QListWidget::itemDoubleClicked,this,[this]{accept();});
        connect(&list,&QListWidget::currentRowChanged,this,[this]{updateButtons();});
        connect(&search,&QLineEdit::textChanged,this,[this]{refresh(selected());});
        connect(&filter,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{refresh(selected());});
        connect(&sample,&QLineEdit::textChanged,this,[this]{updateSample();});
        connect(&favourite,&QPushButton::clicked,this,[this]{
            QString family=selected();
            if(family.isEmpty())return;
            if(!stars.removeAll(family))stars<<family;
            QSettings prefs(file,QSettings::IniFormat);prefs.setValue("favourites",stars);
            refresh(family);
        });
        updateSample();refresh(name);
    }
    void updateSample(){
        delegate.sample=sample.text().trimmed().isEmpty()?"Omega Vinyl  0123456789":sample.text().left(100);
        list.viewport()->update();
    }
    QString selected() const{return list.currentItem()?list.currentItem()->text():QString();}
    void updateButtons(){
        auto name=selected();
        buttons.button(QDialogButtonBox::Ok)->setEnabled(!name.isEmpty());
        favourite.setEnabled(!name.isEmpty());
        favourite.setText(stars.contains(name)?"Remove favourite":"Add favourite");
    }
    void refresh(QString current){
        QSignalBlocker block(list);list.clear();
        const auto &names=filter.currentIndex()==2?recent:available;
        int match=0;
        for(auto family:names){
            if(filter.currentIndex()==2&&!available.contains(family))continue;
            if(filter.currentIndex()==1&&!stars.contains(family))continue;
            if(!family.contains(search.text().trimmed(),Qt::CaseInsensitive))continue;
            if(family==current)match=list.count();
            auto *item=new QListWidgetItem(family,&list);item->setData(Qt::UserRole,stars.contains(family));
        }
        list.setCurrentRow(match);updateButtons();
    }
};
}
