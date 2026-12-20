#include "softwareview.h"
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QDebug>

#define CHECK(v) do { if (!(v)) { qCritical()<<__LINE__<<#v; return 1; } } while(false)

int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    SoftwareView view;
    view.setSize({340,340});
    QImage image(340,340,QImage::Format_ARGB32_Premultiplied);
    auto draw=[&]{
        image.fill(Qt::transparent);
        QPainter painter(&image);
        view.paint(&painter);
    };
    auto item=[](int start, float z){
        return QVariantMap{{"start",start},{"end",start+5},{"tint",QColor(200,40,30)},
                           {"pos",QVector3D(0,0,z)},{"scale",QVector3D(1,1,1)}};
    };
    auto at=[&](int x,int y){return view.pick(x,y).toMap().value("start",-1).toInt();};
    QVariantMap layers{{"OBST",QVariantList{item(20,65),item(10,-65)}}};
    view.setProperty("groups",layers);
    draw();
    CHECK(at(170,170)==20 && at(5,5)==-1 && image.pixelColor(170,170).alpha()==255);
    const auto normal=image.pixelColor(170,170);
    view.setProperty("cursor",21);
    draw();
    CHECK(image.pixelColor(170,170)!=normal);
    view.setProperty("checks",QVariantMap{{"20",2}});
    draw();
    CHECK(image.pixel(170,170)==QColor(255,140,76).darker(112).rgba());
    view.setProperty("yaw",180.);
    draw();
    CHECK(at(170,170)==10);
    view.setProperty("layerMask",16);
    draw();
    CHECK(at(170,170)==-1);
    layers["POINT"]=QVariantList{item(30,0)};
    layers["GRID"]=QVariantList{item(-2,0)};
    view.setProperty("groups",layers);
    view.setProperty("pitch",-90.);
    draw();
    CHECK(at(170,170)==30 && at(174,170)==-1);
    view.setProperty("zoom",2.);
    draw();
    CHECK(at(174,170)==30);
    view.setProperty("target",QVector3D(999,0,0));
    draw();
    CHECK(at(170,170)==-1);
    view.setProperty("target",QVector3D());
    view.setProperty("layerMask",2);
    view.setProperty("yaw",0.);
    draw();
    CHECK(at(170,40)==10 && at(170,300)==20);
    view.setProperty("groups",QVariantMap{});
    draw();
    CHECK(at(170,40)==-1);
    // A wall at the far end of a slab is above it, even though its
    // centre is farther from the camera than the slab's centre.
    view.setProperty("zoom",1.);
    view.setProperty("pitch",-30.);
    auto slab=item(40,0);
    slab["pos"]=QVector3D(0,-1,0);
    slab["scale"]=QVector3D(2,.02,2);
    slab["tint"]=QColor(80,80,80);
    auto wall=item(50,-55);
    wall["pos"]=QVector3D(0,10,-55);
    wall["scale"]=QVector3D(.2,.2,.2);
    wall["low"]=0;
    wall["high"]=20;
    auto below=item(60,55);
    below["pos"]=QVector3D(0,-12,55);
    below["scale"]=wall["scale"];
    auto render=[&]{
        view.setProperty("groups",QVariantMap{{"OBST",QVariantList{wall,slab,below}}});
        draw();
    };
    render();
    CHECK(at(170,134)==50 && at(170,208)==40);
    CHECK(image.pixelColor(170,208)==QColor(80,80,80));
    wall["tint"]=QColor(240,0,0,128);
    render();
    const auto mix=image.pixelColor(170,134);
    CHECK(mix.red()>120 && mix.green()==40 && mix.alpha()==255);
    CHECK(at(170,134)==50);
    view.setProperty("clipRange",QVariantList{0,3,0,1});
    draw();
    CHECK(at(170,134)!=50 && at(170,144)==50);
    view.setProperty("clipRange",QVariantList{20,30,0,1});
    draw();
    CHECK(at(170,144)==-1);
    return 0;
}
