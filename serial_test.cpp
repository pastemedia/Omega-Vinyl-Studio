// Linux-only integration test. All traffic is confined to a new pseudo-terminal.
#include "jog.h"
#include "registration_head.h"
#include "roll_check.h"
#include <QJSEngine>
#include "connection_wizard.h"
#include "communication.h"
#include <fcntl.h>
#include <future>
#include <poll.h>
#include <unistd.h>
#include <stdlib.h>
int main(int argc,char **argv){
    QApplication app(argc,argv);
    int master=posix_openpt(O_RDWR|O_NOCTTY|O_NONBLOCK);
    if(master<0||grantpt(master)||unlockpt(master))return 1;
    QSerialPort port;
    auto name=QString::fromLocal8Bit(ptsname(master));
    cutter::Profile profile;
    profile.adapter="1234:ABCD:missing";
    if(cutter::openPort(port,name,profile).isEmpty()||port.isOpen())return 39;
    profile.adapter.clear();
    if(!cutter::openPort(port,name,profile).isEmpty())return 2;
    // A pseudo-terminal may expose a serial write over several reads.
    auto receive=[&](int count){
        char travel[256];
        QByteArray result;
        QElapsedTimer deadline;deadline.start();
        while(result.size()<count&&deadline.elapsed()<1000){
            pollfd input{master,POLLIN,0};
            if(poll(&input,1,100)<=0)continue;
            int n=read(master,travel,sizeof travel);
            if(n>0)result.append(travel,n);
        }
        return result;
    };
    char probe;
    if(read(master,&probe,1)>0||port.baudRate()!=profile.baud)return 8;
    port.close();
    profile.port=name;
    if(!cutter::openPort(port,name,profile,true).isEmpty())return 45;
    {
        cutter::BufferWindow stale({16,800,true});
        stale.grant(512);
        QThread::msleep(260);
        if(!stale.needsQuery()||stale.take("PU;",0,3))return 91;
        QByteArray job="IN;PA;PU400,400;"+QByteArray("PD800,800;").repeated(300)+"PU;";
        QByteArray request=cutter::queryBytes(cutter::Inquiry::Buffer),received,pending;
        int requests=0,limit=0,reserve=8;
        bool invalid=false,cancelSecond=false,pauseFirst=false;
        QByteArray fixed;
        QTimer peer;
        QObject::connect(&peer,&QTimer::timeout,[&]{
            char data[1024];
            int total=0,n=0;
            while((n=read(master,data,sizeof data))>0){
                pending.append(data,n);total+=n;
            }
            if(!total||!pending.endsWith(request))return;
            pending.chop(request.size());
            if(pending.size()>limit||(!pending.isEmpty()&&!pending.endsWith(';')))invalid=true;
            received+=pending;pending.clear();
            ++requests;
            if(pauseFirst&&requests==1){
                auto *dialog=QApplication::activeModalWidget();
                auto *pause=dialog?dialog->findChild<QPushButton*>("pauseTransfer"):nullptr;
                if(!pause){invalid=true;return;}
                pause->click();
                QTimer::singleShot(40,pause,&QPushButton::click);
            }
            if(cancelSecond&&requests==2){
                if(auto *dialog=QApplication::activeModalWidget()){
                    QKeyEvent key(QEvent::KeyPress,Qt::Key_F12,Qt::NoModifier);
                    QApplication::sendEvent(dialog,&key);
                }
                return;
            }
            auto reply=fixed.isNull()?QByteArray(requests==1?"0\r":requests==2?"24\r":"128\r"):fixed;
            limit=qMax(0,reply.trimmed().toInt()-reserve);
            if(write(master,reply.constData(),reply.size())!=reply.size())invalid=true;
        });
        peer.start(1);
        cutter::TransferReport stats;
        qint64 sent=0;
        auto run=[&]{return cutter::transfer(port,job,1,nullptr,128,0,false,{},nullptr,false,&sent,true,&stats);};
        if(!run().isEmpty()||sent!=job.size()||stats.waits!=1||stats.queries!=requests||
           stats.largest!=120||stats.blocks!=requests-1||received+pending+receive(job.size()-received.size()-pending.size())!=job||invalid)return 81;
        received.clear();pending.clear();requests=0;limit=0;reserve=16;fixed="528\r";
        auto batched=cutter::transfer(port,job,1,nullptr,128,0,false,{},nullptr,false,&sent,true,&stats,{16,800,true});
        if(!batched.isEmpty()||stats.batched==0||requests>14||stats.replies!=requests||
           stats.lastFree!=528||sent!=job.size()||invalid||
           received+pending+receive(job.size()-received.size()-pending.size())!=job)return 88;
        received.clear();pending.clear();requests=0;limit=0;pauseFirst=true;
        auto paused=cutter::transfer(port,job.left(16),1,nullptr,128,0,false,{},nullptr,false,&sent,true,&stats,{16,800,true});
        if(!paused.isEmpty()||sent!=16||!received.isEmpty()||stats.queries!=2||invalid||
           pending+receive(16-pending.size())!=job.left(16))return 90;
        pauseFirst=false;reserve=8;
        if(cutter::transfer(port,job,1,nullptr,128,1,false,{},nullptr,false,&sent,true,&stats,{8,800,true}).isEmpty()||sent)return 89;
        received.clear();pending.clear();
        cancelSecond=true;requests=0;limit=0;fixed="24\r";
        if(!run().contains("cancelled")||sent!=16||received!=job.left(16)||stats.queries!=2||invalid)return 87;
        received.clear();cancelSecond=false;
        fixed="0\r";
        auto stalled=run();
        if(!stalled.contains("free space")||!stalled.contains("stalled")||stats.waits<2||sent)return 82;
        fixed="32\r64\r";
        if(run().isEmpty()||sent||stats.queries!=1)return 83;
        fixed=request;
        if(run().isEmpty()||sent)return 84;
        fixed="";
        if(!cutter::transfer(port,job,1,nullptr,128,0,false,{},nullptr,false,&sent,true,&stats,{8,500,false}).contains("No buffer reply")||sent||!received.isEmpty()||!pending.isEmpty())return 85;
        if(cutter::transfer(port,job,1,nullptr,128,0,true,{},nullptr,false,&sent,true).isEmpty()||sent)return 86;
    }
    profile.dmpl=true;
    if(!cutter::identify(port,profile).contains("unavailable")||read(master,&probe,1)>0)return 46;
    profile.dmpl=false;
    if(write(master,"OLD\r",4)!=4||!cutter::identify(port,profile).contains("before query")||read(master,&probe,1)>0)return 47;
    port.readAll();
    auto checkReply=[&](QByteArray reply,QString expected,cutter::Inquiry kind=cutter::Inquiry::Identity){
        auto fake=std::async(std::launch::async,[master,reply,kind]{
            pollfd input{master,POLLIN,0};
            char query[16];
            return poll(&input,1,1200)>0&&read(master,query,sizeof query)==3&&
                QByteArray(query,3)==cutter::queryBytes(kind)&&write(master,reply.constData(),reply.size())==reply.size();
        });
        auto response=cutter::identify(port,profile,kind);
        return fake.get()&&response.contains(expected);
    };
    if(!checkReply("CUTTER-63\r","CUTTER-63")||!checkReply("OI;\r","echoed")||
       !checkReply(QByteArray(130,'X'),"Unexpected"))return 48;
    auto status=cutter::Inquiry::Status;
    if(!checkReply("16\r\n","0x10",status)||!checkReply("256\r","Unexpected",status)||
       !checkReply("OS;\r","echoed",status)||!checkReply("1\r2\r","Unexpected",status))return 146;
    if(!cutter::identify(port,profile,cutter::Inquiry::Position).contains("unavailable")||read(master,&probe,1)>0)return 147;
    profile.dmpl=true;
    if(!cutter::identify(port,profile,status).contains("unavailable")||read(master,&probe,1)>0)return 148;
    profile.dmpl=false;
    port.close();
    {
        auto config=profile;config.driver={100,256,true,false,true};
        config.scaleX=1.02;config.scaleY=.98;config.name="Virtual HP-GL cutter";
        cutter::RegistrationHead head(config,{210,297},
            {{10,287},{200,287},{10,10},{200,10},{105,287},{105,10},{10,148.5},{200,148.5}},1,nullptr);
        head.show();
        auto spin=[](){QEventLoop loop;QTimer::singleShot(45,&loop,&QEventLoop::quit);loop.exec();};
        auto respond=[&](QByteArray bytes){
            if(write(master,bytes.constData(),bytes.size())!=bytes.size())return false;
            spin();return true;
        };
        auto acceptMove=[]{
            QTimer::singleShot(10,[]{
                if(auto *box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))box->button(QMessageBox::Yes)->click();
            });
        };
        head.permit.click();head.link.click();spin();
        if(!head.read.isEnabled()||head.go.isEnabled()||read(master,&probe,1)>0)return 120;
        head.read.click();spin();
        if(receive(3)!="OA;"||!respond("0,")||head.save.isEnabled()||!respond("0,0\r")||!head.go.isEnabled())return 121;
        head.left.click();spin();
        if(read(master,&probe,1)>0)return 122;
        for(int i=0;i<head.targets.size();++i){
            if(head.row()!=i||head.apply.isEnabled())return 123;
            acceptMove();head.go.click();spin();
            auto expected=config.driver.axes(head.units(head.targets[i]));
            QByteArray xy=QByteArray::number(expected.x())+","+QByteArray::number(expected.y());
            QByteArray move="PU;PA;PU"+xy+";PU;OA;";
            auto received=receive(move.size());
            if(received!=move||head.save.isEnabled()||!respond(xy+",0\r"))return 124;
            if(i==0){
                head.step.setCurrentIndex(0);
                acceptMove();head.right.click();spin();
                QByteArray jog="PU;PA;PU-28126,1030;PU;OA;";
                if(receive(jog.size())!=jog||!respond("-28126,1030,0\r"))return 125;
                xy="-28126,1030";
            }
            head.save.click();spin();
            if(receive(3)!="OA;"||!respond(xy+",0\r")||!head.located)return 126;
        }
        if(!head.apply.isEnabled()||qAbs(head.samples.first().x()-10.098)>.001)return 127;
        if(app.arguments().contains("--capture"))head.grab().save("/tmp/registration87.png");
        head.save.click();spin();
        if(receive(3)!="OA;"||!respond("-14553,20400,1\r")||head.device.isOpen()||
            head.apply.isEnabled()||head.permit.isChecked())return 128;
        head.permit.click();head.link.click();head.read.click();spin();
        if(receive(3)!="OA;"||!respond("0,0,0\r")||!head.go.isEnabled())return 129;
        acceptMove();head.go.click();spin();
        QByteArray lastMove="PU;PA;PU-14553,20400;PU;OA;";
        if(receive(lastMove.size())!=lastMove||!respond("0,0,0\r")||head.device.isOpen()||head.save.isEnabled())return 130;
    }
    {
        auto simulated=profile;simulated.name="Virtual cutter    /    Test session";
        simulated.driver={100,16,true,false,true};
        cutter::Terminal terminal(simulated,nullptr);
        terminal.show();app.processEvents();
        terminal.ports.clear();terminal.ports.addItem(name);terminal.ports.setCurrentIndex(0);
        terminal.link.click();
        if(!terminal.device.isOpen()||terminal.once.isEnabled()||read(master,&probe,1)>0)return 50;
        auto spin=[&](int ms){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();};
        terminal.permit.setChecked(true);terminal.once.click();spin(60);
        if(receive(3)!="OI;"||write(master,"VIRTUAL-66\r",11)!=11)return 62;
        spin(60);
        if(!terminal.identity.text().contains("VIRTUAL-66"))return 63;
        terminal.mode.setCurrentIndex(1);terminal.permit.setChecked(true);terminal.once.click();
        spin(50);
        if(receive(3)!="OS;"||!terminal.pending||terminal.once.isEnabled())return 51;
        if(write(master,"1",1)!=1)return 52;
        spin(40);
        if(!terminal.pending||write(master,"6\r\n",3)!=3)return 53;
        spin(40);
        if(terminal.pending||!terminal.status.text().contains("0x10"))return 54;
        if(terminal.lastStatus!=16||terminal.samples!=1||terminal.calibrate.isEnabled())return 111;
        terminal.once.click();spin(60);
        if(receive(3)!="OS;"||write(master,"5\r",2)!=2)return 112;
        spin(80);
        if(!terminal.changes.text().contains("-4 +2 +0")||terminal.samples!=2)return 113;
        if(!terminal.changes.text().contains("Last "+terminal.state.text().section("    /    ",-1)))return 114;
        if(app.arguments().contains("--capture"))terminal.grab().save("/tmp/control81.png");
        terminal.mode.setCurrentIndex(3);
        if(terminal.permit.isChecked()||terminal.watch.isEnabled())return 71;
        terminal.permit.setChecked(true);terminal.interval.setValue(500);terminal.watch.click();spin(60);
        if(receive(3)!="OA;"||write(master,"-2500,",6)!=6)return 72;
        spin(50);
        if(!terminal.pending||write(master,"12345,0\r",8)!=8)return 73;
        spin(100);
        if(!terminal.position.text().contains("123.450")||!terminal.position.text().contains("25.000")||!terminal.monitoring)return 74;
        if(app.arguments().contains("--capture"))terminal.grab().save("/tmp/position75.png");
        spin(550);
        if(receive(3)!="OA;"||write(master,"-2500,12345,1\r",14)!=14)return 75;
        spin(120);
        if(terminal.monitoring||terminal.permit.isChecked()||terminal.next.isActive()||!terminal.position.text().contains("DOWN"))return 76;
        terminal.mode.setCurrentIndex(2);
        if(terminal.permit.isChecked()||terminal.once.isEnabled())return 55;
        terminal.permit.setChecked(true);terminal.interval.setValue(500);terminal.watch.click();spin(80);
        if(receive(3)!=QByteArray("\x1b.B",3)||write(master,"1024\r",5)!=5)return 56;
        spin(150);
        if(!terminal.status.text().contains(QChar(':'))||!terminal.buffer.text().contains(QChar(':')))return 65;
        if(app.arguments().contains("--capture"))terminal.grab().save("/tmp/terminal66-live.png");
        spin(550);
        if(!terminal.buffer.text().contains("1024")||receive(3)!=QByteArray("\x1b.B",3))return 57;
        if(write(master,"BAD\r",4)!=4)return 58;
        spin(120);
        if(terminal.device.isOpen()||terminal.monitoring||terminal.pending||terminal.next.isActive())return 59;
        terminal.link.click();
        if(!terminal.device.isOpen()||terminal.permit.isChecked()||read(master,&probe,1)>0)return 60;
        terminal.permit.setChecked(true);terminal.once.click();spin(2300);
        if(terminal.device.isOpen()||!terminal.state.text().contains("timed out")||receive(3)!=QByteArray("\x1b.B",3))return 61;
        terminal.inspect.click();
        if(!terminal.review||terminal.result()!=QDialog::Rejected)return 64;
    }
    {
        profile.port=name;profile.allowTap=true;profile.speed=8;profile.force=15;
        profile.driver={100,16,true,false,true};
        cutter::JogPanel panel(profile,420,230,nullptr);
        if(!cutter::openPort(panel.device,name,profile,true).isEmpty())return 14;
        panel.show();panel.refresh();app.processEvents();
        panel.x.setValue(10);panel.y.setValue(20);
        if(panel.send.isEnabled())return 15;
        panel.ready.setChecked(true);
        if(!panel.send.isEnabled())return 16;
        panel.x.setValue(11);
        if(panel.ready.isChecked()||panel.send.isEnabled())return 38;
        panel.x.setValue(10);panel.ready.setChecked(true);
        QTimer::singleShot(50,&panel,[]{
            auto *prompt=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if(prompt)prompt->button(QMessageBox::No)->click();
        });
        panel.send.click();
        if(panel.jog.waiting||read(master,&probe,1)>0)return 17;
        QTimer::singleShot(50,&panel,[]{
            auto *prompt=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if(prompt)prompt->button(QMessageBox::Yes)->click();
        });
        panel.send.click();
        if(!panel.jog.waiting||panel.send.isEnabled()||panel.pad.isEnabled())return 18;
        QByteArray expectedMove="PU;PA;PU-2000,1000;PU;";
        int moved=expectedMove.size();
        if(receive(moved)!=expectedMove)return 19;
        panel.ack.click();
        if(panel.jog.confirmed!=QPoint(1000,2000)||panel.send.isEnabled())return 20;
        if(panel.tx!=moved||panel.ready.isChecked())return 31;
        if(write(master,"OK",2)!=2||!panel.device.waitForReadyRead(500)||panel.rx!=2)return 32;
        for(auto *b:panel.findChildren<QPushButton*>())if(b->text()=="Set work zero")b->click();
        if(panel.zero!=panel.jog.confirmed)return 33;
        panel.mark.click();
        panel.feed.setValue(15.5);panel.x.setValue(44);panel.ready.setChecked(true);
        panel.advance.click();
        if(panel.jog.target!=QPoint(1000,3550)||panel.ready.isChecked()||panel.send.isEnabled()||
           panel.command()!="PU;PA;PU-3550,1000;PU;"||read(master,&probe,1)>0)return 91;
        auto confirmMove=[&]{
            panel.ready.setChecked(true);
            QTimer::singleShot(25,&panel,[]{
                auto *prompt=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
                if(prompt)prompt->button(QMessageBox::Yes)->click();
            });
            panel.send.click();
        };
        confirmMove();
        if(receive(moved)!="PU;PA;PU-3550,1000;PU;"||!panel.jog.waiting||panel.advance.isEnabled()||
           panel.lift.isEnabled()||panel.recall.isEnabled()||!panel.phase.text().contains("VERIFY"))return 92;
        panel.roll(-1);panel.stageLift();
        if(panel.jog.target!=QPoint(1000,3550)||read(master,&probe,1)>0)return 93;
        panel.ack.click();panel.recall.click();
        if(panel.jog.target!=QPoint(1000,2000)||panel.send.isEnabled())return 94;
        panel.rewind.click();
        if(panel.command()!=expectedMove)return 95;
        confirmMove();
        if(receive(moved)!=expectedMove||!panel.jog.waiting)return 96;
        panel.ack.click();
        panel.feed.setValue(100);panel.rewind.click();
        if(!panel.command().isEmpty()||panel.send.isEnabled()||panel.rewind.isEnabled()||!panel.rewind.toolTip().contains("Outside"))return 97;
        for(int mode:{cutter::JogPanel::Lift,cutter::JogPanel::Settings,cutter::JogPanel::Tap}){
            panel.action.setCurrentIndex(mode);
            if(panel.send.isEnabled()||panel.map.isEnabled())return 34;
            panel.ready.setChecked(true);
            QTimer::singleShot(30,&panel,[]{
                auto *prompt=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
                if(prompt)prompt->button(QMessageBox::Yes)->click();
            });
            panel.send.click();
            QByteArray expected=mode==cutter::JogPanel::Lift?"PU;":mode==cutter::JogPanel::Settings?"VS8;FS15;":"PD;PU;";
            if(receive(expected.size())!=expected||!panel.jog.waiting)return 35;
            panel.ack.click();
            if(panel.ready.isChecked()||panel.jog.confirmed!=panel.zero)return 36;
        }
        panel.setBoundary(QRectF(15,170,25,30),230);
        panel.action.setCurrentIndex(cutter::JogPanel::Trace);
        panel.ready.setChecked(true);
        QTimer::singleShot(30,&panel,[]{
            auto *prompt=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if(prompt)prompt->button(QMessageBox::Yes)->click();
        });
        panel.send.click();
        QByteArray trace="PU;PA;PU-3000,1500;PU-3000,4000;PU-6000,4000;PU-6000,1500;PU-3000,1500;PU-2000,1000;PU;";
        if(receive(trace.size())!=trace)return 41;
        if(!panel.jog.waiting||panel.send.isEnabled()||!panel.log.toPlainText().contains("4f 4b"))return 42;
        panel.ack.click();
        if(panel.jog.confirmed!=QPoint(1000,2000)||panel.ready.isChecked())return 43;
        panel.action.setCurrentIndex(cutter::JogPanel::Tracking);
        panel.ready.setChecked(true);panel.feed.setValue(150);
        if(panel.send.isEnabled()||panel.ready.isChecked())return 77;
        panel.ready.setChecked(true);
        QTimer::singleShot(30,&panel,[]{
            auto *prompt=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if(prompt)prompt->button(QMessageBox::Yes)->click();
        });
        panel.send.click();
        QByteArray track="PU;PA;PU-17000,1000;PU-2000,1000;PU;";
        if(receive(track.size())!=track||!panel.jog.waiting||panel.feed.isEnabled())return 78;
        panel.link.click();
        if(!panel.recovery||panel.link.isEnabled())return 79;
        panel.inspected.click();
        if(!panel.link.isEnabled())return 80;
        if(panel.action.currentIndex()!=cutter::JogPanel::Travel||panel.link.text()!="Reconnect"||
           panel.send.isEnabled()||read(master,&probe,1)>0)return 44;
        if(panel.marked||panel.recall.isEnabled()||!panel.zero.isNull())return 37;
        if(panel.device.isOpen()||panel.ready.isChecked()||!panel.jog.confirmed.isNull())return 21;
    }
    {
        cutter::JogPanel panel(profile,420,230,nullptr);
        auto spin=[](int ms=55){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();};
        auto respond=[&](QByteArray data){
            if(write(master,data.constData(),data.size())!=data.size())return false;
            spin();return true;
        };
        auto connectChecked=[&]{
            if(!cutter::openPort(panel.device,name,profile,true).isEmpty())return false;
            panel.refresh();panel.checkedMode.click();
            if(!panel.readHead.isEnabled()||panel.ready.isEnabled()||read(master,&probe,1)>0)return false;
            panel.readHead.click();spin();
            return receive(3)=="OA;"&&panel.querying&&!panel.send.isEnabled();
        };
        panel.show();spin();
        if(!connectChecked()||!respond("0,0,")||!panel.querying||!respond("0\r")||!panel.matched)return 131;
        auto move=[&]{
            panel.ready.setChecked(true);
            QTimer::singleShot(25,&panel,[]{
                auto *prompt=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
                if(prompt)prompt->button(QMessageBox::Yes)->click();
            });
            panel.send.click();
        };
        panel.x.setValue(12);panel.y.setValue(25);
        panel.ready.setChecked(true);
        if(!panel.send.isEnabled())return 141;
        panel.expiry.start(1);spin();
        if(panel.matched||panel.countdown.isActive()||panel.ready.isChecked()||panel.send.isEnabled()||read(master,&probe,1)>0)return 142;
        panel.readHead.click();spin();
        if(receive(3)!="OA;"||!respond("0,0,0\r"))return 143;
        move();
        QByteArray travel="PU;PA;PU-2500,1200;PU;";
        if(receive(travel.size())!=travel||panel.ack.isEnabled()||!panel.jog.waiting||panel.checkedMode.isEnabled())return 132;
        panel.readHead.click();spin();
        if(receive(3)!="OA;"||!respond("-2500,1200,0\r\n")||!panel.ack.isEnabled()||!panel.jog.confirmed.isNull())return 133;
        panel.expiry.start(1);spin();
        if(!panel.jog.waiting||panel.ack.isEnabled()||!panel.jog.confirmed.isNull())return 144;
        panel.readHead.click();spin();
        if(receive(3)!="OA;"||!respond("-2500,1200,0\r"))return 145;
        panel.ack.click();
        panel.setBoundary(QRectF(12,50,300,155),230);
        panel.action.setCurrentIndex(cutter::JogPanel::Checkpoints);
        if(panel.stops.size()!=4||panel.send.isEnabled()||panel.matches!=4||
           !panel.countdown.isActive()||!panel.feedback.text().contains("s left"))return 146;
        for(QPoint pt:QVector<QPoint>{{31200,2500},{31200,18000},{1200,18000},{1200,2500}}){
            auto axes=QByteArray::number(-pt.y())+","+QByteArray::number(pt.x());
            auto expected="PU;PA;PU"+axes+";PU;";
            if(panel.jog.target!=pt||panel.command()!=expected||panel.ready.isChecked())return 147;
            move();
            if(receive(expected.size())!=expected||!panel.jog.waiting||panel.ack.isEnabled())return 148;
            panel.readHead.click();spin();
            if(receive(3)!="OA;"||!respond(axes+",0\r")||!panel.ack.isEnabled())return 149;
            panel.ack.click();spin();
            if(panel.jog.confirmed!=pt||panel.send.isEnabled()||read(master,&probe,1)>0)return 150;
            if(panel.leg==2&&app.arguments().contains("--capture"))panel.grab().save("/tmp/checkpoints95.png");
        }
        if(panel.leg!=4||panel.matches!=8||!panel.command().isEmpty()||!panel.feedback.text().contains("Peak"))return 151;
        panel.action.setCurrentIndex(cutter::JogPanel::Travel);
        panel.feed.setValue(20);panel.advance.click();
        if(panel.jog.confirmed!=QPoint(1200,2500)||panel.jog.target!=QPoint(1200,4500))return 134;
        if(app.arguments().contains("--capture"))panel.grab().save("/tmp/verified90.png");
        move();
        if(receive(travel.size())!="PU;PA;PU-4500,1200;PU;"||!panel.jog.waiting)return 135;
        panel.readHead.click();spin();
        if(receive(3)!="OA;"||!respond("-4499,1200,0\r")||panel.device.isOpen()||
            !panel.recovery||panel.ack.isEnabled()||panel.checkedMode.isChecked()||
            !panel.log.toPlainText().contains("Device delta 1, 0 steps"))return 136;
        if(!connectChecked()||!respond("0,0,0\r"))return 152;
        panel.action.setCurrentIndex(cutter::JogPanel::Checkpoints);
        move();
        if(receive(travel.size())!=travel||!panel.jog.waiting||panel.leg)return 153;
        panel.readHead.click();spin();
        if(receive(3)!="OA;"||!respond("-2500,1201,0\r")||panel.device.isOpen()||
           !panel.recovery||panel.leg||!panel.stops.isEmpty()||panel.countdown.isActive()||read(master,&probe,1)>0)return 154;
        if(!connectChecked()||!respond("0,0,1\r")||panel.device.isOpen()||!panel.status.text().contains("Tool down"))return 137;
        if(!connectChecked()||!respond("bad\r")||panel.device.isOpen()||panel.querying)return 138;
        if(!connectChecked())return 139;
        panel.deadline.start(1);spin();
        if(panel.device.isOpen()||!panel.recovery||!panel.status.text().contains("timed out"))return 140;
    }
    if(!cutter::openPort(port,name,profile).isEmpty())return 9;
    {
        // A tool-up check must not inherit the job's blade or setup commands.
        QJSEngine js;
        auto input=js.evaluate("({paths:[[[40,40],[80,201]]],bounds:[[40,40,80,201]],kinds:['Art'],hpgl:'IN;PA;VS8;FS15;PU40,40;PD80,201;PU;'})");
        cutting::Plan plan(input,100);
        auto p=profile;p.driver={30,16,true,false,true};p.speed=8;p.force=15;
        spool::Job roll{"Virtual roll",p.driver.encode(plan.output(1),50,100),p,50,100,1};
        cutting::RollCheck check(roll,plan,{});
        check.prepare(.01,10);
        const QByteArray expected="PU;PA;PU-152,0;PU0,0;PU;";
        if(check.motion!=expected||!cutter::transfer(port,check.motion,2,nullptr,16).isEmpty()||
           receive(expected.size())!=expected)return 81;
    }
    const QByteArray frame("IN;PA;PU;PU420,2400;PU1260,2400;PU1260,3200;PU420,3200;PU420,2400;PU0,0;PU;");
    if(!cutter::transfer(port,frame,2,nullptr).isEmpty())return 11;
    if(receive(frame.size())!=frame)return 13;
    QByteArray dmpl=cutter::dmpl2("IN;PA;PU40,80;PD120,160;PU;");
    QElapsedTimer timer;timer.start();
    if(!cutter::transfer(port,dmpl,1,nullptr,64,20,true).isEmpty()||timer.elapsed()<100)return 22;
    if(receive(dmpl.size())!=dmpl||!cutter::commandLog().first().contains(QString::fromLatin1(dmpl)))return 23;
    QByteArray paced("IN;PA;PU10,20;PD50,60;PU;");
    timer.restart();
    if(!cutter::transfer(port,paced,1,nullptr,64,25).isEmpty()||timer.elapsed()<95)return 24;
    if(receive(paced.size())!=paced)return 25;
    QByteArray withFeed=paced+"PU;PA;PU50,200;PU;";
    cutter::RunInfo planned;
    qint64 sent=0;
    if(!cutter::transfer(port,withFeed,2,nullptr,16,0,false,"Test job",&planned,true,&sent).isEmpty()
       ||sent!=withFeed.size()||receive(withFeed.size())!=withFeed)return 49;
    for(int i=0;i<31;++i)cutter::recordTransfer(name,"HP-GL",QByteArray(3000,'X'),3000,{});
    if(cutter::commandLog().size()!=30||cutter::commandLog().first().contains(QString(2049,'X')))return 26;
    cutter::commandLog().clear();
    QByteArray job("IN;PA;PU200,200;PD600,600;PU;");
    job=job.repeated(150);
    bool held=false;
    QByteArray echoed;
    qint64 received=0;
    auto monitor=QObject::connect(&port,&QSerialPort::bytesWritten,[&](qint64 size){
        received+=size;
        if(received!=64)return;
        auto *dlg=QApplication::activeModalWidget();
        auto *pause=dlg?dlg->findChild<QPushButton*>("pauseTransfer"):nullptr;
        if(!pause)return;
        pause->click();
        QTimer::singleShot(1150,pause,[&,pause]{
            echoed=receive(64);
            held=echoed==job.left(64);
            pause->click();
        });
    });
    auto error=cutter::transfer(port,job,1,nullptr,64);
    QObject::disconnect(monitor);
    if(!held)return 10;
    if(!error.isEmpty()){qWarning()<<error;return 3;}
    echoed+=receive(job.size()-echoed.size());
    if(echoed!=job)return 4;
    qInfo()<<"exact transfer"<<echoed.size();
    // Leave the peer unread until the output queue blocks.
    error=cutter::transfer(port,job.repeated(200),1,nullptr);
    if(!error.contains("stalled"))return 6;
    QTimer::singleShot(20,[]{
        for(auto *widget:QApplication::topLevelWidgets())
            if(widget->objectName()=="serialTransfer"){
                QKeyEvent key(QEvent::KeyPress,Qt::Key_F12,Qt::NoModifier);
                QApplication::sendEvent(widget,&key);
            }
    });
    error=cutter::transfer(port,job.repeated(200),2,nullptr);
    if(!error.contains("cancelled")){qWarning()<<error;return 7;}
    QTimer::singleShot(10,[master]{close(master);});
    error=cutter::transfer(port,job.repeated(200),2,nullptr);
    qInfo()<<"disconnect"<<error;
    if(error.isEmpty())return 5;
    return 0;
}
