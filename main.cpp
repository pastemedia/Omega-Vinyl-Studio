#include <QtWidgets>
#include "connectivity.h"
#include "communication.h"
#include "spool_dialog.h"
#include "material_dialog.h"
#include "material_tests.h"
#include "production_dialog.h"
#include "production_tests.h"
#include "release_tests.h"
#include "sticker_dialog.h"
#include "sticker_tests.h"
#include "trace_dialog.h"
#include "batch_trace.h"
#include "vector_import.h"
#include "page_import.h"
#include "import_tests.h"
#include <functional>
#include <QPainterPathStroker>
#include <QJSEngine>
#include "plotter.h"
#include "roll_check.h"
#include "driver_bench.h"
#include "driver_review.h"
#include "jog.h"
#include "registration_head.h"
#include "console.h"
#include "run_setup.h"
#include "arc_sign.h"
#include "udisk.h"
#include <QtNetwork/QTcpServer>
#include <QtNetwork/QTcpSocket>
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
#include "type_dialog.h"
#include "design.h"
#include "symbol_library.h"
#include "vector_edit.h"
#include "cleanup_dialog.h"
#include "export_dialog.h"
#include "layout_dialog.h"
#include "project_library.h"
#include "sign_dialog.h"
#include "vinyl_dialog.h"
#include "production_roll.h"
#include "cutplot.h"
struct Shape:QGraphicsPathItem {
    using QGraphicsPathItem::QGraphicsPathItem;
    lettering::Object type;
    signs::Object sign;
    bool layered() const{return type.active()||sign.active();}
    material::Art layers() const{return sign.active()?sign.layers(brush().color()):type.layers(brush().color());}
    QUuid batch;
    bool locked=false,centreline=false;
    void lock(bool on){
        locked=on;
        if(on)setSelected(false);
        setFlag(ItemIsSelectable,!on);setFlag(ItemIsMovable,!on);
        setAcceptedMouseButtons(on?Qt::NoButton:Qt::AllButtons);
    }
    void paint(QPainter *p,const QStyleOptionGraphicsItem *option,QWidget *widget) override{
        if(centreline){
            p->save();p->setPen(QPen(brush().color(),0));p->setBrush(Qt::NoBrush);p->drawPath(path());p->restore();return;
        }
        if(!layered())return QGraphicsPathItem::paint(p,option,widget);
        p->save();
        if(sign.active()){
            for(int i=0;i<sign.art.size();++i)p->fillPath(sign.art[i].path,i==sign.face?brush().color():sign.art[i].colour);
        }else type.draw(p,brush().color());
        if(isSelected()){
            p->setPen(QPen(QColor("#167b96"),0,Qt::DashLine));p->setBrush(Qt::NoBrush);
            p->drawRect(path().boundingRect());
        }
        p->restore();
    }
};
struct Canvas:QGraphicsView {
    std::function<void()> changed;
    using QGraphicsView::QGraphicsView;
    std::function<void(QPointF)> click,drag,release;
    void mouseMoveEvent(QMouseEvent *e) override{
        if(drag&&(e->buttons()&Qt::LeftButton)){drag(mapToScene(e->pos()));return;}
        QGraphicsView::mouseMoveEvent(e);
    }
    void mousePressEvent(QMouseEvent *e) override{
        if(click&&e->button()==Qt::LeftButton){click(mapToScene(e->pos()));e->accept();return;}
        QGraphicsView::mousePressEvent(e);
    }
    void wheelEvent(QWheelEvent *e) override {
        double k=e->angleDelta().y()>0?1.2:1/1.2;
        if(transform().m11()*k>.05&&transform().m11()*k<150)scale(k,k);
    }
    void mouseReleaseEvent(QMouseEvent *e) override{
        if(release&&e->button()==Qt::LeftButton){release(mapToScene(e->pos()));return;}
        QGraphicsView::mouseReleaseEvent(e);
        changed();
    }
};
#include "node_editor.h"
#include "bezier_pen.h"
#include "shape_studio.h"
#include "shape_builder.h"
#include "stencil.h"
#include "rhinestones.h"
#include "halftone.h"
#include "code_dialog.h"
#include "label_dialog.h"
#include "print_studio.h"
#include "workspace.h"
#include "navigation.h"
struct Studio:QMainWindow {
    QJSEngine js;
    QGraphicsScene scene;
    Workspace view{&scene};
    QDoubleSpinBox widthMM,heightMM,x,y,w,h,gap,angle;
    QSpinBox copies;
    QCheckBox mirror{"Mirror job"},weed{"3 mm weed border"};
    QListWidget layers;
    QColor ink{"#136f72"};
    QVector<QByteArray> history;
    int cursor=-1;
    bool busy=false;
    QString recovery=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/recovery.cutproj";
    void warn(QString s){if(testingUI()){qWarning()<<s;return;}QMessageBox::warning(this,"Omega Vinyl Studio",s);}
    QList<Shape*> items(bool selected=false){
        QList<Shape*> a;
        for(auto *i:scene.items(Qt::AscendingOrder))
            if(!selected||i->isSelected())a<<static_cast<Shape*>(i);
        return a;
    }
    Shape *add(QPainterPath p,QString label,QColor color={},bool select=true){
        auto *i=new Shape(p);
        i->setPen(QPen(QColor("#142b42"),0));i->setBrush(color.isValid()?color:ink);scene.addItem(i);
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
        context();
        auto b=bounds();
        x.setValue(b.x());y.setValue(b.y());w.setValue(b.width());h.setValue(b.height());
    }
    void refresh(){
        resetStationReport();
        QSignalBlocker block(layers);
        layers.clear();
        for(auto *i:items()){
            auto *row=new QListWidgetItem((i->locked?QString("[Locked] "):QString())+(i->batch.isNull()?"":"[Group] ")+i->data(0).toString(),&layers);
            row->setToolTip(i->data(0).toString()+"   "+i->brush().color().name());
            row->setCheckState(i->isVisible()?Qt::Checked:Qt::Unchecked);
            QPixmap chip(14,14);chip.fill(i->brush().color());row->setIcon(QIcon(chip));
        }
        filterLayers();
        scene.setSceneRect(0,0,widthMM.value(),heightMM.value());
        properties();
        view.viewport()->update();
    }
    QByteArray state(){
        QByteArray b;
        QDataStream s(&b,QIODevice::WriteOnly);
        s.setVersion(QDataStream::Qt_5_13);
        auto ordered=items();
        bool live=std::any_of(ordered.begin(),ordered.end(),[](Shape *i){return i->type.active();});
        bool extended=std::any_of(ordered.begin(),ordered.end(),[](Shape *i){return i->locked||!i->batch.isNull();});
        bool typography=std::any_of(ordered.begin(),ordered.end(),[](Shape *i){
            return i->type.active()&&i->type.style.advanced();
        });
        bool hasLines=std::any_of(ordered.begin(),ordered.end(),[](Shape *i){return i->centreline;});
        bool hasSigns=std::any_of(ordered.begin(),ordered.end(),[](Shape *i){return i->sign.active();});
        bool studioType=std::any_of(ordered.begin(),ordered.end(),[](Shape *i){
            return i->type.active()&&i->type.style.studio();
        });
        bool measured=view.notes.active()||studioType;
        hasSigns=hasSigns||measured;
        hasLines=hasLines||hasSigns;
        typography=typography||hasLines;
        extended=extended||typography;
        s<<quint32(studioType?0x43555409:measured?0x43555408:hasSigns?0x43555407:hasLines?0x43555406:typography?0x43555405:extended?0x43555404:live?0x43555403:0x43555402)<<widthMM.value()<<heightMM.value()<<copies.value()
         <<gap.value()<<mirror.isChecked()<<weed.isChecked()<<int(items().size());
        for(auto *i:items())s<<i->path()<<i->pos()<<i->brush().color()<<i->data(0).toString()<<i->isVisible();
        for(int axis:{0,1})s<<view.guides[axis];
        if(live||extended)for(auto *i:ordered)s<<i->type;
        if(extended)for(auto *i:ordered)s<<i->batch<<i->locked;
        if(typography)for(auto *i:ordered)if(i->type.active())i->type.style.writeExtras(s);
        if(hasLines)for(auto *i:ordered)s<<i->centreline;
        if(hasSigns)for(auto *i:ordered)s<<i->sign;
        if(measured)view.notes.write(s);
        if(studioType)for(auto *i:ordered)if(i->type.active()){
            i->type.style.writeStudio(s);s<<i->type.outerBack;
        }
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
        updateTitle();refresh();
        checkpoint();
    }
    bool restore(QByteArray b){
        QDataStream s(b);s.setVersion(QDataStream::Qt_5_13);
        quint32 magic; double a,d,g;int n,count;bool m,v;
        s>>magic>>a>>d>>n>>g>>m>>v>>count;
        if((magic<0x43555401||magic>0x43555409)||count<0||count>50000||s.status()!=QDataStream::Ok)return warn("Invalid project"),false;
        struct Object{QPainterPath p;QPointF pos;QColor c;QString name;bool show;lettering::Object type;signs::Object sign;QUuid batch;bool locked=false,centreline=false;};
        QList<Object> objects;
        for(int j=0;j<count;j++){
            Object o;s>>o.p>>o.pos>>o.c>>o.name>>o.show;
            if(s.status()!=QDataStream::Ok||o.p.isEmpty())return warn("Damaged project"),false;
            objects<<o;
        }
        QVector<double> loaded[2];
        if(magic>=0x43555402)for(int axis:{0,1}){
            quint32 size=0;s>>size;
            if(size>10000||s.status()!=QDataStream::Ok)return warn("Invalid guide count"),false;
            for(quint32 j=0;j<size;j++){
                double pos=0;s>>pos;
                if(!std::isfinite(pos)||pos<0||pos>50000||s.status()!=QDataStream::Ok)return warn("Damaged guide"),false;
                loaded[axis]<<pos;
            }
        }
        if(magic>=0x43555403)for(auto &o:objects){
            s>>o.type;
            if(s.status()!=QDataStream::Ok)return warn("Damaged lettering data"),false;
        }
        if(magic>=0x43555404)for(auto &o:objects){
            s>>o.batch>>o.locked;
            if(s.status()!=QDataStream::Ok)return warn("Damaged group data"),false;
        }
        if(magic>=0x43555405)for(auto &o:objects)
            if(o.type.active()&&!o.type.style.readExtras(s))return warn("Damaged type settings"),false;
        if(magic>=0x43555406)for(auto &o:objects){
            s>>o.centreline;
            if(s.status()!=QDataStream::Ok||(o.centreline&&o.type.active()))return warn("Damaged centreline data"),false;
        }
        if(magic>=0x43555407)for(auto &o:objects){
            s>>o.sign;
            if(s.status()!=QDataStream::Ok||(o.sign.active()&&(o.centreline||o.type.active())))return warn("Damaged sign data"),false;
        }
        precision::Notes notes;
        if(magic>=0x43555408&&!notes.read(s))return warn("Damaged dimensions"),false;
        if(magic>=0x43555409)for(auto &o:objects)if(o.type.active()){
            if(!o.type.style.readStudio(s))return warn("Invalid Text Studio settings"),false;
            s>>o.type.outerBack;
            if(s.status()!=QDataStream::Ok||(o.type.style.outer>0)==o.type.outerBack.isEmpty())
                return warn("Invalid outer outline"),false;
        }
        view.setNotes(notes);
        for(int axis:{0,1})view.guides[axis]=loaded[axis];
        busy=true;scene.clear();
        widthMM.setValue(a);heightMM.setValue(d);copies.setValue(n);gap.setValue(g);
        mirror.setChecked(m);weed.setChecked(v);
        for(auto &o:objects){
            auto *i=add(o.p,o.name,o.c,false);i->type=o.type;i->sign=o.sign;i->setPos(o.pos);i->setVisible(o.show);i->batch=o.batch;i->lock(o.locked);i->centreline=o.centreline;
        }
        busy=false;refresh();view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
        return true;
    }
    void load(QString path){
        QFile f(path);
        if(!f.open(QIODevice::ReadOnly)||f.size()>64000000)return warn("Cannot read project");
        restore(f.readAll());commit();
    }
    void undo(int delta){
        if(cursor+delta<0||cursor+delta>=history.size())return;
        cursor+=delta;restore(history[cursor]);updateTitle();checkpoint();
    }
    void place(QPainterPath p,QString label){
        if(p.isEmpty())return;
        scene.clearSelection();
        p.translate(QPointF(10,10)-p.boundingRect().topLeft());
        add(p,label);commit();
    }
    #include "sign_tools.inc"
    bool requirePaths(){
        for(auto *i:items(true))if(i->layered()){
            warn("Use To paths first to convert editable lettering or signs into separate vinyl layers.");return false;
        }
        return true;
    }
    void toPaths(){
        for(auto *i:items(true))if(i->layered()){
            auto layers=i->layers();
            for(const auto &part:layers){
                auto *piece=add(part.path,i->sign.active()?"Sign layer":"Lettering path",part.colour);
                piece->batch=i->batch;piece->setPos(i->pos());piece->stackBefore(i);
            }
            delete i;
        }
        commit();
    }
    void setTextObject(Shape *existing,lettering::Object object,Shape *guide){
        auto &style=object.style;
        if(existing){
            object.transform(existing->type.placement);
            if(style.mode!=lettering::Follow){
                auto d=existing->path().boundingRect().topLeft()-object.footprint().boundingRect().topLeft();
                object.transform(QTransform::fromTranslate(d.x(),d.y()));
            }
        }else{
            if(style.mode==lettering::Follow&&guide)guide->setVisible(false);
            else{
                auto d=QPointF(10,10)-object.footprint().boundingRect().topLeft();
                object.transform(QTransform::fromTranslate(d.x(),d.y()));
                style.guide=QPainterPath();
            }
            scene.clearSelection();
            existing=add(object.footprint(),"Text");
        }
        existing->type=object;
        existing->setData(0,"T  "+style.text.simplified().left(32));
        existing->setPath(object.footprint());existing->update();
        commit();
    }
    void editText(bool follow=false){
        auto selected=items(true);
        auto *item=selected.size()==1?selected.first():nullptr;
        Shape *existing=item&&item->type.active()?item:nullptr;
        Shape *guide=existing?nullptr:item;
        lettering::Style style;
        style.family=QApplication::font().family();
        if(existing)style=existing->type.style;
        else if(guide)style.guide=guide->mapToScene(guide->path());
        if(follow){
            if(!guide)return warn("Select one path for the lettering baseline.");
            style.mode=lettering::Follow;
        }
        if(existing&&!QFontDatabase().families().contains(style.family,Qt::CaseInsensitive)){
            auto answer=QMessageBox::question(this,"Missing font",
                QString("The saved font %1 is unavailable. Editing with a replacement font may change the cut paths. Choose a replacement?").arg(style.family),
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
            if(answer!=QMessageBox::Yes)return;
        }
        lettering::Dialog dialog(style,existing?existing->brush().color():ink,this);
        if(dialog.exec()==QDialog::Accepted&&dialog.result.error.isEmpty())
            setTextObject(existing,dialog.result.object,guide);
    }
    #include "vector_tools.inc"
    #include "cleanup_tools.inc"
    void editPath(bool create){
        if(!create&&!requirePaths())return;
        QPainterPath path;
        if(!create){
            if(items(true).size()!=1)return warn("Select one object");
            auto *source=items(true).first();
            path=source->mapToScene(source->path());
            if(path.isEmpty()||path.elementCount()>3000)return warn("Select a path with 1 to 3000 elements.");
            QVector<QPainterPath> pieces;
            if(!nodes::edit(this,path,pieces))return;
            if(!pieces.isEmpty())return replacePieces(source,pieces,"Broken path");
            source->setPos(0,0);source->setPath(path);commit();return;
        }
        auto selected=items(true);
        Shape *source=selected.size()==1?selected.first():nullptr;
        if(source&&!source->locked&&source->isVisible()&&!source->layered()&&source->batch.isNull()){
            path=source->mapToScene(source->path());
            if(!curves::single(path)||QPointF(path.elementAt(0))==path.currentPosition())path={};
        }
        QVector<QPainterPath> references;
        for(auto *item:items())if(item->isVisible()&&(item!=source||path.isEmpty()))
            references.append(item->mapToScene(item->path()));
        bezier::Dialog pen(this,scene.sceneRect(),path,references);
        if(pen.exec()!=QDialog::Accepted)return;
        auto result=pen.board.stroke.path();
        if(result.isEmpty())return;
        if(pen.mode.currentIndex()){
            source->setPos(0,0);source->setPath(result);
        }else{
            scene.clearSelection();add(result,"Pen");
        }
        commit();
    }
    void classicPen(){
        QPainterPath path;
        QDialog dlg(this);
        dlg.setWindowTitle("Draw path");
        dlg.resize(820,620);
        QVBoxLayout layout(&dlg);
        layout.addWidget(new QLabel("Click to add points. Curve adds two control points and an endpoint."));
        QGraphicsScene local;local.setSceneRect(scene.sceneRect());
        Canvas editor(&local);editor.changed=[]{};layout.addWidget(&editor);
        QCheckBox curve("Curve for next three clicks"),closed("Close contour");
        layout.addWidget(&curve);layout.addWidget(&closed);
        QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        layout.addWidget(&buttons);
        connect(&buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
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
                if(handle)local.addLine(QLineF(a,path.elementAt(a.isCurveTo()?k-1:k+1)),QPen(QColor("#df9938"),0,Qt::DashLine));
                dot(QPointF(a.x,a.y),QColor(handle?"orange":"teal"));
            }
            for(auto pt:pending)dot(pt,Qt::red);
        };
        editor.click=[&](QPointF p){
            if(!path.elementCount())path.moveTo(p);
            else if(curve.isChecked()||!pending.isEmpty()){
                pending<<p;
                if(pending.size()==3){path.cubicTo(pending[0],pending[1],pending[2]);pending.clear();}
            }else path.lineTo(p);
            buttons.button(QDialogButtonBox::Ok)->setEnabled(pending.isEmpty()&&!path.isEmpty());
            redraw();
        };
        redraw();
        QTimer::singleShot(0,&dlg,[&]{editor.fitInView(local.sceneRect(),Qt::KeepAspectRatio);});
        if(dlg.exec()!=QDialog::Accepted||path.isEmpty())return;
        if(closed.isChecked())path.closeSubpath();
        scene.clearSelection();add(path,"Pen");
        commit();
    }
    void combine(int op){
        if(!requirePaths())return;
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
    void insertDrawing(const artwork::Drawing &drawing,QString label){
        if(!drawing.error.isEmpty()||drawing.paths.isEmpty())return;
        scene.clearSelection();
        for(const auto &p:drawing.paths)add(p,label);
        commit();
    }
    void importDrawing(QString file,bool cad){
        QFile f(file);
        if(!f.open(QIODevice::ReadOnly)||f.size()>16000000)return warn("Cannot read drawing or file over 16 MB.");
        auto data=f.readAll();
        auto drawing=cad?artwork::dxf(data):artwork::plot(data);
        if(!drawing.error.isEmpty())return warn(drawing.error);
        if(drawing.unitless){
            QStringList names{"Millimetres","Centimetres","Inches","Feet","Metres"};
            bool ok=false;
            auto unit=QInputDialog::getItem(this,"DXF units","No recognised units. Choose source units",names,0,false,&ok);
            if(!ok)return;
            drawing.mm=QVector<double>{1,10,25.4,304.8,1000}.at(names.indexOf(unit));
        }
        auto box=drawing.normalize();
        if(!drawing.error.isEmpty())return warn(drawing.error);
        QDialog dialog(this);
        dialog.setWindowTitle(cad?"Import DXF":"Import HP-GL   /   40 units per mm");
        dialog.resize(700,520);
        QVBoxLayout layout(&dialog);
        layout.addWidget(new QLabel(QString("%1 paths     %2 x %3 mm     Placed at 10, 10 mm")
            .arg(drawing.paths.size()).arg(box.width(),0,'f',2).arg(box.height(),0,'f',2)));
        if(!drawing.skipped.isEmpty()){
            auto *notice=new QLabel("Skipped unsupported DXF entities: "+drawing.skipped.values().join(", "));
            notice->setTextFormat(Qt::PlainText);notice->setWordWrap(true);
            notice->setStyleSheet("color:#974613;background:#fff0de;padding:6px;");layout.addWidget(notice);
        }
        if(box.width()+10>widthMM.value()||box.height()+10>heightMM.value())
            layout.addWidget(new QLabel("Exceeds the current material. Resize or reposition before cutting."));
        QGraphicsScene sim;
        QGraphicsView screen(&sim);
        screen.setRenderHint(QPainter::Antialiasing);
        layout.addWidget(&screen);
        for(const auto &p:drawing.paths)sim.addPath(p,QPen(ink.lightness()>220?QColor("#35475d"):ink,0));
        QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        buttons.button(QDialogButtonBox::Ok)->setText("Insert paths");
        layout.addWidget(&buttons);
        connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        QTimer::singleShot(0,&dialog,[&]{screen.fitInView(sim.itemsBoundingRect(),Qt::KeepAspectRatio);});
        if(dialog.exec()==QDialog::Accepted)insertDrawing(drawing,cad?"DXF":"PLT");
    }
    void importPage(QString file,bool eps){
        QString program=artwork::renderer();
        if(program.isEmpty()){
            return warn("PDF and EPS tracing requires a separate Ghostscript 10 or 11 installation in Program Files/gs. Use a trusted, patched version compatible with your system, or import SVG or PNG.");
        }
        if(QFileInfo(file).size()>64000000)return warn("Document exceeds the 64 MB limit.");
        int page=1;
        if(!eps){
            bool ok=false;
            page=QInputDialog::getInt(this,"PDF to trace","Page to render for tracing (text and paths will be rasterized)",1,1,100000,1,&ok);
            if(!ok)return;
        }
        auto rendered=artwork::render(program,file,eps,page,this);
        if(rendered.cancelled)return;
        if(!rendered.error.isEmpty())return warn(rendered.error);
        traceImage(rendered.image,rendered.width);
    }
    void batchProduction(){
        batchtrace::Dialog dialog(script(":/engine.js"),desktop::folder()+"/batch-trace.ini",this);
        dialog.exec();
    }
    void importArt(bool traceOnly=false){
        QString file=QFileDialog::getOpenFileName(this,traceOnly?"Image Tracing Studio":"Import",{},
            traceOnly?"Images (*.png *.jpg *.jpeg *.bmp)":"Artwork (*.svg *.png *.jpg *.jpeg *.bmp *.dxf *.plt *.hpgl *.hpg *.pdf *.eps);;CAD / plotter (*.dxf *.plt *.hpgl *.hpg);;Pages to trace (*.pdf *.eps)");
        if(file.isEmpty())return;
        auto ext=QFileInfo(file).suffix().toLower();
        if(ext=="dxf"||ext=="plt"||ext=="hpg"||ext=="hpgl")return importDrawing(file,ext=="dxf");
        if(ext=="pdf"||ext=="eps")return importPage(file,ext=="eps");
        if(file.endsWith(".svg",Qt::CaseInsensitive)){
            QFile f(file);if(!f.open(QIODevice::ReadOnly)||f.size()>16000000)return warn("Cannot read SVG");
            auto data=f.readAll();
            std::unique_ptr<NSVGimage,decltype(&nsvgDelete)> img(nsvgParse(data.data(),"mm",96),nsvgDelete);
            if(!img||!img->shapes)return warn("No SVG paths. Outline text first.");
            struct ImportedSvg { QPainterPath path; QColor colour; bool line; };
            QVector<ImportedSvg> imported;
            int totalNodes=0;
            for(auto *a=img->shapes;a;a=a->next){
                if(!(a->flags&NSVG_FLAGS_VISIBLE))continue;
                QPainterPath p;
                p.setFillRule(a->fillRule==NSVG_FILLRULE_EVENODD?Qt::OddEvenFill:Qt::WindingFill);
                for(auto *b=a->paths;b;b=b->next){
                    if(!b->pts||b->npts<1)continue;
                    auto *t=b->pts;
                    if(!std::isfinite(t[0])||!std::isfinite(t[1]))return warn("Invalid SVG coordinates.");
                    p.moveTo(t[0],t[1]);
                    for(int k=1;k+2<b->npts;k+=3){
                        auto *r=t+2*k;
                        if(!std::isfinite(r[0])||!std::isfinite(r[1])||!std::isfinite(r[2])||
                           !std::isfinite(r[3])||!std::isfinite(r[4])||!std::isfinite(r[5]))
                            return warn("Invalid SVG coordinates.");
                        p.cubicTo(r[0],r[1],r[2],r[3],r[4],r[5]);
                    }
                    if(b->closed)p.closeSubpath();
                }
                if(!p.isEmpty()){
                    const QRectF box=p.boundingRect();
                    if(!std::isfinite(box.x())||!std::isfinite(box.y())||!std::isfinite(box.width())||!std::isfinite(box.height())||
                       box.width()>50000||box.height()>50000)return warn("SVG exceeds 50000 mm or has invalid bounds.");
                    totalNodes+=p.elementCount();
                    if(imported.size()>=10000||totalNodes>500000)return warn("SVG has too many paths or nodes. Simplify or split the file.");
                    bool line=a->fill.type==NSVG_PAINT_NONE&&a->stroke.type==NSVG_PAINT_COLOR;
                    auto paint=line?a->stroke:a->fill;
                    auto rgb=paint.type==NSVG_PAINT_COLOR?paint.color:0u;
                    auto colour=paint.type==NSVG_PAINT_COLOR?QColor(rgb&255,(rgb>>8)&255,(rgb>>16)&255):ink;
                    imported<<ImportedSvg{p,colour,line};
                }
            }
            if(imported.isEmpty())return warn("No visible SVG paths.");
            scene.clearSelection();
            for(const auto &entry:imported){
                auto *item=add(entry.path,"SVG",entry.colour);item->centreline=entry.line;item->setPos(10,10);
            }
            commit();return;
        }
        if(QFileInfo(file).size()>64000000)return warn("Image exceeds the 64 MB limit.");
        QImageReader reader(file);
        reader.setAutoTransform(true);
        auto size=reader.size();
        if(size.isValid()&&(qint64(size.width())*size.height()>40000000||qMax(size.width(),size.height())>32000))
            return warn("Image exceeds 40 megapixels or 32,000 pixels on one side. Resize it before importing.");
        if(size.isValid()&&qMax(size.width(),size.height())>1200)
            reader.setScaledSize(size.scaled(1200,1200,Qt::KeepAspectRatio).expandedTo(QSize(1,1)));
        QImage image=reader.read();
        if(image.isNull())return warn(reader.errorString());
        traceImage(image,100,traceOnly);
    }
    void traceImage(const QImage &image,double width,bool autoLogo=false){
        tracing::Dialog dialog(image,ink,script(":/engine.js"),this);
        dialog.widthMM.setValue(width);
        if(autoLogo)dialog.automatic.click();
        if(dialog.exec()!=QDialog::Accepted)return;
        insertTrace(dialog.output,dialog.widthMM.value()/image.width());
    }
    void insertTrace(const tracing::Result &result,double scale){
        if(!result.error.isEmpty()||result.layers.isEmpty())return;
        scene.clearSelection();
        QTransform transform=QTransform::fromScale(scale,scale);
        // Keep a single image origin, including transparent margins between colours.
        for(const auto &layer:result.layers){
            auto *item=add(transform.map(layer.path),(result.centreline?"Centreline ":"Trace ")+layer.colour.name(),layer.colour);
            item->centreline=result.centreline;
            item->setPos(10,10);
        }
        commit();
    }

    cutter::Profiles profiles;
    QString profileFile=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/cutters.json";
    QPushButton *profileButton=nullptr;
    #include "diagnostics.inc"
    #include "driver_manager.inc"
    #include "compatibility.inc"
    #include "communication.inc"
    #include "weeding.inc"
    #include "cut_settings.inc"
    #include "plotter.inc"
    #include "console.inc"
    #include "roll_production.inc"
    #include "production_workspace.inc"
    #include "station.inc"
    #include "cutplot.inc"
    #include "cutting_centre.inc"
    #include "vinyl_tools.inc"
    void editProfiles(){
        cutter::Editor dialog(profiles,this);
        if(dialog.exec()!=QDialog::Accepted)return;
        if(!dialog.draft.save(profileFile))return warn("Cannot save profiles. Existing settings retained.");
        profiles=dialog.draft;materialName.clear();defaultPasses=1;
        displayProfile();
    }
    void displayProfile(){
        syncStation();
        auto p=jobProfile();
        profileButton->setText(materialName.isEmpty()?"Cutter: "+p.name.left(22):materialName.left(18)+"  x"+QString::number(defaultPasses));
        profileButton->setToolTip(p.summary());
    }
    void cuttingManager(QWidget *owner,const spool::Job *job=nullptr,bool immediate=false,bool repeat=false,const QVector<spool::Job> *batch=nullptr,bool inspectOnly=false,QString stationFilter={},double rollStock=-1){
        try{
            spool::Queue queue(desktop::folder()+"/transfers.sqlite");
            int id=repeat?queue.repeatLast():job?queue.add(*job):0;
            if(batch)id=queue.addRun(*batch,rollStock);
            if(immediate&&job){
                transmit(job->data,job->profile,false,job->passes,&queue,id,true);
                return;
            }
            spool::Manager manager(queue,profiles,owner);
            if(batch&&rollStock>=0)manager.roll.setCurrentIndex(manager.roll.findData(id));
            if(!stationFilter.isEmpty()){
                int index=manager.machine.findData(stationFilter);
                if(index<1)throw QString("Cutter queue unavailable. Check the active profile.");
                manager.machine.setCurrentIndex(index);
            }
            if(inspectOnly)manager.filter.setCurrentIndex(spool::Manager::Check);
            manager.dispatch=[&](int key,spool::Job selected){
                transmit(selected.data,selected.profile,false,selected.passes,&queue,key);
            };
            if(id)manager.refresh(id);
            manager.exec();
        }catch(const QString &error){warn(error);}
    }
    void transmit(const QByteArray &bytes,cutter::Profile profile,bool test,int passes=1,spool::Queue *queue=nullptr,int id=0,bool direct=false,QString motion={},bool pen=false,bool advance=false,plotout::Destination rawOutput={}){
        auto decline=[&]{
            if(direct&&queue)queue->finish(id,spool::Cancelled,"Cancelled before sending.");
        };
        auto unavailable=[&](QString reason){
            if(queue)queue->finish(id,spool::Failed,reason);
            warn(reason);
        };
        auto payload=profile.wire(bytes);
        if(payload.isEmpty())return unavailable("The selected protocol cannot represent this job.");
        auto sendRaw=[&](plotout::Destination to,std::function<QWidget*(QWidget*)> monitor={},QString extraNote={}){
            if(!to.valid())return unavailable("Invalid plotter destination.");
            QString heading=pen?"Confirm RAW pen plot":!motion.isEmpty()?"Confirm RAW tool-up motion":test?"Confirm RAW test cut":"Confirm RAW output";
            QString extra=pen?QString("Fit the pen and remove the blade. Passes per path: %1.\n").arg(passes)
                :!motion.isEmpty()?QString("%1. Remove the tool. ").arg(motion)
                :test?QString("Test cut. Passes per path: %1.\n").arg(passes):QString();
            QMessageBox confirm(QMessageBox::Warning,heading,
                to.label()+"\n"+profile.language()+"   /   "+QString::number(payload.size())+" bytes\n"+extra+
                "Check the cutter identity, origin and media. Motion may start now or when a queued device comes online. Use the physical stop for buffered motion.",
                QMessageBox::Yes|QMessageBox::No,this);
            confirm.setTextFormat(Qt::PlainText);confirm.setDefaultButton(QMessageBox::No);
            if(confirm.exec()!=QMessageBox::Yes)return decline();
            if(queue)queue->start(id,profile,to.label());
            auto result=plotout::run(this,to,payload,profile.timeout,monitor);
            bool success=result.error.isEmpty();
            QString report=to.label()+QString("\n%1/%2 bytes accepted by host. ").arg(result.bytes).arg(payload.size())+
                (success?"Verify physical completion at the cutter.":result.error+" No retry. Inspect the cutter and clear pending jobs before restarting.");
            if(success&&!extraNote.isEmpty())report+="\n"+extraNote;
            if(queue)queue->finish(id,success?spool::Sent:result.cancelled?spool::Cancelled:spool::Failed,report);
            cutter::recordTransfer(to.label(),profile.language(),payload,result.bytes,result.error);
            QMessageBox outcome(success?QMessageBox::Information:QMessageBox::Warning,"Plotter output",report,QMessageBox::Ok,this);
            outcome.setTextFormat(Qt::PlainText);outcome.exec();
        };
        QStringList ports;
        for(auto info:QSerialPortInfo::availablePorts())ports<<info.portName();
        QString port=profile.port;
        cutter::RunInfo run;
        bool full=false;
        QString feedNote,mode;
        int block=profile.driver.block,delay=profile.delayMs;
        bool buffered=false;
        cutter::BufferPolicy policy;
        if(queue){
            auto job=queue->read(id);
            if(queue->paused(spool::station(job.profile))||queue->paused(spool::station(profile)))
                return warn(QString("Cutter queue paused. Job #%1 remains queued. Resume in Cutting Manager.").arg(id));
            job.profile=profile;
            consoleui::RunSetup setup(job,id,this);
            if(setup.exec()!=QDialog::Accepted)return decline();
            port=setup.ports.currentText();full=setup.isFullScreen();run=setup.info;
            run.monitor=[this,queue](QWidget *parent){return spool::monitor(*queue,profiles,parent);};
            block=setup.block.value();delay=setup.delay.value();
            buffered=setup.buffered();policy=setup.bufferPolicy();mode=setup.preset.currentText();
            ports.clear();
            for(auto info:QSerialPortInfo::availablePorts())ports<<info.portName();
            if(!setup.tail.isEmpty()){
                payload+=setup.tail;
                feedNote=setup.target.text().section('\n',0,0);
            }
            if(!setup.serial()){
                sendRaw(setup.destination,run.monitor,feedNote);
                return;
            }
        }else{
            if(rawOutput.kind==plotout::Serial&&profile.serialPending){
                plotout::Selector selector(this,spool::destinationKey(profile),profile.language(),{plotout::Tcp,{},0},profile.isArc());
                if(selector.exec()!=QDialog::Accepted)return decline();
                rawOutput=selector.destination();
            }
            if(rawOutput.kind!=plotout::Serial){
                sendRaw(rawOutput);
                return;
            }
        }
        if(profile.serialPending)return unavailable("USB serial inactive. Choose Direct TCP / RAW, configure USB in Connection wizard, or export the preview to UDisk.");
        if(ports.isEmpty())return unavailable("No serial ports found.");
        if(port.isEmpty()){
            bool ok=false;
            port=QInputDialog::getItem(this,"Serial connection","Port",ports,0,false,&ok);
            if(!ok)return decline();
        }else if(!ports.contains(port))return unavailable("Saved port is offline. Review the cutter profile.");
        QString message=(test?QString("Test cut"):QString("Cut job"))+" on "+port+"?\n"+
            QString("Passes per path: %1\n").arg(passes)+profile.summary()+"\n"+QString::number(profile.baud)+" baud, 8N1, flow: "+cutter::flows()[profile.flow]+
            "\nSheet origin at lower left. Check media travel, blade clearance and settings. "
            "The cutter may move immediately. Use its hardware stop to halt motion.";
        if(!motion.isEmpty()||pen){
            message=(pen?"Pen plot":motion)+" on "+port+"?\n"+
                QString("%1 baud, 8N1, flow %2. %3, %4.\n").arg(profile.baud).arg(cutter::flows()[profile.flow],profile.language(),profile.driver.description())+
                (pen?QString("Fit the pen and remove the blade. The tool will lower. Passes per path: %1.\n").arg(passes):
                advance?QString("Verify the cut is finished. Remove the tool. No return to zero.\n"):QString("Remove the tool. Motion includes return to X0 Y0. No tool-down, speed or force commands.\n"))+
                "Confirm idle machine, lower-left origin and clear media travel. Use the hardware stop to halt movement.";
        }
        if(profile.dmpl)message+="\nExperimental DMPL mode 2. Verify the language, device speed and force before sending.";
        QMessageBox prompt(QMessageBox::Warning,pen?"Confirm pen plot":motion.isEmpty()?"Confirm physical cut":"Confirm tool-up motion",message,QMessageBox::Yes|QMessageBox::No,this);
        prompt.setTextFormat(Qt::PlainText);prompt.setDefaultButton(QMessageBox::No);
        if(!queue&&prompt.exec()!=QMessageBox::Yes)return decline();
        profile.port=port;
        QSerialPort device;
        auto failure=cutter::openPort(device,port,profile,buffered);
        if(!failure.isEmpty())return unavailable(failure);
        QString context;
        if(queue){
            context=QString("#%1   /   ").arg(id)+queue->one("SELECT title FROM transfers WHERE id=?",{id}).value(0).toString()+"\n"+profile.name+
                    QString("   /   %1 baud   /   %2 passes").arg(profile.baud).arg(passes);
            try{queue->start(id,profile);}
            catch(const QString &error){device.close();return warn(error);}
        }
        qint64 sent=0;
        cutter::TransferReport stats;
        auto error=cutter::transfer(device,payload,profile.timeout,this,block,delay,profile.dmpl,context,queue?&run:nullptr,full,&sent,buffered,&stats,policy);
        device.close();
        QString report=queue?"\n"+stats.summary(mode,block,delay,sent,payload.size()):QString();
        if(queue)queue->finish(id,error.isEmpty()?spool::Sent:error.contains("cancelled")?spool::Cancelled:spool::Failed,
            ((error.isEmpty()?feedNote:error+" Inspect the machine and clear buffered commands before a full re-cut.")+report).trimmed());
        if(!error.isEmpty())return warn(error+" Check for a partial cut before restarting. No retry was sent."+report);
        if(queue&&!profile.dmpl&&feedNote.isEmpty()){
            QMessageBox done(QMessageBox::Information,"Transfer","Bytes sent. Wait for the machine to finish and inspect the cut."+report,QMessageBox::Ok,this);
            auto *feed=done.addButton("Advance vinyl...",QMessageBox::ActionRole);
            done.setDefaultButton(QMessageBox::Ok);done.exec();
            if(done.clickedButton()==feed)advanceAfterCut(queue->read(id));
        }else QMessageBox::information(this,"Transfer","Bytes sent. Check completion at the cutter."+report);
    }
    exporting::Layers artworkForExport(bool selected){
        exporting::Layers layers;
        for(auto *i:items(selected))if(i->isVisible()){
            if(i->layered()){
                for(auto part:i->layers())
                    exporting::append(layers,i->mapToScene(part.path),part.colour,false);
            }else exporting::append(layers,i->mapToScene(i->path()),i->brush().color(),i->centreline);
        }
        return layers;
    }
    void exportArtwork(){
        auto art=artworkForExport(false);
        if(art.isEmpty())return warn("No visible artwork to export.");
        const auto &doc=documents.at(activeTab);
        auto title=doc.file.isEmpty()?doc.title:QFileInfo(doc.file).completeBaseName();
        exporting::Dialog dlg(art,artworkForExport(true),scene.sceneRect(),title,this);
        dlg.exec();
    }
    material::Art visibleArt(bool selected=false){
        material::Art art;
        for(auto *i:items(selected))if(i->isVisible()){
            if(i->layered()){
                for(auto part:i->layers())
                    art.append(material::Part{i->mapToScene(part.path),part.colour});
            }else art.append(material::Part{i->mapToScene(i->path()),i->brush().color(),i->centreline});
        }
        return art;
    }
    QJSValue prepareArt(const material::Art &art,QString chosen,double jobHeight,bool arranged,double printWidth=0,bool lastBox=false,double stockWidth=0,bool pen=false,const cutter::Profile *overrides=nullptr,double weedMM=-1,bool splitWeed=false,bool fine=false,QVariantMap weeding={}){
        QVariantList input,enabled;
        for(const auto &part:art){
            for(auto poly:part.path.toSubpathPolygons(QTransform::fromScale(20,20))){
                QVariantList line;
                for(auto pt:poly)line.append(QVariant(QVariantList{pt.x()/20,pt.y()/20}));
                input.append(QVariant(line));
                enabled.append(chosen.isEmpty()||part.colour.name()==chosen);
            }
        }
        auto opts=(pen?penProfile():overrides?*overrides:jobProfile()).options();
        opts["fine"]=fine&&!pen;
        opts["lastBox"]=lastBox;
        opts["lines"]=!pen&&(weedMM<0?lines->isChecked():splitWeed)&&printWidth<=0;
        if(!weeding.isEmpty()){opts["weeding"]=weeding;opts["lines"]=false;}
        if(weedMM>0)opts["weedMM"]=weedMM;
        return js.globalObject().property("prepare").call({js.toScriptValue(input),stockWidth>0?stockWidth:(printWidth>0?printWidth:widthMM.value()),jobHeight,
              arranged?1:copies.value(),gap.value(),!arranged&&mirror.isChecked(),!pen&&printWidth<=0&&(weedMM<0?weed.isChecked():weedMM>0),40,
              js.toScriptValue(enabled),js.toScriptValue(opts)});
    }
    void printCut(const sticker::Source *label=nullptr){
        sticker::Dialog dialog(js,visibleArt(),QSizeF(widthMM.value(),heightMM.value()),this,label);
        auto review=[&](const QPainterPath &contours,QSizeF paper,bool pen,bool testMarks=false){
            if(paper.width()>widthMM.value()||paper.height()>heightMM.value()){
                QMessageBox::warning(&dialog,"Sheet exceeds material","Choose a smaller sheet or increase the usable material dimensions in Production.");
                return;
            }
            auto result=prepareArt({{contours,Qt::black}},QString(),paper.height(),true,paper.width(),false,0,pen);
            auto proof=penProfile();
            const int number=dialog.sheet.pageIndex+1;
            showJob(result,false,QString(testMarks?"Registration test marks / Sheet %1 of %2":"Sticker contours / Sheet %1 of %2").arg(number).arg(dialog.sheet.pages),
                    paper.height(),QString(testMarks?"registration-%1.plt":pen?"proof-sheet-%1.plt":"contours-sheet-%1.plt").arg(number),paper.width(),false,pen?&proof:nullptr,pen);
        };
        dialog.output=[&](const QPainterPath &path,QSizeF paper){review(path,paper,false);};
        dialog.proofOutput=[&](const QPainterPath &path,QSizeF paper){review(path,paper,true);};
        auto ready=[&]{
            if(dialog.timer.isActive())dialog.refresh();
            dialog.verified.setChecked(false);
            if(!dialog.sheet.error.isEmpty()){warn(dialog.sheet.error);return false;}
            auto paper=dialog.sheet.settings.paper;
            if(paper.width()>profiles.current().driver.usableWidth(widthMM.value())||paper.height()>heightMM.value()){
                warn("Sheet exceeds usable machine travel. Check material and profile limits.");return false;
            }
            return true;
        };
        connect(&dialog.plotMarks,&QPushButton::clicked,&dialog,[&]{
            if(ready())review(sticker::crosses(dialog.sheet),dialog.sheet.settings.paper,true,true);
        });
        connect(&dialog.machine,&QPushButton::clicked,&dialog,[&]{
            if(!ready())return;
            cutter::RegistrationHead head(profiles.current(),dialog.sheet.settings.paper,
                sticker::nominal(dialog.sheet),dialog.sheet.pageIndex+1,&dialog);
            if(head.exec()!=QDialog::Accepted||!head.apply.isEnabled())return;
            dialog.manual.setChecked(true);
            dialog.loadMarks(head.samples);
        });
        dialog.exec();
    }
    static QString panelName(int index,QString colour){
        return QString("panel-%1-%2.plt").arg(index+1,3,10,QChar('0')).arg(colour.isEmpty()?"all":colour.mid(1));
    }
    QString exportPanels(material::Plan plan,QString colour,QString directory,QWidget *owner){
        auto fail=[&](QString reason){warn(reason);return QString();};
        QTemporaryDir folder(QDir(directory).filePath("Omega-panels-XXXXXX"));
        if(!folder.isValid())return fail("Cannot create output folder.");
        QByteArray manifest="File,Width mm,Feed mm,Layout position\n";
        QProgressDialog progress("Preparing panels...","Cancel",0,plan.sheets.size(),owner);
        progress.setWindowModality(Qt::ApplicationModal);
        for(int i=0;i<plan.sheets.size();i++){
            progress.setValue(i);QCoreApplication::processEvents();
            if(progress.wasCanceled())return {};
            const auto &sheet=plan.sheets[i];
            if(!colour.isEmpty()&&std::none_of(sheet.art.begin(),sheet.art.end(),
                [&](const material::Part &part){return part.colour.name()==colour;}))continue;
            auto result=prepareArt(sheet.art,colour,sheet.length,true,0,false,plan.stockWidth);
            if(result.isError())return fail(QString("Panel %1: ").arg(i+1)+result.toString());
            auto name=jobProfile().outputName(panelName(i,colour));
            auto bytes=jobProfile().wire(jobProfile().driver.encode(cutting::Plan(result,sheet.length).output(defaultPasses),plan.stockWidth>0?plan.stockWidth:widthMM.value(),sheet.length));
            if(bytes.isEmpty())return fail("Invalid path sequence or too many points. Reduce material passes.");
            if(!save(folder.filePath(name),bytes))return fail("Cannot save plotter set.");
            manifest+=QString("%1,%2,%3,%4\n").arg(name).arg(plan.stockWidth>0?plan.stockWidth:widthMM.value(),0,'f',2).arg(sheet.length,0,'f',3).arg(sheet.label).toUtf8();
        }
        if(!save(folder.filePath("panels.csv"),manifest))return fail("Cannot save panel list.");
        progress.setValue(plan.sheets.size());
        folder.setAutoRemove(false);
        return folder.path();
    }
    desktop::Preferences defaults;
    QString database() const{return QFileInfo(recovery).absolutePath()+"/production.sqlite";}
    void transferDatabase(bool restore){
        QString title=restore?"Restore production database":"Back up production database";
        QString filter="Omega database (*.sqlite)";
        if(!restore&&!QFile::exists(database())){warn("Open Production first to create a database.");return;}
        QString path=restore?QFileDialog::getOpenFileName(this,title,{},filter):
            QFileDialog::getSaveFileName(this,title,QDateTime::currentDateTime().toString("'Omega-'yyyyMMdd-HHmmss'.sqlite'"),filter,nullptr,QFileDialog::DontConfirmOverwrite);
        if(path.isEmpty())return;
        if(restore&&QMessageBox::question(this,title,
            "Replace all production records with this backup? Only restore trusted files. Current records will be saved in a separate safety copy.",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        try{
            auto previous=archive::transfer(database(),path,restore);
            QString result=restore?"Production database restored.":"Backup saved to\n"+path;
            if(!previous.isEmpty())result+="\nPrevious records saved to\n"+previous;
            QMessageBox::information(this,title,result);
        }catch(const QString &e){warn(e);}
    }
    void resetMedia(){
        widthMM.setValue(defaults.width);heightMM.setValue(defaults.length);gap.setValue(defaults.gap);
        copies.setValue(1);mirror.setChecked(false);weed.setChecked(false);
    }
    void manageJobs(QWidget *parent,double width,double length,QString title={},QByteArray plot={}){
        try{
            production::Store db;
            archive::Lock lock(database());
            db.open(database());
            production::Manager manager(db,{width,length,title,plot,items().isEmpty()?QByteArray():state()},parent);
            if(!title.isEmpty())QTimer::singleShot(0,&manager,[&]{
                try{manager.create();}catch(const QString &e){QMessageBox::warning(&manager,"Job",e);}
            });
            manager.exec();
        }catch(const QString &e){warn(e);}
    }
    template<class PanelDialog> void panelActions(PanelDialog &dialog){
        if(jobProfile().dmpl)dialog.batch.setText("Export DMPL set");
        dialog.output=[&](const material::Plan &plan,int panel,QString colour,bool batch){
            if(!batch){
                auto &sheet=plan.sheets[panel];
                auto result=prepareArt(sheet.art,colour,sheet.length,true,0,false,plan.stockWidth);
                showJob(result,false,QString("Panel %1   ").arg(panel+1)+colour,sheet.length,panelName(panel,colour),plan.stockWidth);
                return;
            }
            QString directory=QFileDialog::getExistingDirectory(&dialog,"Choose parent folder for a new plotter set");
            if(directory.isEmpty())return;
            auto path=exportPanels(plan,colour,directory,&dialog);
            if(!path.isEmpty())QMessageBox::information(&dialog,"Plotter set saved",QDir::toNativeSeparators(path));
        };
    }
    void openLayoutPage(const material::Sheet &sheet,double width){
        newDocument();
        widthMM.setValue(width);heightMM.setValue(std::ceil(sheet.length*100)/100);
        copies.setValue(1);mirror.setChecked(false);
        busy=true;
        QUuid group=QUuid::createUuid();
        for(auto &part:sheet.art){
            auto *item=add(part.path,sheet.label,part.colour);
            item->centreline=part.stroke;item->batch=group;
        }
        busy=false;commit();view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
    }
    void productionLayout(){
        material::Settings settings;
        settings.width=widthMM.value();settings.height=heightMM.value();
        settings.copies=copies.value();settings.gap=gap.value();settings.mirror=mirror.isChecked();
        double minimum=material::roundUp((weed.isChecked()?3.:0.)+jobProfile().offset+0.025);
        layoutjob::Dialog dialog(visibleArt(!items(true).isEmpty()),ink,settings,minimum,
                                 desktop::folder()+"/layouts.ini",this);
        panelActions(dialog);
        if(dialog.exec()==QDialog::Accepted&&dialog.page.currentIndex()>=0)
            openLayoutPage(dialog.plan.sheets.at(dialog.page.currentIndex()),settings.width);
    }
    void optimize(){
        material::Settings settings;
        settings.width=widthMM.value();settings.height=heightMM.value();
        settings.copies=copies.value();settings.gap=gap.value();settings.mirror=mirror.isChecked();
        double minimum=(weed.isChecked()?3.:0.)+jobProfile().offset+0.025;
        material::Dialog dialog(visibleArt(),settings,material::roundUp(minimum),this,desktop::folder()+"/offcuts.ini");
        dialog.quote=[&](double feed,QString colour){
            manageJobs(&dialog,dialog.settings.width,feed,"Optimized vinyl pass "+colour);
        };
        panelActions(dialog);
        dialog.exec();
    }
    QJSValue sheetCut(QString colour={}){
        return prepareArt(visibleArt(),colour,heightMM.value(),false,0,false,0,false,nullptr,-1,false,materialFine());
    }
    void preview(bool test=false){
        const auto profile=jobProfile();
        const auto options=js.toScriptValue(profile.options());
        QJSValue result;
        QString chosen;
        if(test){
            result=js.globalObject().property("testPattern").call({widthMM.value(),heightMM.value(),options});
        }else{
            QStringList colours;
            for(const auto &part:visibleArt()){
                auto name=part.colour.name();
                if(!colours.contains(name))colours<<name;
            }
            if(colours.size()>1){
                bool ok=false;
                colours<<"All visible colours";
                auto choice=QInputDialog::getItem(this,"Vinyl separation","Preview and cut",colours,0,false,&ok);
                if(!ok)return;
                if(choice!=colours.last())chosen=choice;
            }
            result=sheetCut(chosen);
        }
        showJob(result,test,chosen,heightMM.value(),"job.plt");
    }
    void showJob(QJSValue result,bool test,QString chosen,double jobHeight,QString fileName,double printWidth=0,bool calibration=false,const cutter::Profile *trial=nullptr,bool pen=false,QString patternName={},bool reduceTravel=false,int trialPasses=1){
        auto profile=trial?*trial:jobProfile();
        if(calibration){profile=profiles.current();profile.scaleX=profile.scaleY=1;profile.offset=profile.overcut=0;profile.speed=profile.force=0;}
        if(result.isError())return warn(result.toString());
        cutting::Plan plan(result,jobHeight);
        double beforeTravel=plan.travel(plan.order);
        if(reduceTravel)cutting::optimiseDetail(plan);
        bool weedOnly=result.property("weeding").isObject()&&result.property("weeding").property("output").toString()=="weed";
        const bool coupon=test&&trial&&printWidth>0&&!calibration&&!pen;
        int passes=coupon?trialPasses:(test||pen||weedOnly)?1:defaultPasses;
        if(plan.output(passes).isEmpty())return warn("Invalid sequence or too many points. Reduce material passes.");
        QDialog dialog(this);dialog.setWindowTitle(pen?"Pen plot   /   "+profile.language()+"   "+chosen:calibration?"Calibration   /   100 mm square":test?"Test cut   /   "+(patternName.isEmpty()?QString("15 mm square with triangle"):patternName):"Cut preview | "+profile.language()+"   "+chosen);dialog.resize(970,650);
        QVBoxLayout layout(&dialog);

        layout.addWidget(new QLabel(QString("%1 paths before optimisation   |   %2 open contours   |   %3 duplicates removed   |   Origin at lower left")
            .arg(plan.paths.size()).arg(result.property("open").toInt()).arg(result.property("duplicates").toInt())));
        if(result.property("deviceRepeats").toInt()>0){
            auto *alert=new QLabel(QString("CHECK REPEATED CUTS    /    %1 matching paths at %2 units/mm. Both retained. Source order %3")
                .arg(result.property("deviceRepeats").toInt()).arg(profile.driver.resolution)
                .arg(result.property("deviceExamples").toVariant().toStringList().join(", ")));
            alert->setWordWrap(true);alert->setStyleSheet("background:#ffe4dc;color:#883118;font-weight:bold;padding:6px;");
            layout.addWidget(alert);
        }
        auto *info=new QLabel(profile.summary());info->setTextFormat(Qt::PlainText);info->setWordWrap(true);
        layout.addWidget(info);
        if(calibration)layout.addWidget(new QLabel(QString("Uncorrected 100 × %1 mm reference. Use a pen and measure centre to centre.").arg(jobHeight-20)));
        else if(test&&printWidth>0)layout.addWidget(new QLabel(QString("Passes per contour   %1    /    Keep the lower-left origin fixed. Use an unused cell and check the liner.").arg(passes)));
        else if(test)layout.addWidget(new QLabel("One test at 5 mm from lower left. Artwork, copies, mirror and weed border are excluded."));
        if(printWidth>0&&!calibration&&chosen.startsWith("Sticker contours"))layout.addWidget(new QLabel(QString("Contours only   /   %1 x %2 mm sheet   /   Origin at bottom left of paper").arg(printWidth).arg(jobHeight)));
        double width=printWidth>0?printWidth:widthMM.value();
        if(!test){
            double area=width*jobHeight,used=result.property("footprint").toNumber();
            layout.addWidget(new QLabel(QString("Sheet %1 m²     /     Copy bounds %2 m²     /     Outside bounds %3 m² (%4%)")
                .arg(area/1e6,0,'f',4).arg(used/1e6,0,'f',4).arg(qMax(0.,area-used)/1e6,0,'f',4)
                .arg(qMax(0.,100*(1-used/area)),0,'f',1)));
        }
        if(result.property("detail").property("small").toInt()>0){
            auto info=result.property("detail");
            auto *quality=new QLabel(QString("FINE DETAIL     /     %1 small loops     /     %2 starts moved     /     %3 sharp pivots     /     %4 overcuts limited     /     %5")
                .arg(info.property("small").toInt()).arg(info.property("starts").toInt())
                .arg(info.property("pivots").toInt()).arg(info.property("limited").toInt())
                .arg(!reduceTravel?QString("Original order"):plan.paths.size()>2000?QString("Route limit exceeded"):QString("Initial travel saved %1 mm").arg(beforeTravel-plan.travel(plan.order),0,'f',1)));
            quality->setStyleSheet("background:#12625e;color:white;font-weight:bold;padding:8px;");
            quality->setWordWrap(true);layout.addWidget(quality);
        }
        cutting::Preview sim(plan,width,test,profile.offset>0||profile.overcut>0);
        if(test||weedOnly)sim.passes.setRange(passes,passes);
        sim.passes.setValue(passes);
        // Fixed test previews have no editable pass control to rebuild the route.
        if(test&&passes>1)sim.rebuild();
        layout.addWidget(&sim,1);
        auto output=[&]{return profile.driver.encode(plan.output(sim.passes.value()),width,jobHeight);};
        auto *bar=new QDialogButtonBox;layout.addWidget(bar);
        auto button=[&](QString title,auto fn){connect(bar->addButton(title,QDialogButtonBox::ActionRole),&QPushButton::clicked,&dialog,[&,title,fn]{
            if(title!="Close"&&sim.blocked)return warn("Reverse feed exceeds the preview limit. Change order, reduce passes or split the job.");
            if(title!="Close"&&profile.wire(output()).isEmpty())return warn("Output blocked. Check the driver X limit, sheet margins and paths that collapse at this resolution.");
            fn();
        });};
        auto queuedJob=[&]{
            QString title=activeTab>=0?documents.at(activeTab).title:fileName;
            if(!chosen.isEmpty())title+=" / "+chosen;
            return spool::Job{title,output(),profile,width,jobHeight,sim.passes.value()};
        };
        if(!test&&!pen&&!profile.dmpl){
            auto *roll=new QPushButton("Roll check...");
            roll->setObjectName("rollCheck");
            roll->setToolTip("Test feed and rewind, inspect drift and queue a checked roll or separate sections.");
            auto *row=new QHBoxLayout;
            layout.removeWidget(info);row->addWidget(info,1);row->addWidget(roll);layout.insertLayout(1,row);
            connect(roll,&QPushButton::clicked,&dialog,[&]{
                sim.pause();
                if(sim.blocked)return warn("Review the reverse feed limit first.");
                try{
                    const auto job=queuedJob();
                    cutting::RollDialog rollDialog(job,plan,sim.bands,&dialog);
                    rollDialog.configureLimits(QFileInfo(recovery).absolutePath()+"/calibration.ini",machineLogKey(profiles.current()));
                    rollDialog.send=[&](QByteArray motion,QString title){
                        transmit(motion,profile,false,1,nullptr,0,false,title);
                    };
                    rollDialog.log=[&](QString report){
                        auto entry=profile.name+"   /   Roll check   /   "+job.title+"   /   "+report;
                        calibrationLog(entry);
                        rollDialog.record.setText("Record again");
                    };
                    if(rollDialog.exec()==QDialog::Accepted&&rollDialog.canQueue()){
                        auto batch=rollDialog.pendingJobs();
                        cuttingManager(&dialog,nullptr,false,false,&batch);
                    }
                }catch(const QString &error){warn(error);}
            });
        }
        plotout::Destination rawOutput;
        QPushButton *sendButton=nullptr;
        auto updateSendLabel=[&]{
            if(!sendButton)return;
            if(rawOutput.kind!=plotout::Serial)
                sendButton->setText((pen?"Send pen plot (":"Send test (")+rawOutput.label()+")...");
            else
                sendButton->setText(pen?"Send pen plot...":"Send job...");
        };
        if(test||pen)button("Output...",[&]{
            sim.pause();
            auto initial=rawOutput.kind==plotout::Serial&&profile.serialPending?plotout::Destination{plotout::Tcp,{},0}:rawOutput;
            plotout::Selector selector(&dialog,spool::destinationKey(profile),profile.language(),initial,profile.isArc());
            if(selector.exec()==QDialog::Accepted){rawOutput=selector.destination();updateSendLabel();}
        });
        button("Machine check...",[&]{sim.pause();checkTravel(&dialog,plan,width,sim.passes.value(),profile);});
        if(!test&&!pen)button("Add to cutter queue",[&]{
            sim.pause();auto job=queuedJob();bool ok=false;
            job.title=QInputDialog::getText(&dialog,"Add to cutter queue","Job name",QLineEdit::Normal,job.title,&ok).trimmed();
            if(ok&&!job.title.isEmpty())cuttingManager(&dialog,&job);
        });
        if(!test&&!pen&&!profile.dmpl)button("Cost / queue",[&]{
            sim.pause();manageJobs(&dialog,width,jobHeight,"Vinyl cut "+chosen,output());
        });
        button("UDisk...",[&]{
            sim.pause();
            try{udisk::exportJob(&dialog,queuedJob());}
            catch(const QString &error){warn(error);}
        });
        button(profile.dmpl?"Export DMPL":"Export PLT",[&]{
            auto name=QFileDialog::getSaveFileName(&dialog,"Save "+profile.language(),profile.outputName(fileName),profile.filter());
            if(!name.isEmpty()&&!save(name,profile.wire(output())))warn("Cannot save plotter file.");
        });
        sendButton=bar->addButton(pen?"Send pen plot...":"Send job...",QDialogButtonBox::ActionRole);
        connect(sendButton,&QPushButton::clicked,&dialog,[&]{
            if(sim.blocked)return warn("Reverse feed exceeds the preview limit. Change order, reduce passes or split the job.");
            if(profile.wire(output()).isEmpty())return warn("Output blocked. Check the driver X limit, sheet margins and paths that collapse at this resolution.");
            sim.pause();dialog.accept();
        });
        button("Close",[&]{dialog.reject();});
        QTimer::singleShot(0,&dialog,[&]{
            double span=printWidth>0?printWidth:25;
            sim.screen.fitInView(test?QRectF(0,printWidth>0?0:jobHeight-span,span,printWidth>0?jobHeight:span):sim.scene.sceneRect(),Qt::KeepAspectRatio);
        });
        if(dialog.exec()==QDialog::Accepted){
            if(sim.blocked||profile.wire(output()).isEmpty())return warn("Output blocked. Review reverse feed and device limits.");
            if(pen)transmit(output(),profile,false,sim.passes.value(),nullptr,0,false,{},true,false,rawOutput);
            else if(test)transmit(output(),profile,true,sim.passes.value(),nullptr,0,false,{},false,false,rawOutput);
            else{auto job=queuedJob();cuttingManager(this,&job,true);}
        }
    }
    QToolButton *currentColour=nullptr;
    QList<QToolButton*> swatches;
    void chooseInk(QColor c){
        for(auto *button:swatches)button->setChecked(button->property("ink").value<QColor>()==c);
        ink=c;
        if(symbolsPanel)symbolsPanel->draw();
        currentColour->setStyleSheet("background:"+ink.name()+";border:2px solid #163249;border-radius:4px;");
        currentColour->setToolTip("Custom colour "+ink.name());
    }
    void colour(QColor c){
        chooseInk(c);
        for(auto *i:items(true))i->setBrush(c);
        commit();
    }
    void snapGroup(){
        auto selection=items(true);
        if(selection.isEmpty())return;
        QVector<QRectF> fixed;
        for(auto *i:items())if(!i->isSelected()&&i->isVisible())
            fixed.append(i->mapToScene(i->path()).boundingRect());
        QRectF box=bounds();
        double dx=view.correction(box,0,fixed),dy=view.correction(box,1,fixed);
        for(auto *i:selection)i->moveBy(dx,dy);
    }
    struct Unit{
        QList<Shape*> parts;
        QRectF box;
        void shift(int axis,double distance){
            for(auto *i:parts)i->moveBy(axis?0:distance,axis?distance:0);
        }
    };
    QVector<Unit> units(){
        QVector<Unit> result;
        QHash<QUuid,int> ids;
        for(auto *i:items(true)){
            if(i->batch.isNull()||!ids.contains(i->batch)){
                ids.insert(i->batch,result.size());result.append(Unit{});
            }
            auto &unit=result[ids.value(i->batch)];
            unit.parts<<i;unit.box|=i->mapToScene(i->path()).boundingRect();
        }
        return result;
    }
    void distribute(int axis,bool gaps){
        auto list=units();
        if(list.size()<3)return warn("Select three or more objects or groups.");
        auto start=[axis](const Unit &u){return axis?u.box.top():u.box.left();};
        auto size=[axis](const Unit &u){return axis?u.box.height():u.box.width();};
        auto key=[&](const Unit &u){return start(u)+(gaps?0:size(u)/2);};
        std::stable_sort(list.begin(),list.end(),[&](const Unit &a,const Unit &b){return key(a)<key(b);});
        double span=key(list.last())-key(list.first());
        if(gaps)for(int k=0;k<list.size()-1;++k)span-=size(list[k]);
        if(span<0)return warn("Spread objects farther apart for equal gaps.");
        double target=key(list.first());
        for(int k=1;k<list.size()-1;++k){
            target+=span/(list.size()-1)+(gaps?size(list[k-1]):0);
            list[k].shift(axis,target-key(list[k]));
        }
        commit();
    }
    void alignSelection(int mode,bool sheet){
        auto selected=items(true);
        if(selected.isEmpty()||(!sheet&&selected.size()<2)){
            statusBar()->showMessage(sheet?"Select artwork first":"Select at least two objects or choose Sheet",3000);
            return;
        }
        int axis=mode/3,anchor=mode%3;
        auto target=Workspace::anchors(sheet?scene.sceneRect():bounds(),axis)[anchor];
        double group=Workspace::anchors(bounds(),axis)[anchor];
        for(auto &unit:units()){
            double from=sheet?group:Workspace::anchors(unit.box,axis)[anchor];
            unit.shift(axis,target-from);
        }
        commit();
    }
    void applyDrawing(precision::Dialog &dialog,Shape *target){
        view.setNotes(dialog.drawing.notes);
        if(target&&!dialog.replacement.isEmpty()){
            target->setPath(dialog.replacement);target->setPos(0,0);
        }
        if(!dialog.added.isEmpty())scene.clearSelection();
        for(auto &part:dialog.added)add(part.path,"Precision path",part.colour)->centreline=true;
        commit();
    }
    void precisionDrawing(){
        auto selected=items(true);
        Shape *target=selected.size()==1?selected.first():nullptr;
        int index=-1,count=0;
        for(auto *item:items())if(item->isVisible()){
            if(item==target&&!item->layered()&&!item->centreline)index=count;
            count+=item->layered()?item->layers().size():1;
        }
        precision::Dialog dialog(visibleArt(),scene.sceneRect(),view.notes,view.guides,index,ink,this);
        dialog.snap.setChecked(view.snapping);
        if(dialog.exec()==QDialog::Accepted)applyDrawing(dialog,target);
    }
    void workspaceTools(){
        view.snapSelection=[this]{snapGroup();};
        auto *position=new QLabel("X  0.00    Y  0.00 mm");
        position->setMinimumWidth(210);
        statusBar()->addPermanentWidget(position);
        view.pointer=[this,position](QPointF pt){
            position->setText(QString("X  %1    Y  %2").arg(precision::length(pt.x(),view.notes.unit),precision::length(pt.y(),view.notes.unit)));
        };
        auto *bar=addToolBar("Workspace");
        gridBar=bar;
        bar->setMovable(false);
        auto *grid=bar->addAction("Grid");
        grid->setCheckable(true);grid->setChecked(true);
        connect(grid,&QAction::toggled,[this](bool on){view.grid=on;view.viewport()->update();});
        auto *pitch=new QComboBox;
        for(int mm:{1,2,5,10,20,50})pitch->addItem(QString::number(mm)+" mm",mm);
        pitch->setCurrentIndex(3);pitch->setToolTip("Grid spacing");bar->addWidget(pitch);
        connect(pitch,QOverload<int>::of(&QComboBox::currentIndexChanged),[this,pitch](int){
            view.spacing=pitch->currentData().toDouble();view.viewport()->update();
        });
        auto *snap=bar->addAction("Snap");
        snap->setCheckable(true);snap->setChecked(true);snap->setShortcut(QKeySequence("F8"));
        snap->setToolTip("Snap edges and centres while moving. Hold Alt to bypass.");
        connect(snap,&QAction::toggled,[this](bool on){view.snapping=on;});
        auto apply=[this,grid,pitch,snap]{
            grid->setChecked(defaults.grid);snap->setChecked(defaults.snap);
            pitch->setCurrentIndex(pitch->findData(defaults.pitch));
        };
        apply();
        auto *studio=menuBar()->addMenu("&Studio");
        studio->addAction("Save as...",this,[this]{saveDocument();},QKeySequence("Ctrl+Shift+S"));
        studio->addAction("Project library...",this,[this]{projectLibrary();},QKeySequence("Ctrl+Alt+P"));
        studio->addAction("Cutting Manager...",this,[this]{cuttingManager(this);},QKeySequence("Ctrl+Alt+J"));
        studio->addAction("Batch Production Studio...",this,[this]{batchProduction();});
        studio->addAction("Production layout...",this,[this]{productionLayout();},QKeySequence("Ctrl+Alt+L"));
        studio->addAction("Export artwork...",this,[this]{exportArtwork();},QKeySequence("Ctrl+E"));
        recent=studio->addMenu("Recent projects");
        connect(recent,&QMenu::aboutToShow,this,[this]{fillRecent();});
        studio->addAction("Close tab",this,[this]{closeTab(activeTab);},QKeySequence("Ctrl+W"));
        studio->addAction("Next tab",this,[this]{activate((activeTab+1)%documents.size());},QKeySequence("Ctrl+Tab"));
        studio->addAction("Preferences...",this,[this,apply]{
            if(defaults.edit(this,desktop::folder()+"/preferences.ini"))apply();
        },QKeySequence("Ctrl+,"));
        studio->addSeparator();
        studio->addAction("Back up production database...",this,[this]{transferDatabase(false);});
        studio->addAction("Restore production database...",this,[this]{transferDatabase(true);});
        auto *guide=new QToolButton;
        guide->setText("Guides");guide->setPopupMode(QToolButton::InstantPopup);
        auto *menu=new QMenu(guide);
        for(int axis:{0,1})menu->addAction(axis?"Horizontal...":"Vertical...",[this,axis]{
            bool ok=false;
            double limit=axis?heightMM.value():widthMM.value();
            double value=QInputDialog::getDouble(this,"New guide",axis?"Y (mm)":"X (mm)",limit/2,0,limit,2,&ok);
            if(ok)view.addGuide(axis,value);
        });
        menu->addAction("Clear all",[this]{view.guides[0].clear();view.guides[1].clear();commit();});
        guide->setMenu(menu);bar->addWidget(guide);
        bar->addSeparator();
        bar->addWidget(new QLabel("  Align to  "));
        auto *target=new QComboBox;
        target->addItems({"Selection","Sheet"});bar->addWidget(target);
        QStringList labels={"Left","Centre X","Right","Top","Centre Y","Bottom"};
        for(int k=0;k<6;k++)bar->addAction(labels[k],[this,k,target]{alignSelection(k,target->currentIndex()==1);});

        auto *palette=new QToolBar("Vinyl colours");
        palette->setMovable(false);
        addToolBar(Qt::BottomToolBarArea,palette);
        palette->addWidget(new QLabel("   VINYL   "));
        currentColour=new QToolButton;
        currentColour->setFixedSize(31,26);
        currentColour->setStyleSheet("background:"+ink.name()+";border:2px solid #163249;border-radius:4px;");
        currentColour->setToolTip("Custom colour");
        connect(currentColour,&QToolButton::clicked,[this]{
            auto c=QColorDialog::getColor(ink,this);if(c.isValid())colour(c);
        });
        palette->addWidget(currentColour);palette->addSeparator();
        for(auto hex:{"#121b29","#445468","#8391a2","#c1ccd7","#ffffff","#8c2038","#e12f41","#fb6537",
                      "#ff9d21","#fed530","#91cc39","#19ac71","#136f72","#08baca","#2397ed","#2258cd",
                      "#182f75","#704bc6","#a552c3","#ef519e","#f6a7bf","#915737","#b79750","#c0c0c0"}){
            QColor c(hex);
            auto *button=new QToolButton;
            swatches<<button;button->setProperty("ink",c);
            button->setCheckable(true);button->setChecked(c==ink);
            button->setAccessibleName("Vinyl "+c.name());
            button->setFixedSize(24,24);button->setToolTip(c.name()+"   Click to apply · Right-click for new artwork only");
            button->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(button,&QToolButton::customContextMenuRequested,this,[this,c]{chooseInk(c);});
            QPixmap mark(16,16);mark.fill(Qt::transparent);
            QPainter pen(&mark);pen.setRenderHint(QPainter::Antialiasing);
            pen.setPen(QPen(qGray(c.rgb())<135?Qt::white:Qt::black,2.3,Qt::SolidLine,Qt::RoundCap));
            pen.drawLine(3,8,7,12);pen.drawLine(7,12,13,4);pen.end();
            QIcon tick;QPixmap blank(16,16);blank.fill(Qt::transparent);
            tick.addPixmap(blank,QIcon::Normal,QIcon::Off);tick.addPixmap(mark,QIcon::Normal,QIcon::On);
            button->setIcon(tick);button->setIconSize(QSize(16,16));
            button->setStyleSheet(QString("QToolButton{padding:0;background:%1;border:1px solid #b4c1cc;border-radius:3px;}"
                                         "QToolButton:hover{border:2px solid #192b40;}").arg(c.name()));
            connect(button,&QToolButton::clicked,[this,c]{colour(c);});
            palette->addWidget(button);
        }
    }
    struct CopiedArt {
        QPainterPath path;
        QPointF pos;
        QColor colour;
        QString name;
        QUuid batch;
        bool centreline=false;
        lettering::Object type;
        signs::Object sign;
    };
    QVector<CopiedArt> artClipboard;
    int clipboardTab=-1,pasteCount=0;
    bool forwardTextShortcut(const char *slot){
        auto *focus=QApplication::focusWidget();
        if(!focus)return false;
        if(auto *edit=qobject_cast<QLineEdit*>(focus)){QMetaObject::invokeMethod(edit,slot);return true;}
        if(auto *edit=qobject_cast<QPlainTextEdit*>(focus)){QMetaObject::invokeMethod(edit,slot);return true;}
        if(auto *edit=qobject_cast<QTextEdit*>(focus)){QMetaObject::invokeMethod(edit,slot);return true;}
        return false;
    }
    void copySelection(){
        if(forwardTextShortcut("copy"))return;
        auto list=items(true);
        if(list.isEmpty())return;
        artClipboard.clear();
        for(auto *i:list)
            artClipboard<<CopiedArt{i->path(),i->pos(),i->brush().color(),i->data(0).toString(),i->batch,i->centreline,i->type,i->sign};
        clipboardTab=activeTab;pasteCount=0;
    }
    void cutSelection(){
        if(forwardTextShortcut("cut"))return;
        auto list=items(true);
        if(list.isEmpty())return;
        copySelection();
        qDeleteAll(list);
        commit();
    }
    void pasteSelection(){
        if(forwardTextShortcut("paste"))return;
        if(artClipboard.isEmpty()){
            if(!QApplication::clipboard()->image().isNull())pasteTrace();
            return;
        }
        const int step=clipboardTab==activeTab?++pasteCount:0;
        const QPointF offset(5*step,5*step);
        scene.clearSelection();
        QHash<QUuid,QUuid> ids;
        for(const auto &src:artClipboard){
            auto *copy=add(src.path,src.name,src.colour);
            if(!src.batch.isNull()){
                if(!ids.contains(src.batch))ids.insert(src.batch,QUuid::createUuid());
                copy->batch=ids.value(src.batch);
            }
            copy->centreline=src.centreline;copy->type=src.type;copy->sign=src.sign;
            copy->setPos(src.pos+offset);
        }
        commit();
    }
    void installHelpMenu(){
        auto *help=menuBar()->addMenu("&Help");
        help->addAction("User manual",this,[this]{desktop::help(this,"User manual","MANUAL.md");},QKeySequence("F1"));
        help->addAction("Keyboard shortcuts",this,[this]{desktop::help(this,"Keyboard shortcuts","SHORTCUTS.md");},QKeySequence("Shift+F1"));
        help->addAction("Release notes",this,[this]{desktop::help(this,"Release notes","README.md");});
        help->addSeparator();
        help->addAction("About",this,[this]{QMessageBox::about(this,"Omega Vinyl Studio",
            QString("Omega Vinyl Studio 10.4.0\n%1-bit desktop edition\nQt %2\nThird-party notices are in the application folder.").arg(sizeof(void*)*8).arg(qVersion()));});
    }
    void orderMenus(){
        const QStringList order{"&Studio","&Design","&Path","&Cutting","&View","&Toolbars","&Help"};
        auto existing=menuBar()->actions();
        QList<QAction*> sorted;
        for(const auto &name:order)
            for(auto *a:existing)if(a->text()==name&&!sorted.contains(a))sorted<<a;
        for(auto *a:existing)if(!sorted.contains(a))sorted<<a;
        for(auto *a:existing)menuBar()->removeAction(a);
        for(auto *a:sorted)menuBar()->addAction(a);
    }
    #include "documents.inc"
    #include "project_tools.inc"
    #include "shell.inc"
    #include "welcome.inc"
    #include "interface.inc"
    #include "design_tools.inc"
    void artIcons(bool dark){
        for(auto *a:artCommands){
            QPixmap icon(40,40);icon.fill(Qt::transparent);
            QPainter p(&icon);p.setRenderHint(QPainter::Antialiasing);p.scale(2,2);
            p.setPen(QPen(QColor(dark?"#cee7ff":"#264663"),1.5));
            auto name=a->text();
            if(name=="Rectangle")p.drawRect(2,4,16,12);
            else if(name=="Ellipse")p.drawEllipse(2,3,16,14);
            else if(name=="To paths"){
                p.drawLine(3,15,10,4);p.drawLine(10,4,17,15);
                p.drawRect(1,13,4,4);p.drawRect(8,2,4,4);p.drawRect(15,13,4,4);
            }else if(name=="Text"){
                p.drawLine(3,3,17,3);p.drawLine(10,3,10,17);p.drawLine(6,17,14,17);
            }else if(name=="Pen"){
                QPainterPath nib;nib.moveTo(2,18);nib.lineTo(5,7);nib.lineTo(12,5);
                nib.lineTo(15,8);nib.lineTo(13,15);nib.closeSubpath();p.drawPath(nib);
                p.drawLine(2,18,8,12);p.drawEllipse(7,9,4,4);
                p.setPen(QPen(QColor("#10a89b"),3));p.drawLine(13,2,18,7);
            }else if(name=="Nodes"){
                QPainterPath path;path.moveTo(3,16);path.cubicTo(3,3,17,17,17,4);p.drawPath(path);
                p.setBrush(QColor("#16b3ab"));
                p.drawRect(1,14,4,4);p.drawRect(15,2,4,4);
                p.drawRect(8,8,4,4);
            }else if(name=="Colour"){
                p.setPen(Qt::NoPen);
                p.setBrush(QColor("#ed7145"));p.drawEllipse(5,1,10,10);
                p.setBrush(QColor("#3183e0"));p.drawEllipse(1,8,10,10);
                p.setBrush(QColor("#10ad90"));p.drawEllipse(9,8,10,10);
            }else if(name=="Offset"){
                p.drawRect(2,2,16,16);p.drawRect(6,6,8,8);
            }else{
                QPainterPath left,right;left.addRect(2,2,11,11);right.addRect(7,7,11,11);
                p.setPen(QPen(QColor("#99acbf"),1));p.drawPath(left);p.drawPath(right);
                p.fillPath(name=="Weld"?left.united(right):name=="Subtract"?left.subtracted(right):left.intersected(right),QColor("#137b80"));
            }
            p.end();icon.setDevicePixelRatio(2);a->setIcon(QIcon(icon));
        }
    }
    Studio(){
        lightStyle=QStringLiteral(R"(
            QWidget {font-size:13px;color:#203850;}
            QWidget#inspector {background:#f5f7fa;}
            QLabel#section {font-size:11px;font-weight:bold;color:#26767b;padding-top:4px;}
            QMainWindow, QDockWidget, QToolBar {background:#f4f7fa;color:#203850;}
            QToolBar {spacing:2px;padding:4px;border-bottom:1px solid #ccd6df;}
            QToolBar#primary {background:#162b42;}
            QToolBar#primary QToolButton {color:white;}
            QToolBar#primary QToolButton:hover {background:#32516a;}
            QToolButton {border:0;padding:5px 8px;border-radius:3px;color:#163249;}
            QToolButton:hover,QPushButton:hover {background:#dce9f1;}
            QToolButton:checked {background:#096e70;color:white;}
            QDoubleSpinBox,QSpinBox,QListWidget,QComboBox,QPushButton {background:white;border:1px solid #c5d1dd;border-radius:3px;padding:4px;}
            QListWidget::item {padding:3px;}
            QPushButton {font-weight:bold;}
            QStatusBar {background:#e6ecf2;color:#304960;}
            QDockWidget::title {background:#dfe8f1;padding:6px;font-weight:bold;color:#233e56;}
            QTabBar::tab {background:#dbe4ee;color:#37516c;padding:6px 12px;min-width:90px;}
            QMainWindow > QTabBar::tab {min-width:52px;padding:6px 8px;}
            QTabBar::tab:selected {background:white;color:#0a676c;border-bottom:3px solid #0c9692;}
            QMenuBar::item {padding:5px 9px;}
            QMenu::item {padding:6px 20px;}
        )");
        setWindowTitle("Omega Vinyl Studio   /   10.4.0");desktop::fitScreen(this,1240,780);
        auto run=js.evaluate(script(":/engine.js"));
        if(run.isError())qFatal("Engine load failed");
        QDir().mkpath(QFileInfo(recovery).absolutePath());
        installTabs();
        view.setRenderHint(QPainter::Antialiasing);
        view.setDragMode(QGraphicsView::RubberBandDrag);
        view.setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        view.changed=[this]{commit();};
        view.editLettering=[this]{
            auto selection=items(true);
            if(selection.size()==1&&selection.first()->sign.active())signDesigner();
            else editText();
        };
        connect(&scene,&QGraphicsScene::selectionChanged,this,[this]{if(!busy){
            QSignalBlocker block(scene);
            QSet<QUuid> ids;
            for(auto *i:items(true))if(!i->batch.isNull())ids.insert(i->batch);
            if(!ids.isEmpty())for(auto *i:items())if(ids.contains(i->batch))i->setSelected(true);
            properties();
        }});
        auto *dock=new QDockWidget("  PRODUCTION",this);
        dock->setObjectName("production");
        propertiesDock=dock;dock->setWindowTitle("Design properties");
        auto *scroll=new QScrollArea;
        scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);
        dock->setMinimumWidth(275);
        auto *panel=new QWidget;
        panel->setObjectName("inspector");
        auto *form=new QFormLayout(panel);
        form->setVerticalSpacing(4);form->setContentsMargins(7,5,7,5);
        auto section=[form](QString text){
            auto *label=new QLabel(text);label->setObjectName("section");form->addRow(label);
        };
        auto *column=new QWidget;
        auto *stack=new QVBoxLayout(column);stack->setContentsMargins(0,0,0,0);
        scroll->setWidget(panel);stack->addWidget(scroll);
        dock->setWidget(column);addDockWidget(Qt::RightDockWidgetArea,dock);
        for(auto *box:{&widthMM,&heightMM,&w,&h,&gap,&x,&y}){
            box->setRange(0,50000);box->setSuffix(" mm");box->setKeyboardTracking(false);
        }
        widthMM.setMinimum(1);heightMM.setMinimum(1);
        if(!qApp->arguments().contains("--test"))defaults.load(desktop::folder()+"/preferences.ini");
        resetMedia();
        x.setMinimum(-50000);y.setMinimum(-50000);
        copies.setRange(1,500);angle.setRange(-360,360);
        section("MATERIAL");
        form->addRow("Media width",&widthMM);form->addRow("Length",&heightMM);
        section("TRANSFORM");
        auto dimensions=[&](QString left,QDoubleSpinBox &a,QString right,QDoubleSpinBox &b){
            auto *row=new QHBoxLayout;row->setSpacing(5);
            for(auto *field:{&a,&b}){
                field->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
                field->setMinimumWidth(78);
            }
            row->addWidget(new QLabel(left));row->addWidget(&a,1);
            row->addWidget(new QLabel(right));row->addWidget(&b,1);
            form->addRow(row);
        };
        dimensions("X",x,"Y",y);dimensions("W",w,"H",h);
        form->addRow("Rotate by",&angle);
        auto *apply=new QPushButton("Apply to selection");form->addRow(apply);
        connect(apply,&QPushButton::clicked,[this]{
            auto b=bounds();
            if((b.width()&&w.value()==0)||(b.height()&&h.value()==0))return;
            QTransform t;t.translate(x.value(),y.value());t.rotate(angle.value());
            t.scale(b.width()?w.value()/b.width():1,b.height()?h.value()/b.height():1);
            t.translate(-b.x(),-b.y());
            view.applySelection(t);
            angle.setValue(0);
        });
        view.selectionBox=[this]{return bounds();};
        view.applySelection=[this](QTransform t){
            for(auto *i:items(true)){
                auto p=t.map(i->mapToScene(i->path()));
                if(i->type.active())i->type.transform(i->sceneTransform()*t);
                if(i->sign.active())i->sign.transform(i->sceneTransform()*t);
                i->setPos(0,0);i->setPath(p);
            }
            commit();
        };
        auto *layerDock=new QDockWidget("Layers  /  Cut visibility",this);
        layerDock->setWindowTitle("Layers");
        layerDock->setObjectName("layers");layerPanel(layerDock);
        layers.setMinimumHeight(48);
        addDockWidget(Qt::RightDockWidgetArea,layerDock);
        installNavigator();
        resizeDocks({dock,layerDock,findChild<QDockWidget*>("navigator")},{435,120,150},Qt::Vertical);
        connect(&layers,&QListWidget::itemChanged,[this](QListWidgetItem *row){
            auto *i=items().at(layers.row(row));
            for(auto *part:items())if(i==part||(!i->batch.isNull()&&part->batch==i->batch))
                part->setVisible(row->checkState()==Qt::Checked);
            QTimer::singleShot(0,this,[this]{commit();});
        });
        connect(&layers,&QListWidget::itemClicked,[this](QListWidgetItem *row){
            auto *i=items().at(layers.row(row));
            bool extend=QApplication::keyboardModifiers()&Qt::ControlModifier;
            bool was=i->isSelected();
            if(!extend)scene.clearSelection();
            if(!i->locked&&i->isVisible()){
                QSignalBlocker guard(scene);
                for(auto *part:items())if(part==i||(!i->batch.isNull()&&i->batch==part->batch))
                    part->setSelected(!extend||!was);
            }
            properties();
        });
        cutDock=new QDockWidget("Cut settings",this);cutDock->setObjectName("cutPanel");
        auto *cutPanel=new QWidget;stack=new QVBoxLayout(cutPanel);
        auto *cutForm=new QFormLayout;stack->addLayout(cutForm);
        cutForm->addRow("Copies across",&copies);cutForm->addRow("Spacing",&gap);cutForm->addRow(&mirror);cutForm->addRow(&weed);
        auto *cutScroll=new QScrollArea;
        cutScroll->setWidgetResizable(true);cutScroll->setFrameShape(QFrame::NoFrame);
        cutScroll->setWidget(cutPanel);cutDock->setMinimumWidth(280);
        cutDock->setWidget(cutScroll);addDockWidget(Qt::RightDockWidgetArea,cutDock);cutDock->hide();
        installTraceDock();
        for(auto *box:{&widthMM,&heightMM,&gap})connect(box,&QDoubleSpinBox::editingFinished,[this]{commit();});
        connect(&copies,&QSpinBox::editingFinished,[this]{commit();});
        for(auto *box:{&mirror,&weed})connect(box,&QCheckBox::clicked,[this]{commit();});
        auto *devices=new QHBoxLayout;
        profileButton=new QPushButton;
        auto *trial=new QPushButton("Test cut");
        devices->addWidget(profileButton,1);devices->addWidget(trial);stack->addLayout(devices);
        connect(profileButton,&QPushButton::clicked,this,[this]{editProfiles();});
        connect(trial,&QPushButton::clicked,this,[this]{preview(true);});
        if(!QCoreApplication::arguments().contains("--test")&&!profiles.load(profileFile))
            QTimer::singleShot(0,this,[this]{warn("Invalid cutter settings. Generic defaults are active.");});
        displayProfile();
        auto *layoutButton=new QPushButton("Optimize / tile...");
        layoutButton->setToolTip("Nest copies and tile long rolls to save vinyl.");
        connect(layoutButton,&QPushButton::clicked,this,[this]{optimize();});
        auto *sheetButtons=new QHBoxLayout;
        auto *stickers=new QPushButton("Print + contour...");
        stickers->setToolTip("Create print-and-cut registration marks and sticker contour sheets.");
        connect(stickers,&QPushButton::clicked,this,[this]{printCut();});
        sheetButtons->addWidget(layoutButton);sheetButtons->addWidget(stickers);stack->addLayout(sheetButtons);
        auto *centre=new QPushButton("Plotter Control Centre...");
        centre->setToolTip("Preflight duplicate cuts, tune VS/FS speed and force, and review tool paths.");
        auto *queueButton=new QPushButton("Cutting Manager...");
        queueButton->setToolTip("View queued, scheduled, sent, and interrupted jobs across cutters.");
        auto *centreRow=new QHBoxLayout;centreRow->addWidget(centre);centreRow->addWidget(queueButton);stack->addLayout(centreRow);
        connect(queueButton,&QPushButton::clicked,this,[this]{cuttingManager(this);});
        connect(centre,&QPushButton::clicked,this,[this]{cuttingCentre();});
        auto *go=new QPushButton("Preview and cut");go->setStyleSheet("background:#087870;color:white;padding:12px;font-weight:bold");
        go->setToolTip("Default cutting flow: inspect paths, send to cutter, queue, or export UDisk / PLT.");
        stack->addWidget(go);connect(go,&QPushButton::clicked,[this]{preview();});
        auto *bar=addToolBar("File");
        bar->setObjectName("primary");bar->setMovable(false);
        installModes(bar);
        auto action=[&](QString title,auto fn,QString key=QString()){
            auto *a=bar->addAction(title);connect(a,&QAction::triggered,this,fn);
            if(!key.isEmpty())a->setShortcut(QKeySequence(key));
        };
        action("New",[this]{newDocument();},"Ctrl+N");
        action("Open",[this]{
            auto file=QFileDialog::getOpenFileName(this,"Open",{},"Project (*.cutproj)");
            if(!file.isEmpty())newDocument(file);
        },"Ctrl+O");
        action("Save",[this]{saveCurrent();},"Ctrl+S");
        action("Import / Trace",[this]{importArt();},"Ctrl+I");
        action("Production",[this]{manageJobs(this,widthMM.value(),heightMM.value());},"Ctrl+J");
        action("Undo",[this]{undo(-1);},"Ctrl+Z");action("Redo",[this]{undo(1);},"Ctrl+Y");
        action("Fit",[this]{view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);},"Ctrl+0");
        action("Duplicate",[this]{
            auto list=items(true);scene.clearSelection();
            QHash<QUuid,QUuid> ids;
            for(auto *i:list){
                auto *copy=add(i->path(),i->data(0).toString(),i->brush().color());
                if(!i->batch.isNull()){
                    if(!ids.contains(i->batch))ids.insert(i->batch,QUuid::createUuid());
                    copy->batch=ids.value(i->batch);
                }
                copy->centreline=i->centreline;copy->type=i->type;copy->sign=i->sign;copy->setPos(i->pos()+QPointF(5,5));
            }
            commit();
        },"Ctrl+D");
        action("Delete",[this]{qDeleteAll(items(true));commit();},"Delete");
        bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        bar->setIconSize(QSize(19,19));
        for(auto *item:bar->actions())if(!item->text().isEmpty()){
            item->setIcon(commandIcon(item->text()));
            if(QStringList{"Undo","Redo","Fit","Duplicate","Delete"}.contains(item->text())){
                if(auto *tool=qobject_cast<QToolButton*>(bar->widgetForAction(item)))
                    tool->setToolButtonStyle(Qt::ToolButtonIconOnly);
            }
        }
        bar=new QToolBar("Artwork");addToolBar(Qt::LeftToolBarArea,bar);bar->setMovable(false);
        action("Pen",[this]{editPath(true);});
        action("Nodes",[this]{editPath(false);});
        action("Rectangle",[this]{QPainterPath p;p.addRect(0,0,100,50);place(p,"Rectangle");});
        action("Ellipse",[this]{QPainterPath p;p.addEllipse(0,0,60,60);place(p,"Ellipse");});
        action("Text",[this]{editText();},"Ctrl+T");
        action("To paths",[this]{toPaths();},"Ctrl+Shift+O");
        action("Colour",[this]{
            auto c=QColorDialog::getColor(ink,this);if(!c.isValid())return;
            colour(c);
        });
        action("Weld",[this]{combine(0);});action("Subtract",[this]{combine(1);});action("Intersect",[this]{combine(2);});
        action("Offset",[this]{vectorTool(Tool::Offset);});
        drawingTools=bar;
        for(auto *a:bar->actions())addAction(a);
        pathTools();
        addToolBarBreak();
        workspaceTools();
        installStation();
        designTools();
        cuttingTools();
        connect(lines,&QAction::toggled,this,[this]{resetStationReport();});
        bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        bar->setIconSize(QSize(20,20));
        installContext();installHelpMenu();installInterface();orderMenus();
        Document first;first.title=QString("Untitled %1").arg(++untitled);first.saved=state();
        documents<<first;activeTab=0;tabs.addTab(first.title);
        statusBar()->showMessage("Drag guides from rulers   |   Right-click guide to remove   |   Alt bypasses snap");
        refresh();
        QTimer::singleShot(0,this,[this]{
            view.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
            if(!testingUI())recoverSessions();
            if(cursor<0)commit();
            if(!testingUI()&&documents.size()==1&&items().isEmpty()&&QSettings(uiFile(),QSettings::IniFormat).value("welcome",true).toBool())welcome(true);
        });
    }
    ~Studio(){view.onPaint={};disconnect(&tabs,nullptr,this,nullptr);busy=true;disconnect(&scene,nullptr,this,nullptr);view.setScene(nullptr);}
};
int main(int argc,char **argv){
    QApplication app(argc,argv);
    QApplication::setWindowIcon(QIcon(":/branding/omega.png"));
    int mayekId=QFontDatabase::addApplicationFont(":/third_party/NotoSansMeeteiMayek-Regular.ttf");
    if(mayekId<0)qWarning()<<"Could not load Meetei Mayek font";
    QApplication::setStyle("Fusion");
    if(app.arguments().contains("--test")){
        QJSEngine js;
        auto r=js.evaluate(script(":/engine.js")+"\n"+script(":/tests.js"));
        if(r.isError()){qWarning()<<r.toString();return 1;}
        if(!r.toBool())return 1;
        QTemporaryDir scratch;
        if(!scratch.isValid())return 2;
        if(int result=checkStickers(js,scratch.path(),app.arguments().contains("--capture")))return result;
        if(int result=testProduction(scratch.path(),app.arguments().contains("--capture")))return result;
        if(int result=testRelease(scratch.path(),app.arguments().contains("--capture")))return result;
        try{
            #include "spool_tests.inc"
        }catch(const QString &error){qWarning()<<error;return 919;}
        #include "controller_tests.inc"
        #include "output_tests.inc"
        #include "arc_tests.inc"
        if(int result=testMaterial(app.arguments().contains("--capture")))return result;
        if(int result=checkImports(scratch.path(),js))return result;
        cutter::Profiles presets;
        cutter::Editor settings(presets,nullptr);
        settings.copy.click();
        settings.name.setText("Shop cutter");
        settings.flow.setCurrentIndex(1);
        settings.baud.setCurrentText("38400");
        settings.offset.setValue(0.25);
        settings.overcut.setValue(0.5);
        settings.useSpeed.setChecked(true);
        settings.speed.setValue(12);
        settings.capture();
        QString profileTest=scratch.filePath("profiles.json");
        if(!settings.draft.save(profileTest)||!presets.load(profileTest)||
            presets.list.size()!=2||presets.active!=1||presets.current().flow!=1||
            presets.current().baud!=38400||presets.list[0].offset!=0)return 34;
        auto sample=js.globalObject().property("testPattern").call({40,40,js.toScriptValue(presets.current().options())});
        if(!sample.property("hpgl").toString().startsWith("IN;PA;VS12;PU"))return 35;
        if(app.arguments().contains("--capture"))settings.grab().save("profiles.png");
        #include "driver_tests.inc"
        {
            auto output=js.evaluate("prepare([[[90,80],[91,80]],[[10,80],[11,80]]],100,100,1,0,false,true,40,null,{lines:true,speed:5})");
            if(output.isError())return 150;
            cutting::Plan plan(output,100);
            if(plan.paths.size()!=4||plan.output(1)!=output.property("hpgl").toString().toLatin1())return 151;
            if(!plan.optimize()||plan.order.first()!=1||plan.order.last()!=3)return 152;
            auto twice=plan.output(2);
            if(!twice.startsWith("IN;PA;VS5;PU400,800;PD440,800;PU;PU400,800;PD440,800;PU;")||
                twice.count("PU;")!=8||!plan.output(9).isEmpty())return 153;
            cutting::Plan nested(sample,45);
            if(nested.optimize()||nested.order.first()!=0)return 154;
            cutting::Preview preview(plan,100,false);
            preview.passes.setValue(2);preview.slider.setValue(10000);
            if(preview.head->pos()!=plan.paths.last().points.last())return 155;
            auto calibrated=presets;
            calibrated.list[calibrated.active].scaleX=1.05;
            if(!calibrated.save(profileTest)||!calibrated.load(profileTest)||calibrated.current().scaleX!=1.05)return 156;
        }
        #include "smart_tests.inc"
        #include "lettering_tests.inc"
        Studio window;
        window.recovery=scratch.filePath("test.cutproj");
        app.processEvents();
        #include "type_tests.inc"
        #include "symbol_tests.inc"
        {
            if(mayekId<0)return 86;
            lettering::Style s;
            s.family=QFontDatabase::applicationFontFamilies(mayekId).value(0);
            s.text=QString::fromUtf8(u8"\uabc3\uabe4\uabc7\uabe9 \uabc3\uabcc\uabe6\uabdb");
            auto mayek=lettering::render(s);
            if(!mayek.error.isEmpty()||mayek.object.face.isEmpty())return 87;
            if(app.arguments().contains("--capture")){
                lettering::Dialog native(s,window.ink,nullptr);
                native.show();app.processEvents();native.grab().save("mayek.png");
            }
            s.family=QApplication::font().family();s.text="OMEGA VINYL";
            auto straight=lettering::render(s);
            s.tracking=1.5;
            if(lettering::render(s).object.face.boundingRect().width()<=straight.object.face.boundingRect().width())return 88;
            s.guide.moveTo(20,90);s.guide.cubicTo(90,20,200,110,340,80);
            for(int mode=lettering::Straight;mode<=lettering::Envelope;mode++){
                s.mode=mode;
                auto r=lettering::render(s);
                if(!r.error.isEmpty()||r.object.face.isEmpty())return 89;
            }
            s.mode=lettering::Straight;s.text="OMEGA\nVINYL";
            auto tight=lettering::render(s);
            s.leading=2;
            if(lettering::render(s).object.face.boundingRect().height()<=tight.object.face.boundingRect().height())return 90;
            s.mode=lettering::Follow;
            if(lettering::render(s).error.isEmpty())return 91;
            s.text="OMEGA VINYL";
            auto *guide=window.add(s.guide,"Baseline");
            window.setTextObject(nullptr,lettering::render(s).object,guide);
            if(guide->isVisible()||window.visibleArt().size()!=1)return 92;
            window.scene.clear();
            s.guide={};s.mode=lettering::Arch;s.bold=true;s.radius=110;
            s.outline=1.2;s.dx=2.5;s.dy=3;
            lettering::Dialog dialog(s,window.ink,nullptr);
            dialog.show();app.processEvents();
            if(!dialog.result.error.isEmpty())return 93;
            if(app.arguments().contains("--capture"))dialog.grab().save("lettering.png");
            dialog.close();
            window.setTextObject(nullptr,dialog.result.object,nullptr);
            auto *item=window.items().first();item->moveBy(20,15);window.commit();
            auto bytes=window.state();
            window.scene.clear();window.restore(bytes);
            if(window.state()!=bytes||window.visibleArt().size()!=3)return 94;
            item=window.items().first();
            if(item->type.style.text!=s.text||item->pos()!=QPointF(20,15))return 95;
            auto job=window.prepareArt(window.visibleArt(),window.ink.name(),420,false);
            if(job.isError()||job.property("open").toInt()!=0)return 96;
            if(!sticker::vectors(window.visibleArt()).error.isEmpty())return 97;
            item->setSelected(true);window.toPaths();
            if(window.items().size()!=3||window.items().first()->type.active())return 98;
            window.undo(-1);
            if(window.state()!=bytes)return 99;
            auto *restored=window.items().first();
            auto updated=restored->type.style;
            updated.text="VINYL";
            auto next=lettering::render(updated);
            if(!next.error.isEmpty())return 100;
            QPointF anchor=restored->sceneBoundingRect().topLeft();
            window.setTextObject(restored,next.object,nullptr);
            if(restored->type.style.text!="VINYL"||QLineF(anchor,restored->sceneBoundingRect().topLeft()).length()>.1)return 101;
            window.scene.clear();window.history.clear();window.cursor=-1;window.commit();
        }
        {
            QPainterPath symbol;symbol.addEllipse(0,0,40,40);
            sticker::Options options;options.copies=3;options.four=true;options.perimeter=true;
            auto sheet=sticker::arrange(sticker::vectors({{symbol,Qt::red}}),options);
            if(!sheet.error.isEmpty())return 81;
            auto measured=sticker::nominal(sheet);
            for(auto &p:measured)p+=QPointF(2,-1);
            auto alignment=sticker::align(sheet,measured);
            if(!alignment.error.isEmpty())return 82;
            auto corrected=alignment.transform.map(sheet.contour);
            window.weed.setChecked(true);window.mirror.setChecked(true);window.copies.setValue(5);
            auto crosses=window.prepareArt({{sticker::crosses(sheet),Qt::black}},QString(),297,true,210,false,0,true);
            auto testPlot=artwork::plot(crosses.property("hpgl").toString().toLatin1());
            if(crosses.isError()||!testPlot.error.isEmpty()||testPlot.paths.size()!=17)return 1006;
            for(bool pen:{false,true}){
                auto result=window.prepareArt({{corrected,Qt::black}},QString(),297,true,210,false,0,pen);
                if(result.isError()||result.property("open").toInt()!=0||
                   result.property("paths").property("length").toInt()!=3)return 83;
                auto plot=artwork::plot(result.property("hpgl").toString().toLatin1());
                if(!plot.error.isEmpty()||plot.paths.size()!=3)return 84;
                QRectF actual;
                for(const auto &p:plot.paths)actual|=QTransform(1./40,0,0,-1./40,0,297).map(p).boundingRect();
                if(QLineF(actual.topLeft(),corrected.boundingRect().topLeft()).length()>.05||
                   QLineF(actual.bottomRight(),corrected.boundingRect().bottomRight()).length()>.05)return 85;
            }
            window.weed.setChecked(false);window.mirror.setChecked(false);window.copies.setValue(1);
        }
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
        window.load(window.documents[window.activeTab].snapshot);
        if(window.state()!=original)return 4;
        QByteArray legacy=original.left(original.size()-8);
        legacy[3]=1;
        auto &view=window.view;
        view.addGuide(0,121.25);
        view.addGuide(1,80);
        auto guided=window.state();
        window.restore(legacy);
        if(window.state()!=original)return 6;
        window.restore(guided);
        if(window.state()!=guided||window.items().size()!=1)return 7;
        auto *first=window.items().first();
        first->setSelected(true);
        first->setPos(110,69);
        view.resetTransform();
        window.snapGroup();
        if(window.bounds().topLeft()!=QPointF(121.25,80))return 8;
        auto *second=window.add(rect,"Other");
        second->setPos(210,150);
        window.alignSelection(0,false);
        if(second->pos()!=QPointF(121.25,150))return 9;
        window.alignSelection(4,true);
        if(window.bounds().center().y()!=210||window.bounds().height()!=95)return 10;
        window.colour(QColor("#ffffff"));
        if(first->brush().color()!=Qt::white||second->brush().color()!=Qt::white)return 11;
        {
            for(int k=0;k<10;++k)if(design::symbol(k).isEmpty())return 140;
            QPainterPath line;line.moveTo(0,0);line.lineTo(40,0);
            auto holes=design::stoneCentres(line,3,1);
            if(holes.size()!=11)return 141;
            auto cubic=design::subdivide(line,1,true);
            if(cubic.elementCount()!=4)return 142;
            cubic.setElementPositionAt(1,4,14);
            auto split=design::subdivide(cubic,3,false);
            if(split.elementCount()!=7||QLineF(split.elementAt(3),cubic.pointAtPercent(.5)).length()>.001)return 143;
            window.groupSelection(true);
            auto grouped=window.state();
            window.scene.clearSelection();first->setSelected(true);
            if(window.items(true).size()!=2||window.units().size()!=1)return 144;
            window.lockSelection(true);
            auto locked=window.state();
            window.undo(-1);
            if(window.state()!=grouped)return 145;
            window.undo(1);
            if(window.state()!=locked||!window.items().first()->locked)return 146;
            window.lockSelection(false);
            window.scene.clear();
            for(int x:{0,60,200})window.add(rect,"Test")->setPos(x,0);
            window.distribute(0,true);
            if(window.items()[1]->pos().x()!=100)return 147;
            window.scene.clear();
            window.colour(QColor("#136f72"));
            auto *sample=window.add(design::symbol(7),"Star");
            for(int mode:{0,1,2}){
                window.scene.clearSelection();sample->setSelected(true);
                QTimer::singleShot(80,&window,[&]{
                    if(auto *dialog=qobject_cast<QDialog*>(app.activeModalWidget())){
                        if(mode==2&&app.arguments().contains("--capture")){
                            dialog->grab().save("stones.png");
                            auto *designer=dynamic_cast<stones::Dialog*>(dialog);
                            if(designer){
                                designer->pattern.setCurrentIndex(stones::Honeycomb);
                                dialog->grab().save("honeycomb.png");
                                designer->pattern.setCurrentIndex(stones::Contour);
                            }
                        }
                        dialog->accept();
                    }
                });
                window.effects(mode);
                if(window.items().size()!=mode+2)return 148;
            }
            if(sample->isVisible())return 149;
        }
        if(view.correction(QRectF(39,50,10,10),0,{})!=1)return 12;
        if(view.correction(QRectF(39,50,10,10),0,{QRectF(51,0,20,20)})!=2)return 13;
        window.restore(guided);
        window.commit();
        app.processEvents();
        if(app.arguments().contains("--capture"))window.grab().save("workspace.png");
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
        if(!valid)return 5;
        {
            window.profiles.list[0].scaleX=1.02;
            QTimer::singleShot(80,&window,[&]{
                auto *dlg=app.activeModalWidget();
                if(!dlg)return;
                dlg->findChild<QComboBox*>()->setEditText("Sample matte");
                for(auto *spin:dlg->findChildren<QSpinBox*>())if(spin->maximum()==8)spin->setValue(2);
                dlg->findChild<QPushButton*>("applyMaterial")->click();
            });
            window.materials();
            QSettings stored(scratch.filePath("materials.ini"),QSettings::IniFormat);
            if(stored.value("Sample matte/passes").toInt()!=2||window.defaultPasses!=2||
               window.jobProfile().scaleX!=1.02||window.materialName!="Sample matte")return 157;
            window.profiles.list[0].scaleX=1;
            auto example=js.evaluate("prepare([[[10,15],[45,15],[45,65],[10,65],[10,15]],[[20,25],[35,25],[35,55],[20,55],[20,25]],[[55,65],[80,15],[105,65],[55,65]]],120,80,1,0,false,true,40,null,{lines:true})");
            QTimer::singleShot(100,&window,[&]{
                if(auto *dlg=qobject_cast<QDialog*>(app.activeModalWidget())){
                    dlg->findChild<QListWidget*>()->setCurrentRow(1);
                    dlg->findChild<QSlider*>()->setValue(3200);
                    if(app.arguments().contains("--capture"))dlg->grab().save("sequence.png");
                    dlg->reject();
                }
            });
            window.showJob(example,false,"Sample",80,"sample.plt",120);
            window.materialName.clear();window.defaultPasses=1;
        }
        window.profiles=presets;
        bool pattern=false;
        QTimer::singleShot(100,&window,[&]{
            if(auto *dlg=qobject_cast<QDialog*>(app.activeModalWidget())){
                for(auto *label:dlg->findChildren<QLabel*>())
                    if(label->text().startsWith("2 paths"))pattern=true;
                if(app.arguments().contains("--capture"))dlg->grab().save("pattern.png");
                dlg->reject();
            }
        });
        window.preview(true);
        if(!pattern||window.state()!=guided)return 36;
        {
            material::Settings tiling;
            tiling.mode=material::Tiles;
            tiling.width=window.widthMM.value();tiling.height=window.heightMM.value();
            QPainterPath red,blue;
            red.addRect(0,0,880,200);blue.addRect(40,25,45,58);
            material::Art design{{red,Qt::red},{blue,Qt::blue}};
            auto plan=material::make(design,tiling);
            if(plan.sheets.size()!=2)return 57;
            auto dir=window.exportPanels(plan,"#0000ff",scratch.path(),&window);
            if(dir.isEmpty()||QDir(dir).entryList({"*.plt"},QDir::Files).size()!=1)return 58;
            QFile file(dir+"/panel-001-0000ff.plt");
            auto &panel=plan.sheets.first();
            auto result=window.prepareArt(panel.art,"#0000ff",panel.length,true);
            if(!file.open(QIODevice::ReadOnly)||file.readAll()!=result.property("hpgl").toString().toLatin1())return 59;
            if(!QFile::exists(dir+"/panels.csv")||window.state()!=guided)return 60;
            tiling.width=110;tiling.mode=material::Contours;tiling.margin=8;
            auto offcut=material::make({{blue,Qt::blue}},tiling);
            if(offcut.sheets.size()!=1||offcut.stockWidth!=110)return 224;
            bool oldWeed=window.weed.isChecked();window.weed.setChecked(true);
            auto folder=window.exportPanels(offcut,"#0000ff",scratch.path(),&window);
            window.weed.setChecked(oldWeed);
            QFile manifest(folder+"/panels.csv"),plot(folder+"/panel-001-0000ff.plt");
            if(folder.isEmpty()||!manifest.open(QIODevice::ReadOnly)||!manifest.readAll().contains(",110.00,")||
                !plot.open(QIODevice::ReadOnly)||plot.readAll().count("PU;")<2)return 225;
        }
        QImage logo(240,160,QImage::Format_ARGB32);
        logo.fill(Qt::white);
        {
            QPainter p(&logo);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#007977"));p.drawEllipse(16,25,110,110);
            p.setBrush(Qt::white);p.drawEllipse(42,51,58,58);
            p.fillRect(154,25,60,110,QColor("#e35732"));
            p.fillRect(2,2,1,1,QColor("#007977"));
        }
        logo.setPixel(4,4,qRgba(0,0,0,0));
        tracing::Settings cfg;
        cfg.threshold=200;
        cfg.tolerance=0;
        auto mono=tracing::run(js,logo,cfg);
        if(mono.layers.size()!=1||mono.contours!=3||mono.nodes!=mono.inputNodes)return 14;
        cfg.invert=true;
        auto inverted=tracing::run(js,logo,cfg);
        if(inverted.layers.isEmpty()||!inverted.layers[0].path.contains(QPointF(20,10)))return 15;
        tracing::Dialog dialog(logo,Qt::black,script(":/engine.js"),&window);
        dialog.show();
        dialog.mode.setCurrentIndex(1);
        dialog.colours.setValue(2);
        dialog.smoothing.setValue(1);
        QElapsedTimer timer;timer.start();
        while((dialog.working||dialog.dirty)&&timer.elapsed()<12000){
            app.processEvents();QThread::msleep(5);
        }
        const auto &result=dialog.output;
        if(!dialog.actions.button(QDialogButtonBox::Ok)->isEnabled()||
           result.layers.size()!=2||result.contours!=3||result.nodes>=result.inputNodes)return 16;
        if(app.arguments().contains("--capture"))dialog.grab().save("trace.png");
        dialog.close();
        window.insertTrace(result,0.5);
        if(window.items(true).size()!=2)return 17;
        for(auto *item:window.items(true)){
            auto p=item->mapToScene(item->path());
            if(p.contains(QPointF(45,50)))return 18;
            if(item->brush().color()==QColor("#007977")){
                if(!p.contains(QPointF(25,50)))return 19;
            }else if(item->brush().color()!=QColor("#e35732")||!p.contains(QPointF(100,50)))return 20;
        }
        window.undo(-1);
        if(window.state()!=guided)return 21;
        {
            window.view.setTransform(QTransform::fromScale(2,2));
            int before=window.cursor;
            window.newDocument();
            if(window.tabs.count()!=2||window.cursor!=0||!window.items().isEmpty())return 160;
            window.place(design::symbol(7),"Star");
            auto star=window.state();
            QString file=scratch.filePath("star.cutproj");
            if(!window.saveDocument(file))return 161;
            window.activate(0);
            if(window.state()!=guided||window.cursor!=before||window.view.transform().m11()!=2)return 162;
            window.newDocument(file);
            if(window.activeTab!=1||window.tabs.count()!=2||window.state()!=star)return 163;
            window.undo(-1);
            if(!window.items().isEmpty())return 164;
            window.undo(1);
            if(window.state()!=star)return 165;
            window.closeTab(1);
            if(window.state()!=guided||window.tabs.count()!=1)return 166;
            window.newDocument(file);
            window.fillRecent();
            if(window.state()!=star||window.recent->actions().size()!=2)return 167;
            if(!window.commands.contains("New")||!window.commands.contains("Full screen"))return 168;
            window.setDark(true);app.processEvents();
            if(!window.view.dark||!window.navigator||!window.navigator->scene())return 169;
            window.setDark(false);
        }
        #include "vector_tests.inc"
        #include "stencil_tests.inc"
        #include "rhinestone_tests.inc"
        #include "halftone_tests.inc"
        #include "code_tests.inc"
        #include "label_tests.inc"
        #include "print_studio_tests.inc"
        #include "label_type_tests.inc"
        #include "shape_studio_tests.inc"
        #include "trace_tests.inc"
        #include "trace_studio_tests.inc"
        #include "batch_trace_tests.inc"
        #include "export_tests.inc"
        #include "layout_tests.inc"
        #include "project_tests.inc"
        #include "centre_tests.inc"
        #include "roll_tests.inc"
        #include "production_workspace_tests.inc"
        #include "cutplot_tests.inc"
        #include "protocol_tests.inc"
        #include "driver_manager_tests.inc"
        #include "driver_setup_tests.inc"
        #include "compatibility_tests.inc"
        #include "communication_tests.inc"
        {
            cutter::Profile p;p.port="COM7";p.driver={100,256,true,false,true};
            p.scaleX=1.02;p.scaleY=.98;
            cutter::RegistrationHead head(p,{210,297},{{10,287},{200,287},{10,10}},1,nullptr);
            auto target=head.units({10,287});
            if(head.link.isEnabled()||head.go.isEnabled()||head.apply.isEnabled()||
               target!=QPoint(1020,28126)||head.physical(target)!=QPointF(10,287))return 1003;
            head.permit.click();
            if(!head.link.isEnabled()||head.save.isEnabled()||head.step.count()!=3)return 1004;
            p.dmpl=true;
            cutter::RegistrationHead blocked(p,{210,297},head.targets,1,nullptr);
            blocked.permit.click();
            if(blocked.link.isEnabled())return 1005;
        }
        #include "weeding_tests.inc"
        #include "sign_tests.inc"
        #include "vinyl_tests.inc"
        #include "precision_tests.inc"
        #include "cleanup_tests.inc"
        #include "shell_tests.inc"
        return 0;
    }
    desktop::Preferences startup;
    startup.load(desktop::folder()+"/preferences.ini");
    QSplashScreen splash(desktop::splash());
    if(startup.splash)splash.show();
    Studio studio;
    studio.show();
    splash.finish(&studio);
    return app.exec();
}
