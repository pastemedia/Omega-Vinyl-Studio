#pragma once
#include <algorithm>
#include "art_export.h"
#include "third_party/qrcodegen.hpp"

namespace codes {
enum Kind { Text,Website,Phone,Email,Wifi,Code128,Ean13 };
struct Settings {
    Kind kind=Text;
    QString data,password;
    QString security="WPA";
    bool hidden=false;
    double width=80,height=30;
    int ecc=1;
};
struct Symbol {
    QPainterPath path;
    QSizeF mm;
    double pitch=0;
    int left=0,right=0;
    QString error,caption;
    exporting::Page page()const{
        return {{{path,Qt::black,false}},mm};
    }
};
inline QString escapeWifi(QString input){
    QString out;
    for(auto ch:input){
        if(QStringLiteral("\\;,:\"").contains(ch))out+='\\';
        out+=ch;
    }
    return out;
}
inline QString payload(const Settings &s){
    auto text=s.data.trimmed();
    if(text.isEmpty())throw QString("Enter content to generate a symbol.");
    switch(s.kind){
    case Website:{
        if(!text.contains("://"))text.prepend("https://");
        QUrl url(text,QUrl::StrictMode);
        if(!url.isValid()||!url.userInfo().isEmpty()||url.host().isEmpty()||(url.scheme()!="http"&&url.scheme()!="https"))
            throw QString("Enter a valid HTTP or HTTPS address without embedded credentials.");
        return url.toString(QUrl::FullyEncoded);
    }
    case Phone:
        text.remove(QRegularExpression("[ ().-]"));
        if(!QRegularExpression("^\\+?[0-9]{3,20}$").match(text).hasMatch())throw QString("Enter a phone number with optional country prefix.");
        return "tel:"+text;
    case Email:
        if(!QRegularExpression("^[^\\s@?#]+@[^\\s@?#]+$").match(text).hasMatch())throw QString("Enter an email address.");
        return "mailto:"+QString::fromLatin1(QUrl::toPercentEncoding(text,"@.+-"));
    case Wifi:{
        QString result="WIFI:T:"+s.security+";S:"+escapeWifi(s.data)+";";
        if(s.security!="nopass"){
            if(s.password.isEmpty())throw QString("Enter the network password or choose Open.");
            result+="P:"+escapeWifi(s.password)+";";
        }
        if(s.hidden)result+="H:true;";
        return result+";";
    }
    default:return s.data;
    }
}

// Mark only boundaries between black and white cells. Walk clockwise
// around black modules with a right turn at diagonal contacts.
inline QPainterPath outline(const qrcodegen::QrCode &qr){
    int size=qr.getSize(),stride=size+1;
    QVector<quint8> edges(stride*stride);
    const int step[]={1,stride,-1,-stride};
    for(int y=0;y<size;++y)for(int x=0;x<size;++x)if(qr.getModule(x,y)){
        int v=y*stride+x;
        if(!qr.getModule(x,y-1))edges[v]|=1;
        if(!qr.getModule(x+1,y))edges[v+1]|=2;
        if(!qr.getModule(x,y+1))edges[v+stride+1]|=4;
        if(!qr.getModule(x-1,y))edges[v+stride]|=8;
    }
    QPainterPath out;
    auto point=[stride](int v){return QPointF(v%stride,v/stride);};
    for(int start=0;start<edges.size();++start)while(edges[start]){
        int d=0,v=start;
        while(!(edges[v]&(1<<d)))++d;
        out.moveTo(point(v));
        do{
            edges[v]&=~(1<<d);v+=step[d];
            if(v==start)break;
            int next=-1;
            for(int turn:{1,0,3})if(edges[v]&(1<<((d+turn)%4))){next=(d+turn)%4;break;}
            if(next<0)throw QString("Could not close the QR outline.");
            if(d!=next)out.lineTo(point(v));
            d=next;
        }while(true);
        out.closeSubpath();
    }
    return out;
}

inline QByteArray code128(const QString &data){
    // Code set B, alternating bar/space widths in modules (ISO/IEC 15417).
    static const char *const widths[]={
        "212222","222122","222221","121223","121322","131222","122213","122312","132212","221213",
        "221312","231212","112232","122132","122231","113222","123122","123221","223211","221132",
        "221231","213212","223112","312131","311222","321122","321221","312212","322112","322211",
        "212123","212321","232121","111323","131123","131321","112313","132113","132311","211313",
        "231113","231311","112133","112331","132131","113123","113321","133121","313121","211331",
        "231131","213113","213311","213131","311123","311321","331121","312113","312311","332111",
        "314111","221411","431111","111224","111422","121124","121421","141122","141221","112214",
        "112412","122114","122411","142112","142211","241211","221114","413111","241112","134111",
        "111242","121142","121241","114212","124112","124211","411212","421112","421211","212141",
        "214121","412121","111143","111341","131141","114113","114311","411113","411311","113141",
        "114131","311141","411131","211412","211214","211232","2331112"};
    if(data.isEmpty()||data.size()>128)throw QString("Enter 1 to 128 printable ASCII characters.");
    QByteArray bits;
    auto append=[&](int i){
        bool bar=true;
        for(auto p=widths[i];*p;++p){bits.append(*p-'0',bar?'1':'0');bar=!bar;}
    };
    int sum=104;append(104);
    for(int i=0;i<data.size();++i){
        int code=data.at(i).unicode()-32;
        if(code<0||code>94)throw QString("Code 128 B supports printable ASCII only.");
        append(code);sum+=(i+1)*code;
    }
    append(sum%103);append(106);return bits;
}
inline QByteArray ean(QString &digits){
    if(!QRegularExpression("^[0-9]{12,13}\\z").match(digits).hasMatch())
        throw QString("Enter 12 digits or 13 including the check digit.");
    int sum=0;
    for(int i=0;i<12;++i)sum+=digits.at(i).digitValue()*(i%2?3:1);
    int check=(10-sum%10)%10;
    if(digits.size()==12)digits+=QString::number(check);
    else if(digits.at(12).digitValue()!=check)throw QString("Invalid EAN-13 check digit. Expected %1.").arg(check);
    static const char *const left[]={"0001101","0011001","0010011","0111101","0100011","0110001","0101111","0111011","0110111","0001011"};
    static const char *const parity[]={"LLLLLL","LLGLGG","LLGGLG","LLGGGL","LGLLGG","LGGLLG","LGGGLL","LGLGLG","LGLGGL","LGGLGL"};
    QByteArray bits="101";
    auto pattern=parity[digits.at(0).digitValue()];
    for(int i=1;i<=12;++i){
        if(i==7)bits+="01010";
        QByteArray part=left[digits.at(i).digitValue()];
        if(i>6||pattern[i-1]=='G'){
            for(auto &ch:part)ch=ch=='0'?'1':'0';
            if(i<=6)std::reverse(part.begin(),part.end());
        }
        bits+=part;
    }
    return bits+"101";
}
inline Symbol generate(const Settings &s){
    Symbol result;
    try{
        if(!(s.width>=1&&s.width<=5000&&s.height>=1&&s.height<=5000))throw QString("Check the physical dimensions.");
        QString value=payload(s);
        if(s.kind<=Wifi){
            using namespace qrcodegen;
            auto bytes=value.toUtf8();
            if(bytes.size()>2953)throw QString("QR payload too long. Shorten the content.");
            std::vector<QrSegment> segments;
            if(bytes.size()!=value.size())segments.push_back(QrSegment::makeEci(26));
            segments.push_back(QrSegment::makeBytes(std::vector<std::uint8_t>(bytes.begin(),bytes.end())));
            auto qr=QrCode::encodeSegments(segments,QrCode::Ecc(s.ecc),1,40,-1,false);
            result.pitch=s.width/(qr.getSize()+8);
            result.left=result.right=4;
            result.mm={s.width,s.width};
            result.path=QTransform::fromScale(result.pitch,result.pitch).map(outline(qr).translated(4,4));
            result.caption=QString("QR version %1   /   %2 × %2 modules").arg(qr.getVersion()).arg(qr.getSize());
        }else{
            bool retail=s.kind==Ean13;
            QByteArray bits=retail?ean(value):code128(value);
            result.left=retail?11:10;result.right=retail?7:10;
            result.pitch=s.width/(bits.size()+result.left+result.right);
            result.mm={s.width,s.height};
            for(int i=0;i<bits.size();){
                if(bits.at(i)=='0'){++i;continue;}
                int start=i;
                while(i<bits.size()&&bits.at(i)=='1')++i;
                result.path.addRect((result.left+start)*result.pitch,0,(i-start)*result.pitch,s.height);
            }
            result.caption=retail?"EAN-13   /   "+value:QString("Code 128 B   /   %1 modules").arg(bits.size());
        }
    }catch(const QString &error){result.error=error;}
    catch(const qrcodegen::data_too_long &){result.error="Too much data. Shorten the content or lower QR correction.";}
    return result;
}
}
