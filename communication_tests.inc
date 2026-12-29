{
    using cutter::Inquiry;
    cutter::Reply buffer;buffer.append("40",Inquiry::Buffer);buffer.append("96\r\n",Inquiry::Buffer);
    if(!buffer.complete||!buffer.error.isEmpty()||buffer.number!=4096)return 747;
    cutter::Reply zero;zero.append("0\r",Inquiry::Buffer);
    if(!zero.complete||zero.number!=0||!zero.error.isEmpty())return 748;
    for(QByteArray data:QList<QByteArray>{"256\r","-2\r","OS;\r","5\r6\r","abc\r",QByteArray(129,'7')}){
        cutter::Reply bad;bad.append(data,Inquiry::Status);
        if(bad.error.isEmpty())return 749;
    }
    cutter::Reply pos;pos.append("-40, 8",Inquiry::Position);pos.append("0,1\r\n",Inquiry::Position);
    if(!pos.complete||!pos.error.isEmpty()||pos.position!=QPoint(-40,80)||!pos.toolDown)return 901;
    for(QByteArray data:QList<QByteArray>{"OA;\r","1,2\r","1,2,3\r","1.5,2,0\r","2147483648,2,0\r","1,2,0\r1,2,1\r"}){
        cutter::Reply bad;bad.append(data,Inquiry::Position);
        if(bad.error.isEmpty())return 902;
    }
    cutter::Profile p;p.dmpl=true;
    cutter::Terminal dm(p,nullptr);
    if(dm.permit.isEnabled()||dm.mode.isEnabled()||dm.once.isEnabled()||dm.watch.isEnabled())return 750;
    p.dmpl=false;p.name="Workshop    /    Simulated responses";p.allowTap=true;
    cutter::Terminal panel(p,nullptr);
    panel.delay.setValue(15);panel.block.setValue(64);
    auto adjusted=panel.settings();
    if(adjusted.allowTap||adjusted.delayMs!=15||adjusted.driver.block!=64||panel.save.isEnabled())return 751;
    panel.mode.setCurrentIndex(2);
    if(panel.once.isEnabled()||panel.watch.isEnabled()||panel.pending)return 752;
    panel.inspect.click();
    if(!panel.review||panel.device.isOpen()||panel.result()!=QDialog::Rejected)return 753;
}
