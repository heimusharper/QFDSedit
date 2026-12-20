#include "softwareview.h"
#include "raster.h"
#include <QPainter>
#include <QtMath>
#include <algorithm>

namespace {
enum Layer { Mesh, Obstacle, Vent, Hole, Device, Point, Grid };
const QStringList names{"MESH","OBST","VENT","HOLE","DEVC","POINT","GRID"};
}

SoftwareView::SoftwareView(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    connect(this,&SoftwareView::groupsChanged,this,&SoftwareView::rebuild);
    connect(this,&SoftwareView::selectionChanged,this,&SoftwareView::recolor);
    connect(this,&SoftwareView::cameraChanged,this,[this]{ dirty=true; update(); });
}

void SoftwareView::rebuild()
{
    parts.clear();
    hits.clear();
    for (int layer=0;layer<names.size();++layer) {
        const auto entries=groups.value(names[layer]).toList();
        for (const auto &v : entries) {
            const auto part=v.toMap();
            parts.push_back({part.value("pos").value<QVector3D>(),part.value("scale").value<QVector3D>()*50,
                             part.value("tint").value<QColor>(),layer,part.value("start").toInt(),
                             part.value("end").toInt(),part.value("low").toFloat(),
                             part.value("high").toFloat(),part,{}});
        }
    }
    recolor();
}

void SoftwareView::recolor()
{
    for (auto &p : parts) {
        const int mark=checks.isEmpty() ? 0 : checks.value(QString::number(p.start)).toInt();
        const QColor c=mark==2 ? QColor(255,140,76) : mark ? QColor(85,255,188) :
            cursor>=p.start && cursor<p.end ? QColor(255,228,76) : p.tint;
        p.colors={c.darker(132),c,c.darker(112)};
    }
    dirty=true;
    update();
}

void SoftwareView::project()
{
    dirty=false;
    lastSize=size();
    const double cy=qCos(qDegreesToRadians(yaw)), sy=qSin(qDegreesToRadians(yaw));
    const double cp=qCos(qDegreesToRadians(pitch)), sp=qSin(qDegreesToRadians(pitch));
    const double k=std::min(width(),height())*zoom/340.;
    const double radius=3*k;
    const int w=qRound(width()), heightPx=qRound(height());
    frame=QImage(w,heightPx,QImage::Format_ARGB32_Premultiplied);
    hits.clear();
    if (frame.isNull()) return;
    frame.fill(0);
    if (k<=0) return;
    hits.assign(size_t(w)*heightPx,-1);
    Raster raster(frame,hits);
    const bool clip=clipRange.size()==4;
    const float bottom=clipRange.value(0).toFloat(), top=clipRange.value(1).toFloat();
    const float centerZ=clipRange.value(2).toFloat(), factor=clipRange.value(3).toFloat();
    const QPointF origin(width()/2,height()/2);
    // Screen-space basis for the three scene axes, including the FDS Y/Z conversion.
    const QPointF axis[]{QPointF(cy,-sp*sy)*k,QPointF(0,-cp)*k,QPointF(-sy,-sp*cy)*k};
    const double depth[]{cp*sy,-sp,cp*cy};
    const int sides[3][4]={{1,3,7,5},{2,3,7,6},{4,5,7,6}};
    const int flip[]{sy>=0?0:1,sp<=0?0:2,cy>=0?0:4};

    for (int index=0;index<int(parts.size());++index) {
        const auto &p=parts[index];
        if (p.layer!=Grid && !(layerMask & (1<<std::min(p.layer,int(Device))))) continue;
        auto h=p.half;
        auto v=p.pos-target;
        if (clip) {
            const float from=qMax(p.low,bottom), to=qMin(p.high,top);
            if (from>to || (from==to && p.low!=p.high)) continue;
            if (from!=p.low || to!=p.high) {
                v.setY(((from+to)/2-centerZ)*factor-target.y());
                h.setY((to-from)*factor/2);
            }
        }
        const auto center=origin+axis[0]*v.x()+axis[1]*v.y()+axis[2]*v.z();
        const double z=depth[0]*v.x()+depth[1]*v.y()+depth[2]*v.z();
        const double dx=p.layer==Point ? radius : (qAbs(cy)*h.x()+qAbs(sy)*h.z())*k;
        const double dy=p.layer==Point ? radius :
            (qAbs(sp*sy)*h.x()+qAbs(cp)*h.y()+qAbs(sp*cy)*h.z())*k;
        if (center.x()+dx < -1 || center.x()-dx > width()+1 ||
            center.y()+dy < -1 || center.y()-dy > height()+1) continue;
        if (p.layer==Point) {
            raster.dot(center,radius,z,index,p.colors[1]);
        } else if (p.layer==Grid) {
            const auto offset=h.x()>h.z()?axis[0]*h.x():axis[2]*h.z();
            const double length=std::hypot(offset.x(),offset.y());
            if (length<1e-8) continue;
            const QPointF n=QPointF(-offset.y(),offset.x())*(.325/length);
            const double dz=h.x()>h.z()?depth[0]*h.x():depth[2]*h.z();
            raster.quad({center-offset-n,center+offset-n,center+offset+n,center-offset+n},
                        z,offset*(dz/(length*length)),-1,p.tint);
        } else {
            const QPointF x=axis[0]*h.x(), y=axis[1]*h.y(), b=axis[2]*h.z();
            const QPointF corners[]{center-x-y-b,center+x-y-b,center-x+y-b,center+x+y-b,
                                     center-x-y+b,center+x-y+b,center-x+y+b,center+x+y+b};
            for (int s=0;s<3;++s) {
                if (qAbs(depth[s])<1e-8) continue;
                std::array<QPointF,4> face;
                for (int j=0;j<4;++j) face[j]=corners[sides[s][j]^flip[s]];
                // On an axis-aligned face its normal coordinate is constant.
                const auto gradient=axis[s]*(-1/(k*k*depth[s]));
                raster.quad(face,z+qAbs(depth[s])*h[s],gradient,index,p.colors[s]);
            }
        }
    }
    raster.resolve();
}

void SoftwareView::paint(QPainter *painter)
{
    if (dirty || lastSize!=size()) project();
    painter->drawImage(0,0,frame);
}

QVariant SoftwareView::pick(double x,double y) const
{
    if (hits.empty() || !frame.rect().contains(qFloor(x),qFloor(y))) return {};
    const int index=hits[qFloor(y)*frame.width()+qFloor(x)];
    return index<0 ? QVariant{} : parts[index].source;
}
