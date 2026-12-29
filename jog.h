#pragma once
#include "cutter.h"
#include <cmath>
#include "travel_map.h"

namespace cutter {
// Coordinates are absolute device units. Never infer motion from serial progress.
struct Jog {
    QPoint limit,confirmed,target;
    bool waiting=false;
    Driver driver;
    Jog(double width,double length,Driver d={}):driver(d){
        auto units=[this](double mm){return mm>0&&mm<=1000000?int(std::floor(mm*driver.resolution+1e-7)):0;};
        limit={units(driver.usableWidth(width)),units(length)};
    }
    bool contains(QPoint p) const{
        return limit.x()>0&&limit.y()>0&&p.x()>=0&&p.y()>=0&&p.x()<=limit.x()&&p.y()<=limit.y();
    }
    bool stage(QPoint next){
        if(waiting||!contains(next))return false;
        target=next;return true;
    }
    QByteArray command() const{
        if(waiting||target==confirmed||!contains(target))return {};
        auto mapped=driver.axes(target);
        return "PU;PA;PU"+QByteArray::number(mapped.x())+","+QByteArray::number(mapped.y())+";PU;";
    }
    // Convert an inspected device path (top-left mm) back to absolute sheet steps.
    QVector<QPoint> corners(QRectF box,double height) const{
        if(!driver.valid()||!box.isValid()||!(height>0&&height<=1000000)||
           !(box.left()>=0&&box.top()>=-1e-7&&box.right()<=1000000&&box.bottom()<=height+1e-7))return {};
        int u=driver.resolution;
        QPoint lo(qRound(box.left()*u),qRound((height-box.bottom())*u));
        QPoint hi(qRound(box.right()*u),qRound((height-box.top())*u));
        if(!contains(lo)||!contains(hi)||lo.x()>=hi.x()||lo.y()>=hi.y())return {};
        return {lo,{hi.x(),lo.y()},hi,{lo.x(),hi.y()},lo};
    }
    QByteArray outline(const QVector<QPoint> &points) const{
        if(waiting||!driver.valid()||!contains(confirmed)||points.size()!=5||points.first()!=points.last())return {};
        QByteArray bytes="PU;PA;";
        for(auto pt:points+QVector<QPoint>{confirmed}){
            if(!contains(pt))return {};
            auto mapped=driver.axes(pt);
            bytes+="PU"+QByteArray::number(mapped.x())+","+QByteArray::number(mapped.y())+";";
        }
        return bytes+"PU;";
    }
    QByteArray track(QPoint end) const{
        if(waiting||!driver.valid()||!contains(confirmed)||!contains(end)||
           end.x()!=confirmed.x()||end.y()<=confirmed.y())return {};
        QByteArray bytes="PU;PA;";
        for(auto pt:{end,confirmed}){
            auto mapped=driver.axes(pt);
            bytes+="PU"+QByteArray::number(mapped.x())+","+QByteArray::number(mapped.y())+";";
        }
        return bytes+"PU;";
    }
    void acknowledge(){
        if(waiting){confirmed=target;waiting=false;}
    }
};

struct JogPanel:QDialog {
    Profile profile;
    Jog jog;
    QSerialPort device;
    QWidget pad; // Parent must outlive the value-member controls it contains.
    enum Action {Travel,Lift,Tap,Settings,Trace,Tracking,Checkpoints};
    QComboBox step,action;
    QSpinBox speed,force;
    TravelMap map;
    QPoint zero;
    QLabel relative,traffic,bounds,routeInfo,hint;
    QString boundarySource="Visible artwork";
    QPlainTextEdit log;
    bool reconnect=false,recovery=false;
    QCheckBox checkedMode{"Verify position with OA (confirmed in cutter manual)"};
    QPushButton readHead{"Check position"};
    QLabel feedback;
    QTimer deadline,expiry,countdown;
    QElapsedTimer lastMatch,responseClock;
    int matches=0;
    qint64 peakMs=0,lastMs=0;
    void showMatch(){
        if(!matched||!lastMatch.isValid())return;
        auto remaining=matchWindow-lastMatch.elapsed();
        if(remaining<=0){expirePosition();return;}
        feedback.setText("OA    /    "+xy(jog.waiting?jog.target:jog.confirmed)+
            QString("    /    Tool up    /    %1 s left\n%2 matched    /    Last %3 ms    /    Peak %4 ms")
            .arg((remaining+999)/1000).arg(matches).arg(lastMs).arg(peakMs));
    }
    QVector<QPoint> stops;
    QStringList stopNames;
    int leg=0;
    bool checking()const{return action.currentIndex()==Checkpoints;}
    void beginChecks(){
        stops.clear();stopNames.clear();leg=0;
        if(!checking()||map.boundary.size()!=5||!jog.contains(jog.confirmed))return;
        const QStringList names={"Lower left","Lower right","Upper right","Upper left","Lower left","Return to start"};
        auto route=map.boundary+QVector<QPoint>{jog.confirmed};
        QPoint previous=jog.confirmed;
        for(int i=0;i<route.size();++i){
            if(route[i]==previous)continue;
            stops<<route[i];stopNames<<names[i];previous=route[i];
        }
        if(!stops.isEmpty())jog.stage(stops.first());
    }
    void describeChecks(){
        if(stops.isEmpty()){
            routeInfo.setText("No valid boundary. Prepare artwork inside the sheet limits.");return;
        }
        QStringList lines;
        lines<<QString("CHECKPOINTS    /    %1 of %2 verified").arg(leg).arg(stops.size())<<"";
        for(int i=0;i<stops.size();++i)
            lines<<QString("%1   %2    /    %3").arg(i<leg?"✓":i==leg?"▶":QString::number(i+1),stopNames[i],xy(stops[i]));
        lines<<""<<(leg==stops.size()?"Returned to start. Check edge drift before cutting.":
            "Inspect roller clearance, vinyl alignment and tool lift at each stop.");
        routeInfo.setText(lines.join("\n"));
    }
    Reply reply;
    bool querying=false,matched=false;
    static constexpr int matchWindow=30000;
    bool permitted()const{
        return !checkedMode.isChecked()||(matched&&lastMatch.isValid()&&lastMatch.elapsed()<matchWindow);
    }
    void expirePosition(){
        countdown.stop();expiry.stop();
        if(!matched)return;
        matched=false;ready.setChecked(false);
        feedback.setText("OA expired    /    Check the position again.");
        status.setText("Position check expired. Verify the machine is idle.");
        refresh();
    }
    void checkPosition(){
        if(!readHead.isEnabled()||!device.isOpen()||busy||!checkedMode.isChecked())return;
        if(device.bytesAvailable()||device.bytesToWrite()||!matchesAdapter(profile,connectedAdapter(profile.port))){
            resetLink("Unexpected traffic or adapter change. Inspect the cutter.",true);return;
        }
        countdown.stop();expiry.stop();ready.setChecked(false);matched=false;reply=Reply{};
        querying=busy=true;
        feedback.setText("OA    /    Awaiting tool-up position");
        refresh();
        responseClock.start();deadline.start(profile.timeout*1000);
        auto query=queryBytes(Inquiry::Position);
        record("TX   OA;   /   Position check");
        if(device.write(query)!=query.size())resetLink("OA write failed.",true);
    }
    void verifyReply(QByteArray data){
        if(!checkedMode.isChecked())return;
        if(!querying){
            if(data!="\n"&&data!="\r\n")resetLink("Unrequested serial data. Check the device.",true);
            return;
        }
        reply.append(data,Inquiry::Position);
        if(!reply.error.isEmpty()){resetLink(reply.error,true);return;}
        if(!reply.complete)return;
        deadline.stop();querying=busy=false;
        auto expected=jog.waiting?jog.target:jog.confirmed;
        auto actual=profile.driver.sheet(reply.position.x(),reply.position.y());
        QString text=QString("Last OA    /    X %1    Y %2 mm").arg(actual.x(),0,'f',3).arg(actual.y(),0,'f',3);
        auto ms=responseClock.elapsed();
        if(ms>=profile.timeout*1000){resetLink("Position check timed out. Inspect the machine.",true);return;}
        auto expectedAxes=profile.driver.axes(expected);
        record(QString("OA   %1 ms   /   Device delta %2, %3 steps").arg(ms)
               .arg(qint64(reply.position.x())-expectedAxes.x()).arg(qint64(reply.position.y())-expectedAxes.y()));
        if(reply.toolDown||!jog.contains(expected)||reply.position!=profile.driver.axes(expected)){
            resetLink(text+(reply.toolDown?"   Tool down.":"   Expected "+xy(expected)+".")+" Stop and inspect the cutter.",true);return;
        }
        matched=true;lastMatch.start();expiry.start(matchWindow);
        ++matches;lastMs=ms;peakMs=qMax(peakMs,ms);
        record(text+"    /    Tool up    /    Match");
        showMatch();countdown.start(250);
        status.setText(jog.waiting?"Position matches. Check physical alignment and idle state before confirming.":"Reference matches. Stage a command and verify clearance.");
        refresh();
    }
    QCheckBox inspected{"Stopped, buffers clear, tool up and origin reset to X0 Y0"};
    QPoint feedEnd() const{
        return jog.confirmed+QPoint(0,qRound(feed.value()*profile.driver.resolution));
    }
    void record(QString event){
        log.appendPlainText(QTime::currentTime().toString("HH:mm:ss")+"   "+event);
    }
    void setBoundary(QRectF box,double height,QString why={}){
        if(busy||jog.waiting)return;
        map.boundary=jog.corners(box,height);
        if(map.boundary.isEmpty())bounds.setText("Trace unavailable. "+(why.isEmpty()?QString("Use a cut with width and height."):why));
        else{
            auto lo=map.boundary.first(),hi=map.boundary.at(2);
            bounds.setText("CUT BOUNDS    "+xy(hi-lo)+"\nLower left    "+xy(lo));
        }
        if(checking()){jog.stage(jog.confirmed);beginChecks();}
        ready.setChecked(false);refresh();
    }
    qint64 tx=0,rx=0;
    void describeRoute(){
        if(map.boundary.isEmpty()){
            routeInfo.setText("A two-dimensional cut is required. Check the artwork and sheet limits.");
            return;
        }
        auto lo=map.boundary.first(),hi=map.boundary.at(2);
        double u=profile.driver.resolution;
        double travel=2*(QLineF(jog.confirmed,lo).length()+hi.x()-lo.x()+hi.y()-lo.y())/u;
        routeInfo.setText(QString("PEN-UP ROUTE    /    %1\n\n"
            "1    Approach lower left     %2\n"
            "2    Right → feed → left → rewind\n"
            "3    Return to reference    %3\n\n"
            "Sheet clearance (mm)\nLeft %4     Right %5     Bottom %6     Top %7\n"
            "Total travel    %8 mm")
            .arg(boundarySource,xy(lo),xy(jog.confirmed))
            .arg(lo.x()/u,0,'f',2).arg((jog.limit.x()-hi.x())/u,0,'f',2)
            .arg(lo.y()/u,0,'f',2).arg((jog.limit.y()-hi.y())/u,0,'f',2).arg(travel,0,'f',2));
    }
    void counters(){
        traffic.setText(QString("TX %1 B    /    RX %2 B    /    %3").arg(tx).arg(rx).arg(device.isOpen()?device.portName():"No connection"));
    }
    QByteArray command() const{
        if(jog.waiting||profile.dmpl||!profile.valid())return {};
        switch(action.currentIndex()){
        case Travel:return jog.command();
        case Checkpoints:
            if(leg<stops.size()&&jog.target==stops[leg])return jog.command();
            return {};
        case Tracking:return jog.track(feedEnd());
        case Trace:return jog.outline(map.boundary);
        case Lift:return "PU;";
        case Tap:
            // Never split down and up with a command delay.
            if(profile.allowTap&&!profile.delayMs)return "PD;PU;";
            break;
        case Settings:{
            QByteArray bytes;
            if(profile.speed)bytes+="VS"+QByteArray::number(speed.value())+";";
            if(profile.force)bytes+="FS"+QByteArray::number(force.value())+";";
            return bytes;
        }
        }
        return {};
    }
    QDoubleSpinBox x,y;
    QLabel status,position,code;
    QCheckBox ready{"Tool removed, machine idle, origin and travel clear"};
    QPushButton link{"Open port"},send{"Send one move..."},ack{"I verified the target and machine is idle"};
    bool busy=false;
    QString xy(QPoint p) const{
        return QString("X  %1     Y  %2 mm").arg(p.x()/double(profile.driver.resolution),0,'f',3).arg(p.y()/double(profile.driver.resolution),0,'f',3);
    }
    QPushButton expand,lift{"Lift tool   Alt+L"},advance{"Roll +Y"},rewind{"Roll −Y"};
    QPushButton mark{"Mark park"},recall{"Stage park"};
    QDoubleSpinBox feed;
    QLabel phase,delta;
    QPoint park;
    bool marked=false;
    #include "jog_setup.inc"
    bool canStage() const{
        return !busy&&!jog.waiting&&!profile.dmpl&&action.currentIndex()==Travel;
    }
    void propose(QPoint target){
        if(!canStage())return;
        ready.setChecked(false);
        if(!jog.stage(target)){
            jog.stage(jog.confirmed);refresh();
            code.setText("Outside sheet limits. Target cleared.");return;
        }
        refresh();
    }
    void roll(int direction){
        int units=qRound(feed.value()*profile.driver.resolution);
        propose(jog.confirmed+QPoint(0,direction*units));
    }
    void stageLift(){
        if(busy||jog.waiting||profile.dmpl)return;
        ready.setChecked(false);action.setCurrentIndex(Lift);refresh();
    }
    void shortcut(int key,std::function<void()> fn){
        auto *binding=new QShortcut(QKeySequence(Qt::ALT|key),this);
        binding->setAutoRepeat(false);
        connect(binding,&QShortcut::activated,this,[this,fn]{
            if(!busy&&!jog.waiting&&!profile.dmpl)fn();
        });
    }
    void operatorState(){
        bool active=canStage();
        setup.setEnabled(active);
        lockPanel.setEnabled(!busy||querying);
        session.setText(QString("Commands verified   %1   /   %2 mm travel").arg(verified).arg(verifiedMm,0,'f',3));
        lift.setEnabled(!busy&&!jog.waiting&&!profile.dmpl);
        for(auto *button:{&advance,&rewind,&mark})button->setEnabled(active);
        recall.setEnabled(active&&marked);
        feed.setEnabled(active||(!busy&&!jog.waiting&&action.currentIndex()==Tracking));
        recall.setToolTip(marked?xy(park):"Mark a verified position first");
        auto difference=jog.target-jog.confirmed;
        if(active){
            int amount=qRound(feed.value()*profile.driver.resolution);
            advance.setEnabled(jog.contains(jog.confirmed+QPoint(0,amount)));
            rewind.setEnabled(jog.contains(jog.confirmed-QPoint(0,amount)));
            advance.setToolTip(advance.isEnabled()?"Stage feed from the verified reference":"Outside sheet limits. Reduce feed.");
            rewind.setToolTip(rewind.isEnabled()?"Stage rewind from the verified reference":"Outside sheet limits. Reduce rewind.");
        }
        delta.setText((action.currentIndex()==Travel||checking())?"Move by    "+xy(difference):action.currentText());
        QString state=recovery?"LOCKED":querying?"READING OA":busy?"SENDING":jog.waiting?"VERIFY AT CUTTER":!device.isOpen()?"OFFLINE PREVIEW":
            ready.isChecked()?"CONFIRM TO SEND":command().isEmpty()?"PORT OPEN":"STAGED";
        phase.setText(state);
        QString bg=recovery?"#99283a":busy||jog.waiting?"#9a460e":device.isOpen()?"#087870":"#415d74";
        phase.setStyleSheet("background:"+bg+";color:white;font-weight:bold;padding:8px;");
    }
    void refresh(){
        if(map.target!=jog.target){
            QSignalBlocker lock(ready);ready.setChecked(false);
        }
        editTarget();
        position.setText("Operator reference     "+xy(jog.confirmed));
        auto bytes=command();
        code.setText(jog.waiting?"Check the physical position before continuing":bytes.isEmpty()?"Select a target within the sheet":QString::fromLatin1(bytes));
        bool idle=!jog.waiting&&!busy;
        bool travel=action.currentIndex()==Travel;
        map.checking=checking();
        map.tracing=action.currentIndex()==Trace||checking();
        const bool tracking=action.currentIndex()==Tracking;
        map.tracking=tracking&&!jog.track(feedEnd()).isEmpty();
        map.turn=feedEnd();
        pad.setVisible(!map.tracing&&!tracking);routeInfo.setVisible(map.tracing||tracking);
        if(tracking){
            const double u=profile.driver.resolution;
            routeInfo.setText(QString("ROLL TRACKING    /    TOOL UP\n\n"
                "1    Mark the vinyl edge at the roller.\n"
                "2    Feed to    %1\n"
                "3    Return to    %2\n\n"
                "Round trip    %3 mm     /     Y remaining    %4 mm\n"
                "Check edge drift and return accuracy before cutting.")
                .arg(xy(feedEnd()),xy(jog.confirmed)).arg(2.*(feedEnd().y()-jog.confirmed.y())/u,0,'f',2)
                .arg((jog.limit.y()-feedEnd().y())/u,0,'f',2));
        }
        relative.setVisible(!map.tracing&&!tracking);
        if(checking())describeChecks();else if(map.tracing)describeRoute();
        hint.setText(tracking?"Set Roll from reference below the map. Check roller grip and unwind enough vinyl for the full feed.":map.tracing?"Dashed line shows approach and return. Check roller clearance before tracing.":
            "Alt + arrows stage jogs. Alt + 0 selects one device step. Alt + 1–4 select larger steps. Roll buttons replace the target from the verified reference. Work zero is local.");
        if(checking())hint.setText("One tool-up move per confirmation. Wait for the cutter to stop. Verify each corner before continuing.");
        pad.setEnabled(idle&&travel);map.setEnabled(idle&&(travel||map.tracing||tracking));map.setCursor(travel?Qt::CrossCursor:Qt::ArrowCursor);
        action.setEnabled(idle);
        speed.setEnabled(idle&&profile.speed&&action.currentIndex()==Settings);
        force.setEnabled(idle&&profile.force&&action.currentIndex()==Settings);
        map.current=jog.confirmed;map.target=jog.target;map.zero=zero;map.update();
        relative.setText("Sheet target    "+xy(jog.target)+"     /     Work    "+xy(jog.target-zero));
        counters();operatorState();
        send.setText(tracking?"Test feed and return...":map.tracing?"Trace boundary...":travel?"Send one move...":"Send command...");
        ready.setText(action.currentIndex()==Tap?"Scrap loaded, tool clear, holder idle, hands away":"Tool removed, machine idle, origin and travel clear");
        if(!travel&&!jog.waiting&&bytes.isEmpty())code.setText(action.currentIndex()==Tap?
            "Requires PD / PU permission and zero delay in profile.":"Enable VS or FS in the cutter profile first.");
        if(tracking){
            code.setText(bytes.isEmpty()&&!jog.waiting?"Feed exceeds the available sheet length.":jog.waiting?
                "Inspect edge drift and return position before continuing.":"Tool up   /   Feed once and return along the same axis");
            ack.setText("I verified tracking, return position and idle state");
        }else if(map.tracing&&!jog.waiting){
            code.setText(bytes.isEmpty()?"No valid cut boundary.": "Tool up   /   Four edges and return to reference");
            ack.setText("I verified the return position and machine is idle");
        }else if(!map.tracing)ack.setText("I verified the target and machine is idle");
        if(checking()){
            send.setText("Send one checkpoint...");
            ack.setText("I verified clearance, position and idle state");
            code.setText(stops.isEmpty()?"No valid cut boundary.":leg==stops.size()?"All stops verified. No cut sent.":
                QString("Stop %1    /    %2\n%3").arg(leg+1).arg(stopNames[leg],xy(stops[leg])));
        }
        if(travel&&!bytes.isEmpty()){
            auto room=jog.limit-jog.target;
            double u=profile.driver.resolution;
            code.setText(QString("Move   %1 mm    /    Remaining   +X %2   +Y %3 mm\n%4")
                .arg(motionMm(),0,'f',3).arg(room.x()/u,0,'f',3).arg(room.y()/u,0,'f',3)
                .arg(QString::fromLatin1(bytes)));
        }
        code.setToolTip(QString::fromLatin1(bytes));
        checkedMode.setEnabled(device.isOpen()&&!busy&&!jog.waiting&&!profile.dmpl);
        readHead.setEnabled(device.isOpen()&&!busy&&checkedMode.isChecked()&&!profile.dmpl);
        ack.setEnabled(permitted()&&!busy&&jog.waiting);
        ack.setVisible(jog.waiting&&!busy);
        link.setText(device.isOpen()?"Disconnect":reconnect?"Reconnect":"Open port");
        inspected.setVisible(recovery);
        link.setEnabled(!profile.dmpl&&!busy&&!profile.port.isEmpty()&&(!recovery||inspected.isChecked()));
        ready.setEnabled(permitted()&&!busy&&!jog.waiting&&device.isOpen()&&!bytes.isEmpty());
        send.setEnabled(permitted()&&!busy&&device.isOpen()&&ready.isChecked()&&!bytes.isEmpty());
    }
    void resetLink(QString reason,bool interrupted=false){
        recovery=recovery||interrupted||jog.waiting||querying;
        countdown.stop();expiry.stop();deadline.stop();querying=busy=matched=false;
        {QSignalBlocker lock(checkedMode);checkedMode.setChecked(false);}
        feedback.setText("OA off    /    Operator verification required");
        inspected.setChecked(false);
        if(action.currentIndex()==Tap)
            reason+=" Tool may be down. Stop the machine and verify lift before moving.";
        if(device.isOpen()){QSignalBlocker block(device);device.close();}
        if(jog.waiting)reason+=" Position unverified. Stop and inspect the machine.";
        record(reason);reconnect=true;
        marked=false;park={};jog.confirmed=jog.target=zero={};jog.waiting=false;
        action.setCurrentIndex(Travel);
        ready.setChecked(false);
        status.setText(reason+" Verify X0 Y0 on the machine before reconnecting.");
        refresh();
    }
    void toggle(){
        if(device.isOpen()){resetLink("Disconnected.");return;}
        if(recovery&&!inspected.isChecked())return;
        bool listed=false;
        for(auto p:QSerialPortInfo::availablePorts())if(p.portName()==profile.port)listed=true;
        if(!listed){resetLink("Port offline. Check the cable and profile.");return;}
        busy=true;auto error=openPort(device,profile.port,profile,true);busy=false;
        if(!error.isEmpty()){resetLink(error);return;}
        recovery=false;inspected.setChecked(false);
        record("Opened "+profile.port+"   /   Verify machine zero");
        verified=0;verifiedMm=0;tx=rx=0;matches=0;peakMs=0;marked=false;park=zero=jog.target={};ready.setChecked(false);
        if(checking())beginChecks();else if(action.currentIndex()!=Tracking)action.setCurrentIndex(Travel);
        status.setText("Verify X0 Y0. Position checks are off until you enable OA.");
        refresh();
    }
    void moveOnce(){
        auto bytes=command();
        if(!send.isEnabled()||bytes.isEmpty())return;
        auto message=QString("Move on %1 to %2?\nFrom %3. Tool up, absolute HP-GL. %4 Verify the tool is removed and the path is clear. Use the machine stop to halt motion.")
            .arg(profile.port,xy(jog.target),xy(jog.confirmed),profile.driver.description());
        if(checking()){
            message=QString("Checkpoint %1 of %2    /    %3\n").arg(leg+1).arg(stops.size()).arg(stopNames[leg])+message;
        }else if(action.currentIndex()==Tracking){
            message=QString("Feed and rewind on %1?\n%2\n%3\nRemove the tool and clear the full travel. Use the physical stop for buffered motion.")
                .arg(profile.port,routeInfo.text(),profile.driver.description());
        }else if(action.currentIndex()==Trace){
            message=QString("Trace the cut boundary on %1?\n%2\nReturn to %3.\n%4\nRemove the tool. Verify the origin, roller clearance and full travel. Use the physical stop for buffered motion.")
                .arg(profile.port,bounds.text(),xy(jog.confirmed),profile.driver.description());
        }else if(action.currentIndex()!=Travel){
            message=QString("Send %1 on %2?\n%3\n%4").arg(action.currentText(),profile.port,QString::fromLatin1(bytes),
                action.currentIndex()==Tap?"The tool will press into the material. Verify scrap is loaded and hands are clear. A failed transfer may leave the blade down.":
                "Verify command support and units. Device settings may persist after disconnect.");
        }
        if(QMessageBox::warning(this,"Confirm plotter command",message,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        if(!permitted()){expirePosition();return;}
        if(!device.isOpen()||!send.isEnabled()||!ready.isChecked()||command()!=bytes)return;
        if(!profile.adapter.isEmpty()&&!matchesAdapter(profile,connectedAdapter(profile.port))){
            resetLink("USB adapter changed or unavailable. Command blocked.");return;
        }
        countdown.stop();expiry.stop();matched=false;
        record("Request   "+QString::fromLatin1(bytes));busy=true;refresh();
        auto failure=transfer(device,bytes,profile.timeout,this,profile.driver.block,profile.delayMs);
        busy=false;
        if(!device.isOpen()){
            if(!recovery)resetLink("Link closed during transfer. Stop and inspect the machine.",true);
            return;
        }
        if(!failure.isEmpty()){resetLink(failure+" Position unknown. No retry. Stop and inspect the cutter.",true);return;}
        record("Sent   "+QString::number(bytes.size())+" B   /   Awaiting operator");
        matched=false;
        if(checkedMode.isChecked())feedback.setText("Wait for motion to stop, then check position.");
        jog.waiting=true;ready.setChecked(false);
        status.setText(action.currentIndex()==Tap?
            "Check that the tool lifted. Use the machine stop if it stayed down.":
            "Bytes sent. Wait for motion to stop. Disconnect if the position differs.");
        refresh();
    }
    ~JogPanel() override{device.disconnect(this);if(device.isOpen())device.close();}
    JogPanel(Profile p,double width,double length,QWidget *parent,QPointF suggested={}):QDialog(parent),profile(p),jog(width,length,p.driver){
        setWindowTitle("Plotter Control Panel   /   Precision motion");resize(1190,745);
        auto *columns=new QHBoxLayout(this);
        auto *left=new QVBoxLayout;
        columns->addLayout(left,1);
        auto *body=new QVBoxLayout;columns->addLayout(body);
        auto *title=new QLabel("TRAVEL MAP    /    +Y feed, +X right");
        title->setStyleSheet("background:#18364d;color:white;font-weight:bold;padding:10px");
        auto *head=new QHBoxLayout;left->addLayout(head);
        head->addWidget(title,1);head->addWidget(&setup);head->addWidget(&expand);
        setup.setAutoDefault(false);
        connect(&setup,&QPushButton::clicked,this,[this]{motionSetup();});
        fullScreenButton(this,&expand);
        map.limit=jog.limit;map.setMinimumSize(340,200);map.setCursor(Qt::CrossCursor);
        map.stage=[this](QPoint pt){if(!busy&&action.currentIndex()==Travel&&jog.stage(pt))refresh();};
        left->addWidget(&map,1);
        bounds.setWordWrap(true);bounds.setTextFormat(Qt::PlainText);
        bounds.setStyleSheet("background:#d8efed;color:#105753;padding:7px;font-weight:bold;");
        bounds.setText("No cut boundary supplied.");left->addWidget(&bounds);
        auto *legend=new QHBoxLayout;left->addLayout(legend);
        legend->addWidget(new QLabel("● Reference   □ Work zero   ⊕ Target"));legend->addStretch();
        session.setToolTip("Operator-verified commands and planned path lengths since opening the port. No encoder feedback.");
        legend->addWidget(&session);
        relative.setWordWrap(true);
        left->addWidget(&relative);
        auto *rollBar=new QHBoxLayout;left->addLayout(rollBar);
        feed.setDecimals(3);feed.setRange(1./p.driver.resolution,5000);feed.setSingleStep(1./p.driver.resolution);feed.setValue(100);feed.setSuffix(" mm");
        feed.setToolTip("Absolute Y travel from the verified reference. Replaces the staged target.");
        rollBar->addWidget(new QLabel("Roll from reference"));rollBar->addWidget(&feed,1);
        rollBar->addWidget(&rewind);rollBar->addWidget(&advance);
        auto *parkBar=new QHBoxLayout;left->addLayout(parkBar);
        parkBar->addWidget(&delta,1);parkBar->addWidget(&mark);parkBar->addWidget(&recall);
        for(auto *b:{&mark,&recall,&advance,&rewind,&lift})b->setAutoDefault(false);
        connect(&feed,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{
            if(canStage())propose(jog.confirmed);
            else if(action.currentIndex()==Tracking){ready.setChecked(false);refresh();}
        });
        connect(&advance,&QPushButton::clicked,this,[this]{roll(1);});
        connect(&rewind,&QPushButton::clicked,this,[this]{roll(-1);});
        connect(&mark,&QPushButton::clicked,this,[this]{
            if(!canStage())return;
            park=jog.confirmed;marked=true;record("Park saved   /   "+xy(park));propose(park);
        });
        connect(&recall,&QPushButton::clicked,this,[this]{if(marked)propose(park);});
        connect(&lift,&QPushButton::clicked,this,[this]{stageLift();});
        hint.setWordWrap(true);left->addWidget(&hint);
        traffic.setStyleSheet("background:#18364d;color:white;padding:10px;font-weight:bold");
        auto *stateBar=new QHBoxLayout;left->addLayout(stateBar);
        stateBar->addWidget(&phase);stateBar->addWidget(&traffic,1);
        log.setReadOnly(true);log.setMaximumBlockCount(120);log.setFixedHeight(72);
        log.setStyleSheet("background:#f4f8fa;color:#21435b;border:1px solid #cad9e2;");
        auto *verify=new QHBoxLayout;
        verify->addWidget(&checkedMode,1);verify->addWidget(&readHead);left->addLayout(verify);
        readHead.setAutoDefault(false);
        checkedMode.setToolTip("Only for serial HP-GL cutters supporting OA in absolute device steps. Check the reference and every completed command. Matches expire after 30 seconds. Keep the tool removed.");
        feedback.setText("OA off    /    Operator verification required");
        feedback.setStyleSheet("background:#e3f1fa;color:#17344f;font-weight:bold;padding:7px;");
        feedback.setWordWrap(true);left->addWidget(&feedback);
        connect(&checkedMode,&QCheckBox::toggled,this,[this](bool on){
            countdown.stop();expiry.stop();matched=false;ready.setChecked(false);
            feedback.setText(on?"Tool removed and machine idle? Check the reference before sending.":"OA off    /    Operator verification required");
            refresh();
        });
        connect(&countdown,&QTimer::timeout,this,[this]{showMatch();});
        expiry.setSingleShot(true);expiry.setTimerType(Qt::PreciseTimer);
        connect(&expiry,&QTimer::timeout,this,[this]{expirePosition();});
        deadline.setSingleShot(true);deadline.setTimerType(Qt::PreciseTimer);
        connect(&deadline,&QTimer::timeout,this,[this]{if(querying)resetLink("Position check timed out. Inspect the machine.",true);});
        connect(&readHead,&QPushButton::clicked,this,[this]{checkPosition();});
        left->addWidget(&log);record("Offline preview   /   No commands sent");
        connect(&device,&QSerialPort::bytesWritten,this,[this](qint64 n){tx+=n;counters();});
        connect(&device,&QSerialPort::readyRead,this,[this]{auto data=device.readAll();rx+=data.size();counters();
            record("RX   "+QString::fromLatin1(data.left(32).toHex(' '))+(data.size()>32?" ...":""));verifyReply(data);});
        auto note=[&](QString text,QString style){
            auto *label=new QLabel(text);label->setTextFormat(Qt::PlainText);
            label->setWordWrap(true);label->setFixedWidth(485);label->setStyleSheet(style);
            body->addWidget(label);
        };
        note("HP-GL    /    "+p.driver.description()+"\n"+p.name+(p.model.isEmpty()?QString():"   /   "+p.model)+
             QString("   %1   %2 baud   8N1   Flow %3").arg(p.port).arg(p.baud).arg(flows().at(p.flow)),
             "background:#18364d;color:white;font-weight:bold;padding:10px");
        auto *row=new QHBoxLayout;body->addLayout(row);
        status.setWordWrap(true);status.setTextFormat(Qt::PlainText);
        status.setText(p.port.isEmpty()?"Offline preview. Save a port in Connection wizard first.":"Offline preview. Opening the port may toggle control lines.");
        row->addWidget(&status,1);row->addWidget(&link);
        body->addWidget(&inspected);
        connect(&inspected,&QCheckBox::toggled,this,[this]{refresh();});
        auto *reference=new QHBoxLayout;body->addLayout(reference);
        reference->addWidget(&position,1);reference->addWidget(&lift);
        position.setWordWrap(true);
        auto *modes=new QHBoxLayout;body->addLayout(modes);
        action.addItems({"Jog / feed","Lift tool","Down + up test","Speed / force","Trace boundary","Roll tracking","Boundary checkpoints"});
        modes->addWidget(&action,1);
        speed.setPrefix("VS  ");force.setPrefix("FS  ");
        for(auto *box:{&speed,&force}){
            box->setRange(0,100);box->setSpecialValueText(box==&speed?"VS off":"FS off");
            modes->addWidget(box);
        }
        if(p.speed){speed.setMinimum(1);speed.setValue(p.speed);}
        if(p.force){force.setMinimum(1);force.setValue(p.force);}
        connect(&action,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{
            ready.setChecked(false);jog.stage(jog.confirmed);beginChecks();refresh();
        });
        for(auto *box:{&speed,&force})connect(box,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{
            ready.setChecked(false);refresh();
        });
        if(!suggested.isNull()){
            auto *use=new QPushButton("Stage console target   /   "+xy({qRound(suggested.x()*p.driver.resolution),qRound(suggested.y()*p.driver.resolution)}));
            use->setAutoDefault(false);body->addWidget(use);
            connect(use,&QPushButton::clicked,this,[this,suggested]{
                if(jog.waiting||busy||action.currentIndex()!=Travel)return;
                jog.stage({qRound(suggested.x()*profile.driver.resolution),qRound(suggested.y()*profile.driver.resolution)});refresh();
            });
        }
        routeInfo.setTextFormat(Qt::PlainText);routeInfo.setWordWrap(true);
        routeInfo.setStyleSheet("background:#e7eef4;color:#173953;padding:14px;");
        body->addWidget(&routeInfo);
        body->addWidget(&pad);
        auto *grid=new QGridLayout(&pad);grid->setContentsMargins(0,0,0,0);
        for(int n:{1,5,10,50,100,250,500,1000,2500,5000})step.addItem(QString::number(n/10.)+" mm",n*p.driver.resolution/10);
        step.addItem(QString("1 step (%1 mm)").arg(1./p.driver.resolution,0,'f',3),1);
        step.setCurrentIndex(2);
        grid->addWidget(new QLabel("Step"),0,0);grid->addWidget(&step,0,1);
        auto button=[&](QString name,int r,int c,auto fn){
            auto *b=new QPushButton(name);b->setAutoDefault(false);grid->addWidget(b,r,c);
            connect(b,&QPushButton::clicked,this,fn);return b;
        };
        for(int i=0;i<3;++i)grid->setColumnStretch(i,1);
        auto shift=[&](QString name,int r,int c,QPoint axis,int key){
            auto nudge=[this,axis]{propose(jog.target+axis*step.currentData().toInt());};
            auto *b=button(name,r,c,nudge);
            b->setMinimumHeight(48);
            b->setStyleSheet("QPushButton{background:#17506b;color:white;font-size:16px;font-weight:bold;border:0;border-radius:4px;}"
                             "QPushButton:hover{background:#087870;}QPushButton:pressed{background:#102f46;}"
                             "QPushButton:disabled{background:#8797a3;}");
            shortcut(key,nudge);
        };
        shift("Feed  +Y",1,1,{0,1},Qt::Key_Up);shift("Rewind  −Y",3,1,{0,-1},Qt::Key_Down);
        shift("Left  −X",2,0,{-1,0},Qt::Key_Left);shift("Right  +X",2,2,{1,0},Qt::Key_Right);
        auto increment=[&](QString title,int r,int c,int index,int key){
            auto choose=[this,index]{
                if(!canStage())return;
                step.setCurrentIndex(index);
            };
            button(title,r,c,choose);shortcut(key,choose);
        };
        increment("Fine   0.1 mm",1,0,0,Qt::Key_1);
        increment("Normal   1 mm",1,2,2,Qt::Key_2);
        increment("Coarse   10 mm",3,0,4,Qt::Key_3);
        increment("Roll   100 mm",3,2,7,Qt::Key_4);
        auto origin=[this]{propose({});};
        auto clear=[this]{propose(jog.confirmed);};
        button("Origin  0, 0",2,1,origin);shortcut(Qt::Key_Home,origin);
        button("Clear target",0,2,clear);shortcut(Qt::Key_Backspace,clear);
        shortcut(Qt::Key_End,[this]{propose(zero);});
        shortcut(Qt::Key_0,[this]{if(canStage())step.setCurrentIndex(step.count()-1);});
        shortcut(Qt::Key_L,[this]{stageLift();});
        connect(&step,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{
            x.setSingleStep(step.currentData().toDouble()/profile.driver.resolution);
            y.setSingleStep(x.singleStep());
            ready.setChecked(false);refresh();
        });
        basis.addItems({"Sheet X/Y","Work X/Y","Move by"});
        basis.setToolTip("Enter sheet coordinates, offsets from work zero, or a displacement from the operator reference.");
        connect(&basis,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{
            ready.setChecked(false);refresh();
        });
        x.setDecimals(3);y.setDecimals(3);
        x.setKeyboardTracking(false);y.setKeyboardTracking(false);
        x.setMaximum(jog.limit.x()/double(profile.driver.resolution));y.setMaximum(jog.limit.y()/double(profile.driver.resolution));
        x.setPrefix("X   ");y.setPrefix("Y   ");
        for(auto *box:{&x,&y}){
            box->setSuffix(" mm");
            connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{
                propose(basePoint()+QPoint(qRound(x.value()*profile.driver.resolution),qRound(y.value()*profile.driver.resolution)));
            });
        }
        grid->addWidget(&basis,4,0);grid->addWidget(&x,4,1);grid->addWidget(&y,4,2);
        button("Set work zero",5,0,[this]{zero=jog.confirmed;propose(zero);});
        button("Go to zero",5,1,[this]{propose(zero);});
        button("Reset zero",5,2,[this]{zero={};propose(jog.confirmed);});
        code.setWordWrap(true);
        send.setStyleSheet("QPushButton{background:#087870;color:white;font-weight:bold;padding:9px}QPushButton:disabled{background:#637d8e}");
        code.setStyleSheet("background:#e3f3f1;color:#085c58;padding:9px;font-weight:bold");body->addWidget(&code);
        note("Sheet limits   "+xy(jog.limit)+"\nVerify feed direction and physical limits. Start at the lower-left origin. Use the physical stop to halt motion. F12 stops sending during transfer or locks this panel when idle.",
             "background:#fff0da;color:#783b12;padding:9px");
        body->addWidget(&ready);body->addWidget(&ack);
        auto *bar=new QHBoxLayout;body->addLayout(bar);
        auto *close=new QPushButton("Close");
        for(auto *b:{&link,&send,&ack,close})b->setAutoDefault(false);
        lockPanel.setAutoDefault(false);
        lockPanel.setStyleSheet("background:#972b38;color:white;padding:9px;font-weight:bold");
        lockPanel.setToolTip("Close the serial link and require inspection. Use the cutter stop for buffered motion.");
        auto *lockKey=new QShortcut(QKeySequence(Qt::Key_F12),this);lockKey->setAutoRepeat(false);
        connect(lockKey,&QShortcut::activated,&lockPanel,&QPushButton::click);
        connect(&lockPanel,&QPushButton::clicked,this,[this]{lockMotion();});
        bar->addWidget(&send,1);bar->addWidget(&lockPanel);bar->addWidget(close);
        connect(close,&QPushButton::clicked,this,&QDialog::reject);
        connect(&link,&QPushButton::clicked,this,[this]{toggle();});
        connect(&ready,&QCheckBox::toggled,this,[this]{refresh();});
        connect(&send,&QPushButton::clicked,this,[this]{moveOnce();});
        connect(&ack,&QPushButton::clicked,this,[this]{
            if(!permitted()){expirePosition();return;}
            if(!jog.waiting||busy)return;
            double mm=motionMm();
            verifiedMm+=mm;++verified;
            record("Operator verified   "+xy(jog.target)+QString("   /   %1 mm travel").arg(mm,0,'f',3));
            jog.acknowledge();
            if(checking()){
                ++leg;
                if(leg<stops.size())jog.stage(stops[leg]);
                status.setText(leg<stops.size()?"Next stop staged. Check clearance before sending.":"Check complete. Inspect vinyl tracking.");
            }else{
                action.setCurrentIndex(Travel);status.setText("Operator verified. Stage the next target.");
            }
            refresh();
        });
        connect(&device,&QSerialPort::errorOccurred,this,[this](QSerialPort::SerialPortError error){
            if(error!=QSerialPort::NoError&&(!busy||querying)&&device.isOpen())resetLink(device.errorString(),querying);
        });
        refresh();
    }
};
}
