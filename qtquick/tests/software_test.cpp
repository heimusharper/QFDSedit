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
    return 0;
}
