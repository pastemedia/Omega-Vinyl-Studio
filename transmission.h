#pragma once
#include <QtCore>
namespace cutter {
enum class Inquiry { Identity, Status, Buffer, Position };
inline QByteArray queryBytes(Inquiry kind){
    switch(kind){
    case Inquiry::Identity:return "OI;";
    case Inquiry::Status:return "OS;";
    case Inquiry::Position:return "OA;";
    case Inquiry::Buffer:return QByteArray("\x1b.B",3);
    }
    return {};
}

// Only accept one terminated ASCII response to an outstanding query.
struct Reply {
    QByteArray text;
    QString error;
    bool complete=false;
    int number=-1;
    QPoint position;
    bool toolDown=false;
    void append(QByteArray bytes,Inquiry kind){
        if(!error.isEmpty())return;
        for(char c:bytes){
            if(c=='\r'||c=='\n'){
                if(text.isEmpty()||complete)continue;
                text=text.trimmed();
                if(text.isEmpty())continue;
                complete=true;
                if(text==queryBytes(kind)||text=="OI"||text=="OS"){
                    error="Query echoed. Check local echo and TX/RX wiring.";return;
                }
                if(kind==Inquiry::Position){
                    const auto parts=text.split(',');
                    bool validX=false,validY=false;
                    const int x=parts.value(0).toInt(&validX),y=parts.value(1).toInt(&validY);
                    const auto pen=parts.value(2).trimmed();
                    if(parts.size()!=3||!validX||!validY||(pen!="0"&&pen!="1")){
                        error="Expected OA coordinates and tool state. Verify HP-GL support and output format.";return;
                    }
                    position={x,y};toolDown=pen=="1";
                }else if(kind!=Inquiry::Identity){
                    bool ok=false;number=text.toInt(&ok);
                    if(!ok||number<0||(kind==Inquiry::Status&&number>255)){
                        error="Unexpected number. Check command support and serial settings.";return;
                    }
                }
            }else if(complete||c<32||c>126||text.size()>=128){
                error="Unexpected reply. Check baud, flow and command language.";return;
            }else text+=c;
        }
    }
};

struct TransferReport {
    int blocks=0, smallest=0, largest=0, queries=0, waits=0;
    qint64 activeMs=0;
    void addBlock(int size){
        smallest=blocks?qMin(smallest,size):size;
        largest=qMax(largest,size);
        ++blocks;
    }
    QString summary(QString mode,int block,int delay,qint64 sent,int total) const{
        return QString("%1 (%2 B limit, %3 ms delay)\n%4/%5 B sent in %6 s • %7 B/s • %8 writes (%9–%10 B)")
            .arg(mode).arg(block).arg(delay).arg(sent).arg(total).arg(activeMs/1000.,0,'f',2)
            .arg(sent*1000/qMax<qint64>(1,activeMs)).arg(blocks).arg(smallest).arg(largest)
            +(queries?QString("\n%1 buffer queries • %2 low-space waits").arg(queries).arg(waits):QString());
    }
};

// ESC . B must never interrupt an HP-GL command. Leave room in the
// advertised buffer for serial control traffic and discard unused credit.
inline int bufferBlock(const QByteArray &data,int start,int limit,int available){
    int n=qMin(limit,qMax(0,available-8));
    while(n&&data.at(start+n-1)!=';')--n;
    return n;
}
}
