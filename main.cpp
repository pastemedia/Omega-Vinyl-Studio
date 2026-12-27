#include <QtWidgets>
#include <functional>
#include <QPainterPathStroker>
#include <QJSEngine>
#include <QtSerialPort/QSerialPort>
#include <QtSerialPort/QSerialPortInfo>
#define NANOSVG_IMPLEMENTATION
#include <nanosvg.h>
#include <memory>
#include <cmath>

static QString script(const QString &name){
    QFile f(name);
    if(!f.open(QIODevice::ReadOnly)) qFatal("Missing engine");
    return QString::fromUtf8(f.readAll());
}
using Shape=QGraphicsPathItem;
struct Canvas:QGraphicsView {
    std::function<void()> changed;
    using QGraphicsView::QGraphicsView;
    std::function<void(QPointF)> click;
    void mousePressEvent(QMouseEvent *e) override{
        if(click&&e->button()==Qt::LeftButton){click(mapToScene(e->pos()));e->accept();return;}
        QGraphicsView::mousePressEvent(e);
    }
    void wheelEvent(QWheelEvent *e) override {
        double k=e->angleDelta().y()>0?1.2:1/1.2;
        if(transform().m11()*k>.05&&transform().m11()*k<150)scale(k,k);
    }
    void mouseReleaseEvent(QMouseEvent *e) override{
        QGraphicsView::mouseReleaseEvent(e);
        changed();
    }
};
struct Studio:QMainWindow {
    QJSEngine js;
    QGraphicsScene scene;
    Canvas view{&scene};
    QDoubleSpinBox widthMM,heightMM,x,y,w,h,gap,angle;
    QSpinBox copies;
    QCheckBox mirror{"Mirror job"},weed{"3 mm weed border"};
    QListWidget layers;
    QColor ink{"#136f72"};
    QVector<QByteArray> history;
    int cursor=-1;
    bool busy=false;
    QString recovery=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/recovery.cutproj";
    void warn(QString s){QMessageBox::warning(this,"Omega Vinyl Studio",s);}
    QList<Shape*> items(bool selected=false){
        QList<Shape*> a;
        for(auto *i:scene.items(Qt::AscendingOrder))
            if(!selected||i->isSelected())a<<static_cast<Shape*>(i);
        return a;
    }
    Shape *add(QPainterPath p,QString label,QColor color={},bool select=true){
        auto *i=scene.addPath(p,QPen(QColor("#142b42"),0),color.isValid()?color:ink);
        i->setFlags(QGraphicsItem::ItemIsSelectable|QGraphicsItem::ItemIsMovable);
        i->setData(0,label);
        i->setSelected(select);
        return i;
    }
    QRectF bounds(){
        QRectF box;
        for(auto *i:items(true))box|=i->mapToScene(i->path()).boundingRect();
        return box;
    }
    void properties(){
        auto b=bounds();
        x.setValue(b.x());y.setValue(b.y());w.setValue(b.width());h.setValue(b.height());
    }
    void refresh(){
        QSignalBlocker block(layers);
        layers.clear();
        for(auto *i:items()){
            auto *row=new QListWidgetItem(i->data(0).toString(),&layers);
            row->setCheckState(i->isVisible()?Qt::Checked:Qt::Unchecked);
            row->setForeground(i->brush().color());
        }
        scene.setSceneRect(0,0,widthMM.value(),heightMM.value());
        properties();
        view.viewport()->update();
    }
    QByteArray state(){
        QByteArray b;
        QDataStream s(&b,QIODevice::WriteOnly);
        s.setVersion(QDataStream::Qt_5_13);
        s<<quint32(0x43555401)<<widthMM.value()<<heightMM.value()<<copies.value()
         <<gap.value()<<mirror.isChecked()<<weed.isChecked()<<int(items().size());
        for(auto *i:items())s<<i->path()<<i->pos()<<i->brush().color()<<i->data(0).toString()<<i->isVisible();
        return b;
    }
    bool save(QString file,const QByteArray &b){
        QSaveFile f(file);
        return f.open(QIODevice::WriteOnly)&&f.write(b)==b.size()&&f.commit();
    }
    void commit(){
        if(busy)return;
        auto b=state();
        if(cursor>=0&&history[cursor]==b){properties();return;}
        history.resize(cursor+1);history<<b;
        if(history.size()>50)history.removeFirst();
        cursor=history.size()-1;
        refresh();
        if(!save(recovery,b))statusBar()->showMessage("Recovery save failed");
    }
    void restore(QByteArray b){
        QDataStream s(b);s.setVersion(QDataStream::Qt_5_13);
        quint32 magic; double a,d,g;int n,count;bool m,v;
        s>>magic>>a>>d>>n>>g>>m>>v>>count;
        if(magic!=0x43555401||count<0||count>50000||s.status()!=QDataStream::Ok)return warn("Invalid project");
        struct Object{QPainterPath p;QPointF pos;QColor c;QString name;bool show;};
        QList<Object> objects;
        for(int j=0;j<count;j++){
            Object o;s>>o.p>>o.pos>>o.c>>o.name>>o.show;
            if(s.status()!=QDataStream::Ok||o.p.isEmpty())return warn("Damaged project");
            objects<<o;
        }
        busy=true;scene.clear();
        widthMM.setValue(a);heightMM.setValue(d);copies.setValue(n);gap.setValue(g);
        mirror.setChecked(m);weed.setChecked(v);
        for(auto &o:objects){
            auto *i=add(o.p,o.name,o.c,false);i->setPos(o.pos);i->setVisible(o.show);
        }
        busy=false;refresh();view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
    }
    void load(QString path){
        QFile f(path);
        if(!f.open(QIODevice::ReadOnly)||f.size()>64000000)return warn("Cannot read project");
        restore(f.readAll());commit();
    }
    void undo(int delta){
        if(cursor+delta<0||cursor+delta>=history.size())return;
        cursor+=delta;restore(history[cursor]);save(recovery,history[cursor]);
    }
    void place(QPainterPath p,QString label){
        if(p.isEmpty())return;
        scene.clearSelection();
        p.translate(QPointF(10,10)-p.boundingRect().topLeft());
        add(p,label);commit();
    }
    void editPath(bool create){
        Shape *source=nullptr;
        if(!create){
            if(items(true).size()!=1)return warn("Select one object");
            source=items(true).first();
        }
        QPainterPath path=create?QPainterPath():source->mapToScene(source->path());
        if(path.elementCount()>3000)return warn("Node editor limit is 3000 elements.");
        QDialog dlg(this);
        dlg.setWindowTitle(create?"Draw path":"Move nodes and curve handles");
        dlg.resize(820,620);
        QVBoxLayout layout(&dlg);
        layout.addWidget(new QLabel(create?"Click to add points. Curve adds two control points and an endpoint.":"Click a node, then click its new location. Orange points control curves."));
        QGraphicsScene local;local.setSceneRect(scene.sceneRect());
        Canvas editor(&local);editor.changed=[]{};layout.addWidget(&editor);
        QCheckBox curve("Curve for next three clicks"),closed("Close contour");
        if(create){layout.addWidget(&curve);layout.addWidget(&closed);}
        QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        layout.addWidget(&buttons);
        connect(&buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
        int picked=-1;
        QVector<QPointF> pending;
        auto redraw=[&]{
            local.clear();local.addRect(local.sceneRect(),QPen(Qt::lightGray,0));
            local.addPath(path,QPen(Qt::black,0));
            auto dot=[&](QPointF pt,QColor c){
                auto *mark=local.addEllipse(-4,-4,8,8,QPen(Qt::NoPen),QBrush(c));
                mark->setFlag(QGraphicsItem::ItemIgnoresTransformations);mark->setPos(pt);
            };
            for(int k=0;k<path.elementCount();k++){
                auto a=path.elementAt(k);
                bool handle=a.isCurveTo()||(a.type==QPainterPath::CurveToDataElement&&k>0&&path.elementAt(k-1).isCurveTo());
                dot(QPointF(a.x,a.y),QColor(k==picked?"red":handle?"orange":"teal"));
            }
            for(auto pt:pending)dot(pt,Qt::red);
        };
        editor.click=[&](QPointF p){
            if(create){
                if(!path.elementCount())path.moveTo(p);
                else if(curve.isChecked()||!pending.isEmpty()){
                    pending<<p;
                    if(pending.size()==3){path.cubicTo(pending[0],pending[1],pending[2]);pending.clear();}
                }else path.lineTo(p);
                buttons.button(QDialogButtonBox::Ok)->setEnabled(pending.isEmpty()&&!path.isEmpty());
            }else if(picked<0){
                double best=10/editor.transform().m11();
                for(int k=0;k<path.elementCount();k++){
                    auto a=path.elementAt(k);
                    double distance=QLineF(QPointF(a.x,a.y),p).length();
                    if(distance<best){picked=k;best=distance;}
                }
            }else{
                int first=picked,last=picked;
                while(first>0&&!path.elementAt(first).isMoveTo())--first;
                while(last+1<path.elementCount()&&!path.elementAt(last+1).isMoveTo())++last;
                auto a=path.elementAt(first),b=path.elementAt(last);
                if((picked==first||picked==last)&&a.x==b.x&&a.y==b.y){
                    path.setElementPositionAt(first,p.x(),p.y());path.setElementPositionAt(last,p.x(),p.y());
                }else path.setElementPositionAt(picked,p.x(),p.y());
                picked=-1;
            }
            redraw();
        };
        redraw();
        QTimer::singleShot(0,&dlg,[&]{editor.fitInView(local.sceneRect(),Qt::KeepAspectRatio);});
        if(dlg.exec()!=QDialog::Accepted||path.isEmpty())return;
        if(closed.isChecked())path.closeSubpath();
        if(source){source->setPos(0,0);source->setPath(path);}
        else{scene.clearSelection();add(path,"Pen");}
        commit();
    }
    void combine(int op){
        auto list=items(true);if(list.size()<2)return;
        QPainterPath result;
        for(auto *i:list){
            auto p=i->mapToScene(i->path());
            if(i==list.first())result=p;
            else if(op==0)result=result.united(p);
            else if(op==1)result=result.subtracted(p);
            else result=result.intersected(p);
        }
        if(result.isEmpty())return warn("Empty result");
        for(auto *i:list)delete i;
        add(result,"Combined");commit();
    }
    void importArt(){
        QString file=QFileDialog::getOpenFileName(this,"Import",{},"Artwork (*.svg *.png *.jpg *.jpeg *.bmp)");
        if(file.isEmpty())return;
        if(file.endsWith(".svg",Qt::CaseInsensitive)){
            QFile f(file);if(!f.open(QIODevice::ReadOnly)||f.size()>16000000)return warn("Cannot read SVG");
            auto data=f.readAll();
            std::unique_ptr<NSVGimage,decltype(&nsvgDelete)> img(nsvgParse(data.data(),"mm",96),nsvgDelete);
            if(!img||!img->shapes)return warn("No SVG paths. Outline text first.");
            scene.clearSelection();
            for(auto *a=img->shapes;a;a=a->next){
                if(!(a->flags&NSVG_FLAGS_VISIBLE))continue;
                QPainterPath p;
                p.setFillRule(a->fillRule==NSVG_FILLRULE_EVENODD?Qt::OddEvenFill:Qt::WindingFill);
                for(auto *b=a->paths;b;b=b->next){
                    auto *t=b->pts;p.moveTo(t[0],t[1]);
                    for(int k=1;k+2<b->npts;k+=3){
                        auto *r=t+2*k;p.cubicTo(r[0],r[1],r[2],r[3],r[4],r[5]);
                    }
                    if(b->closed)p.closeSubpath();
                }
                if(!p.isEmpty())add(p,"SVG")->setPos(10,10);
            }
            commit();return;
        }
        QImage im(file);if(im.isNull())return warn("Image unreadable");
        bool ok;
        int threshold=QInputDialog::getInt(this,"Trace dark pixels","Threshold",128,1,255,1,&ok);
        if(!ok)return;
        if(im.width()>1200||im.height()>1200)im=im.scaled(1200,1200,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        QVariantList rows;
        for(int j=0;j<im.height();j++){
            QString row;
            for(int k=0;k<im.width();k++){
                auto c=im.pixelColor(k,j);
                row+=(255-(255-qGray(c.rgb()))*c.alpha()/255<threshold?'1':'0');
            }
            rows<<row;
        }
        auto r=js.globalObject().property("trace").call({js.toScriptValue(rows)});
        if(r.isError())return warn(r.toString());
        QPainterPath path;
        for(auto loop:r.toVariant().toList()){
            QPolygonF poly;
            for(auto pt:loop.toList()){
                auto a=pt.toList();poly<<QPointF(a[0].toDouble(),a[1].toDouble())*(100.0/im.width());
            }
            path.addPolygon(poly);path.closeSubpath();
        }
        if(path.isEmpty())return warn("No dark areas");
        place(path,"Trace");
    }

    void transmit(QByteArray bytes){
        QStringList ports;
        for(auto port:QSerialPortInfo::availablePorts())ports<<port.portName();
        if(ports.isEmpty())return warn("No serial ports found");
        bool ok;
        auto port=QInputDialog::getItem(this,"Generic HP-GL","Port",ports,0,false,&ok);
        if(!ok)return;
        auto baud=QInputDialog::getItem(this,"8N1, no handshake","Baud rate",{"9600","19200","38400","57600","115200"},0,false,&ok);
        if(!ok)return;
        if(QMessageBox::question(this,"Confirm physical cut",
          "Send to "+port+" at "+baud+" baud? Confirm HP-GL, 40 units/mm, lower-left origin, 8N1, no flow control, media clearance and device force. The cutter may move immediately. Use its stop button if needed.",
          QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        QSerialPort device;
        device.setPortName(port);
        if(!device.setBaudRate(baud.toInt())||!device.open(QIODevice::WriteOnly))return warn(device.errorString());
        QProgressDialog progress("Sending job. Stop on the machine to halt buffered motion.","Stop sending",0,bytes.size(),this);
        progress.setWindowModality(Qt::ApplicationModal);
        progress.setMinimumDuration(0);
        for(int pos=0;pos<bytes.size();){
            progress.setValue(pos);
            QCoreApplication::processEvents();
            if(progress.wasCanceled()){device.clear(QSerialPort::Output);return warn("Transfer stopped. Check the cutter before restarting.");}
            auto block=bytes.mid(pos,256);
            if(device.write(block)!=block.size())return warn("Write failed. Check for a partial cut.");
            while(device.bytesToWrite()>0)
                if(!device.waitForBytesWritten(3000))return warn("Transfer interrupted. Check for a partial cut.");
            pos+=block.size();
        }
        progress.setValue(bytes.size());
        QMessageBox::information(this,"Transfer","Bytes sent. Check completion at the cutter.");
    }
    void preview(){
        QVariantList input;
        for(auto *i:items())if(i->isVisible()){
            auto p=i->mapToScene(i->path());
            for(auto poly:p.toSubpathPolygons(QTransform::fromScale(20,20))){
                QVariantList line;
                for(auto pt:poly)line.append(QVariant(QVariantList{pt.x()/20,pt.y()/20}));
                input.append(QVariant(line));
            }
        }
        auto result=js.globalObject().property("prepare").call({js.toScriptValue(input),widthMM.value(),heightMM.value(),
              copies.value(),gap.value(),mirror.isChecked(),weed.isChecked(),40});
        if(result.isError())return warn(result.toString());
        auto bytes=result.property("hpgl").toString().toLatin1();
        QDialog dialog(this);dialog.setWindowTitle("Cut preview | HP-GL 40 units/mm");dialog.resize(850,580);
        QVBoxLayout layout(&dialog);
        auto paths=result.property("paths").toVariant().toList();
        layout.addWidget(new QLabel(QString("%1 paths   |   %2 open contours   |   %3 duplicates removed   |   Origin at lower left")
            .arg(paths.size()).arg(result.property("open").toInt()).arg(result.property("duplicates").toInt())));
        QGraphicsScene sim;
        sim.setSceneRect(scene.sceneRect());
        QGraphicsView screen(&sim);screen.setRenderHint(QPainter::Antialiasing);
        layout.addWidget(&screen);
        sim.addRect(sim.sceneRect(),QPen(Qt::gray,0));
        QPainterPath motion,cut,travel;
        QPointF last(0,heightMM.value());motion.moveTo(last);
        for(auto line:paths){
            bool first=true;
            for(auto pt:line.toList()){
                auto a=pt.toList();
                QPointF next(a[0].toDouble()/40,heightMM.value()-a[1].toDouble()/40);
                if(first){travel.moveTo(last);travel.lineTo(next);cut.moveTo(next);}
                else cut.lineTo(next);
                first=false;motion.lineTo(next);last=next;
            }
        }
        sim.addPath(travel,QPen(QColor("#db9158"),0,Qt::DashLine));
        sim.addPath(cut,QPen(QColor("#047673"),0));
        auto *head=sim.addEllipse(-4,-4,8,8,QPen(Qt::NoPen),QBrush(Qt::red));
        head->setFlag(QGraphicsItem::ItemIgnoresTransformations);
        head->setPos(0,heightMM.value());
        QSlider slider(Qt::Horizontal);slider.setRange(0,1000);layout.addWidget(&slider);
        double length=motion.length();
        connect(&slider,&QSlider::valueChanged,[&](int t){head->setPos(motion.pointAtPercent(motion.percentAtLength(t*length/1000)));});
        QTimer clock;
        connect(&clock,&QTimer::timeout,[&]{slider.setValue(slider.value()+2);if(slider.value()==1000)clock.stop();});
        auto *bar=new QDialogButtonBox;layout.addWidget(bar);
        auto button=[&](QString title,auto fn){connect(bar->addButton(title,QDialogButtonBox::ActionRole),&QPushButton::clicked,fn);};
        button("Play / pause",[&]{if(clock.isActive())clock.stop();else{if(slider.value()==1000)slider.setValue(0);clock.start(25);}});
        button("Export PLT",[&]{
            auto name=QFileDialog::getSaveFileName(&dialog,"Save HP-GL","job.plt","Plotter (*.plt)");
            if(!name.isEmpty()&&!save(name,bytes))warn("Cannot save PLT");
        });
        button("Send once...",[&]{clock.stop();dialog.accept();});
        button("Close",[&]{dialog.reject();});
        QTimer::singleShot(0,&dialog,[&]{screen.fitInView(sim.sceneRect(),Qt::KeepAspectRatio);});
        if(dialog.exec()==QDialog::Accepted)transmit(bytes);
    }
    Studio(){
        setWindowTitle("Omega Vinyl Studio   /   Vinyl workshop");resize(1240,780);
        auto run=js.evaluate(script(":/engine.js"));
        if(run.isError())qFatal("Engine load failed");
        QDir().mkpath(QFileInfo(recovery).absolutePath());
        setCentralWidget(&view);
        view.setRenderHint(QPainter::Antialiasing);
        view.setDragMode(QGraphicsView::RubberBandDrag);
        view.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        view.changed=[this]{commit();};
        connect(&scene,&QGraphicsScene::selectionChanged,this,[this]{if(!busy)properties();});
        auto *dock=new QDockWidget("Production",this);
        auto *panel=new QWidget;
        auto *form=new QFormLayout(panel);
        dock->setWidget(panel);addDockWidget(Qt::RightDockWidgetArea,dock);
        for(auto *box:{&widthMM,&heightMM,&w,&h,&gap,&x,&y}){
            box->setRange(0,50000);box->setSuffix(" mm");box->setKeyboardTracking(false);
        }
        widthMM.setMinimum(1);heightMM.setMinimum(1);
        widthMM.setValue(610);heightMM.setValue(420);gap.setValue(5);
        x.setMinimum(-50000);y.setMinimum(-50000);
        copies.setRange(1,500);angle.setRange(-360,360);
        form->addRow("Media width",&widthMM);form->addRow("Length",&heightMM);
        form->addRow("X",&x);form->addRow("Y",&y);form->addRow("Width",&w);form->addRow("Height",&h);
        form->addRow("Rotate by",&angle);
        auto *apply=new QPushButton("Apply to selection");form->addRow(apply);
        connect(apply,&QPushButton::clicked,[this]{
            auto b=bounds();
            if((b.width()&&w.value()==0)||(b.height()&&h.value()==0))return;
            QTransform t;t.translate(x.value(),y.value());t.rotate(angle.value());
            t.scale(b.width()?w.value()/b.width():1,b.height()?h.value()/b.height():1);
            t.translate(-b.x(),-b.y());
            for(auto *i:items(true)){auto p=t.map(i->mapToScene(i->path()));i->setPos(0,0);i->setPath(p);}
            angle.setValue(0);commit();
        });
        form->addRow(new QLabel("Objects / cut visibility"));form->addRow(&layers);
        connect(&layers,&QListWidget::itemChanged,[this](QListWidgetItem *row){
            auto *i=items().at(layers.row(row));i->setVisible(row->checkState()==Qt::Checked);
            QTimer::singleShot(0,this,[this]{commit();});
        });
        connect(&layers,&QListWidget::itemClicked,[this](QListWidgetItem *row){
            scene.clearSelection();items().at(layers.row(row))->setSelected(true);
        });
        form->addRow("Copies across",&copies);form->addRow("Spacing",&gap);form->addRow(&mirror);form->addRow(&weed);
        for(auto *box:{&widthMM,&heightMM,&gap})connect(box,&QDoubleSpinBox::editingFinished,[this]{commit();});
        connect(&copies,&QSpinBox::editingFinished,[this]{commit();});
        for(auto *box:{&mirror,&weed})connect(box,&QCheckBox::clicked,[this]{commit();});
        auto *go=new QPushButton("Preview and cut");go->setStyleSheet("background:#087870;color:white;padding:12px;font-weight:bold");
        form->addRow(go);connect(go,&QPushButton::clicked,[this]{preview();});
        auto *bar=addToolBar("File");
        auto action=[&](QString title,auto fn,QString key=QString()){
            auto *a=bar->addAction(title);connect(a,&QAction::triggered,this,fn);
            if(!key.isEmpty())a->setShortcut(QKeySequence(key));
        };
        action("New",[this]{scene.clear();commit();},"Ctrl+N");
        action("Open",[this]{auto f=QFileDialog::getOpenFileName(this,"Open",{},"Project (*.cutproj)");if(!f.isEmpty())load(f);},"Ctrl+O");
        action("Save as",[this]{auto f=QFileDialog::getSaveFileName(this,"Save","design.cutproj","Project (*.cutproj)");if(!f.isEmpty()&&!save(f,state()))warn("Save failed");},"Ctrl+S");
        action("Import / Trace",[this]{importArt();},"Ctrl+I");
        action("Undo",[this]{undo(-1);},"Ctrl+Z");action("Redo",[this]{undo(1);},"Ctrl+Y");
        action("Fit",[this]{view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);},"Ctrl+0");
        action("Duplicate",[this]{
            auto list=items(true);scene.clearSelection();
            for(auto *i:list)add(i->path(),i->data(0).toString(),i->brush().color())->setPos(i->pos()+QPointF(5,5));
            commit();
        },"Ctrl+D");
        action("Delete",[this]{qDeleteAll(items(true));commit();},"Delete");
        addToolBarBreak();bar=addToolBar("Artwork");
        action("Pen",[this]{editPath(true);});
        action("Nodes",[this]{editPath(false);});
        action("Rectangle",[this]{QPainterPath p;p.addRect(0,0,100,50);place(p,"Rectangle");});
        action("Ellipse",[this]{QPainterPath p;p.addEllipse(0,0,60,60);place(p,"Ellipse");});
        action("Text",[this]{
            bool ok;auto label=QInputDialog::getText(this,"Text to outlines","Lettering",QLineEdit::Normal,{},&ok);
            if(!ok||label.isEmpty())return;
            auto font=QFontDialog::getFont(&ok,this);if(!ok)return;
            font.setPixelSize(40);QPainterPath p;p.addText(0,0,font,label);place(p,label);
        });
        action("Colour",[this]{
            auto c=QColorDialog::getColor(ink,this);if(!c.isValid())return;
            ink=c;for(auto *i:items(true))i->setBrush(c);commit();
        });
        action("Weld",[this]{combine(0);});action("Subtract",[this]{combine(1);});action("Intersect",[this]{combine(2);});
        action("Offset",[this]{
            bool ok;double mm=QInputDialog::getDouble(this,"Offset","Distance (mm)",2,-100,100,2,&ok);
            if(!ok||!mm)return;
            QPainterPathStroker stroke;stroke.setWidth(2*std::abs(mm));stroke.setJoinStyle(Qt::RoundJoin);
            for(auto *i:items(true)){
                auto p=i->path(),edge=stroke.createStroke(p);
                auto result=mm>0?p.united(edge):p.subtracted(edge);
                if(!result.isEmpty())i->setPath(result);
            }
            commit();
        });
        statusBar()->showMessage("Millimetres | Drag to move or select | Ctrl-click for multiple objects | Wheel to zoom");
        refresh();
        QTimer::singleShot(0,this,[this]{
            view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
            if(QFile::exists(recovery)&&QMessageBox::question(this,"Recovery","Reopen previous workspace?")==QMessageBox::Yes)load(recovery);
            else commit();
        });
    }
    ~Studio(){busy=true;disconnect(&scene,nullptr,this,nullptr);view.setScene(nullptr);}
};
int main(int argc,char **argv){
    QApplication app(argc,argv);
    if(app.arguments().contains("--test")){
        QJSEngine js;
        auto r=js.evaluate(script(":/engine.js")+"\n"+script(":/tests.js"));
        if(r.isError()){qWarning()<<r.toString();return 1;}
        if(!r.toBool())return 1;
        QTemporaryDir scratch;
        if(!scratch.isValid())return 2;
        Studio window;
        window.recovery=scratch.filePath("test.cutproj");
        window.show();
        app.processEvents();
        QPainterPath rect;
        rect.addRect(0,0,50,25);
        window.place(rect,"Rectangle");
        auto original=window.state();
        window.place(rect,"Copy");
        window.undo(-1);
        if(window.state()!=original||window.items().size()!=1)return 3;
        window.scene.clear();
        window.load(window.recovery);
        if(window.state()!=original)return 4;
        bool valid=false;
        QTimer::singleShot(50,&window,[&]{
            auto *dialog=qobject_cast<QDialog*>(app.activeModalWidget());
            if(dialog){
                for(auto *label:dialog->findChildren<QLabel*>())
                    if(label->text().startsWith("1 paths")&&label->text().contains("0 open"))valid=true;
                dialog->reject();
            }
        });
        window.preview();
        return valid?0:5;
    }
    QApplication::setStyle("Fusion");
    Studio studio;studio.show();return app.exec();
}
