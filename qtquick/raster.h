#pragma once
#include <QImage>
#include <QPointF>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

// Two samples per axis. Keep the depth buffer and transparent fragments
// for only one scanline, even for large windows and dense scenes.
class Raster
{
    struct Span {
        int left, right;
        double z, dz;
        int part;
        QRgb color;
    };
    struct Fragment { double z; QRgb color; int next; };
    struct Pixel {
        double depth=-std::numeric_limits<double>::infinity();
        double nearest=depth;
        QRgb color=0;
        int part=-1, head=-1;
    };
    QImage &image;
    std::vector<int> &hits;
    std::vector<std::vector<Span>> rows;
    std::vector<Fragment> fragments;
    std::vector<Pixel> pixels;

    static int bound(double v,int limit)
    {
        return int(std::clamp(std::ceil(v*2-.5),0.,double(limit)));
    }
    void span(int y,double a,double b,QPointF center,double z,QPointF gradient,int part,QRgb color)
    {
        const int l=bound(a,pixels.size()), r=bound(b,pixels.size());
        if (r<=l || !qAlpha(color)) return;
        const QPointF delta(l*.5+.25-center.x(),y*.5+.25-center.y());
        rows[y].push_back({l,r,z+QPointF::dotProduct(delta,gradient),gradient.x()*.5,
                           part,qPremultiply(color)});
    }
    static QRgb over(QRgb src,QRgb dst)
    {
        const int a=255-qAlpha(src);
        return src+qRgba((qRed(dst)*a+127)/255,(qGreen(dst)*a+127)/255,
                         (qBlue(dst)*a+127)/255,(qAlpha(dst)*a+127)/255);
    }
    void draw(const Span &s,bool opaque)
    {
        double z=s.z;
        for (int x=s.left;x<s.right;++x,z+=s.dz) {
            auto &p=pixels[x];
            if (z<p.depth) continue;
            if (s.part>=0 && z>=p.nearest) {
                p.nearest=z;
                p.part=s.part;
            }
            if (opaque) {
                p.depth=z;
                p.color=s.color;
            } else {
                // Insert back to front at this sample. Two faces can exchange
                // order even inside the same scanline.
                int *link=&p.head;
                while (*link>=0 && fragments[*link].z<=z)
                    link=&fragments[*link].next;
                const int next=*link;
                *link=int(fragments.size());
                fragments.push_back({z,s.color,next});
            }
        }
    }
    static QRgb average(QRgb a,QRgb b,QRgb c,QRgb d)
    {
        return qRgba((qRed(a)+qRed(b)+qRed(c)+qRed(d)+2)/4,
                     (qGreen(a)+qGreen(b)+qGreen(c)+qGreen(d)+2)/4,
                     (qBlue(a)+qBlue(b)+qBlue(c)+qBlue(d)+2)/4,
                     (qAlpha(a)+qAlpha(b)+qAlpha(c)+qAlpha(d)+2)/4);
    }
public:
    Raster(QImage &frame,std::vector<int> &ids)
        : image(frame),hits(ids),rows(frame.height()*2),pixels(frame.width()*2) {}

    void dot(QPointF center,double radius,double z,int part,QColor color)
    {
        const int end=bound(center.y()+radius,rows.size());
        for (int y=bound(center.y()-radius,rows.size());y<end;++y) {
            const double dy=y*.5+.25-center.y();
            const double dx=std::sqrt(std::max(0.,radius*radius-dy*dy));
            span(y,center.x()-dx,center.x()+dx,center,z,{},part,color.rgba());
        }
    }
    void quad(const std::array<QPointF,4> &v,double z,QPointF gradient,int part,QColor color)
    {
        const auto center=(v[0]+v[2])*.5;
        const auto [low,high]=std::minmax_element(v.begin(),v.end(),
            [](QPointF a,QPointF b){ return a.y()<b.y(); });
        const int end=bound(high->y(),rows.size());
        for (int y=bound(low->y(),rows.size());y<end;++y) {
            const double line=y*.5+.25;
            double left=image.width(),right=0;
            for (int i=0;i<4;++i) {
                const auto a=v[i],b=v[(i+1)%4];
                if ((a.y()>line)==(b.y()>line)) continue;
                const double x=a.x()+(line-a.y())*(b.x()-a.x())/(b.y()-a.y());
                left=std::min(left,x);
                right=std::max(right,x);
            }
            span(y,left,right,center,z,gradient,part,color.rgba());
        }
    }
    void resolve()
    {
        std::vector<QRgb> previous(pixels.size());
        for (int y=0;y<image.height()*2;y+=2) {
            int left=pixels.size(),right=0;
            for (int row : {y,y+1})
                for (const auto &s : rows[row]) {
                    left=std::min(left,s.left & ~1);
                    right=std::max(right,(s.right+1)&~1);
                }
            if (left>=right) continue;
            auto out=reinterpret_cast<QRgb*>(image.scanLine(y/2));
            auto ids=hits.data()+(y/2)*image.width();
            for (int row : {y,y+1}) {
                std::fill(pixels.begin()+left,pixels.begin()+right,Pixel{});
                fragments.clear();
                for (bool opaque : {true,false})
                    for (const auto &s : rows[row])
                        if ((qAlpha(s.color)==255)==opaque) draw(s,opaque);
                for (int x=left;x<right;++x) {
                    auto &p=pixels[x];
                    for (int i=p.head;i>=0;i=fragments[i].next)
                        p.color=over(fragments[i].color,p.color);
                    if (p.part>=0) ids[x/2]=p.part;
                    if (row==y) previous[x]=p.color;
                    else if (x&1) out[x/2]=average(previous[x-1],previous[x],pixels[x-1].color,p.color);
                }
            }
        }
    }
};
