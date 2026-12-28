{
    codes::Settings s;s.kind=codes::Website;s.data="example.org";
    if(codes::payload(s)!="https://example.org")return 401;
    for(int level=0;level<4;++level){
        s.ecc=level;
        auto symbol=codes::generate(s);
        if(!symbol.error.isEmpty()||symbol.left!=4||symbol.mm!=QSizeF(80,80))return 402;
        auto box=symbol.path.boundingRect();
        if(std::abs(box.left()-4*symbol.pitch)>.0001||std::abs(box.bottom()+4*symbol.pitch-80)>.0001)return 403;
        for(const auto &p:cleanup::split(symbol.path))if(!cleanup::loop(p))return 404;
    }
    s.kind=codes::Wifi;s.data="Studio;West";s.password="demo:pass";s.hidden=true;
    if(codes::payload(s)!="WIFI:T:WPA;S:Studio\\;West;P:demo\\:pass;H:true;;")return 405;
    s.security="nopass";
    if(codes::payload(s).contains("P:"))return 406;
    s.kind=codes::Ean13;s.data="400638133393";
    auto ean=codes::generate(s);
    if(!ean.caption.endsWith("4006381333931")||cleanup::split(ean.path).size()!=30||
        std::abs(ean.pitch*113-s.width)>.0001)return 407;
    s.data+="2";
    if(codes::generate(s).error.isEmpty())return 408;
    s.kind=codes::Code128;s.data="OMEGA-3849";
    auto linear=codes::generate(s);
    if(!linear.error.isEmpty()||linear.left!=10||linear.right!=10||codes::code128(s.data).size()!=145)return 409;
    s.data="\n";
    if(codes::generate(s).error.isEmpty())return 410;
    s.kind=codes::Text;s.data=QString(3100,'a');
    if(codes::generate(s).error.isEmpty())return 411;
    auto printFile=scratch.filePath("barcode-print.pdf");
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);printer.setOutputFileName(printFile);
    QString error;
    if(!codes::printSymbol(printer,linear,error)||QFileInfo(printFile).size()<200)return 412;
    window.newDocument();window.widthMM.setValue(610);window.heightMM.setValue(420);
    auto before=window.state();
    bool checked=false;
    QTimer::singleShot(100,&window,[&]{
        auto *d=dynamic_cast<codes::Dialog*>(app.activeModalWidget());
        if(!d)return;
        d->kind.setCurrentIndex(codes::Ean13);d->data.setText("4006381333932");
        bool invalid=!d->svg.isEnabled();
        d->data.setText("4006381333931");
        if(app.arguments().contains("--capture"))d->grab().save("barcode.png");
        d->kind.setCurrentIndex(codes::Website);
        d->data.setText("https://github.com/pastemedia/Omega-Vinyl-Studio");
        d->widthMM.setValue(2);
        bool tiny=!d->buttons.button(QDialogButtonBox::Ok)->isEnabled();
        d->widthMM.setValue(80);
        d->data.setCursorPosition(0);d->kind.setFocus();
        checked=d->destination.toPlainText()==d->data.text()&&invalid&&tiny&&d->svg.isEnabled()&&d->buttons.button(QDialogButtonBox::Ok)->isEnabled();
        if(app.arguments().contains("--capture"))d->grab().save("qr.png");
        d->accept();
    });
    window.codeStudio();
    if(!checked||window.items().size()!=1)return 413;
    auto plan=window.prepareArt(window.visibleArt(),"",420,false);
    if(plan.isError()||plan.property("open").toInt()||plan.property("shared").toInt()||
        plan.property("duplicates").toInt()||plan.property("paths").toVariant().toList().isEmpty())return 414;
    window.undo(-1);
    if(window.state()!=before)return 415;
}
