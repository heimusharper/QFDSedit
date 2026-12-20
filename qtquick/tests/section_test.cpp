#include "geometry.h"
#include <QColor>
#include <QVector3D>
#include <QDebug>
#define CHECK(c) do { if (!(c)) { qCritical() << __LINE__ << #c; return 1; } } while(false)

int main()
{
    const auto scene = Fds::preview(R"(
&MESH XB=0,6,0,4,-1,7, IJK=60,40,80 /
&OBST ID='Floor1_2', XB=0,6,0,4,-0.5,0 /
&OBST ID='Floor2_1', XB=0,6,0,4,3,3.5 /
&OBST ID='Wall_12', XB=0,1,0,1,0,6, SURF_ID='ExtWall' /
&OBST ID='RoofMain', XB=0,6,0,4,6,7 /
&VENT ID='Burner1', SURF_ID='Hot', XB=1,2,1,2,0,0 /
&DEVC ID='Exit_1', XYZ=1,1,4 /
&SURF ID='ExtWall', TRANSPARENCY=0.4 /
&SURF ID='Hot', HRRPUA=100 /
)");
    const auto levels = scene["floors"].toList();
    CHECK(levels.size() == 2 && levels[0].toMap()["high"].toDouble() == 3);
    const auto objects = scene["objects"].toList();
    CHECK(objects[3].toMap()["group"] == "Wall");
    CHECK(objects[5].toMap()["fire"].toBool());
    const auto cut = Fds::section(scene, 0, 2, true, true, true);
    CHECK(cut["OBST"].toList().size() == 1);
    CHECK(cut["GRID"].toList().size() == 102);
    CHECK(cut["POINT"].toList().isEmpty() && cut["VENT"].toList().size() == 1);
    const auto wall = cut["OBST"].toList().first().toMap();
    CHECK(qAbs(wall["tint"].value<QColor>().alphaF() - 0.4) < 0.001);
    const auto factor = scene["factor"].toFloat();
    CHECK(qAbs(wall["scale"].value<QVector3D>().y() * 100 / factor - 2) < 0.001);
    CHECK(qAbs(wall["pos"].value<QVector3D>().y() / factor + 2) < 0.001);
    const auto hidden = Fds::section(scene, -1, 7, false, false, false);
    CHECK(hidden["OBST"].toList().size() == 2);
    CHECK(hidden["POINT"].toList().size() == 1 && !hidden.contains("GRID"));
    const auto split = Fds::section(scene, -1, 7, true, true, false, true);
    CHECK(split["OBST"].toList().size() == 3);
    const auto alpha = split["OBST_ALPHA"].toList();
    CHECK(alpha.size() == 1 && alpha.first().toMap()["start"] == wall["start"]);
    CHECK(!split.contains("VENT_ALPHA"));
    return 0;
}
