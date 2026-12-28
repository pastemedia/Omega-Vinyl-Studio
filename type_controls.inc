void reloadPresets(QString select={}){
    QSettings settings(settingsPath,QSettings::IniFormat);settings.beginGroup("styles");
    presets.clear();presets.addItem("Style presets");presets.addItems(settings.childKeys());
    presets.setCurrentIndex(qMax(0,presets.findText(select)));
}
void savePreset(){
    refresh();
    bool ok=false;
    auto name=QInputDialog::getText(this,"Save style","Name",QLineEdit::Normal,
        presets.currentIndex()>0?presets.currentText():QString(),&ok).trimmed();
    if(!ok)return;
    if(name.isEmpty()||name.size()>60||name.contains('/')||name.contains('\\')||
       name=="."||name==".."||name=="Style presets"){
        QMessageBox::warning(this,"Style","Enter a name up to 60 characters without slashes.");return;
    }
    QSettings settings(settingsPath,QSettings::IniFormat);
    if(settings.contains("styles/"+name)&&QMessageBox::question(this,"Replace style","Replace "+name+"?",
       QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    settings.setValue("styles/"+name,presetData(value));settings.sync();
    if(settings.status()!=QSettings::NoError){QMessageBox::warning(this,"Style","Could not save style.");return;}
    reloadPresets(name);
}
void applyPreset(){
    if(presets.currentIndex()<=0)return;
    QSettings settings(settingsPath,QSettings::IniFormat);
    Style s=value;
    if(!readPreset(settings.value("styles/"+presets.currentText()).toByteArray(),s)){
        QMessageBox::warning(this,"Style","Cannot read the saved preset.");return;
    }
    if(!QFontDatabase().families().contains(s.family,Qt::CaseInsensitive)){
        QMessageBox::warning(this,"Style","Install the missing font first: "+s.family);return;
    }
    family.setCurrentFont(QFont(s.family));bold.setChecked(s.bold);italic.setChecked(s.italic);
    pair.setText(s.pair);adjustment.setValue(s.adjustment);
    kerning.setChecked(s.kerning);direction.setCurrentIndex(s.direction);
    sizeMM.setValue(s.size);tracking.setValue(s.tracking);wordGap.setValue(s.wordGap);
    stretch.setValue(s.stretch);leading.setValue(s.leading);
    mode.setCurrentIndex(s.mode);alignment.setCurrentIndex(s.alignment);
    angle.setValue(s.angle);radius.setValue(s.radius);amount.setValue(s.amount);
    baseline.setValue(s.baseline);position.setValue(qRound(s.position));reverse.setChecked(s.reverse);
    weld.setChecked(s.weld);outer.setValue(s.outer);value.rim=s.rim;updateRim();
    outline.setValue(s.outline);dx.setValue(s.dx);dy.setValue(s.dy);
    value.border=s.border;value.shadow=s.shadow;updateEdge();updateShade();refresh();
}
bool eventFilter(QObject *target,QEvent *event) override{
    if(target==view.viewport()&&mode.currentIndex()==Follow&&!value.guide.isEmpty()&&
       (event->type()==QEvent::MouseButtonPress||event->type()==QEvent::MouseMove)){
        auto *mouse=static_cast<QMouseEvent*>(event);
        if(mouse->buttons()&Qt::LeftButton){
            QPointF point=view.mapToScene(mouse->pos());
            auto guide=reverse.isChecked()?value.guide.toReversed():value.guide;
            double best=std::numeric_limits<double>::infinity(),distance=0,total=0;
            for(const auto &poly:guide.toSubpathPolygons()){
                for(int i=1;i<poly.size();++i){
                    QLineF edge(poly[i-1],poly[i]);double length=edge.length();
                    if(!length)continue;
                    double t=qBound(0.,QPointF::dotProduct(point-poly[i-1],poly[i]-poly[i-1])/(length*length),1.);
                    double d=QLineF(edge.pointAt(t),point).length();
                    if(d<best){best=d;distance=total+t*length;}
                    total+=length;
                }
            }
            if(total>0)position.setValue(qBound(0,qRound(100*distance/qMax(.001,total-result.inkWidth)),100));
            return true;
        }
    }
    return QDialog::eventFilter(target,event);
}
