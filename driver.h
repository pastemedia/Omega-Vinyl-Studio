#pragma once
#include <QtCore>

// The artwork engine works at 40 units/mm. Convert only at the device boundary.
namespace cutter {
struct Driver {
    int resolution=40,block=256;
    bool swapAxes=false,reverseX=false,reverseY=false;
    // Usable sheet X measured from the operator origin, before axis mapping.
    // Zero keeps existing profiles unrestricted by an additional machine limit.
    double maxWidth=0;
    double usableWidth(double sheetWidth) const{
        return maxWidth>0?qMin(sheetWidth,maxWidth):sheetWidth;
    }
    bool valid() const{
        return maxWidth>=0&&maxWidth<=50000&&resolution>=10&&resolution<=1000&&resolution%10==0&&block>=16&&block<=1024;
    }
    QString description() const{
        return QString("%1 units/mm   /   X → %2%3   Y → %4%5").arg(resolution)
            .arg(reverseX?"-":"+",swapAxes?"Y":"X",reverseY?"-":"+",swapAxes?"X":"Y")
            +(maxWidth>0?QString("   /   X limit %1 mm").arg(maxWidth):QString());
    }
    QPoint axes(QPoint p) const{
        if(reverseX)p.rx()=-p.x();
        if(reverseY)p.ry()=-p.y();
        return swapAxes?QPoint(p.y(),p.x()):p;
    }
    QPointF sheet(int x,int y) const{
        double a=swapAxes?y:x,b=swapAxes?x:y;
        return {(reverseX?-a:a)/resolution,(reverseY?-b:b)/resolution};
    }
    // Only convert internally generated absolute PU/PD commands. Never rescale stored jobs.
    QByteArray encode(const QByteArray &src,double width,double height) const{
        if(!valid()||!(width>0&&height>0&&width<=1000000&&height<=1000000))return {};
        // The native grid needs the same bounds and stroke checks as a remapped grid.
        if(!src.startsWith("IN;PA;")||!src.endsWith("PU;"))return {};
        const bool native=resolution==40&&!swapAxes&&!reverseX&&!reverseY;
        width=usableWidth(width);
        QByteArray out;
        if(!native){out.reserve(src.size());out="IN;PA;";}
        QPoint start;
        bool positioned=false,cutting=false,moved=false,hasPoint=false;
        bool speed=false,force=false,header=true;
        for(int i=6;i<src.size();){
            int end=src.indexOf(';',i);
            if(end<0||end-i>24)return {};
            QByteArray op=src.mid(i,end-i);i=end+1;
            if(header&&(op.startsWith("VS")||op.startsWith("FS"))){
                bool ok=false;
                int value=op.mid(2).toInt(&ok);
                if(!ok||value<1||value>100||op.mid(2)!=QByteArray::number(value))return {};
                if(op.startsWith("VS")){
                    if(speed||force)return {};
                    speed=true;
                }else{
                    if(force)return {};
                    force=true;
                }
                if(!native)out+=op+';';
                continue;
            }
            header=false;
            if(op=="PU"){
                if(cutting&&!moved)return {};
                positioned=cutting=moved=false;
            }else if(op.startsWith("PU")||op.startsWith("PD")){
                int comma=op.indexOf(',');
                bool a=false,b=false;
                int x=op.mid(2,comma-2).toInt(&a),y=op.mid(comma+1).toInt(&b);
                if(comma<3||!a||!b||x<0||y<0||x>width*40+1e-6||y>height*40+1e-6)return {};
                if(op.mid(2)!=QByteArray::number(x)+","+QByteArray::number(y))return {};
                auto convert=[&](int n){return int((qint64(n)*resolution+20)/40);};
                QPoint pt=axes({convert(x),convert(y)});
                if(convert(x)>width*resolution+1e-6||convert(y)>height*resolution+1e-6)return {};
                hasPoint=true;
                if(op.startsWith("PU")){
                    if(cutting)return {};
                    start=pt;positioned=true;
                }else{
                    if(!positioned)return {};
                    cutting=true;moved|=pt!=start;
                }
                if(native)continue;
                op=op.left(2)+QByteArray::number(pt.x())+","+QByteArray::number(pt.y());
            }else return {};
            if(!native){out+=op;out+=';';}
        }
        if(cutting||!hasPoint)return {};
        return native?src:out;
    }
};
}
