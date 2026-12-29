{
    using namespace plotout;
    for(QString host:{"", "plotter:9100","0.0.0.0","255.255.255.255","224.0.0.1","10.1"})
        if(Destination{Tcp,host,9100}.valid())return 901;
    QTcpServer local;
    if(!local.listen(QHostAddress::LocalHost,0))return 902;
    Destination to{Tcp,"127.0.0.1",int(local.serverPort())};
    Selector panel(nullptr,"test71","HP-GL",to);
    panel.show();app.processEvents();
    if(!panel.test.isEnabled()||panel.use.isEnabled()||panel.verified.isEnabled())return 903;
    panel.test.click();
    if(!panel.checked||!panel.verified.isEnabled()||panel.use.isEnabled())return 904;
    panel.verified.setChecked(true);
    if(!panel.use.isEnabled())return 905;
    panel.port.setValue(9100);panel.address.setText("192.0.2.25");
    if(panel.use.isEnabled()||panel.checked||panel.verified.isChecked())return 906;
    if(app.arguments().contains("--capture"))panel.grab().save("connections71.png");
    panel.reject();
    if(!local.hasPendingConnections()&&!local.waitForNewConnection(1500))return 907;
    auto *probe=local.nextPendingConnection();
    if(probe->bytesAvailable()||probe->waitForReadyRead(100))return 908;
    QByteArray job=QByteArray("IN;PA;PU0,0;PD100,200;PU;").repeated(1000);
    auto result=plotout::run(nullptr,to,job,2);
    if(!result.error.isEmpty()||result.bytes!=job.size())return 909;
    if(!local.hasPendingConnections()&&!local.waitForNewConnection(1500))return 910;
    auto *peer=local.nextPendingConnection();
    QByteArray received=peer->readAll();
    while(received.size()<job.size()&&peer->waitForReadyRead(1000))received+=peer->readAll();
    if(received!=job)return 911;
    local.close();
    State cancelled;cancelled.stop=true;
    if(transfer(to,job,1,cancelled).isEmpty()||cancelled.bytes)return 912;
    State failed;
    if(transfer(to,job,1,failed).isEmpty()||failed.bytes)return 913;
}
