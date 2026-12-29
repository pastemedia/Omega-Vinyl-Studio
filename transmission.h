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

struct BufferPolicy {
    int reserve=8,replyMs=1800;
    bool batch=false;
    bool valid()const{return reserve>=8&&reserve<=256&&replyMs>=500&&replyMs<=10000;}
};

struct TransferReport {
    BufferPolicy policy;
    int replies=0,freeMin=0,freeMax=0,lastFree=0,batched=0;
    qint64 lastMs=0,peakMs=0;
    void sample(int freeBytes,qint64 ms){
        freeMin=replies?qMin(freeMin,freeBytes):freeBytes;
        freeMax=qMax(freeMax,freeBytes);lastFree=freeBytes;
        lastMs=ms;peakMs=qMax(peakMs,ms);++replies;
    }
    QString bufferSummary()const{
        auto settings=QString("Reserve %1 B   /   Reply limit %2 ms   /   %3")
            .arg(policy.reserve).arg(policy.replyMs).arg(policy.batch?"Batch up to 4":"Single block");
        return settings+QString("\n%1/%2 replies   /   %3 low-space waits   /   %4 extra blocks").arg(replies).arg(queries).arg(waits).arg(batched)
            +(replies?QString("\nFree %1–%2 B   /   Peak reply %3 ms").arg(freeMin).arg(freeMax).arg(peakMs):QString());
    }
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
            +(queries?"\n"+bufferSummary():QString());
    }
};

// One allowance per valid ESC . B reply. Only complete HP-GL commands
// can cross the serial interface. Reuse is opt-in and never adds credit.
struct BufferWindow {
    BufferPolicy policy;
    int available=0,used=0,backoff=0;
    bool fresh=false;
    QElapsedTimer age;
    explicit BufferWindow(BufferPolicy p):policy(p){}
    void clear(){available=0;used=0;fresh=false;}
    void grant(int bytes){
        available=qMax(0,bytes-policy.reserve);used=0;fresh=true;age.start();
    }
    bool needsQuery()const{
        if(!fresh&&(used==0||used>=4||available==0))return true;
        return policy.batch&&age.elapsed()>=250;
    }
    int take(const QByteArray &data,int start,int limit){
        if(needsQuery())return 0;
        int n=qMin(limit,qMin(available,data.size()-start));
        while(n>0&&data.at(start+n-1)!=';')--n;
        fresh=false;
        if(!n)return 0;
        available-=n;++used;backoff=0;
        if(!policy.batch)available=0;
        return n;
    }
    int waitMs(){
        backoff=backoff?qMin(640,backoff*2):80;
        return backoff;
    }
};
}
