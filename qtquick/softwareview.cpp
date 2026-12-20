#include "softwareview.h"
#include <QPainter>
#include <QtMath>
#include <numeric>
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
    order.clear();
    faces.clear();
    for (int layer=0;layer<names.size();++layer) {
        const auto entries=groups.value(names[layer]).toList();
        for (const auto &v : entries) {
            const auto part=v.toMap();
            parts.push_back({part.value("pos").value<QVector3D>(),part.value("scale").value<QVector3D>()*50,
                             part.value("tint").value<QColor>(),layer,part.value("start").toInt(),
                             part.value("end").toInt(),part,{}});
        }
    }
    dirty=true;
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
    update();
}

void SoftwareView::project()
{
    dirty=false;
    lastSize=size();
    const double cy=qCos(qDegreesToRadians(yaw)), sy=qSin(qDegreesToRadians(yaw));
    const double cp=qCos(qDegreesToRadians(pitch)), sp=qSin(qDegreesToRadians(pitch));
    const double k=std::min(width(),height())*zoom/340.;
    radius=3*k;
    const QPointF origin(width()/2,height()/2);
    // Screen-space basis for the three scene axes, including the FDS Y/Z conversion.
    const QPointF axis[]{QPointF(cy,-sp*sy)*k,QPointF(0,-cp)*k,QPointF(-sy,-sp*cy)*k};
    const double depth[]{cp*sy,-sp,cp*cy};
    const int sides[3][4]={{1,3,7,5},{2,3,7,6},{4,5,7,6}};
    const int flip[]{sy>=0?0:1,sp<=0?0:2,cy>=0?0:4};
    faces.clear();
    faces.reserve(parts.size()*3);
    for (int index=0;index<int(parts.size());++index) {
        const auto &p=parts[index];
        if (p.layer!=Grid && !(layerMask & (1<<std::min(p.layer,int(Device))))) continue;
        const auto &h=p.half;
        const auto v=p.pos-target;
        const auto center=origin+axis[0]*v.x()+axis[1]*v.y()+axis[2]*v.z();
        const double z=depth[0]*v.x()+depth[1]*v.y()+depth[2]*v.z();
        const double dx=p.layer==Point ? radius : (qAbs(cy)*h.x()+qAbs(sy)*h.z())*k;
        const double dy=p.layer==Point ? radius :
            (qAbs(sp*sy)*h.x()+qAbs(cp)*h.y()+qAbs(sp*cy)*h.z())*k;
        if (center.x()+dx < -1 || center.x()-dx > width()+1 ||
            center.y()+dy < -1 || center.y()-dy > height()+1) continue;
        if (p.layer==Point) {
            faces.push_back({{center},z,index,1});
        } else if (p.layer==Grid) {
            const auto offset=h.x()>h.z()?axis[0]*h.x():axis[2]*h.z();
            faces.push_back({{center-offset,center+offset},z,index,1});
        } else {
            const QPointF x=axis[0]*h.x(), y=axis[1]*h.y(), b=axis[2]*h.z();
            const QPointF corners[]{center-x-y-b,center+x-y-b,center-x+y-b,center+x+y-b,
                                     center-x-y+b,center+x-y+b,center-x+y+b,center+x+y+b};
            for (int s=0;s<3;++s) {
                if (pitch==-90 && s!=1) continue;
                Face face;
                face.part=index;
                face.side=s;
                face.depth=z+qAbs(depth[s])*h[s];
                for (int j=0;j<4;++j) face.points[j]=corners[sides[s][j]^flip[s]];
                faces.push_back(face);
            }
        }
    }
    order.resize(faces.size());
    std::iota(order.begin(),order.end(),0);
    std::sort(order.begin(),order.end(),[this](int a,int b){
        return faces[a].depth==faces[b].depth ? a<b : faces[a].depth<faces[b].depth;
    });
}

void SoftwareView::paint(QPainter *painter)
{
    if (dirty || lastSize!=size()) project();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    for (const auto i : order) {
        const auto &f=faces[i];
        const auto &p=parts[f.part];
        if (p.layer==Grid) {
            painter->setPen(QPen(p.tint,0.65));
            painter->drawLine(f.points[0],f.points[1]);
            painter->setPen(Qt::NoPen);
        } else {
            painter->setBrush(p.colors[f.side]);
            if (p.layer==Point) painter->drawEllipse(f.points[0],radius,radius);
            else painter->drawConvexPolygon(f.points.data(),4);
        }
    }
}

QVariant SoftwareView::pick(double x,double y) const
{
    const QPointF pos(x,y);
    for (auto it=order.rbegin();it!=order.rend();++it) {
        const auto &f=faces[*it];
        const auto &p=parts[f.part];
        if (p.layer==Grid) continue;
        const auto &pts=f.points;
        if (p.layer==Point) {
            const auto d=pos-pts[0];
            if (QPointF::dotProduct(d,d)<=radius*radius) return p.source;
        } else {
            const auto u=pts[1]-pts[0],v=pts[3]-pts[0],d=pos-pts[0];
            const auto det=u.x()*v.y()-u.y()*v.x();
            if (qAbs(det)<1e-10) continue;
            const auto a=(d.x()*v.y()-d.y()*v.x())/det;
            const auto b=(u.x()*d.y()-u.y()*d.x())/det;
            if (a>=0 && a<=1 && b>=0 && b<=1) return p.source;
        }
    }
    return {};
}
