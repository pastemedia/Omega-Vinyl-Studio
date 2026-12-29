void cutPlot(){
    const auto all=visibleArt(),selection=visibleArt(true);
    if(all.isEmpty())return warn("Add visible artwork before opening Cut & Plot.");
    const double w=widthMM.value(),h=heightMM.value();
    QDialog dialog(this);dialog.setWindowTitle("Cut & Plot");dialog.resize(1080,685);
    QGridLayout layout(&dialog);layout.setColumnStretch(0,1);layout.setRowStretch(2,1);
    QLabel title;title.setTextFormat(Qt::PlainText);title.setWordWrap(true);
    title.setStyleSheet("background:#17354e;color:white;font-weight:bold;padding:12px;");
    layout.addWidget(&title,0,0,1,2);
    auto *source=new QHBoxLayout;layout.addLayout(source,1,0);
    QComboBox tool,layer,rotation;tool.setObjectName("plotTool");layer.setObjectName("plotLayer");
    tool.addItems({"Vinyl cutter","Pen plotter"});
    QCheckBox selected("Selected only");selected.setObjectName("plotSelected");selected.setEnabled(!selection.isEmpty());
    selected.setChecked(!selection.isEmpty());
    source->addWidget(&tool);source->addWidget(&selected);source->addStretch();
    source->addWidget(new QLabel("Output layer"));source->addWidget(&layer);
    cutplot::Sheet map;map.setObjectName("plotMap");layout.addWidget(&map,2,0);
    auto *form=new QFormLayout;layout.addLayout(form,1,1,4,1);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto section=[&](QString text){
        auto *label=new QLabel(text);label->setStyleSheet("background:#254a66;color:white;font-weight:bold;padding:7px;");
        form->addRow(label);
    };
    section("01    PLACEMENT");
    QDoubleSpinBox x,y,across,up,border;
    auto mm=[&](QDoubleSpinBox &box,QString id,QString name,double maximum,double value){
        box.setObjectName(id);box.setDecimals(3);box.setRange(0,maximum);box.setSuffix(" mm");box.setValue(value);
        box.setKeyboardTracking(false);form->addRow(name,&box);
    };
    mm(x,"plotX","Left  X",w,8);mm(y,"plotY","Bottom  Y",h,8);
    rotation.addItems({"0°","90°","180°","270°"});rotation.setObjectName("plotRotation");form->addRow("Rotate",&rotation);
    QCheckBox reflect("Mirror horizontally"),reverse("Reverse path direction");
    reflect.setChecked(mirror.isChecked());reverse.setToolTip("Traverse each path backwards before knife compensation.");
    form->addRow(&reflect);form->addRow(&reverse);
    QPushButton fit("Fit at origin"),centre("Centre grid"),spread("Distribute gaps");
    form->addRow(&fit,&centre);
    section("02    COPIES");
    QSpinBox cols,rows;
    for(auto *box:{&cols,&rows})box->setRange(1,500);
    cols.setValue(copies.value());cols.setObjectName("plotCols");rows.setObjectName("plotRows");
    form->addRow("Across",&cols);form->addRow("Up",&rows);
    mm(across,"plotDX","Column gap",50000,gap.value());mm(up,"plotDY","Row gap",50000,gap.value());
    spread.setObjectName("plotSpread");
    spread.setToolTip("Use the same margins on opposite edges and distribute copies evenly.");
    form->addRow(&spread);
    section("03    FINISHING");
    mm(border,"plotBorder","Weed border",50,weed.isChecked()?3:0);
    border.setSpecialValueText("Off");border.setSingleStep(1);
    QCheckBox split("Separate clear gaps"),fine("Fine detail");
    split.setChecked(lines->isChecked());fine.setChecked(materialFine());form->addRow(&split);form->addRow(&fine);
    QLabel key("<font color='#087870'>● Tool path</font> &nbsp; <font color='#8045ac'>● Weeding</font> &nbsp; <font color='#2279bc'>□ Grid</font> &nbsp; Drag the grid or use arrow keys. Shift moves 0.1 mm.");
    key.setWordWrap(true);layout.addWidget(&key,3,0);
    QLabel status;status.setWordWrap(true);status.setTextFormat(Qt::PlainText);layout.addWidget(&status,4,0);
    QPushButton close("Close"),dashboard("Plotter controls..."),review("Review cut...");
    review.setObjectName("plotReview");dashboard.setObjectName("plotControls");
    review.setStyleSheet("QPushButton{background:#087870;color:white;font-weight:bold;padding:10px;}QPushButton:disabled{background:#78909f;}");
    auto *bar=new QHBoxLayout;layout.addLayout(bar,5,0,1,2);bar->addWidget(&close);bar->addStretch();
    bar->addWidget(&dashboard);bar->addWidget(&review);
    for(auto *button:dialog.findChildren<QPushButton*>())button->setAutoDefault(false);
    auto art=[&]() -> const material::Art & {return selected.isChecked()?selection:all;};
    auto layers=[&]{
        QSignalBlocker lock(layer);layer.clear();layer.addItem("All colours",QString());
        for(const auto &part:art()){
            auto ink=part.colour.name();
            if(layer.findData(ink)>=0)continue;
            QPixmap chip(15,15);chip.fill(part.colour);layer.addItem(QIcon(chip),ink,ink);
        }
        int count=qMin(4,layer.count()-1);
        if(count){
            QPixmap strip(16,16);QPainter paint(&strip);
            for(int i=0;i<count;++i)paint.fillRect(16*i/count,0,16*(i+1)/count-16*i/count,16,QColor(layer.itemData(i+1).toString()));
            paint.end();layer.setItemIcon(0,QIcon(strip));
        }
    };
    layers();
    auto profile=[&]{
        auto p=tool.currentIndex()?penProfile():jobProfile();p.name=p.name.left(60);return p;
    };
    auto settings=[&]{
        cutplot::Grid g;g.sheet={w,h};g.origin={x.value(),y.value()};g.columns=cols.value();g.rows=rows.value();
        g.turns=rotation.currentIndex();g.mirror=reflect.isChecked();g.reverse=reverse.isChecked();
        g.dx=across.value();g.dy=up.value();g.border=tool.currentIndex()?0:material::roundUp(border.value());
        auto p=profile();
        g.clearance=material::roundUp((p.offset+.025+.5/p.driver.resolution)/qMin(1.,qMin(p.scaleX,p.scaleY)));
        return g;
    };
    QJSValue result;
    QRectF envelope;
    auto note=[&](QString message,bool ok){
        status.setText(message);
        status.setStyleSheet(QString("background:%1;color:white;padding:10px;font-weight:bold;").arg(ok?"#116563":"#85451f"));
    };
    auto calculate=[&]{
        map.cancelDrag();map.tool={};map.weed={};map.error.clear();result=QJSValue();
        review.setEnabled(false);dashboard.setEnabled(false);
        auto g=settings();map.grid=g;
        auto p=profile();bool pen=tool.currentIndex()==1;
        title.setText(QString("CUT & PLOT     /     %1     •     %2     •     %3 × %4 mm     •     %5")
            .arg(p.name,p.language()).arg(w).arg(h).arg(p.port.isEmpty()?"Choose port at send":p.port));
        review.setText(pen?"Review pen plot...":"Review cut...");
        border.setEnabled(!pen);split.setEnabled(!pen&&g.border>0);fine.setEnabled(!pen);
        across.setEnabled(g.columns>1);up.setEnabled(g.rows>1);spread.setEnabled(g.columns>1||g.rows>1);
        try{
            auto placed=g.place(art());
            auto span=g.footprint(g.piece(art()));
            map.footprint=QRectF(g.origin.x(),h-g.origin.y()-span.height(),span.width(),span.height());
            result=prepareArt(placed,layer.currentData().toString(),h,true,0,false,w,pen,&p,g.border,split.isChecked(),fine.isChecked());
            if(result.isError())throw result.toString();
            cutting::Plan plan(result,h);
            int passes=pen?1:defaultPasses;
            if(plan.order.isEmpty()||plan.points*passes>500000)throw QString("Reduce copies, passes or path complexity.");
            auto inspect=[&](QByteArray data){
                auto encoded=p.driver.encode(data,w,h);
                if(encoded.isEmpty())throw QString("Check cutter resolution, blade offset and sheet clearance.");
                spool::Job job{"Cut & Plot",encoded,p,w,h,1};
                return job.inspect();
            };
            QByteArray cuts=plan.header,weeds=plan.header;
            int dividers=0;
            for(const auto &line:plan.paths){
                if(line.kind=="Art")cuts+=line.code;
                else{weeds+=line.code;if(line.kind=="Line")++dividers;}
            }
            auto plot=inspect(cuts);
            if(weeds!=plan.header)map.weed=inspect(weeds);
            map.tool=plot;envelope=plot.boundingRect();
            if(!map.weed.isEmpty())envelope|=map.weed.boundingRect();
            review.setEnabled(true);dashboard.setEnabled(!p.dmpl);
            note(QString("Copies %1    /    Grid %2 × %3 mm    /    Paths %4    /    Passes %5\nOpen paths %6    /    Weed dividers %7    /    %8")
                .arg(g.rows*g.columns).arg(span.width(),0,'f',2).arg(span.height(),0,'f',2)
                .arg(plan.paths.size()).arg(passes).arg(result.property("open").toInt()).arg(dividers)
                .arg(pen?"Pen only, device defaults":QString("Blade offset %1 mm").arg(p.offset)),true);
        }catch(const QString &error){map.error=error;note("Output blocked. Adjust the layout to continue.",false);}
        map.update();
    };
    auto position=[&](QPointF pt){
        QSignalBlocker a(x),b(y);x.setValue(pt.x());y.setValue(pt.y());calculate();
    };
    map.moveTo=[&](QPointF point){
        auto g=settings();auto size=g.footprint(g.piece(art()));double pad=g.border+g.clearance;
        if(point.x()<pad||point.y()<pad||point.x()+size.width()+pad>w||point.y()+size.height()+pad>h)
            return note("Move rejected. Keep the grid and weed border on the sheet.",false);
        auto old=g.origin;position(point);
        if(!map.error.isEmpty()){position(old);note("Move rejected. Verify device clearance.",false);}
    };
    connect(&fit,&QPushButton::clicked,&dialog,[&]{
        auto g=settings();double pad=g.border+g.clearance;position({pad,pad});
    });
    connect(&centre,&QPushButton::clicked,&dialog,[&]{
        auto g=settings();auto s=g.footprint(g.piece(art()));position({(w-s.width())/2,(h-s.height())/2});
    });
    connect(&spread,&QPushButton::clicked,&dialog,[&]{
        auto g=settings();auto s=g.piece(art());
        QSignalBlocker a(across),b(up);
        auto gapFor=[](double available,double size,int count){
            return std::floor((available-count*material::roundUp(size))*40/(count-1))/40;
        };
        double dx=g.columns>1?gapFor(w-2*x.value(),s.width(),g.columns):g.dx;
        double dy=g.rows>1?gapFor(h-2*y.value(),s.height(),g.rows):g.dy;
        if((g.columns>1&&dx<2*g.clearance)||(g.rows>1&&dy<2*g.clearance))
            return note("Cannot distribute safely. Reduce margins or copy count. Gaps unchanged.",false);
        across.setValue(dx);up.setValue(dy);
        calculate();
    });
    for(auto *box:{&x,&y,&across,&up,&border})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,calculate);
    for(auto *box:{&cols,&rows})connect(box,QOverload<int>::of(&QSpinBox::valueChanged),&dialog,calculate);
    for(auto *box:{&tool,&layer,&rotation})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,calculate);
    for(auto *box:{&reflect,&reverse,&split,&fine})connect(box,&QCheckBox::toggled,&dialog,calculate);
    connect(&selected,&QCheckBox::toggled,&dialog,[&]{layers();calculate();});
    connect(&dashboard,&QPushButton::clicked,&dialog,[&]{
        cutter::JogPanel controls(profile(),w,h,&dialog);
        controls.boundarySource="Cut & Plot";controls.setBoundary(envelope,h);controls.exec();
    });
    connect(&review,&QPushButton::clicked,&dialog,[&]{
        bool pen=tool.currentIndex()==1;auto p=profile();
        showJob(result,false,layer.currentText(),h,pen?"drawing.plt":"vinyl.plt",w,false,&p,pen,{},!pen&&fine.isChecked());
    });
    connect(&close,&QPushButton::clicked,&dialog,&QDialog::reject);
    calculate();dialog.exec();
}
