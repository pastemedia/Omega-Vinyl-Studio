    QHash<QRgb,QColor> assignments;
    // The parent must outlive the member widgets it contains.
    QWidget separationBar;
    QComboBox detected,vinyl,passView;
    QCheckBox curves{"Round gentle turns"};
    QPushButton automatic{"Auto logo"},custom{"Custom..."},resetInks{"Reset inks"};
    QLabel accuracy;
    static QIcon chip(QColor c){
        QPixmap pix(22,16);pix.fill(c);
        QPainter painter(&pix);painter.setPen(QColor("#8195a7"));painter.drawRect(0,0,21,15);
        return QIcon(pix);
    }
    void buildPalette(){
        passView.setMinimumWidth(158);
        passView.setToolTip("Preview a single pass. Insert vectors keeps all assigned colours.");
        connect(&passView,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{
            if(!working&&!dirty)redraw();
        });
        auto *row=new QHBoxLayout(&separationBar);row->setContentsMargins(0,2,0,2);
        row->addWidget(new QLabel("Source"));row->addWidget(&detected,1);
        row->addWidget(new QLabel("Vinyl"));row->addWidget(&vinyl,1);
        row->addWidget(&custom);row->addWidget(&resetInks);
        connect(&automatic,&QPushButton::clicked,this,[this]{
            assignments.clear();geometry.setCurrentIndex(0);mode.setCurrentIndex(1);
            background.setCurrentIndex(1);range.setValue(40);white.setChecked(false);
            colours.setValue(5);noise.setValue(6);areaLimit.setValue(3);
            smoothing.setValue(1);corner.setValue(65);tolerance.setValue(.65);
            curves.setChecked(false);schedule();
        });
        connect(&detected,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{selectInk();});
        connect(&vinyl,QOverload<int>::of(&QComboBox::activated),this,[this](int i){
            assign(vinyl.itemData(i).value<QColor>());
        });
        connect(&custom,&QPushButton::clicked,this,[this]{
            auto colour=QColorDialog::getColor(QColor::fromRgb(detected.currentData().toUInt()),this,"Choose vinyl");
            if(colour.isValid())assign(colour);
        });
        connect(&resetInks,&QPushButton::clicked,this,[this]{assignments.clear();schedule();});
        connect(&widthMM,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{showAccuracy();});
    }
    void showAccuracy(){
        double scale=widthMM.value()/qMax(1,source.width());
        accuracy.setText(QString("Height %1 mm   /   Tolerance ≈ %2 mm").arg(source.height()*scale,0,'f',2).arg(tolerance.value()*scale,0,'f',3));
    }
    void assign(QColor colour){
        if(detected.currentIndex()<0)return;
        auto rgb=detected.currentData().toUInt();
        if(colour.isValid()&&rgb==colour.rgb())assignments.remove(rgb);
        else assignments.insert(rgb,colour);
        schedule();
    }
    void selectInk(){
        vinyl.clear();
        if(detected.currentIndex()<0)return;
        auto rgb=detected.currentData().toUInt();
        auto chosen=assignments.value(rgb,QColor::fromRgb(rgb));
        vinyl.addItem("Exclude",QColor());
        auto offer=[&](QColor c){
            if(c.isValid()&&vinyl.findData(c)<0)vinyl.addItem(chip(c),c.name(),c);
        };
        for(auto sourceRGB:output.detected){
            offer(QColor::fromRgb(sourceRGB));offer(assignments.value(sourceRGB));
        }
        vinyl.setCurrentIndex(chosen.isValid()?vinyl.findData(chosen):0);
    }
    void refreshPalette(){
        QSignalBlocker block(detected),hold(passView);
        auto selected=passView.currentData();
        passView.clear();passView.addItem("All vinyl passes");
        for(auto &layer:output.layers)passView.addItem(chip(layer.colour),layer.colour.name(),layer.colour);
        passView.setCurrentIndex(qMax(0,passView.findData(selected)));
        passView.setEnabled(output.layers.size()>1);
        auto previous=detected.currentData();
        detected.clear();
        for(int i=0;i<output.detected.size();++i){
            auto rgb=output.detected[i];
            auto c=QColor::fromRgb(rgb);
            QString name=c.name()+QString("   %1 px").arg(output.coverage[i]);
            if(assignments.contains(rgb))name+=assignments[rgb].isValid()?"  *":"  (off)";
            detected.addItem(chip(c),name,rgb);
        }
        if(detected.count())detected.setCurrentIndex(qMax(0,detected.findData(previous)));
        selectInk();
        separationBar.setEnabled(detected.count()>0);
    }
