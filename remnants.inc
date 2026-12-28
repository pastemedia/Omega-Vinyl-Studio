    QComboBox stock;
    QPushButton addStock{"Save offcut..."},removeStock{"Remove"};
    QString stockFile;
    Settings roll;
    void reloadStock(QString select={}){
        QSignalBlocker guard(stock);
        stock.clear();stock.addItem("Current material");
        if(!stockFile.isEmpty()){
            QSettings library(stockFile,QSettings::IniFormat);
            for(auto id:library.childGroups()){
                auto size=library.value(id+"/size").toSizeF();
                if(size.width()<=0||size.height()<=0||size.width()>50000||size.height()>50000)continue;
                stock.addItem(QString("%1  /  %2 x %3 mm").arg(library.value(id+"/name").toString())
                    .arg(size.width()).arg(size.height()),size);
                stock.setItemData(stock.count()-1,id,Qt::UserRole+1);
                if(id==select)stock.setCurrentIndex(stock.count()-1);
            }
        }
    }
    bool recordStock(QString name,QSizeF size){
        auto id=QUuid::createUuid().toString(QUuid::WithoutBraces);
        QSettings library(stockFile,QSettings::IniFormat);
        library.setValue(id+"/name",name.trimmed());library.setValue(id+"/size",size);
        library.sync();
        if(library.status()!=QSettings::NoError)return false;
        reloadStock(id);mode.setCurrentIndex(Contours);calculate();return true;
    }
    void saveStock(){
        QDialog editor(this);editor.setWindowTitle("Save rectangular offcut");
        QFormLayout form(&editor);
        QLineEdit name;
        name.setPlaceholderText("e.g. Teal gloss A12");
        QDoubleSpinBox width,height;
        for(auto *box:{&width,&height}){box->setRange(0.1,50000);box->setSuffix(" mm");}
        width.setValue(settings.width);
        double tail=settings.height-plan.length();
        height.setValue(plan.sheets.size()==1&&tail>0?tail:settings.height);
        form.addRow(new QLabel("Measure the usable rectangle before saving.\nSaving adds a separate piece to the library."));
        form.addRow("Label",&name);form.addRow("Width",&width);form.addRow("Length",&height);
        QDialogButtonBox buttons(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        form.addRow(&buttons);
        buttons.button(QDialogButtonBox::Save)->setEnabled(false);
        connect(&name,&QLineEdit::textChanged,&editor,[&](QString value){
            buttons.button(QDialogButtonBox::Save)->setEnabled(!value.trimmed().isEmpty());
        });
        connect(&buttons,&QDialogButtonBox::accepted,&editor,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,&editor,&QDialog::reject);
        if(editor.exec()==QDialog::Accepted&&!recordStock(name.text(),{width.value(),height.value()}))
            QMessageBox::warning(this,"Offcuts","Could not save the library.");
    }
    void forgetStock(){
        if(stock.currentIndex()<1||QMessageBox::question(this,"Remove offcut","Remove this piece from the library?")!=QMessageBox::Yes)return;
        QSettings library(stockFile,QSettings::IniFormat);
        library.remove(stock.currentData(Qt::UserRole+1).toString());library.sync();
        if(library.status()!=QSettings::NoError)QMessageBox::warning(this,"Offcuts","Could not update the library.");
        reloadStock();calculate();
    }
