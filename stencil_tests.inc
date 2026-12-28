{
    QPainterPath ring;
    ring.addRect(10,10,80,60);ring.addRect(20,20,60,40);
    if(stencil::islands(ring).size()!=1)return 350;
    for(double angle:{0.,90.,45.,-30.}){
        auto links=stencil::automatic(ring,{},2,angle);
        auto cut=stencil::build(ring,links,2);
        if(links.size()!=1||cut.isEmpty()||!stencil::islands(cut).isEmpty()||!curves::closed(cut))return 351;
        if(!stencil::inspect({ring},cut).isEmpty())return 352;
    }
    QPainterPath nested=ring;nested.addRect(30,30,40,20);nested.addRect(35,35,30,10);
    auto links=stencil::automatic(nested,{},2,0);
    if(stencil::islands(nested).size()!=2||!stencil::islands(stencil::build(nested,links,2)).isEmpty())return 353;
    auto manual=stencil::build(ring,{QLineF(5,40,25,40)},3);
    if(manual.contains({15,41.4})||!manual.contains({15,41.6})||!stencil::islands(manual).isEmpty())return 354;
    QPainterPath dot;dot.addRect(100,30,1,1);
    if(stencil::inspect({dot,ring},manual).isEmpty())return 355;
    auto tiny=stencil::build(ring,{QLineF(5,40,25,40)},.01);
    if(stencil::inspect({ring},tiny).isEmpty())return 356;
    QString error;
    QPainterPath open;open.moveTo(1,1);open.lineTo(2,3);
    if(!stencil::artwork({open},error).isEmpty()||error.isEmpty())return 357;
    window.newDocument();
    window.widthMM.setValue(610);window.heightMM.setValue(420);
    QFont font("Arial");font.setPixelSize(72);font.setBold(true);
    QPainterPath text;
    text.addText(0,70,font,"OMEGA");
    text.addText(0,145,font,"B8  042");
    lettering::Object object;object.style.text="OMEGA\nB8  042";object.style.family=font.family();object.face=text;
    window.setTextObject(nullptr,object,nullptr);
    auto original=window.state();
    bool passed=false;
    QTimer::singleShot(100,&window,[&]{
        auto *d=dynamic_cast<stencil::Dialog*>(app.activeModalWidget());
        if(!d)return;
        auto &v=d->view;
        int count=v.loose.size();
        if(app.arguments().contains("--capture"))d->grab().save("islands.png");
        d->widthBox.setValue(3.5);d->generate.click();
        if(v.links.isEmpty()){d->reject();return;}
        if(app.arguments().contains("--capture"))d->grab().save("stencil.png");
        auto previous=v.links;
        auto mouse=[&](QEvent::Type kind,QPointF pt){
            QMouseEvent event(kind,QPointF(v.mapFromScene(pt)),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
            QApplication::sendEvent(v.viewport(),&event);
        };
        auto mid=v.links.first().center();
        mouse(QEvent::MouseButtonPress,mid);
        mouse(QEvent::MouseButtonRelease,mid+QPointF(0,2));
        bool moved=v.links!=previous;
        d->undo.click();
        bool restored=v.links==previous;
        d->clear.click();d->undo.click();d->redo.click();
        bool clear=v.links.isEmpty()&&v.loose.size()==count;
        d->undo.click();
        d->preview.click();
        passed=count>=6&&moved&&restored&&clear&&v.loose.isEmpty()&&d->buttons.button(QDialogButtonBox::Ok)->isEnabled();
        if(passed)d->accept();else d->reject();
    });
    window.stencilMaker();
    if(!passed||window.items().size()!=1||window.items().first()->layered())return 358;
    auto result=window.prepareArt(window.visibleArt(),"",420,false);
    if(result.isError()||result.property("open").toInt()||result.property("paths").toVariant().toList().isEmpty())return 359;
    window.undo(-1);
    if(window.state()!=original||!window.items().first()->type.active())return 360;
}
