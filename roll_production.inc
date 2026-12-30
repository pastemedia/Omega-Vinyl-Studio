struct RollPanel {int index;double end,seconds;QString label;};
QString saveRollSet(QString folder,const QVector<spool::Job> &jobs,const QVector<RollPanel> &rows,double rate,QString colour){
    if(jobs.isEmpty()||jobs.size()!=rows.size())return {};
    QTemporaryDir dest(QDir(folder).filePath("Omega-roll-XXXXXX"));
    if(!dest.isValid())return {};
    auto csvField=[](QString text){
        auto clean=text.trimmed();
        bool danger=!clean.isEmpty()&&QString("=+-@").contains(clean.at(0));
        if(danger)text.prepend(QChar(39));
        if(danger||text.contains(',')||text.contains('"')||text.contains('\n')||text.contains('\r')){
            text.replace('"',"\"\"");
            return "\""+text+"\"";
        }
        return text;
    };
    QByteArray csv="Panel,File,Width mm,Feed mm,End mm,Motion seconds,Material cost,Layout\n";
    for(int i=0;i<jobs.size();++i){
        const auto &r=rows[i];
        const auto &job=jobs[i];
        auto name=job.profile.outputName(panelName(r.index,colour));
        auto payload=job.profile.wire(job.data);
        if(payload.isEmpty()||!save(dest.filePath(name),payload))return {};
        QString price=rate?QString::number(job.width*job.height*rate/1e6,'f',2):QString();
        csv+=QString("%1,%2,%3,%4,%5,%6,%7,%8\n").arg(r.index+1).arg(csvField(name)).arg(job.width).arg(job.height,0,'f',3)
            .arg(r.end,0,'f',3).arg(r.seconds,0,'f',1).arg(price,csvField(r.label)).toUtf8();
    }
    if(!save(dest.filePath("roll.csv"),csv))return {};
    dest.setAutoRemove(false);return dest.path();
}

// Prepare a single vinyl colour across the full layout, keeping colour registration.
void rollProduction(cutter::Profile profile,QString selected){
    const auto art=visibleArt();
    profile.name=profile.name.left(60);
    if(art.isEmpty())return warn("Add visible artwork before planning a roll.");
    QDialog dialog(this);dialog.setWindowTitle("Roll production   /   Omega Vinyl Studio");
    dialog.resize(1060,672);
    QGridLayout grid(&dialog);grid.setColumnStretch(0,1);grid.setRowStretch(1,1);
    QLabel banner;
    banner.setTextFormat(Qt::PlainText);
    banner.setText(QString("ROLL PRODUCTION      /      %1      /      %2 mm wide      /      Passes %3%4")
        .arg(profile.name).arg(widthMM.value()).arg(defaultPasses).arg(mirror.isChecked()?"      /      Mirrored":""));
    banner.setStyleSheet("background:#18334c;color:white;padding:12px;font-weight:bold;");
    grid.addWidget(&banner,0,0,1,2);
    QGraphicsScene scene;
    struct PanelMap:QGraphicsView {
        using QGraphicsView::QGraphicsView;
        void resizeEvent(QResizeEvent *e) override{
            QGraphicsView::resizeEvent(e);fitInView(sceneRect(),Qt::KeepAspectRatio);
        }
    };
    PanelMap map(&scene);
    map.setRenderHint(QPainter::Antialiasing);map.setBackgroundBrush(QColor("#dae4ec"));
    map.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);map.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    grid.addWidget(&map,1,0);
    QTableWidget list;list.setObjectName("rollPanels");
    list.setColumnCount(5);list.setHorizontalHeaderLabels({"Panel","Feed mm","End mm","Motion","Sequence"});
    list.setEditTriggers(QAbstractItemView::NoEditTriggers);list.setSelectionBehavior(QAbstractItemView::SelectRows);
    list.setSelectionMode(QAbstractItemView::SingleSelection);list.verticalHeader()->hide();
    list.horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    list.horizontalHeader()->setSectionResizeMode(4,QHeaderView::Stretch);
    list.verticalHeader()->setDefaultSectionSize(25);list.setFixedHeight(140);list.setAlternatingRowColors(true);
    list.setStyleSheet("QTableWidget{selection-background-color:#087870;selection-color:white;alternate-background-color:#edf4f7;}");
    QDoubleSpinBox stock;stock.setDecimals(3);stock.setRange(0,1000000);stock.setSuffix(" mm");
    stock.setSpecialValueText("Unmeasured");stock.setObjectName("rollStock");
    stock.setToolTip("Usable feed after roller and loading allowances. Zero disables the stock limit.");
    QPushButton all("All"),only("Only current"),fit("Fit roll");
    fit.setObjectName("fitRoll");only.setObjectName("onlyPanel");
    fit.setToolTip("Include consecutive panels from the current row until the next panel would exceed usable feed.");
    auto *selection=new QHBoxLayout;
    selection->addWidget(new QLabel("Usable roll"));selection->addWidget(&stock,1);
    for(auto *button:{&all,&only,&fit}){selection->addWidget(button);button->setAutoDefault(false);}
    auto *panels=new QVBoxLayout;panels->addLayout(selection);panels->addWidget(&list);
    grid.addLayout(panels,2,0);
    QLabel totals;totals.setWordWrap(true);totals.setTextFormat(Qt::PlainText);grid.addWidget(&totals,3,0);
    auto *form=new QFormLayout;grid.addLayout(form,1,1,3,1);
    auto heading=[&](QString text){
        auto *label=new QLabel(text);label->setStyleSheet("background:#19334c;color:white;padding:8px;font-weight:bold;");
        form->addRow(label);
    };
    heading("01    VINYL AND PANELS");
    QComboBox colour,mode;
    for(const auto &part:art){
        QString name=part.colour.name();
        if(colour.findData(name)>=0)continue;
        QPixmap chip(15,15);chip.fill(part.colour);colour.addItem(QIcon(chip),name,name);
    }
    if(colour.count()>1)colour.addItem("All visible colours",QString());
    if(!selected.isEmpty())colour.setCurrentIndex(qMax(0,colour.findData(selected)));
    mode.addItems({"Group copies","Tile oversized art"});
    form->addRow("Vinyl pass",&colour);form->addRow("Layout",&mode);
    QSpinBox quantity;quantity.setRange(1,500);quantity.setValue(copies.value());quantity.setObjectName("rollQty");
    form->addRow("Copies",&quantity);
    QDoubleSpinBox limit,edge,space,lap,border,rate;
    border.setObjectName("rollBorder");
    auto mm=[&](QDoubleSpinBox &box,QString name,double value,double maximum){
        box.setRange(0,maximum);box.setSuffix(" mm");box.setValue(value);box.setKeyboardTracking(false);
        form->addRow(name,&box);
    };
    mm(limit,"Max panel feed",heightMM.value(),heightMM.value());limit.setMinimum(1);
    mm(edge,"Edge to artwork",5,50000);mm(space,"Copy gap",gap.value(),50000);
    mm(lap,"Tile overlap",10,50000);
    QCheckBox rotate("Allow 90° rotation"),reduce("Reduce tool-up travel"),split("Separate clear gaps");
    rotate.setChecked(true);reduce.setChecked(true);form->addRow(&rotate);
    heading("02    FINISHING");
    mm(border,"Weed border",weed.isChecked()?3:0,50);border.setSpecialValueText("Off");
    border.setToolTip("One box per panel. Choose 1–50 mm or zero to omit.");
    split.setChecked(lines->isChecked());form->addRow(&split);form->addRow(&reduce);
    heading("03    ESTIMATE");
    rate.setRange(0,10000000);rate.setSpecialValueText("Not priced");rate.setObjectName("rollRate");
    form->addRow("Cost per m²",&rate);
    QSpinBox speed;speed.setRange(1,5000);speed.setValue(100);speed.setSuffix(" mm/s");
    form->addRow("Est. cut speed",&speed);
    QLabel assumptions("Travel 300 mm/s   /   Lift cycle 150 ms\nExcludes loading and operator time.");
    assumptions.setStyleSheet("color:#436078;padding:4px;");form->addRow(&assumptions);
    QPushButton build("Calculate layout"),preview("Preview panel..."),exportSet(profile.dmpl?"Export DMPL set...":"Export PLT set..."),queue("Queue run..."),close("Close");
    build.setObjectName("planRoll");queue.setObjectName("queueRoll");
    build.setStyleSheet("background:#087870;color:white;padding:9px;font-weight:bold;");
    auto *bar=new QHBoxLayout;grid.addLayout(bar,4,0,1,2);bar->addWidget(&close);bar->addStretch();
    for(auto *button:{&preview,&exportSet,&queue,&build})bar->addWidget(button);
    for(auto *button:{&preview,&exportSet,&queue,&build,&close})button->setAutoDefault(false);
    QVector<RollPanel> rows;
    QVector<spool::Job> jobs;
    material::Plan plan;
    QVector<RollPanel> included;
    QVector<spool::Job> output;
    QString fullSummary;
    const double width=widthMM.value();
    auto status=[&](QString message,bool good){
        totals.setStyleSheet(QString("background:%1;color:white;padding:10px;font-weight:bold;").arg(good?"#12625e":"#894820"));
        totals.setText(message);
    };
    auto updateSelection=[&]{
        QSignalBlocker guard(list);
        output.clear();included.clear();
        double feed=0,occupied=0,seconds=0;
        for(int i=0;i<list.rowCount();++i){
            bool use=list.item(i,0)->checkState()==Qt::Checked;
            if(use){
                feed+=jobs[i].height;seconds+=rows[i].seconds;
                output<<jobs[i];included<<rows[i];included.last().end=feed;
                for(const auto &box:plan.sheets[rows[i].index].boxes)occupied+=box.width()*box.height();
            }
            auto *end=list.item(i,2);
            end->setText(use?QString::number(feed,'f',3):QString("—"));
            end->setForeground(QColor(use&&stock.value()>0&&feed>stock.value()+1e-7?"#a12430":"#18334c"));
        }
        bool limited=stock.value()>0;
        fit.setEnabled(limited&&list.rowCount()>0);
        double balance=stock.value()-feed;
        bool ok=!output.isEmpty()&&(!limited||balance>=-1e-7);
        queue.setEnabled(ok);exportSet.setEnabled(ok);
        queue.setText(output.size()==1?"Queue 1 panel...":QString("Queue %1 panels...").arg(output.size()));
        if(output.isEmpty())return status("Check at least one panel that fits the available vinyl.",false);
        QString summary=fullSummary;
        if(output.size()!=jobs.size()){
            summary=QString("%1 of %2 panels   /   %3 mm feed   /   %4 m²   /   %5% outside footprints")
                .arg(output.size()).arg(jobs.size()).arg(feed,0,'f',2).arg(width*feed/1e6,0,'f',4)
                .arg(qMax(0.,100*(1-occupied/(width*feed))),0,'f',1);
            if(rate.value())summary+=QString("\nStock cost %1").arg(rate.value()*width*feed/1e6,0,'f',2);
            summary+="   /   Motion "+QString::number(qCeil(seconds))+" s";
        }
        if(limited)summary+=(ok?QString("   /   %1 mm left"):QString("   /   Short %1 mm")).arg(qAbs(balance),0,'f',3);
        status(summary,ok);
    };
    auto selectPanels=[&](bool currentOnly,bool fill){
        if(!list.rowCount())return;
        QSignalBlocker guard(list);
        double left=stock.value();
        bool full=false;
        for(int i=0;i<list.rowCount();++i){
            bool use=!currentOnly||i==list.currentRow();
            if(fill){
                if(i>=list.currentRow()&&jobs[i].height>left+1e-7)full=true;
                use=i>=list.currentRow()&&!full;
                if(use)left-=jobs[i].height;
            }
            list.item(i,0)->setCheckState(use?Qt::Checked:Qt::Unchecked);
        }
        updateSelection();
    };
    connect(&all,&QPushButton::clicked,&dialog,[&]{selectPanels(false,false);});
    connect(&only,&QPushButton::clicked,&dialog,[&]{selectPanels(true,false);});
    connect(&fit,&QPushButton::clicked,&dialog,[&]{selectPanels(false,true);});
    connect(&list,&QTableWidget::itemChanged,&dialog,updateSelection);
    connect(&stock,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,[&]{if(list.rowCount())updateSelection();});
    auto invalidate=[&]{
        all.setEnabled(false);only.setEnabled(false);fit.setEnabled(false);
        output.clear();included.clear();
        bool tiled=mode.currentIndex()==1;
        rotate.setEnabled(!tiled);space.setEnabled(!tiled);lap.setEnabled(tiled);
        split.setEnabled(border.value()>0);
        preview.setEnabled(false);exportSet.setEnabled(false);queue.setEnabled(false);
        scene.clear();list.setRowCount(0);jobs.clear();rows.clear();
        status("Calculate the layout to update stock and motion estimates.",false);
    };
    auto show=[&]{
        int index=list.currentRow();
        if(index<0||index>=jobs.size())return;
        const auto &job=jobs[index];
        scene.clear();scene.setSceneRect(0,0,width,job.height);
        scene.addRect(scene.sceneRect(),QPen(Qt::gray,0),QBrush(Qt::white));
        QPen pathPen(QColor("#087870"),1.3);pathPen.setCosmetic(true);
        scene.addPath(job.inspect(),pathPen);
        map.fitInView(scene.sceneRect(),Qt::KeepAspectRatio);
    };
    connect(&list,&QTableWidget::itemSelectionChanged,&dialog,show);
    auto prepare=[&](const material::Sheet &sheet){
        return prepareArt(sheet.art,colour.currentData().toString(),sheet.length,true,0,false,width,false,&profile,border.value(),split.isChecked());
    };
    auto duration=[](double seconds){
        int sec=qCeil(seconds);
        return QString("%1m %2s").arg(sec/60).arg(sec%60,2,10,QChar('0'));
    };
    auto calculate=[&]{
        invalidate();
        material::Settings s;
        s.width=width;s.height=limit.value();s.copies=quantity.value();s.gap=space.value();s.mirror=mirror.isChecked();
        s.mode=mode.currentIndex()?material::Tiles:material::Copies;
        s.rotate=rotate.isChecked();s.overlap=lap.value();s.margin=edge.value();
        if(border.value()>0&&border.value()<1)return status("Choose a weed border of at least 1 mm or turn it off.",false);
        plan=material::make(art,s);
        if(!plan.error.isEmpty())return status(plan.error,false);
        QString chosen=colour.currentData().toString();
        double feed=0,seconds=0,occupied=0,savedTravel=0;
        int skipped=0,currentPanel=0,finishedCopies=0;
        const QString run=QDateTime::currentDateTime().toString("yyMMdd-hhmmss");
        try{
            for(int i=0;i<plan.sheets.size();++i){
                currentPanel=i+1;
                const auto &sheet=plan.sheets[i];
                if(!chosen.isEmpty()&&std::none_of(sheet.art.begin(),sheet.art.end(),[&](const material::Part &p){return p.colour.name()==chosen;}))continue;
                auto result=prepare(sheet);
                if(result.isError())throw result.toString();
                cutting::Plan route(result,sheet.length);
                if(route.order.isEmpty()||route.points*defaultPasses>500000)throw QString("Reduce copies, panel length or passes.");
                if(reduce.isChecked()){
                    double before=route.travel(route.order);
                    if(route.paths.size()>2000)++skipped;
                    else if(route.optimize())savedTravel+=before-route.travel(route.order);
                }
                auto bytes=profile.driver.encode(route.output(defaultPasses),width,sheet.length);
                QString sequence=sheet.label;
                if(s.mode==material::Copies){
                    int first=finishedCopies+1;
                    finishedCopies+=sheet.boxes.size();
                    sequence=first==finishedCopies?QString("Copy %1").arg(first):QString("Copies %1–%2").arg(first).arg(finishedCopies);
                }else if(s.copies>1){
                    int perCopy=plan.sheets.size()/s.copies;
                    sequence=QString("Copy %1   /   ").arg(1+i/perCopy)+sequence;
                }
                QString title=QString("Roll %1   P%2   %3   %4").arg(run).arg(i+1,3,10,QChar('0')).arg(chosen.isEmpty()?"All":chosen,sequence);
                if(bytes.isEmpty())throw QString("Check resolution, panel length and edge clearance.");
                spool::Job job{title,bytes,profile,width,sheet.length,defaultPasses};
                job.inspect();
                double motion=cutting::Motion(route,defaultPasses).seconds(speed.value(),300,150);
                feed+=sheet.length;seconds+=motion;
                for(auto b:sheet.boxes)occupied+=b.width()*b.height();
                rows.append(RollPanel{i,feed,motion,sequence});jobs<<job;
            }
        }catch(const QString &error){
            invalidate();return status(QString("Panel %1 blocked   /   ").arg(currentPanel)+error,false);
        }
        if(jobs.isEmpty())return status("No panels contain this colour.",false);
        QSignalBlocker guard(list);
        list.setRowCount(jobs.size());
        for(int i=0;i<jobs.size();++i){
            const auto &r=rows[i];
            QStringList values={QString::number(r.index+1),QString::number(jobs[i].height,'f',3),QString::number(r.end,'f',3),
                                duration(r.seconds),r.label};
            for(int col=0;col<values.size();++col)list.setItem(i,col,new QTableWidgetItem(values[col]));
            list.item(i,0)->setCheckState(Qt::Checked);
        }
        double area=width*feed/1e6;
        QString savings=plan.baseline>0?QString("%1 mm saved vs upright").arg(qMax(0.,plan.baseline-feed),0,'f',2):
            s.mode==material::Tiles?QString("Overlap %1 mm").arg(s.overlap):QString("Upright does not fit");
        QString cost=rate.value()>0?QString("Stock cost %1").arg(area*rate.value(),0,'f',2):QString("Stock unpriced");
        fullSummary=QString("%1 panels   /   %2 mm feed   /   %3 m²   /   %4% outside footprints\n%5   /   %6 rotated   /   %7\nMotion %8   /   Travel saved %9 mm%10")
            .arg(jobs.size()).arg(feed,0,'f',2).arg(area,0,'f',4).arg(qMax(0.,100*(1-occupied/(width*feed))),0,'f',1)
            .arg(cost).arg(plan.rotations).arg(savings,duration(seconds)).arg(savedTravel,0,'f',1)
            .arg(skipped?QString("   /   %1 panels over route limit").arg(skipped):QString());
        list.selectRow(0);preview.setEnabled(true);all.setEnabled(true);only.setEnabled(true);
        updateSelection();
        QTimer::singleShot(0,&dialog,show);
    };
    for(auto *box:{&limit,&edge,&space,&lap,&border,&rate})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,invalidate);
    for(auto *box:{&quantity,&speed})connect(box,QOverload<int>::of(&QSpinBox::valueChanged),&dialog,invalidate);
    for(auto *box:{&mode,&colour})connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,invalidate);
    for(auto *box:{&rotate,&split,&reduce})connect(box,&QCheckBox::toggled,&dialog,invalidate);
    connect(&build,&QPushButton::clicked,&dialog,calculate);
    connect(&close,&QPushButton::clicked,&dialog,&QDialog::reject);
    connect(&preview,&QPushButton::clicked,&dialog,[&]{
        int i=list.currentRow();if(i<0||i>=jobs.size())return;
        const auto &sheet=plan.sheets[rows[i].index];
        showJob(prepare(sheet),false,jobs[i].title,sheet.length,panelName(rows[i].index,colour.currentData().toString()),width,false,&profile,false,{},reduce.isChecked());
    });
    connect(&queue,&QPushButton::clicked,&dialog,[&]{cuttingManager(&dialog,nullptr,false,false,&output,false,{},stock.value());});
    connect(&exportSet,&QPushButton::clicked,&dialog,[&]{
        auto folder=QFileDialog::getExistingDirectory(&dialog,"Choose parent folder for the roll");
        if(folder.isEmpty())return;
        auto path=saveRollSet(folder,output,included,rate.value(),colour.currentData().toString());
        if(path.isEmpty())return warn("Cannot save the roll set. Check the destination and available space.");
        QMessageBox::information(&dialog,"Roll exported",QDir::toNativeSeparators(path));
    });
    calculate();dialog.exec();
}
