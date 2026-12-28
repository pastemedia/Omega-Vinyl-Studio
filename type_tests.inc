{
    using namespace lettering;
    Style s;s.family=QFontInfo(QApplication::font()).family();s.text="AVATAR";
    auto original=render(s);
    s.pair="AV";s.adjustment=4;
    auto spaced=render(s);
    if(!spaced.error.isEmpty()||spaced.object.face.boundingRect().width()<=original.object.face.boundingRect().width())return 190;
    s.adjustment=0;s.pair.clear();
    s.mode=Vertical;s.text="VINE";
    auto vertical=render(s);
    if(!vertical.error.isEmpty()||vertical.object.face.boundingRect().height()<s.size*3)return 191;
    if(clusters(QString::fromUtf8("a\xcc\x81" "b")).size()!=2)return 192;
    s.mode=Taper;s.amount=65;s.stretch=125;
    if(!render(s).error.isEmpty())return 193;
    s.mode=Follow;s.guide.moveTo(20,100);s.guide.lineTo(400,100);
    s.position=0;s.baseline=3;s.kerning=false;s.direction=1;
    auto left=render(s);
    s.position=100;
    auto right=render(s);
    if(!left.error.isEmpty()||!right.error.isEmpty()||
       right.object.face.boundingRect().left()<=left.object.face.boundingRect().left())return 194;
    s.reverse=true;
    auto reverse=render(s);
    if(!reverse.error.isEmpty()||reverse.object.face.boundingRect().left()>21)return 195;
    auto bytes=presetData(s);
    Style copy;copy.text="NEW";copy.guide.moveTo(0,0);copy.guide.lineTo(250,0);
    if(!readPreset(bytes,copy)||copy.text!="NEW"||copy.guide.length()!=250||!copy.reverse||
        copy.stretch!=125||copy.position!=100||copy.kerning||readPreset(bytes.left(12),copy))return 196;
    auto path=scratch.filePath("typography.ini");
    QSettings prefs(path,QSettings::IniFormat);
    prefs.setValue("styles/Sign",bytes);
    rememberFont(prefs,s.family);rememberFont(prefs,s.family);prefs.sync();
    Browser browser(path,s.family,"Omega Vinyl",nullptr);
    browser.filter.setCurrentIndex(2);
    if(browser.list.count()!=1||browser.selected()!=s.family)return 197;
    browser.favourite.click();browser.filter.setCurrentIndex(1);
    if(browser.selected()!=s.family)return 198;
    browser.filter.setCurrentIndex(0);browser.show();app.processEvents();
    if(app.arguments().contains("--capture"))browser.grab().save("fonts.png");
    browser.close();
    Dialog dialog(copy,window.ink,nullptr,path);
    dialog.presets.setCurrentIndex(1);dialog.applyPreset();
    if(dialog.value.text!="NEW"||dialog.value.position!=100||!dialog.reverse.isChecked())return 199;
    s.reverse=false;s.position=36;s.text="OMEGA VINYL";s.baseline=-3;
    s.guide=QPainterPath();s.guide.moveTo(20,110);s.guide.cubicTo(160,10,240,180,440,60);
    Dialog preview(s,window.ink,nullptr,path);preview.show();app.processEvents();
    if(!preview.result.error.isEmpty())return 200;
    if(app.arguments().contains("--capture"))preview.grab().save("path-type.png");
    auto point=preview.view.mapFromScene(s.guide.pointAtPercent(.12));
    QMouseEvent press(QEvent::MouseButtonPress,QPointF(point),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(preview.view.viewport(),&press);
    if(preview.position.value()>=36||preview.position.value()<0)return 205;
    preview.position.setValue(36);preview.refresh();
    preview.close();
    auto *base=window.add(s.guide,"Reference");
    window.setTextObject(nullptr,preview.result.object,base);
    auto data=window.state();
    if(data[3]!=char(5))return 201;
    auto saved=scratch.filePath("type15.cutproj");
    if(!window.save(saved,data))return 206;
    window.scene.clear();window.load(saved);
    if(window.state()!=data||window.items().last()->type.style.position!=36)return 202;
    window.items().last()->setSelected(true);window.toPaths();
    auto cut=window.prepareArt(window.visibleArt(),"",420,false);
    if(cut.isError()||cut.property("open").toInt())return 203;
    window.undo(-1);
    if(window.state()!=data)return 204;
    window.scene.clear();window.history.clear();window.cursor=-1;window.commit();
}
{
    using namespace lettering;
    Style s;s.family=QFontInfo(QApplication::font()).family();s.text="H";s.bold=true;s.size=42;
    auto single=render(s).object.face.boundingRect();
    s.text="HH";
    auto pair=render(s);
    if(pair.glyphs.size()!=2)return 251;
    s.edits[1]={single.width()-pair.object.face.boundingRect().width()+.4,0,0,100};
    s.weld=true;
    auto merged=render(s);
    if(!merged.error.isEmpty()||merged.object.face.toSubpathPolygons().size()!=1||
       qAbs(merged.object.face.boundingRect().width()-single.width()-.4)>.05)return 252;
    s.text="O";s.edits.clear();
    auto hole=render(s).object.face;
    if(hole.contains(hole.boundingRect().center())||hole.toSubpathPolygons().size()!=2)return 253;
    s.text="OMEGA";s.mode=Arch;s.radius=145;s.tracking=1.5;
    s.outline=1.2;s.outer=1.4;s.dx=3;s.dy=4;s.border=QColor("#fff2cc");s.rim=QColor("#153b50");s.shadow=QColor("#e69b32");
    auto path=scratch.filePath("text28.ini");
    Dialog studio(s,QColor("#087a75"),nullptr,path);
    studio.show();app.processEvents();
    if(studio.strip.count()!=5)return 254;
    studio.strip.setCurrentRow(2);
    studio.shiftY.setValue(-3);studio.turn.setValue(-6);studio.scaleGlyph.setValue(112);
    studio.refresh();app.processEvents();
    auto obj=studio.result.object;
    if(!studio.result.error.isEmpty()||obj.layers(Qt::black).size()!=4||
       obj.style.edits.size()!=1||obj.style.edits[2].y!=-3||obj.style.edits[2].rotation!=-6)return 255;
    if(app.arguments().contains("--capture"))studio.grab().save("text-studio.png");
    studio.wire.setChecked(true);studio.resetGlyph.click();
    if(!studio.value.edits.isEmpty()||studio.scene.items().size()!=4)return 180;
    studio.close();
    Style saved;saved.text="Different";
    if(!readPreset(presetData(obj.style),saved)||!saved.weld||saved.outer!=1.4||saved.rim!=s.rim||
       !saved.edits.isEmpty()||saved.text!="Different")return 181;
    window.setTextObject(nullptr,obj,nullptr);
    auto data=window.state();auto file=scratch.filePath("type28.cutproj");
    if(data[3]!=char(9)||!window.save(file,data))return 182;
    window.scene.clear();window.load(file);
    if(window.state()!=data||window.items().size()!=1||window.visibleArt().size()!=4)return 183;
    auto restored=window.items().first()->type;
    if(restored.style.edits[2].scale!=112||!restored.style.weld||restored.outerBack.isEmpty())return 184;
    for(auto &layer:window.visibleArt()){
        auto job=window.prepareArt(window.visibleArt(),layer.colour.name(),420,true);
        if(job.isError()||job.property("open").toInt()||job.property("paths").toVariant().toList().size()>24){
            qWarning()<<"Lettering pass"<<layer.colour<<job.toString();return 185;
        }
    }
    window.scene.clear();window.history.clear();window.cursor=-1;window.commit();
}
