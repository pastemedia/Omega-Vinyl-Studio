QJSValue prepareVinyl(const vinyl::Plan &plan,int step){
    auto &pass=plan.passes.at(step);
    return prepareArt(plan.artwork(step),{},pass.feed,true,plan.width,!pass.box.isEmpty());
}
QString exportVinyl(const vinyl::Plan &plan,const vinyl::Settings &options,QString parent,QWidget *owner){
    if(!plan.error.isEmpty()||plan.passes.isEmpty())return {};
    QTemporaryDir folder(QDir(parent).filePath("Omega-vinyl-XXXXXX"));
    if(!folder.isValid())return warn("Cannot create the output folder."),QString();
    QByteArray csv="Step,File,Colour,Width mm,Feed mm,Roll area m2,Weed box,Marks,Layering,Overlap mm,Copies,Mirror,Passes per path,Collapsed contours\n";
    QProgressDialog progress("Preparing colour passes...","Cancel",0,plan.passes.size(),owner);
    progress.setWindowModality(Qt::ApplicationModal);
    for(int i=0;i<plan.passes.size();++i){
        progress.setValue(i);QCoreApplication::processEvents();
        if(progress.wasCanceled())return {};
        auto &pass=plan.passes[i];
        if(pass.shape.isEmpty())continue;
        auto result=prepareVinyl(plan,i);
        if(result.isError())return warn(QString("Step %1   ").arg(i+1)+result.toString()),QString();
        auto bytes=jobProfile().driver.encode(cutting::Plan(result,pass.feed).output(defaultPasses),plan.width,pass.feed);
        bytes=jobProfile().wire(bytes);
        auto name=jobProfile().outputName(vinyl::filename(i,pass.colour));
        if(bytes.isEmpty()||!save(folder.filePath(name),bytes))return warn("Check pass count and output space for "+name),QString();
        QStringList fields={QString::number(i+1),name,pass.colour.name(),QString::number(plan.width,'f',2),
            QString::number(pass.feed,'f',3),QString::number(pass.feed*plan.width/1e6,'f',6),
            pass.box.isEmpty()?"No":"Yes",QStringList{"None","Squares","Diamonds"}.at(options.marks),
            options.knockout?"Knockout":"Full backing",QString::number(options.knockout?options.overlap:0),
            QString::number(options.copies),options.mirror?"Yes":"No",QString::number(defaultPasses),QString::number(pass.collapsed)};
        csv+=fields.join(",").toUtf8()+"\n";
    }
    if(!save(folder.filePath("application-order.csv"),csv))return warn("Cannot write the application order."),QString();
    folder.setAutoRemove(false);return folder.path();
}
void multiColour(){
    try{
        auto layers=vinyl::separate(visibleArt(),weed.isChecked());
        auto profile=jobProfile();
        vinyl::Settings options;
        options.width=widthMM.value();options.height=heightMM.value();options.copies=copies.value();
        options.mirror=mirror.isChecked();options.gap=gap.value();
        options.offset=profile.offset;options.scaleX=profile.scaleX;options.scaleY=profile.scaleY;
        vinyl::Dialog dialog(layers,options,this);
        if(profile.dmpl)dialog.batch.setText("Export DMPL set");
        dialog.output=[&](const vinyl::Plan &plan,const vinyl::Settings &settings,int step){
            if(step>=0){
                auto &pass=plan.passes[step];
                showJob(prepareVinyl(plan,step),false,QString("Step %1   ").arg(step+1)+pass.colour.name(),
                        pass.feed,vinyl::filename(step,pass.colour),plan.width);
                return;
            }
            auto parent=QFileDialog::getExistingDirectory(&dialog,"Choose a parent folder for the vinyl set");
            if(parent.isEmpty())return;
            auto folder=exportVinyl(plan,settings,parent,&dialog);
            if(!folder.isEmpty())QMessageBox::information(&dialog,"Vinyl set saved",QDir::toNativeSeparators(folder));
        };
        dialog.exec();
    }catch(const QString &error){warn(error);}
}
