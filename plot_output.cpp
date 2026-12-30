#include "plot_output.h"
#include "transfer_panel.h"
#include <functional>
#include <QtNetwork/QTcpSocket>
#include <QtNetwork/QNetworkProxy>
#include <QtConcurrent/QtConcurrentRun>
#include <QtPrintSupport/QPrinterInfo>
#ifdef Q_OS_WIN
#include <windows.h>
#include <winspool.h>
#endif

namespace plotout {
#ifdef Q_OS_WIN
// The spooler API can block. All handle use stays on the worker thread.
static QString spool(const QString &name,const QByteArray &data,State &state){
    auto failure=[](DWORD code){
        return QString("Windows spooler error %1. Check the queue, permissions and RAW support.").arg(code);
    };
    struct Handle {
        HANDLE h=nullptr;
        ~Handle(){if(h)ClosePrinter(h);}
    } printer;
    auto queue=name.toStdWString();
    if(!OpenPrinterW(queue.data(),&printer.h,nullptr))return failure(GetLastError());
    DWORD size=0;
    GetPrinterW(printer.h,2,nullptr,0,&size);
    if(!size||size>16777216)return failure(GetLastError());
    QByteArray buf(int(size),0);
    auto *raw=reinterpret_cast<BYTE*>(buf.data());
    if(!GetPrinterW(printer.h,2,raw,size,&size))return failure(GetLastError());
    auto *info=reinterpret_cast<PRINTER_INFO_2W*>(raw);
    const auto port=QString::fromWCharArray(info->pPortName).toUpper();
    if(port.isEmpty()||port.contains("FILE:")||port.contains("PORTPROMPT:")||port=="NUL:")
        return "Choose a plotter queue with a hardware port.";
    if(info->Status&(PRINTER_STATUS_OFFLINE|PRINTER_STATUS_ERROR|PRINTER_STATUS_PAUSED|PRINTER_STATUS_NOT_AVAILABLE))
        return "Printer queue paused, offline or in error. Check Windows Devices and Printers.";
    if(data.isEmpty()||state.stop)return {};
    wchar_t title[]=L"Omega Vinyl Studio",type[]=L"RAW";
    DOC_INFO_1W doc{title,nullptr,type};
    if(!StartDocPrinterW(printer.h,1,reinterpret_cast<BYTE*>(&doc)))return failure(GetLastError());
    auto abortJob=[&](QString reason){
        if(!AbortPrinter(printer.h))reason+=" Check Windows for a pending job.";
        return reason;
    };
    if(!StartPagePrinter(printer.h))return abortJob(failure(GetLastError()));
    while(state.bytes<data.size()){
        if(state.stop)return abortJob("Cancelled.");
        int start=state.bytes,n=qMin(16384,data.size()-start);
        DWORD written=0;
        if(!WritePrinter(printer.h,const_cast<char*>(data.constData()+start),DWORD(n),&written))
            return abortJob(failure(GetLastError()));
        state.bytes+=int(written);
        if(written!=DWORD(n))return abortJob("Incomplete RAW write.");
    }
    if(!EndPagePrinter(printer.h))return abortJob(failure(GetLastError()));
    if(state.stop)return abortJob("Cancelled.");
    if(!EndDocPrinter(printer.h))return failure(GetLastError());
    return {};
}
#endif

// An empty payload is a connection check. Never retry or switch transports.
QString transfer(Destination to,const QByteArray &data,int seconds,State &state){
    if(!to.valid()||seconds<1||seconds>120)return "Invalid output destination or timeout.";
    if(state.stop)return "Cancelled.";
    if(to.kind==Printer){
#ifdef Q_OS_WIN
        return spool(to.name,data,state);
#else
        return "RAW queues require Windows.";
#endif
    }
    QTcpSocket socket;
    socket.setProxy(QNetworkProxy::NoProxy);
    socket.connectToHost(QHostAddress(to.name),quint16(to.port));
    if(!socket.waitForConnected(seconds*1000))return "TCP connection failed. "+socket.errorString();
    while(state.bytes<data.size()){
        if(state.stop){socket.abort();return "Cancelled.";}
        int start=state.bytes,n=qMin(16384,data.size()-start);
        if(socket.write(data.constData()+start,n)!=n){socket.abort();return "Incomplete TCP write.";}
        QElapsedTimer stall;stall.start();
        while(socket.bytesToWrite()){
            if(state.stop){socket.abort();return "Cancelled.";}
            auto pending=socket.bytesToWrite();
            bool progress=socket.waitForBytesWritten(100);
            if(socket.state()!=QAbstractSocket::ConnectedState||(!progress&&socket.error()!=QAbstractSocket::SocketTimeoutError)){
                auto why=socket.errorString();socket.abort();return "TCP connection lost. "+why;
            }
            if(socket.bytesToWrite()<pending)stall.restart();
            if(stall.elapsed()>=seconds*1000){socket.abort();return "TCP output stalled.";}
        }
        state.bytes+=n;
    }
    socket.disconnectFromHost();
    return {};
}

Result run(QWidget *owner,Destination to,QByteArray data,int seconds,std::function<QWidget*(QWidget*)> monitor){
    State state;
    struct Progress:QDialog {
        std::function<void()> requestStop;
        using QDialog::QDialog;
        void reject() override{requestStop();}
    } progress(owner);
    progress.setWindowTitle(data.isEmpty()?"Checking output":"Plotter output");
    progress.setWindowModality(Qt::ApplicationModal);
    auto *layout=new QVBoxLayout(&progress);
    QLabel message(to.label()+"\nUse the machine stop for buffered motion.");
    message.setTextFormat(Qt::PlainText);layout->addWidget(&message);
    QProgressBar bar;bar.setRange(0,data.size());layout->addWidget(&bar);
    QLabel eta;
    if(!data.isEmpty()){
        layout->addWidget(&eta);eta.setText("Host transfer ETA    /    Sampling");
        eta.setStyleSheet("background:#e6eef5;color:#183850;padding:8px;font-weight:bold;");
    }
    QElapsedTimer elapsed;elapsed.start();
    QPushButton stop("Stop sending   F12");
    stop.setStyleSheet("background:#ae2938;color:white;padding:10px;font-weight:bold;");
    stop.setAutoDefault(false);stop.setShortcut(QKeySequence(Qt::Key_F12));layout->addWidget(&stop);
    if(monitor)layout->addWidget(monitor(&progress));
    QFutureWatcher<QString> task;
    QEventLoop loop;QTimer tick;
    progress.requestStop=[&]{
        state.stop=true;
        message.setText("Stop requested. Waiting for the current system call.\nInspect the cutter and any queued commands.");
        stop.setEnabled(false);eta.clear();
    };
    QObject::connect(&stop,&QPushButton::clicked,&loop,progress.requestStop);
    QObject::connect(&tick,&QTimer::timeout,&loop,[&]{
        if(data.isEmpty()||state.stop)return;
        auto sent=state.bytes.load();
        bar.setValue(sent);
        eta.setText("Host transfer ETA    /    "+cutter::transferEta(data.size(),sent,elapsed.elapsed(),false));
    });
    QObject::connect(&task,&QFutureWatcher<QString>::finished,&loop,&QEventLoop::quit);
    progress.show();tick.start(100);
    task.setFuture(QtConcurrent::run([&]{return transfer(to,data,seconds,state);}));
    loop.exec();
    task.waitForFinished();
    QString error=task.result();
    if(state.stop&&error.isEmpty())error="Stop requested. Data may already have been accepted.";
    return {error,state.stop.load(),state.bytes.load()};
}

Destination Selector::destination() const{
    if(mode.currentIndex()==Tcp)return {Tcp,address.text().trimmed(),port.value()};
    if(mode.currentIndex()==Printer)return {Printer,printers.currentText()};
    return {};
}
void Selector::changed(){
    checked=false;verified.setChecked(false);
    auto to=destination();
    bool tcp=to.kind==Tcp,serial=to.kind==Serial;
    address.setVisible(tcp);port.setVisible(tcp);printers.setVisible(to.kind==Printer);
    verified.setEnabled(false);verified.setVisible(!serial);
    test.setEnabled(to.valid());use.setEnabled(serial);save.setEnabled(false);
    status.setText(serial?"Select the serial port and pacing settings in job setup.":
        !to.valid()?(tcp?"Enter one IPv4 address and the plotter's RAW port.":"Choose an installed plotter queue."):
        "Check access before selecting this destination. No plot data is sent by the check.");
    notice.setText(serial?"Use Connection wizard to bind a USB adapter. Saved adapter checks apply to serial output.":
        "This run uses a separate destination. Serial adapter checks and pacing are inactive. Verify the cutter language and identity. Buffered jobs may run later.");
}
bool Selector::eventFilter(QObject *watched,QEvent *event){
    if(watched==&port&&event->type()==QEvent::FocusIn)
        QTimer::singleShot(0,&port,&QSpinBox::selectAll);
    return QDialog::eventFilter(watched,event);
}
Selector::Selector(QWidget *owner,QString key,QString language,Destination initial,bool arc):QDialog(owner){
    setWindowTitle("Plotter connections");resize(570,370);
    auto *layout=new QVBoxLayout(this);
    auto *title=new QLabel("OUTPUT DESTINATION    /    "+language);
    title->setStyleSheet("background:#183850;color:white;font-weight:bold;padding:12px;");
    layout->addWidget(title);
    mode.addItems({"Serial / USB adapter","Direct TCP / RAW","Windows printer / RAW"});
#ifndef Q_OS_WIN
    mode.removeItem(Printer);
#endif
    layout->addWidget(&mode);
    auto *row=new QHBoxLayout;layout->addLayout(row);
    address.setPlaceholderText("Plotter IPv4 address");address.setMaxLength(15);
    port.setRange(arc?0:1,65535);
    if(arc)port.setSpecialValueText("Enter TCP port");
    port.setPrefix("Port   ");
    port.installEventFilter(this);
    row->addWidget(&address,1);row->addWidget(&port);row->addWidget(&printers,1);
    for(auto *label:{&notice,&status}){
        label->setTextFormat(Qt::PlainText);label->setWordWrap(true);label->setMinimumHeight(62);
        layout->addWidget(label);
    }
    notice.setStyleSheet("background:#fff0dc;color:#834414;padding:9px;");
    status.setStyleSheet("background:#e4f2f2;color:#104f54;padding:9px;");
    verified.setText("I verified the destination and "+language+" support on the cutter");
    layout->addWidget(&verified);
    auto *bar=new QHBoxLayout;layout->addLayout(bar);
    auto *cancel=new QPushButton("Cancel");
    for(auto *b:{&test,&save,cancel,&use}){b->setAutoDefault(false);bar->addWidget(b);}
    use.setStyleSheet("QPushButton{background:#087870;color:white;padding:9px;font-weight:bold;}QPushButton:disabled{background:#758999;}");
    QSettings prefs("Omega Vinyl Studio","Plotter connections");
    address.setText(prefs.value(key+"/address",arc?"192.168.1.20":"").toString());
    port.setValue(prefs.value(key+"/port",arc?0:9100).toInt());
    if(initial.kind==Tcp){address.setText(initial.name);port.setValue(initial.port);}
    auto queue=initial.kind==Printer?initial.name:prefs.value(key+"/printer").toString();
    connect(&mode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this,queue]{
        if(mode.currentIndex()==Printer){
            printers.clear();printers.addItems(QPrinterInfo::availablePrinterNames());
            printers.setCurrentIndex(printers.findText(queue));
        }
        changed();
    });
    connect(&printers,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{changed();});
    connect(&address,&QLineEdit::textChanged,this,[this]{changed();});
    connect(&port,QOverload<int>::of(&QSpinBox::valueChanged),this,[this]{changed();});
    connect(&test,&QPushButton::clicked,this,[this]{
        changed();auto to=destination();
        auto result=run(this,to,{},4);
        if(!result.error.isEmpty()){status.setText(result.error);return;}
        checked=true;verified.setEnabled(true);
        status.setText(to.label()+"\nAccess confirmed. Cutter identity and physical readiness remain unverified.");
    });
    connect(&verified,&QCheckBox::toggled,this,[this](bool on){
        use.setEnabled(checked&&on);save.setEnabled(checked&&on);
    });
    connect(&save,&QPushButton::clicked,this,[this,key]{
        QSettings store("Omega Vinyl Studio","Plotter connections");auto to=destination();
        if(!checked||!verified.isChecked())return;
        if(to.kind==Tcp){store.setValue(key+"/address",to.name);store.setValue(key+"/port",to.port);}
        else store.setValue(key+"/printer",to.name);
        store.sync();
        status.setText(store.status()!=QSettings::NoError?"Cannot save settings.":
            "Saved for this profile. Future runs still start in serial mode.");
    });
    connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
    connect(&use,&QPushButton::clicked,this,[this]{if(use.isEnabled())accept();});
    mode.setCurrentIndex(initial.kind);changed();
}
}
