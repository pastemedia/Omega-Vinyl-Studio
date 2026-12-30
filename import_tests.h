#pragma once
#include "page_import.h"
#include "vector_import.h"

inline int checkImports(const QString &folder,QJSEngine &js){
    using namespace artwork;
    auto close=[](double a,double b){return qAbs(a-b)<0.01;};
    auto command=js.evaluate("prepare([[[10,10],[60,10],[60,35],[10,35],[10,10]]],200,200,1,0,false,false,40).hpgl");
    auto job=plot(command.toString().toLatin1());
    auto box=job.normalize();
    if(!job.error.isEmpty()||job.paths.size()!=1||!close(box.width(),50)||!close(box.height(),25)||
       job.paths[0].currentPosition()!=QPointF(10,10))return 22;
    auto relative=plot("IN;SP1;PU400,400;PR;PD400,0,0,800;PU;PA0,0;CI200;SP0;");
    relative.normalize();
    if(!relative.error.isEmpty()||relative.paths.size()!=2||
       relative.paths[0].currentPosition()!=QPointF(35,10)||!close(relative.paths[1].boundingRect().width(),10))return 23;
    if(plot("PA1,2;PD4;").error.isEmpty()||plot("SC1,2,3,4;").error.isEmpty())return 24;
    auto arc=plot("INPU400,0PDAA0,0,90;PU;");
    arc.normalize();
    if(!arc.error.isEmpty()||arc.paths.size()!=1||!close(arc.paths[0].currentPosition().x(),10)||
       !close(arc.paths[0].currentPosition().y(),10))return 25;
    const QByteArray header="0\nSECTION\n2\nENTITIES\n";
    const QByteArray end="0\nENDSEC\n0\nEOF\n";
    auto cad=dxf("0\nSECTION\n2\nHEADER\n9\n$INSUNITS\n70\n1\n0\nENDSEC\n"+header+
        "0\nLINE\n10\n0\n20\n0\n11\n2\n21\n1\n0\nCIRCLE\n10\n1\n20\n0.5\n40\n0.2\n0\nTEXT\n1\nLettering\n"+end);
    auto bounds=cad.normalize();
    if(cad.unitless||!cad.error.isEmpty()||cad.paths.size()!=2||!close(bounds.width(),50.8)||
        !close(bounds.height(),25.4)||!cad.skipped.contains("TEXT"))return 26;
    auto poly=dxf(header+"0\nLWPOLYLINE\n90\n3\n70\n1\n10\n0\n20\n0\n42\n1\n10\n10\n20\n0\n10\n10\n20\n5\n"+end);
    auto size=poly.normalize();
    if(!poly.unitless||!poly.error.isEmpty()||!close(size.height(),10)||!close(size.width(),10))return 27;
    if(dxf(header+"0\nLINE\n10\n2\n"+end).error.isEmpty())return 28;
    auto old=dxf(header+"0\nPOLYLINE\n70\n0\n0\nVERTEX\n10\n0\n20\n0\n0\nVERTEX\n10\n1\n20\n1\n0\nSEQEND\n"+end);
    if(!old.error.isEmpty()||old.paths.size()!=1)return 29;
    if(dxf(header+"0\nLWPOLYLINE\n90\n2\n70\n0\n10\n0\n20\n0\n42\n1e6\n10\n10\n20\n0\n"+end).error.isEmpty())return 34;
    if(dxf(header+"0\nPOLYLINE\n70\n0\n0\nVERTEX\n10\n0\n20\n0\n42\n-1e6\n0\nVERTEX\n10\n10\n20\n0\n0\nSEQEND\n"+end).error.isEmpty())return 35;
    const QString program=renderer();
    if(program.isEmpty()){qInfo()<<"Ghostscript unavailable. Page integration skipped.";return 0;}
    QString pdf=folder+"/two pages.pdf";
    {
        QPdfWriter writer(pdf);
        writer.setResolution(72);
        writer.setPageSize(QPageSize(QSizeF(72,144),QPageSize::Point));
        writer.setPageMargins(QMarginsF(0,0,0,0));
        QPainter paint(&writer);
        paint.fillRect(0,0,72,144,Qt::red);
        writer.newPage();
        paint.fillRect(0,0,72,144,Qt::blue);
    }
    auto page=render(program,pdf,false,2,nullptr);
    if(!page.error.isEmpty()||!close(page.width,25.4)||page.image.pixelColor(50,50).blue()<200||
       page.image.pixelColor(50,50).red()>50)return 30;
    if(render(program,pdf,false,3,nullptr).error.isEmpty())return 31;
    QFile eps(folder+"/crop.eps");
    if(!eps.open(QIODevice::WriteOnly))return 32;
    eps.write("%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 0 0 144 72\n%%EndComments\n0 0 144 72 rectfill\nshowpage\n%%EOF\n");
    eps.close();
    auto crop=render(program,eps.fileName(),true,1,nullptr);
    if(!crop.error.isEmpty()||!close(crop.width,50.8)||crop.image.height()!=144||
       crop.image.pixelColor(50,50).red()>20)return 33;
    return 0;
}
