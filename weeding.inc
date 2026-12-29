void weedingStudio(){
    const auto art=visibleArt();
    if(art.isEmpty())return warn("Add visible artwork before preparing weed cuts.");
    const auto profile=jobProfile();
    QDialog dlg(this);dlg.resize(1020,605);dlg.setWindowTitle("Weeding Studio   /   Omega Vinyl Studio");
    QGridLayout grid(&dlg);grid.setColumnStretch(0,1);grid.setRowStretch(1,1);
    QLabel title(QString("WEEDING STUDIO     /     %1 × %2 mm     /     Copies %3     /     %4")
                 .arg(widthMM.value()).arg(heightMM.value()).arg(copies.value()).arg(mirror.isChecked()?"Mirrored":"Normal"));
    title.setStyleSheet("background:#19334c;color:white;padding:12px;font-weight:bold;");grid.addWidget(&title,0,0,1,2);
    QGraphicsScene scene;
    struct Map:QGraphicsView{
        using QGraphicsView::QGraphicsView;
        void fit(){if(!sceneRect().isEmpty())fitInView(sceneRect(),Qt::KeepAspectRatio);}
        void resizeEvent(QResizeEvent *e) override{QGraphicsView::resizeEvent(e);fit();}
    } view(&scene);
    view.setBackgroundBrush(QColor("#dce6ee"));view.setRenderHint(QPainter::Antialiasing);
    view.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);view.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    grid.addWidget(&view,1,0);
    auto *form=new QFormLayout;grid.addLayout(form,1,1);
    auto section=[&](QString text){
        auto *heading=new QLabel(text);heading->setStyleSheet("background:#e1ebf3;color:#18364d;font-weight:bold;padding:8px;");
        form->addRow(heading);
    };
    section("01    WEED LAYOUT");
    QComboBox colour,mode,pass;
    for(const auto &part:art){
        QString ink=part.colour.name();
        if(colour.findData(ink)>=0)continue;
        QPixmap chip(16,16);chip.fill(part.colour);colour.addItem(QIcon(chip),ink,ink);
    }
    if(colour.count()>1)colour.addItem("All visible colours",QString());
    mode.setObjectName("weedMode");pass.setObjectName("weedPass");
    mode.addItem("Automatic panels","panels");mode.addItem("Horizontal strips","rows");
    mode.addItem("Vertical strips","columns");mode.addItem("Individual letter boxes","letters");
    mode.addItem("Outer box only","box");
    form->addRow("Vinyl colour",&colour);form->addRow("Layout",&mode);
    QDoubleSpinBox margin,spacing,protect;
    for(auto *box:{&margin,&spacing,&protect}){
        box->setSuffix(" mm");box->setRange(0,50);box->setSingleStep(.5);box->setKeyboardTracking(false);
    }
    margin.setMinimum(1);margin.setValue(3);
    spacing.setMaximum(5000);spacing.setSpecialValueText("All safe gaps");
    protect.setValue(8);protect.setSpecialValueText("Off");
    form->addRow("Box margin",&margin);form->addRow("Min. strip size",&spacing);form->addRow("Protect up to",&protect);
    QLabel hint;hint.setWordWrap(true);hint.setMaximumWidth(316);form->addRow(&hint);
    section("02    CUT SEQUENCE");
    pass.addItem("Artwork then weeding","both");pass.addItem("Artwork only","art");pass.addItem("Weeding only","weed");
    form->addRow("Output",&pass);
    QCheckBox sheet("Show full sheet");form->addRow(&sheet);
    QLabel guidance;guidance.setWordWrap(true);guidance.setMaximumWidth(316);form->addRow(&guidance);
    QLabel status,area;
    for(auto *label:{&status,&area}){
        label->setWordWrap(true);label->setTextFormat(Qt::PlainText);
        label->setStyleSheet("background:#e0f3ef;color:#095c58;padding:10px;font-weight:bold;");
    }
    grid.addWidget(&status,2,0);grid.addWidget(&area,2,1);
    auto *bar=new QHBoxLayout;grid.addLayout(bar,3,0,1,2);
    bar->addWidget(new QLabel("<b style='color:#007975'>Artwork</b> &nbsp; / &nbsp; <b style='color:#8040bb'>Weed cuts</b> &nbsp; / &nbsp; Grey paths excluded"));
    QPushButton close("Close"),review("Simulate and review...");
    review.setObjectName("weedReview");
    review.setStyleSheet("background:#087870;color:white;font-weight:bold;padding:10px;");
    bar->addStretch();bar->addWidget(&close);bar->addWidget(&review);
    close.setAutoDefault(false);review.setAutoDefault(false);
    QJSValue job;
    auto refresh=[&]{
        review.setEnabled(false);scene.clear();area.clear();
        QString layout=mode.currentData().toString(),output=pass.currentData().toString();
        bool boxes=layout=="letters",outer=layout=="box";
        spacing.setEnabled(!boxes&&!outer);protect.setEnabled(!outer);
        hint.setText(outer?"One tight frame around the chosen colour per copy.":boxes?
            "Nearby contours share a box. Small details get extra separation from adjacent boxes.":
            "Dividers use clear gaps only. Small contours get the full margin. Set minimum strip size to skip narrow strips.");
        guidance.setText(output=="both"?QString("All artwork first, then dividers and frames. Passes per path   %1").arg(defaultPasses):
            "Keep the vinyl loaded. Use the same origin, colour, layout, margin and copy settings for both passes. Weed-only output runs once.");
        auto build=[&](QString stage){
            QVariantMap settings{{"mode",layout},{"spacing",spacing.value()},{"protect",protect.value()},{"output",stage}};
            return prepareArt(art,colour.currentData().toString(),heightMM.value(),false,0,false,0,false,&profile,margin.value(),false,false,settings);
        };
        auto both=build("both");
        auto fail=[&](QString text){status.setStyleSheet("background:#ffefdf;color:#813c11;padding:10px;");status.setText(text);};
        if(both.isError())return fail(both.toString());
        job=output=="both"?both:build(output);
        if(job.isError())return fail(job.toString());
        cutting::Plan full(both,heightMM.value()),chosen(job,heightMM.value());
        auto fullBytes=profile.driver.encode(full.output(1),widthMM.value(),heightMM.value());
        if(fullBytes.isEmpty()||profile.wire(fullBytes).isEmpty())return fail("Check both artwork and weed paths at the selected device resolution.");
        auto bytes=profile.driver.encode(chosen.output(output=="weed"?1:defaultPasses),widthMM.value(),heightMM.value());
        if(bytes.isEmpty()||profile.wire(bytes).isEmpty())return fail("Output exceeds device or pass limits. Check the driver and media.");
        QPainterPath paths,frames;
        int count=0;
        for(const auto &path:full.paths){
            if(path.kind=="Art"){paths.addPolygon(path.points);++count;}
            else frames.addPolygon(path.points);
        }
        QRectF paper(0,0,widthMM.value(),heightMM.value());
        auto bounds=paths.boundingRect().united(frames.boundingRect());
        double pad=qMax(bounds.width(),bounds.height())*.05;
        scene.setSceneRect(sheet.isChecked()?paper:bounds.adjusted(-pad,-pad,pad,pad));
        scene.addRect(paper,QPen(QColor("#a3b7c9"),0),Qt::white);
        auto draw=[&](const QPainterPath &path,QString ink){
            QPen pen(QColor(ink),1.6);pen.setCosmetic(true);scene.addPath(path,pen);
        };
        draw(paths,output=="weed"?"#b6c4d0":"#007975");draw(frames,output=="art"?"#b6c4d0":"#8040bb");view.fit();
        auto info=both.property("weeding");
        status.setStyleSheet("background:#e0f3ef;color:#095c58;padding:10px;font-weight:bold;");
        status.setText(QString("%1 art paths    /    %2 boxes    /    %3 dividers    /    Protected details %4")
            .arg(count).arg(info.property("boxes").toInt()).arg(info.property("lines").toInt()).arg(info.property("protectedCount").toInt()));
        double framed=info.property("area").toNumber(),outerArea=info.property("outer").toNumber();
        area.setText(QString("%1 cm² framed    /    %2% unframed").arg(framed/100,0,'f',1).arg(100*(1-framed/outerArea),0,'f',1));
        review.setEnabled(true);
    };
    for(auto *box:{&colour,&mode,&pass})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),&dlg,refresh);
    for(auto *box:{&margin,&spacing,&protect})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dlg,refresh);
    connect(&sheet,&QCheckBox::toggled,&dlg,refresh);
    connect(&close,&QPushButton::clicked,&dlg,&QDialog::reject);
    connect(&review,&QPushButton::clicked,&dlg,[&]{
        if(!review.isEnabled())return;
        showJob(job,false,pass.currentText()+" / "+colour.currentText(),heightMM.value(),"weed-"+pass.currentData().toString()+".plt",0,false,&profile);
    });
    refresh();dlg.exec();
}
