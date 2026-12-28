{
    halftone::Options spec;
    spec.width=40;spec.pitch=4;spec.minimum=.5;spec.maximum=4;spec.gap=.4;
    QImage block(10,6,QImage::Format_ARGB32);block.fill(Qt::black);
    for(auto shape:{halftone::Circle,halftone::Square,halftone::Diamond}){
        spec.shape=shape;
        auto r=halftone::render(block,spec);
        if(!r.error.isEmpty()||r.count!=60||r.size!=QSizeF(40,24)||std::abs(r.cap-3.575)>.0001)return 380;
        auto paths=cleanup::split(r.dots);
        if(paths.size()!=60)return 381;
        for(int i=0;i<paths.size();++i){
            if(!cleanup::loop(paths[i]))return 382;
            if(i%10&&qRound(paths[i].boundingRect().left()*40)-qRound(paths[i-1].boundingRect().right()*40)<16)return 383;
        }
        auto cut=window.prepareArt({{r.dots.translated(10,10),Qt::black}},"",420,true,200);
        if(cut.isError()||cut.property("open").toInt()||cut.property("duplicates").toInt()||
           cut.property("paths").toVariant().toList().size()!=60)return 384;
    }
    QImage strip(4,1,QImage::Format_ARGB32);
    strip.setPixelColor(0,0,Qt::black);strip.setPixelColor(1,0,Qt::white);
    strip.setPixelColor(2,0,Qt::transparent);strip.setPixelColor(3,0,QColor("#404040"));
    spec.width=16;
    auto normal=halftone::render(strip,spec);
    spec.invert=true;
    auto inverted=halftone::render(strip,spec);
    if(normal.count!=2||inverted.count!=2||normal.dots.contains({10,2})||inverted.dots.contains({10,2})||
       !normal.dots.contains({2,2})||!inverted.dots.contains({6,2}))return 385;
    spec.invert=false;spec.contrast=100;
    auto high=halftone::render(strip,spec);
    if(high.dots.boundingRect().right()<=normal.dots.boundingRect().right())return 386;
    spec.brightness=100;spec.contrast=0;
    if(halftone::render(strip,spec).count!=0)return 387;
    spec.brightness=0;spec.gap=4;
    if(halftone::render(strip,spec).error.isEmpty())return 388;
    spec.width=600;spec.gap=.3;
    if(halftone::render(block,spec).error.isEmpty())return 389;

    // A repeatable continuous-tone landscape for the live preview.
    QImage demo(900,660,QImage::Format_RGB32);
    QPainter paint(&demo);paint.setRenderHint(QPainter::Antialiasing);
    QLinearGradient sky(0,0,0,660);
    sky.setColorAt(0,QColor("#427bb2"));sky.setColorAt(.47,QColor("#ffce85"));
    sky.setColorAt(.55,QColor("#e78e55"));sky.setColorAt(1,QColor("#fff6ce"));
    paint.fillRect(demo.rect(),sky);paint.setPen(Qt::NoPen);paint.setBrush(Qt::white);paint.drawEllipse(QPointF(606,208),129,129);
    for(int i=0;i<3;++i){
        QPolygonF ridge;ridge<<QPointF(0,660);
        for(int x=0;x<=900;x+=4){
            double y=266+83*i+67*std::sin(x*.008+i*1.9)+17*std::cos(x*.027+i)+5*std::sin(x*.16);
            ridge<<QPointF(x,y);
        }
        ridge<<QPointF(900,660);
        paint.setBrush(QColor(i==0?"#c99b87":i==1?"#69778d":"#254560"));paint.drawPolygon(ridge);
    }
    paint.setBrush(QColor("#0d263f"));
    for(int x=0;x<920;x+=23){
        double h=100+50*std::cos(x*.014)+38*std::sin(x*.19);
        for(int i=0;i<4;++i){
            double y=640-h+i*h*.22;
            paint.drawPolygon(QPolygonF({QPointF(x,y),QPointF(x-16-i*3,y+h*.46),QPointF(x+16+i*3,y+h*.46)}));
        }
    }
    paint.end();
    window.newDocument();window.widthMM.setValue(610);window.heightMM.setValue(420);
    auto before=window.state();
    auto oldInk=window.ink;window.ink=QColor("#164668");
    int inserted=0;
    QTimer::singleShot(90,&window,[&]{
        auto *d=dynamic_cast<halftone::Dialog*>(app.activeModalWidget());
        if(!d)return;

        d->pitch.setValue(2.5);d->maximum.setValue(2.1);d->gap.setValue(.35);
        d->minimum.setValue(.55);d->contrast.setValue(5);d->setImage(demo);
        if(app.arguments().contains("--capture"))d->grab().save("halftone.png");
        auto dots=d->result.dots;
        d->compare.click();
        if(d->result.dots!=dots){d->reject();return;}
        d->compare.click();
        inserted=d->result.count;
        d->widthMM.setValue(100);d->pitch.setValue(5);d->updatePreview();
        if(!inserted||!d->buttons.button(QDialogButtonBox::Ok)->isEnabled()){d->reject();return;}
        inserted=d->result.count;d->accept();
    });
    window.photoHalftone();window.ink=oldInk;
    if(!inserted||window.items().size()!=1||window.items().first()->pos()!=QPointF(10,10))return 390;
    auto plan=window.prepareArt(window.visibleArt(),"",420,false);
    if(plan.isError()||plan.property("open").toInt()||plan.property("paths").toVariant().toList().size()!=inserted)return 391;
    window.undo(-1);
    if(window.state()!=before)return 392;
}
