// Width belongs to the imported image, not to the tracing style.
QVariantMap preset() const{
    return {{"curves",curves.isChecked()},{"geometry",geometry.currentIndex()},{"mode",mode.currentIndex()},
        {"background",background.currentIndex()},{"sample",sample.name()},{"range",range.value()},
        {"threshold",threshold.value()},{"invert",invert.isChecked()},{"colours",colours.value()},
        {"white",white.isChecked()},{"noise",noise.value()},{"minimum",areaLimit.value()},
        {"corner",corner.value()},{"smoothing",smoothing.value()},{"tolerance",tolerance.value()}};
}
void reload(QString name={}){
    QSettings settings(settingsFile,QSettings::IniFormat);settings.beginGroup("styles");
    presets.clear();presets.addItem("Trace presets");presets.addItems(settings.childKeys());
    presets.setCurrentIndex(qMax(0,presets.findText(name)));
}
void savePreset(){
    bool ok=false;
    auto name=QInputDialog::getText(this,"Save tracing preset","Name",QLineEdit::Normal,
        presets.currentIndex()>0?presets.currentText():QString(),&ok).trimmed();
    if(!ok)return;
    if(name.isEmpty()||name.size()>60||name.contains('/')||name.contains('\\')||name=="."||name==".."||name=="Trace presets"){
        QMessageBox::warning(this,"Preset","Enter a name up to 60 characters without slashes.");return;
    }
    QSettings settings(settingsFile,QSettings::IniFormat);
    if(settings.contains("styles/"+name)&&QMessageBox::question(this,"Replace preset","Replace "+name+"?",
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    settings.setValue("styles/"+name,preset());settings.sync();
    if(settings.status()!=QSettings::NoError){QMessageBox::warning(this,"Preset","Could not save the tracing preset.");return;}
    reload(name);
}
void loadPreset(){
    if(presets.currentIndex()<1)return;
    QSettings settings(settingsFile,QSettings::IniFormat);
    auto map=settings.value("styles/"+presets.currentText()).toMap();
    QColor colour(map.value("sample").toString());
    if(!map.contains("curves"))map.insert("curves",false);
    if(!colour.isValid()||map.size()!=preset().size()){
        QMessageBox::warning(this,"Preset","Invalid tracing preset.");return;
    }
    assignments.clear();curves.setChecked(map["curves"].toBool());
    mode.setCurrentIndex(0);
    geometry.setCurrentIndex(geometry.isEnabled()?qBound(0,map["geometry"].toInt(),1):0);
    background.setCurrentIndex(qBound(0,map["background"].toInt(),3));
    mode.setCurrentIndex(qBound(0,map["mode"].toInt(),2));
    sample=colour;range.setValue(map["range"].toInt());
    threshold.setValue(map["threshold"].toInt());invert.setChecked(map["invert"].toBool());
    colours.setValue(map["colours"].toInt());white.setChecked(map["white"].toBool());
    noise.setValue(map["noise"].toInt());areaLimit.setValue(map["minimum"].toInt());
    corner.setValue(map["corner"].toInt());smoothing.setValue(map["smoothing"].toInt());
    tolerance.setValue(map["tolerance"].toDouble());schedule();
}
