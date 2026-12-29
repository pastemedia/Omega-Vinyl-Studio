    void scheduleJob(){
        int id=selected;
        auto saved=db.read(id);
        QDialog d(this);d.setWindowTitle(QString("Plan job #%1").arg(id));
        QFormLayout form(&d);
        QComboBox target;
        for(int i=0;i<route.count();++i)target.addItem(route.itemText(i),route.itemData(i));
        target.setCurrentIndex(route.currentIndex());form.addRow("Cutter",&target);
        QCheckBox later("Hold until local time");
        auto due=db.one("SELECT coalesce(due,0) FROM transfers LEFT JOIN work ON job=id WHERE id=?",{id}).value(0).toLongLong();
        later.setChecked(due>Queue::clockNow());
        QDateTimeEdit time(later.isChecked()?QDateTime::fromSecsSinceEpoch(due):QDateTime::currentDateTime().addSecs(3600));
        time.setDisplayFormat("yyyy-MM-dd HH:mm");time.setCalendarPopup(true);time.setEnabled(later.isChecked());
        connect(&later,&QCheckBox::toggled,&time,&QWidget::setEnabled);
        form.addRow(&later,&time);
        form.addRow(new QLabel("Release makes the job ready. Sending still requires confirmation."));
        QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        form.addRow(&buttons);connect(&buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
        if(d.exec()!=QDialog::Accepted)return;
        auto when=time.dateTime();when.setTime(QTime(when.time().hour(),when.time().minute()));
        if(later.isChecked()&&(!when.isValid()||when.toSecsSinceEpoch()<=Queue::clockNow()))
            throw QString("Choose a future time or clear the hold.");
        int index=target.currentData().toInt();
        db.plan(id,index<0?saved.profile:profiles.list.at(index),later.isChecked()?when.toSecsSinceEpoch():0);
        showAll(id);
    }
    void usage(){
        int id=selected;
        auto job=db.read(id);
        auto row=db.one("SELECT state,outcome,stock,usedWidth,usedLength FROM transfers LEFT JOIN work ON job=id WHERE id=?",{id});
        QDialog d(this);d.setWindowTitle(QString("Inspect job #%1").arg(id));
        QFormLayout form(&d);
        auto *hint=new QLabel("Check the physical output. Include setup waste in the feed. Count the sheet once for repeated passes.");
        hint->setWordWrap(true);hint->setMinimumWidth(365);form.addRow(hint);
        QComboBox result;
        for(int i=0;i<4;++i)if(i!=1||row.value(0).toInt()==Sent)result.addItem(outcomes()[i],i);
        result.setCurrentIndex(result.findData(row.value(1).toInt()));
        QLineEdit stock;stock.setMaxLength(80);stock.setText(row.value(2).toString());
        QDoubleSpinBox width,feed;
        for(auto *box:{&width,&feed}){box->setRange(0,box==&width?50000:1000000);box->setSuffix(" mm");box->setSpecialValueText("Enter measurement");}
        width.setValue(row.value(3).isNull()?job.width:row.value(3).toDouble());
        feed.setValue(row.value(4).toDouble());
        form.addRow("Outcome",&result);form.addRow("Material",&stock);form.addRow("Stock width",&width);form.addRow("Actual feed",&feed);
        QLabel area;form.addRow(&area);
        QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel);form.addRow(&buttons);
        connect(&buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
        auto update=[&]{
            int code=result.currentData().toInt();bool used=code==1||code==2;
            width.setEnabled(used);feed.setEnabled(used);stock.setEnabled(used);
            area.setText(QString("Vinyl used    %1 m²").arg(used?width.value()*feed.value()/1e6:0,0,'f',5));
            buttons.button(QDialogButtonBox::Save)->setEnabled(code==3||(used&&width.value()>0&&feed.value()>0&&!stock.text().trimmed().isEmpty()));
        };
        for(auto *box:{&width,&feed})connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&d,update);
        connect(&stock,&QLineEdit::textChanged,&d,update);
        connect(&result,QOverload<int>::of(&QComboBox::currentIndexChanged),&d,update);update();
        if(d.exec()!=QDialog::Accepted)return;
        db.recordUsage(id,result.currentData().toInt(),stock.text(),width.value(),feed.value());refresh(id);
    }
    void daily(){
        QDialog d(this);d.setWindowTitle("Daily production   /   "+machine.currentText());d.resize(1190,445);
        QVBoxLayout body(&d);
        QDateEdit day(QDate::currentDate());day.setCalendarPopup(true);day.setDisplayFormat("yyyy-MM-dd");
        QPushButton save("Export CSV..."),close("Close");
        auto *bar=new QHBoxLayout;bar->addWidget(new QLabel("Transfer date"));bar->addWidget(&day);bar->addStretch();bar->addWidget(&save);bar->addWidget(&close);body.addLayout(bar);
        QLabel summary;summary.setStyleSheet(stats.styleSheet());summary.setWordWrap(true);body.addWidget(&summary);
        QTableWidget data;data.setEditTriggers(QAbstractItemView::NoEditTriggers);data.verticalHeader()->hide();
        data.setStyleSheet("QTableWidget{gridline-color:#d7e1e8;alternate-background-color:#f0f6fa;}"
                           "QHeaderView::section{background:#e3ebf2;color:#19334c;padding:6px;font-weight:bold;border:none;}");
        data.setAlternatingRowColors(true);data.setSelectionBehavior(QAbstractItemView::SelectRows);body.addWidget(&data);
        body.addWidget(new QLabel("Recorded usage only. Scrap includes partial cuts. Unrecorded transfers have no measured usage."));
        auto load=[&]{
            Daily report(db,day.date(),machine.currentData().toString());
            summary.setText(report.summary());data.setColumnCount(report.columns.size());data.setHorizontalHeaderLabels(report.columns);
            data.setRowCount(report.rows.size());
            for(int i=0;i<report.rows.size();++i)for(int c=0;c<report.columns.size();++c)
                data.setItem(i,c,new QTableWidgetItem(report.rows[i][c]));
            data.resizeColumnsToContents();
            for(int col:{2,3,6})data.setColumnWidth(col,qBound(100,data.columnWidth(col),195));
        };
        connect(&day,&QDateEdit::dateChanged,&d,[&]{safe(load);});
        connect(&close,&QPushButton::clicked,&d,&QDialog::reject);
        connect(&save,&QPushButton::clicked,&d,[&]{safe([&]{
            Daily report(db,day.date(),machine.currentData().toString());
            auto file=QFileDialog::getSaveFileName(&d,"Daily production","cuts-"+day.date().toString(Qt::ISODate)+".csv","CSV (*.csv)");
            if(file.isEmpty())return;
            QSaveFile out(file);auto bytes=report.csv();
            if(!out.open(QIODevice::WriteOnly)||out.write(bytes)!=bytes.size()||!out.commit())throw QString("Could not save CSV.");
        });});
        load();d.exec();
    }
