#include "geometry.h"
#include <QDebug>
#include <QVector3D>
#define CHECK(c) do { if (!(c)) { qCritical() << __LINE__ << #c; return 1; } } while(false)

int main()
{
    const QString a = "&OBST XB=0,4,0,1,0,2 /";
    const QString b = "&OBST XB=3.75,6,0,1,0,2, PERMIT_HOLE=.FALSE. /";
    const auto scene = Fds::preview(a + b + "&OBST XB=6,7,0,1,0,2 /");
    const auto pairs = Fds::intersections(scene,0)["pairs"].toList();
    CHECK(pairs.size() == 1);
    CHECK(pairs.first().toMap()["extent"].value<QVector3D>() == QVector3D(0.25,1,2));
    CHECK(Fds::intersections(scene,0.25)["pairs"].toList().isEmpty());
    const auto cut = Fds::preview(a + b + "&HOLE XB=3,4,0,1,0,2 /");
    CHECK(Fds::intersections(cut,0)["pairs"].toList().isEmpty());
    const auto split = Fds::preview(a + b + "&HOLE XB=0,4,0.3,0.6,0,2 /");
    CHECK(Fds::intersections(split,0)["pairs"].toList().size() == 1);
    CHECK(Fds::intersections(Fds::preview(a + "&VENT XB=1,1,0,1,0,2 /"),0)["pairs"].toList().isEmpty());
    return 0;
}
