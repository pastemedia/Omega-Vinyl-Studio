{
    window.newDocument();window.widthMM.setValue(340);window.heightMM.setValue(185);
    window.profiles=cutter::Profiles{};window.materialName.clear();window.defaultPasses=1;
    window.copies.setValue(1);window.mirror.setChecked(false);
    QPainterPath letters;
    QFont face("Arial");face.setPixelSize(53);face.setBold(true);
    for(int row=0;row<2;++row){
        auto word=row?QString("VINYL"):QString("OMEGA");
        for(int i=0;i<word.size();++i){
            QPainterPath glyph;glyph.addText(0,0,face,word.mid(i,1));
            glyph.translate(QPointF(48+60*i,56+row*72)-glyph.boundingRect().center());
            letters.addPath(glyph);
        }
    }
    window.add(letters,"Lettering",QColor("#087870"));window.commit();
    bool ok=false;
    QTimer::singleShot(100,&window,[&]{
        auto *d=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!d)return;
        auto *mode=d->findChild<QComboBox*>("weedMode");
        auto *pass=d->findChild<QComboBox*>("weedPass");
        auto *review=d->findChild<QPushButton*>("weedReview");
        if(!mode||!pass||!review){d->reject();return;}
        ok=review->isEnabled();
        if(app.arguments().contains("--capture"))d->grab().save("panels59.png");
        mode->setCurrentIndex(3);
        app.processEvents();
        if(app.arguments().contains("--capture"))d->grab().save("weeding59.png");
        for(int i=0;i<3;++i){pass->setCurrentIndex(i);ok=ok&&review->isEnabled();}
        if(ok){
            bool checked=false;
            window.defaultPasses=3;
            QTimer::singleShot(100,d,[&]{
                if(auto *sim=qobject_cast<QDialog*>(app.activeModalWidget())){
                    for(auto *box:sim->findChildren<QSpinBox*>())
                        if(box->prefix().startsWith("Passes"))checked=box->maximum()==1&&box->value()==1;
                    sim->reject();
                }
            });
            review->click();window.defaultPasses=1;ok=checked;
        }
        d->reject();
    });
    window.weedingStudio();
    if(!ok)return 910;
}
