#pragma once
#include "lettering.h"

namespace layoutjob {
using namespace material;
struct Table {
    QStringList fields;
    QVector<QStringList> rows;
    QString error;
};
inline Table parseCsv(QByteArray bytes){
    Table table;
    auto fail=[](QString message){Table t;t.error=message;return t;};
    if(bytes.startsWith("\xef\xbb\xbf"))bytes.remove(0,3);
    auto text=QString::fromUtf8(bytes);
    if(text.toUtf8()!=bytes||text.contains(QChar::Null))return fail("Choose a UTF-8 CSV file.");
    text.replace("\r\n","\n").replace('\r','\n');
    bool quoted=false,closed=false;
    QStringList row;
    QString value;
    for(int i=0;i<=text.size();++i){
        QChar c=i==text.size()?QChar('\n'):text.at(i);
        if(quoted){
            if(c!='"')value+=c;
            else if(i+1<text.size()&&text.at(i+1)=='"'){value+=c;++i;}
            else {quoted=false;closed=true;}
            continue;
        }
        if(c==','||c=='\n'){
            if(c=='\n'&&row.isEmpty()&&value.isEmpty()&&!closed)continue;
            row<<value;value.clear();closed=false;
            if(row.size()>64)return fail("Use at most 64 columns.");
            if(c==',')continue;
            if(table.fields.isEmpty()){
                for(auto field:row){
                    field=field.trimmed();
                    if(field.isEmpty()||field=="number"||field.contains('{')||field.contains('}')||field.contains('\n')||table.fields.contains(field))
                        return fail("Use unique nonempty headers without braces. 'number' is reserved.");
                    table.fields<<field;
                }
            }else{
                if(row.size()!=table.fields.size())return fail(QString("Check column count in record %1.").arg(table.rows.size()+1));
                table.rows<<row;
                if(table.rows.size()>500)return fail("Split the CSV into batches of 500 records.");
            }
            row.clear();
        }else if(closed)return fail("Unexpected text after a closing quote.");
        else if(c=='"'){
            if(!value.isEmpty())return fail("Unexpected quote in CSV field.");
            quoted=true;
        }else value+=c;
    }
    if(quoted)return fail("Unclosed CSV quote.");
    if(table.rows.isEmpty())return fail("Include column headers and at least one record.");
    return table;
}
struct Labels {
    QString pattern,family;
    int first=1,step=1,digits=3;
    double size=20;
    QColor ink;
};
inline QString labels(const Table &table,const Labels &spec,int count,QVector<Unit> &units){
    if(!table.error.isEmpty())return table.error;
    if(!table.rows.isEmpty())count=table.rows.size();
    QRegularExpression token("\\{([^{}]+)\\}");
    QString literal=spec.pattern;
    literal.remove(token);
    if(literal.contains('{')||literal.contains('}'))return "Check the braces around field names.";
    qint64 nodes=0;
    for(int i=0;i<count;++i){
        lettering::Style style;
        style.family=spec.family;style.size=spec.size;
        auto matches=token.globalMatch(spec.pattern);
        int pos=0;
        while(matches.hasNext()){
            auto m=matches.next();
            style.text+=spec.pattern.mid(pos,m.capturedStart()-pos);
            auto key=m.captured(1);
            int col=table.fields.indexOf(key);
            if(key=="number")style.text+=QString::number(spec.first+i*spec.step).rightJustified(spec.digits,'0');
            else if(col>=0)style.text+=table.rows.at(i).at(col);
            else return "Unknown field {"+key+"}.";
            if(style.text.size()>1024)return "Label text exceeds 1024 characters.";
            pos=m.capturedEnd();
        }
        style.text+=spec.pattern.mid(pos);
        auto rendered=lettering::render(style);
        if(!rendered.error.isEmpty())return QString("Label %1 — ").arg(i+1)+rendered.error;
        auto art=rendered.object.layers(spec.ink);
        nodes+=rendered.object.face.elementCount();
        if(nodes>500000)return "Reduce the number of labels or simplify the lettering.";
        units.append(Unit{art,bounds(art)});
    }
    return {};
}
enum Arrangement { Nest, Repeat, Grid, Ring };
struct Options {
    Settings media;
    int mode=Nest,columns=3,rows=2;
    double vertical=5,radius=85;
    bool radial=true;
};
inline Plan failure(QString message){Plan p;p.error=message;return p;}
inline Plan arrange(const QVector<Unit> &units,Options o){
    auto &s=o.media;
    double m=roundUp(s.margin);
    s.margin=m;s.gap=roundUp(s.gap);
    double w=std::floor(s.width*40)/40-2*m,h=std::floor(s.height*40)/40-2*m;
    if(units.isEmpty())return failure("Select artwork or choose a label source.");
    if(w<=0||h<=0||m<0||s.gap<0||o.vertical<0||o.columns<1||o.rows<1||o.radius<=0)
        return failure("Check the margins and spacing.");
    int n=units.size();
    if(n>500)return failure("Use up to 500 pieces per layout.");
    qint64 nodes=0,parts=0;
    double dx=0,dy=0;
    for(const auto &u:units){
        if(u.box.isEmpty())return failure("Every piece needs a width and height.");
        for(const auto &p:u.art)nodes+=p.path.elementCount();
        parts+=u.art.size();
        dx=qMax(dx,roundUp(u.box.width()));dy=qMax(dy,roundUp(u.box.height()));
    }
    if(nodes>500000||parts>20000)return failure("Split this layout into smaller batches.");
    s.copies=1;
    if(o.mode==Nest)return nest(units,s);
    Plan plan;
    int cols=o.columns,rows=o.rows;
    if(o.mode==Repeat){
        cols=int(qMin(500.,std::floor((w+s.gap+1e-7)/(dx+s.gap))));
        rows=500;
    }
    double pitch=dy+roundUp(o.vertical);
    if(o.mode!=Ring){
        rows=qMin(rows,int(qMin(500.,std::floor((h+roundUp(o.vertical)+1e-7)/pitch))));
        if(cols<1||rows<1||qMin(n,cols)*(dx+s.gap)-s.gap>w+1e-7)
            return failure("The row does not fit. Reduce columns, size or margins.");
    }
    int per=o.mode==Ring?n:cols*rows;
    for(int i=0;i<n;++i){
        if(i%per==0){
            Sheet page;page.label=QString("Page %1").arg(plan.sheets.size()+1);plan.sheets<<page;
        }
        Sheet &page=plan.sheets.last();
        auto &u=units[i];
        QPointF origin;
        double angle=0;
        if(o.mode==Ring){
            double a=360.*i/n;
            origin=QPointF(m+w/2,m+h/2)+QTransform().rotate(a).map(QPointF(0,-o.radius));
            if(o.radial)angle=a;
        }else{
            int k=i%per;
            origin=QPointF(m+(k%cols)*(dx+s.gap)+dx/2,m+(k/cols)*pitch+dy/2);
        }
        QTransform t;
        t.translate(origin.x(),origin.y());t.rotate(angle);
        if(s.mirror)t.scale(-1,1);
        t.translate(-u.box.center().x(),-u.box.center().y());
        auto box=t.mapRect(u.box);
        if(o.mode==Ring){
            if(!QRectF(m,m,w,h).adjusted(-1e-7,-1e-7,1e-7,1e-7).contains(box))
                return failure("The circle exceeds the media. Reduce radius or piece size.");
            for(const auto &other:page.boxes)if(other.adjusted(-s.gap,-s.gap,s.gap,s.gap).intersects(box))
                return failure("Circular footprints overlap. Increase radius or reduce count or spacing.");
        }
        page.boxes<<box;
        page.length=qMax(page.length,roundUp(box.bottom()+m));
        for(auto &p:u.art)page.art.append(Part{t.map(p.path),p.colour,p.stroke});
    }
    return plan;
}
}
