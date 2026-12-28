    QCheckBox compare{"Compare"},nodes{"Nodes"};
    QSlider split{Qt::Horizontal};
    QPushButton svg{"Export SVG..."},passes{"SVG set..."},mono{"Auto B&W"},lineArt{"Pen lines"};
    QLabel *sourceHeading=nullptr,*vectorHeading=nullptr;
    void monoPreset(bool lines){
        auto estimate=estimateMono(source);
        assignments.clear();mode.setCurrentIndex(0);geometry.setCurrentIndex(lines?1:0);
        background.setCurrentIndex(0);threshold.setValue(estimate.threshold);
        invert.setChecked(estimate.light);areaLimit.setValue(lines?3:2);
        noise.setValue(3);smoothing.setValue(lines?0:1);corner.setValue(65);
        tolerance.setValue(lines?.4:.6);curves.setChecked(false);schedule();
    }
    void enableOutput(bool ready){
        actions.button(QDialogButtonBox::Ok)->setEnabled(ready);
        svg.setEnabled(ready);passes.setEnabled(ready&&output.layers.size()>1);
    }
    exporting::Page page(bool selected)const{
        if(dirty||working)throw QString("Wait for the updated trace.");
        QColor pass;
        if(selected&&passView.currentIndex()>0)pass=passView.currentData().value<QColor>();
        return svgPage(output,source.size(),widthMM.value(),pass);
    }
    void exportSvg(bool all){
        try{
            auto art=page(!all);
            if(all){
                auto directory=QFileDialog::getExistingDirectory(this,"Choose parent folder for all vinyl passes");
                if(directory.isEmpty())return;
                auto path=exportPasses(art,directory);
                QMessageBox::information(this,"SVG set saved",QDir::toNativeSeparators(path));
            }else{
                auto name=passView.currentIndex()>0?"trace-"+art.colours().first().mid(1):QString("trace");
                auto path=QFileDialog::getSaveFileName(this,"Export vector paths",name+".svg","SVG (*.svg)");
                if(path.isEmpty())return;
                if(!path.endsWith(".svg",Qt::CaseInsensitive))path+=".svg";
                exporting::writeFile(path,art,exporting::Svg,300);
            }
        }catch(const QString &e){QMessageBox::warning(this,"SVG export",e);}
    }
    void controlsForTrace(QHBoxLayout *controls,QGridLayout *layout,QFormLayout *form){
        auto *quick=new QHBoxLayout;
        quick->addWidget(&automatic);quick->addWidget(&mono);quick->addWidget(&lineArt);
        form->addRow(quick);
        mono.setText("Auto B&&W");
        mono.setToolTip("Detect the contrast threshold and background brightness");
        lineArt.setToolTip("Auto-detect single-line pen strokes. These can be open paths.");
        connect(&mono,&QPushButton::clicked,this,[this]{monoPreset(false);});
        connect(&lineArt,&QPushButton::clicked,this,[this]{monoPreset(true);});
        controls->addWidget(&compare);
        split.setRange(0,100);split.setValue(50);split.setMinimumWidth(105);
        split.setToolTip("Move the source / vector divider");split.hide();controls->addWidget(&split,1);
        controls->addStretch();controls->addWidget(&passView);
        controls->addWidget(&nodes);controls->addWidget(&overlay);controls->addWidget(&outlines);
        auto *bottom=new QHBoxLayout;bottom->addWidget(&summary,1);bottom->addWidget(&svg);bottom->addWidget(&passes);
        layout->addLayout(bottom,4,0,1,2);
        svg.setToolTip("Export the visible pass or all colours together");
        passes.setToolTip("Export a composite and one aligned SVG per vinyl colour");
        connect(&svg,&QPushButton::clicked,this,[this]{exportSvg(false);});
        connect(&passes,&QPushButton::clicked,this,[this]{exportSvg(true);});
        connect(&nodes,&QCheckBox::toggled,this,[this](bool on){preview.showNodes=on;preview.viewport()->update();});
        connect(&split,&QSlider::valueChanged,this,[this](int v){preview.split=v;preview.viewport()->update();});
        connect(&compare,&QCheckBox::toggled,this,[this,layout](bool on){
            split.setVisible(on);original.setVisible(!on);sourceHeading->setVisible(!on);
            preview.comparison=on?source:QImage();
            layout->removeWidget(&preview);layout->removeWidget(vectorHeading);
            layout->addWidget(&preview,1,on?0:1,1,on?2:1);
            layout->addWidget(vectorHeading,0,on?0:1,1,on?2:1);
            vectorHeading->setText(on?"ORIGINAL      /      VECTOR     •     Move the slider to compare":"VECTOR PREVIEW");
            QTimer::singleShot(0,this,[this]{original.fit();preview.fit();});
        });
        for(auto *b:{&svg,&passes,&mono,&lineArt,&automatic})b->setAutoDefault(false);
    }
