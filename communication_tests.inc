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
{
    cutter::Profile bound;bound.port="COM3";bound.adapter="0403:6001:A";
    cutter::Terminal monitor(bound,nullptr);
    cutter::Terminal::Inventory ports;
    ports.insert("COM3",qMakePair(QString("OTHER"),QString("Bridge")));
    monitor.refreshPorts(ports,false);
    if(monitor.link.isEnabled())return 811;
    ports.insert("COM8",qMakePair(bound.adapter,QString("Bridge")));
    monitor.refreshPorts(ports,true);
    if(monitor.ports.currentText()!="COM8"||!monitor.link.isEnabled()||monitor.device.isOpen()||monitor.save.isEnabled())return 812;
    auto log=monitor.log.toPlainText();
    monitor.refreshPorts(ports,true);
    if(monitor.log.toPlainText()!=log)return 813;
    ports.insert("COM9",ports.value("COM8"));monitor.refreshPorts(ports,true);
    monitor.ports.setCurrentIndex(monitor.ports.findText("COM8"));
    if(!monitor.ambiguous||monitor.link.isEnabled())return 814;
    ports.clear();monitor.refreshPorts(ports,true);
    if(monitor.link.isEnabled()||!monitor.log.toPlainText().contains("Removed    COM8"))return 815;
    monitor.showStatus(255,12);monitor.showStatus(255,7);
    if(!monitor.changes.text().contains("Unchanged")||monitor.peakMs!=12)return 816;
    monitor.resetReadings();
    if(monitor.samples||monitor.peakMs||monitor.lastStatus!=-1)return 817;
    monitor.calibrate.click();
    if(monitor.destination!=cutter::Terminal::Calibration)return 818;
}
