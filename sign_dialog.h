#pragma once
#include "sign_engine.h"

namespace signs {
struct Preview:QWidget {
    Result result;
    QTransform screen;
    QPointF grips[6];
    int drag=-1;
    std::function<void(int,QPointF)> change;
    Preview(){setMinimumSize(440,320);setMouseTracking(true);}
    void paintEvent(QPaintEvent *) override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(),QColor("#e6ecf2"));
        if(!result.object.active())return;
        auto &warp=result.warp;
        auto box=material::bounds(result.object.art);
        for(int i=0;i<6;++i){
            double x=i>=4?.5:(i==1||i==2?1.:0.);
            grips[i]=warp.map(x,i==2||i==3||i==5?1.:0.);
            box|=QRectF(grips[i],QSizeF(.01,.01));
        }
        if(drag<0){
            double scale=qMin((width()-76)/box.width(),(height()-76)/box.height());
            screen=QTransform();screen.translate(width()/2.,height()/2.);
            screen.scale(scale,scale);screen.translate(-box.center().x(),-box.center().y());
        }
        p.setTransform(screen);
        for(auto &part:result.object.art)p.fillPath(part.path,part.colour);
        p.resetTransform();
        p.setPen(QPen(QColor("#316fbe"),1,Qt::DashLine));
        for(int j:{0,1}){
            QPainterPath arc;arc.moveTo(screen.map(warp.map(0,j)));
            for(int i=1;i<=64;++i)arc.lineTo(screen.map(warp.map(i/64.,j)));
            p.drawPath(arc);
        }
        for(int j:{0,1})p.drawLine(screen.map(grips[j]),screen.map(grips[3-j]));
        for(int i=0;i<6;i++){
            auto q=screen.map(grips[i]);
            p.setPen(QPen(Qt::white,2));p.setBrush(QColor(i<4?"#225eac":"#cc531c"));
            if(i<4)p.drawRect(QRectF(q-QPointF(6,6),QSizeF(12,12)));
            else p.drawEllipse(q,7,7);
        }
    }
    int hit(QPointF p) const{
        if(result.object.active())for(int i=0;i<6;++i)if(QLineF(p,screen.map(grips[i])).length()<11)return i;
        return -1;
    }
    void mousePressEvent(QMouseEvent *e) override{if(e->button()==Qt::LeftButton)drag=hit(e->pos());}
    void mouseReleaseEvent(QMouseEvent *) override{drag=-1;update();}
    void mouseMoveEvent(QMouseEvent *e) override{
        if(drag<0){setCursor(hit(e->pos())>=0?Qt::SizeAllCursor:Qt::ArrowCursor);return;}
        auto q=screen.inverted().map(e->pos());
        auto &w=result.warp;
        QPointF uv(q.x()/w.size.width(),q.y()/w.size.height());
        change(drag,drag<4?uv:w.perspective.inverted().map(uv));
    }
};
struct Dialog:QDialog {
    Style model;
    Preview preview;
    QComboBox presets,frame,join;
    QLineEdit text;
    QFontComboBox family;
    QCheckBox bold{"Bold"},italic{"Italic"};
    QDoubleSpinBox size,top,bottom,inner,outer,gap,widthIn,dx,dy,padding,rim;
    QPushButton swatches[InkCount];
    QLabel status;
    QDialogButtonBox buttons{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    QTimer delay;
    bool loading=false,graphic=false;
    QString shownFont;
    Dialog(Style input,QWidget *parent):QDialog(parent),model(input){
        graphic=input.text.isEmpty()&&!input.source.isEmpty();
        setWindowTitle("Sign designer   /   Omega Vinyl Studio");resize(1060,640);
        auto *grid=new QGridLayout(this);grid->setColumnStretch(0,1);grid->setRowStretch(1,1);
        auto *bar=new QHBoxLayout;
        bar->addWidget(new QLabel("TEMPLATE"));
        presets.addItems({"Custom","Shopfront","Vehicle lettering","Race number","Heritage plaque","Oval badge"});
        bar->addWidget(&presets);bar->addStretch();
        auto *reset=new QPushButton("Reset distortion");bar->addWidget(reset);
        grid->addLayout(bar,0,0);grid->addWidget(&preview,1,0);
        grid->addWidget(new QLabel("Drag blue squares for perspective and orange circles for the envelope."),2,0);
        auto *side=new QVBoxLayout;grid->addLayout(side,0,1,3,1);
        auto *title=new QLabel(graphic?"VECTOR ARTWORK":"LETTERING");
        title->setStyleSheet("background:#19334c;color:white;padding:9px;font-weight:bold;");side->addWidget(title);
        if(!graphic){
            text.setMaxLength(256);side->addWidget(&text);family.setMaximumWidth(340);side->addWidget(&family);
            auto *font=new QHBoxLayout;side->addLayout(font);
            font->addWidget(&size);font->addWidget(&bold);font->addWidget(&italic);
        }else side->addWidget(new QLabel("Effects use the selected closed path."));
        auto *tabs=new QTabWidget;tabs->setMinimumWidth(340);side->addWidget(tabs,1);
        auto page=[&](QString name){
            auto *host=new QWidget;tabs->addTab(host,name);return new QFormLayout(host);
        };
        auto *shape=page("Shape"),*details=page("Inline / frame"),*palette=page("Vinyl");
        auto spin=[&](QDoubleSpinBox &box,double lo,double hi,QString unit=" mm"){
            box.setRange(lo,hi);box.setSuffix(unit);box.setSingleStep(unit==" mm"?.25:1);
            box.setKeyboardTracking(false);
            connect(&box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{schedule();});
        };
        spin(size,1,1000);spin(top,-75,75," %");spin(bottom,-75,75," %");
        for(auto *b:{&inner,&outer,&gap,&widthIn,&padding})spin(*b,0,100);
        spin(dx,-100,100);spin(dy,-100,100);spin(rim,.1,100);
        shape->addRow("Top bend",&top);shape->addRow("Bottom bend",&bottom);
        shape->addRow("First outline",&inner);shape->addRow("Second outline",&outer);
        join.addItems({"Round","Mitre","Bevel"});shape->addRow("Corner join",&join);
        shape->addRow("Extrusion X",&dx);shape->addRow("Extrusion Y",&dy);
        details->addRow("Inline inset",&gap);details->addRow("Inline width",&widthIn);
        frame.addItems({"None","Rounded","Double rail","Clipped corners","Oval"});
        details->addRow("Frame",&frame);details->addRow("Padding",&padding);details->addRow("Border width",&rim);
        details->addRow(new QLabel("Zero inline width disables the inline.\nUse a test cut for small details."));
        QStringList labels={"Face","First outline","Second outline","Extrusion","Inline","Frame"};
        for(int i=0;i<InkCount;++i){
            palette->addRow(labels[i],&swatches[i]);
            connect(&swatches[i],&QPushButton::clicked,this,[this,i]{
                auto c=QColorDialog::getColor(model.inks[i],this);
                if(c.isValid()){model.inks[i]=c;chips();schedule();}
            });
        }
        grid->addWidget(&status,3,0);grid->addWidget(&buttons,3,1);
        status.setWordWrap(true);status.setStyleSheet("background:#19334c;color:white;padding:9px;");
        buttons.button(QDialogButtonBox::Ok)->setText("Apply sign");
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(&buttons,&QDialogButtonBox::accepted,this,[this]{if(preview.result.object.active()&&!delay.isActive())accept();});
        connect(&text,&QLineEdit::textChanged,this,[this]{schedule();});
        connect(&family,&QFontComboBox::currentFontChanged,this,[this]{schedule();});
        for(auto *b:{&bold,&italic})connect(b,&QCheckBox::toggled,this,[this]{schedule();});
        for(auto *box:{&join,&frame})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{schedule();});
        connect(&presets,QOverload<int>::of(&QComboBox::activated),this,[this](int i){if(i)applyPreset(i);});
        connect(reset,&QPushButton::clicked,this,[this]{
            read();Style plain;for(int i=0;i<4;++i)model.corners[i]=plain.corners[i];
            model.top=model.bottom=0;presets.setCurrentIndex(0);load();
        });
        preview.change=[this](int i,QPointF p){
            if(delay.isActive())calculate();
            Style candidate=model;
            if(i<4)candidate.corners[i]={qBound(-.6,p.x(),1.6),qBound(-.9,p.y(),1.9)};
            else if(i==4)candidate.top=qBound(-.75,p.y(),.75);
            else candidate.bottom=qBound(-.75,p.y()-1,.75);
            Warp check;
            if(!check.setup(candidate))return;
            model=candidate;presets.setCurrentIndex(0);loading=true;top.setValue(100*model.top);bottom.setValue(100*model.bottom);loading=false;calculate();
        };
        delay.setSingleShot(true);connect(&delay,&QTimer::timeout,this,[this]{calculate();});
        load();
    }
    void chips(){
        for(int i=0;i<InkCount;++i){
            QColor c=model.inks[i];swatches[i].setText(c.name().toUpper());
            swatches[i].setStyleSheet(QString("background:%1;color:%2;padding:6px;border:1px solid #aabaca;").arg(c.name(),c.lightness()>135?"#182b40":"white"));
        }
    }
    void load(){
        loading=true;
        text.setText(model.text);family.setCurrentFont(QFont(model.family));shownFont=family.currentFont().family();bold.setChecked(model.bold);italic.setChecked(model.italic);
        size.setValue(model.size);top.setValue(model.top*100);bottom.setValue(model.bottom*100);
        inner.setValue(model.inner);outer.setValue(model.outer);gap.setValue(model.inlineGap);widthIn.setValue(model.inlineWidth);
        dx.setValue(model.dx);dy.setValue(model.dy);padding.setValue(model.padding);rim.setValue(model.rim);
        join.setCurrentIndex(model.join);frame.setCurrentIndex(model.frame);chips();
        loading=false;calculate();
    }
    void read(){
        if(!graphic){
            auto font=family.currentFont().family();
            if(model.text!=text.text()||shownFont!=font||model.size!=size.value()||model.bold!=bold.isChecked()||model.italic!=italic.isChecked())
                model.source=Path();
            if(model.source.isEmpty())model.family=font;
            shownFont=font;model.text=text.text();model.bold=bold.isChecked();model.italic=italic.isChecked();model.size=size.value();
        }
        model.top=top.value()/100;model.bottom=bottom.value()/100;
        model.inner=inner.value();model.outer=outer.value();model.inlineGap=gap.value();model.inlineWidth=widthIn.value();
        model.dx=dx.value();model.dy=dy.value();model.padding=padding.value();model.rim=rim.value();
        model.frame=frame.currentIndex();model.join=join.currentIndex();
    }
    void schedule(){
        if(loading)return;
        presets.setCurrentIndex(0);
        buttons.button(QDialogButtonBox::Ok)->setEnabled(false);delay.start(110);
    }
    void calculate(){
        delay.stop();read();
        auto next=signs::render(model);
        bool ok=next.error.isEmpty();
        if(ok){
            model.source=next.object.style.source;
            auto box=material::bounds(next.object.art);
            status.setText(QString("%1 × %2 mm    /    %3 layers    /    Full vinyl backings").arg(box.width(),0,'f',2).arg(box.height(),0,'f',2).arg(next.object.art.size()));
            if(!graphic&&shownFont.compare(model.family,Qt::CaseInsensitive)!=0)
                status.setText(status.text()+"\nUsing saved glyphs. Text edits will use the displayed font.");
            preview.result=next;
        }else status.setText(next.error);
        buttons.button(QDialogButtonBox::Ok)->setEnabled(ok);
        preview.update();
    }
    void applyPreset(int i){
        read();Style s;
        s.text=model.text;s.family=model.family;s.size=model.size;
        if(graphic)s.source=model.source;
        if(i==2){
            s.frame=0;s.italic=true;s.top=s.bottom=0;s.corners[0]={.08,.08};s.corners[3]={0,.93};
            s.corners[2]={.92,1};s.inks[Face]=QColor("#bb3326");s.inks[Depth]=QColor("#283d55");
        }else if(i==3){
            s.italic=true;s.top=s.bottom=0;s.frame=0;s.join=1;s.dx=6;s.dy=3;s.inner=2;s.outer=3;
            s.inks[Face]=QColor("#f7b51d");s.inks[Inner]=QColor("#1d3042");s.inks[Outer]=Qt::white;
        }else if(i==4){
            s.frame=3;s.top=-.32;s.bottom=.12;s.dx=s.dy=0;s.inks[Face]=QColor("#783d27");s.inks[Outer]=QColor("#bd8838");
        }else if(i==5){
            s.frame=4;s.dx=s.dy=0;s.bottom=.22;s.inner=s.outer=0;s.rim=3;
        }
        model=s;load();
    }
};
}
