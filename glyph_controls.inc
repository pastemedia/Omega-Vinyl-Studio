    QListWidget strip;
    QDoubleSpinBox shiftX,shiftY,turn,scaleGlyph,outer;
    QCheckBox weld{"Weld overlapping letters"},wire{"Cut lines"};
    QPushButton rimColour,resetGlyph{"Reset selected"},resetEdits{"Reset all"};
    std::function<void()> updateRim;
    QLabel glyphTitle;
    void buildStrip(QGridLayout *grid){
        auto *head=new QHBoxLayout;
        glyphTitle.setStyleSheet("color:#183b58;font-weight:bold;padding:4px;");
        head->addWidget(&glyphTitle);head->addStretch();head->addWidget(&weld);head->addWidget(&wire);
        grid->addLayout(head,4,0);
        strip.setFlow(QListView::LeftToRight);strip.setWrapping(false);
        strip.setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        strip.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        strip.setUniformItemSizes(true);strip.setIconSize({38,38});strip.setFixedHeight(72);
        strip.setStyleSheet("QListWidget{background:#e3ebf1;border:1px solid #c5d3db;}"
            "QListWidget::item{background:white;margin:3px;padding:3px;}"
            "QListWidget::item:selected{background:#b7ede6;border:2px solid #08776f;}");
        strip.setToolTip("Select a shaped glyph. Edits follow its position in this list.");
        grid->addWidget(&strip,5,0);
        auto *row=new QGridLayout;
        auto field=[&](int col,QString name,QDoubleSpinBox &box,double low,double high,QString suffix){
            row->addWidget(new QLabel(name),0,col);row->addWidget(&box,1,col);
            box.setRange(low,high);box.setSuffix(suffix);box.setKeyboardTracking(false);
            box.setSingleStep(col<2?.25:1);box.setDecimals(col<2?2:1);
            connect(&box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{
                int index=strip.currentRow();if(index<0)return;
                GlyphEdit edit{shiftX.value(),shiftY.value(),turn.value(),scaleGlyph.value()};
                if(edit.identity())value.edits.remove(index);else value.edits[index]=edit;
                schedule();
            });
        };
        field(0,"Across",shiftX,-500,500," mm");field(1,"Down",shiftY,-500,500," mm");
        field(2,"Rotate",turn,-360,360,"°");field(3,"Scale",scaleGlyph,10,500," %");
        row->addWidget(&resetGlyph,0,4);row->addWidget(&resetEdits,1,4);
        grid->addLayout(row,6,0);
        weld.setChecked(value.weld);
        connect(&weld,&QCheckBox::toggled,this,[this]{schedule();});
        connect(&wire,&QCheckBox::toggled,this,[this]{refresh();});
        connect(&strip,&QListWidget::currentRowChanged,this,[this]{loadGlyph();});
        connect(&resetGlyph,&QPushButton::clicked,this,[this]{value.edits.remove(strip.currentRow());refresh();});
        connect(&resetEdits,&QPushButton::clicked,this,[this]{value.edits.clear();refresh();});
    }
    void loadGlyph(){
        int index=strip.currentRow();
        auto e=value.edits.value(index);
        QSignalBlocker a(shiftX),b(shiftY),c(turn),d(scaleGlyph);
        shiftX.setValue(e.x);shiftY.setValue(e.y);turn.setValue(e.rotation);scaleGlyph.setValue(e.scale);
        for(auto *field:{&shiftX,&shiftY,&turn,&scaleGlyph})field->setEnabled(index>=0);
        glyphTitle.setText(index<0?"GLYPHS":QString("GLYPH    %1 / %2").arg(index+1).arg(strip.count()));
        resetGlyph.setEnabled(!e.identity());resetEdits.setEnabled(!value.edits.isEmpty());
    }
    void refreshStrip(){
        QSignalBlocker guard(strip);
        int selected=strip.currentRow();
        auto &glyphs=result.glyphs;
        while(strip.count()>glyphs.size())delete strip.takeItem(strip.count()-1);
        for(int i=0;i<glyphs.size();++i){
            auto *item=i<strip.count()?strip.item(i):new QListWidgetItem(&strip);
            item->setSizeHint({56,50});
            auto box=glyphs[i].boundingRect();
            QPixmap pix(38,38);pix.fill(Qt::transparent);
            QPainter painter(&pix);painter.setRenderHint(QPainter::Antialiasing);
            double scale=30/qMax(.01,qMax(box.width(),box.height()));
            painter.translate(19,18);painter.scale(scale,scale);painter.translate(-box.center());
            painter.fillPath(glyphs[i],QColor("#183b58"));
            painter.resetTransform();
            if(value.edits.contains(i))painter.fillRect(3,35,32,3,QColor("#078577"));
            painter.end();item->setIcon(QIcon(pix));
        }
        if(strip.count())strip.setCurrentRow(qBound(0,selected,strip.count()-1));
        loadGlyph();
    }
