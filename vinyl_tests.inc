{
    using namespace vinyl;
    try{
        window.newDocument();window.profiles=cutter::Profiles{};window.materialName.clear();window.defaultPasses=1;
        const QColor teal("#087870"),gold("#e48c32"),blue("#19334c");
        Path lower,upper,badge,extra;
        lower.addRect(0,0,100,55);upper.addRect(25,12,40,31);
        badge.addEllipse(34,18,18,18);extra.addRect(105,2,8,8);
        material::Art source{{lower,teal},{upper,gold},{extra,teal}};
        auto layers=separate(source,true);
        if(layers.size()!=2||!layers[0].shape.contains({108,6}))return 216;
        source.append(material::Part{badge,teal});
        if(separate(source,false).size()!=3)return 217;
        bool rejected=false;
        Path line;line.moveTo(1,1);line.lineTo(2,2);
        try{separate({{line,blue}},false);}catch(const QString &){rejected=true;}
        if(!rejected)return 218;
        Settings options;options.width=320;options.height=160;
        options.marks=0;options.knockout=true;
        Path tiny;tiny.addRect(0,0,.001,.001);
        if(make(separate({{tiny,teal}},true),options).error.isEmpty())return 237;
        tiny.addRect(10,10,4,4);
        auto trimmed=make(separate({{tiny,teal}},true),options);
        if(!trimmed.error.isEmpty()||trimmed.collapsed!=1)return 238;
        auto plan=make(layers,options);
        auto &base=plan.passes[0].shape;
        auto centre=plan.passes[1].shape.boundingRect().center();
        if(base.contains(centre)||plan.passes[0].feed<=plan.passes[1].feed)return 219;
        auto edge=centre-QPointF(19.5,0);
        if(base.contains(edge))return 220;
        options.overlap=1;
        auto trap=make(layers,options);
        if(!trap.passes[0].shape.contains(edge)||trap.passes[0].shape.contains(centre))return 221;
        options.copies=2;options.marks=2;options.mirror=true;
        layers[1].pad=6;
        plan=make(layers,options);
        if(!plan.error.isEmpty()||plan.marks.toSubpathPolygons().size()!=3||plan.total!=2*plan.feed)return 222;
        if(plan.passes[0].box.intersects(plan.marks)||plan.passes[1].box.intersects(plan.marks))return 223;
        auto before=window.state();
        auto dir=window.exportVinyl(plan,options,scratch.path(),&window);
        QFile manifest(QDir(dir).filePath("application-order.csv"));
        if(dir.isEmpty()||!manifest.open(QIODevice::ReadOnly)||manifest.readAll().count('\n')!=3)return 224;
        QVector<QByteArray> marks;
        for(int i=0;i<2;++i){
            auto &pass=plan.passes[i];
            auto job=window.prepareVinyl(plan,i);
            if(job.isError())return 225;
            cutting::Plan prepared(job,pass.feed);
            if(prepared.paths.size()<6||prepared.paths.last().kind!="Box")return 226;
            QFile f(QDir(dir).filePath(filename(i,pass.colour)));
            if(!f.open(QIODevice::ReadOnly)||f.readAll()!=prepared.output(1))return 227;
            for(int j=0;j<3;++j){
                if(!i)marks<<prepared.paths[j].code;
                else if(!marks.contains(prepared.paths[j].code))return 228;
            }
        }
        if(window.state()!=before)return 229;
        options.width=30;
        if(make(layers,options).error.isEmpty())return 230;
        options=Settings{};options.width=330;options.height=180;
        auto sign=signs::render(signs::Style{});
        if(!sign.error.isEmpty())return 231;
        auto signLayers=separate(sign.object.art,true);
        Dialog dlg(signLayers,options,&window);
        dlg.show();app.processEvents();
        if(!dlg.plan.error.isEmpty()||dlg.order.count()<3)return 232;
        if(app.arguments().contains("--capture"))dlg.grab().save("multi-colour.png");
        dlg.weed.setChecked(false);
        auto first=dlg.layers.first().colour;
        dlg.movePass(1);
        if(dlg.order.currentRow()!=1||dlg.layers[1].colour!=first||!dlg.plan.passes[1].box.isEmpty())return 233;
        dlg.reset.click();
        dlg.mode.setCurrentIndex(1);dlg.overlap.setValue(.35);
        if(!dlg.plan.error.isEmpty())return 234;
        for(int i=0;i<dlg.plan.passes.size();++i){
            if(dlg.plan.passes[i].shape.isEmpty())continue;
            auto job=window.prepareVinyl(dlg.plan,i);
            if(job.isError()||job.property("open").toInt()){qWarning()<<i<<job.toString();return 235;}
        }
        dlg.close();
    }catch(const QString &error){qWarning()<<error;return 236;}
}
