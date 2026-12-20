#include "geometry.h"
#include <QColor>
#include <QVector3D>

#define CHECK(condition) do { if (!(condition)) { qCritical() << #condition; return 1; } } while (false)

int main()
{
    const auto scene = Fds::preview(R"(
        ! &OBST XB=0,99,0,99,0,99 /
        &mesh XB=-1D0,5,0,4,0,3 /
        &obst SURF_ID='red/!wall', XB=0,2, ! width
               0,1,0,3 /
        &HOLE XB=0.5,1.5,0,1,0,2 /
        &SURF ID='red/!wall', RGB=200,30,10 /
        &DEVC XYZ=1,2,2.5 /
        &VENT XB=0,1,0,0,0,2 /
        &TAIL /
        &DEVC XYZ=100,100,100 /
    )");
    CHECK(scene["count"].toInt() == 5);
    CHECK(scene["span"].value<QVector3D>() == QVector3D(6,4,3));
    const auto parts = scene["parts"].toList();
    CHECK(parts.size() == 12 + 3 + 12 + 1 + 1);
    CHECK(parts[12].toMap()["tint"].value<QColor>() == QColor(200,30,10));
    CHECK(parts[27].toMap()["sphere"].toBool());
    CHECK(parts.last().toMap()["scale"].value<QVector3D>().z() > 0);

    const QString hole = "&HOLE XB=0,1,0,1,0,1 /";
    const QString box = "&OBST XB=0,1,0,1,0,1";
    CHECK(Fds::preview(hole + box + " /")["parts"].toList().size() == 12);
    CHECK(Fds::preview(hole + box + ", PERMIT_HOLE=.FALSE. /")["parts"].toList().size() == 13);
    const auto partial = Fds::preview("&OBST XB=0,1 / &DEVC XYZ=1,2,3 / &MESH XB=0,");
    CHECK(partial["skipped"].toInt() == 2 && partial["count"].toInt() == 1);
    const QString wall = "&OBST XB=0,10,0,1,0,3 /";
    const QString cuts = "&HOLE XB=20,21,0,1,0,3 /"  // outside
                         "&HOLE XB=1,2,0,1,0,3 /"    // split
                         "&HOLE XB=10,11,0,1,0,3 /"  // touching
                         "&HOLE XB=7,8,0,1,0,3 /";   // split again
    CHECK(Fds::preview(wall + cuts)["parts"].toList().size() == 3 + 4 * 12);
    const auto indexed = Fds::preview(box + ", SURF_ID6(1)='brick' /");
    CHECK(indexed["count"].toInt() == 1 && indexed["skipped"].toInt() == 0);
    CHECK(indexed["parts"].toList().size() == 1);
    const auto unsupported = Fds::preview("! test\n&GEOM /\n&MULT /\n&OBST XB=0,1 /\n&MESH");
    const auto issues = unsupported["diagnostics"].toList();
    CHECK(issues.size() == 4);
    for (int i = 0; i < issues.size(); ++i)
        CHECK(issues[i].toMap()["line"].toInt() == i + 2);
    const QString prefix = "! test\n";
    const auto fragments = Fds::preview(prefix + wall + cuts)["parts"].toList();
    for (int i = 0; i < 3; ++i) {
        const auto part = fragments.at(i).toMap();
        CHECK(part["kind"] == "OBST");
        CHECK(part["start"].toInt() == prefix.size());
        CHECK(part["end"].toInt() == prefix.size() + wall.size());
    }
    CHECK(fragments.at(3).toMap()["kind"] == "HOLE");
    const auto open = Fds::preview("&VENT XB=0,0,1,3,0,2, SURF_ID='OPEN' /");
    CHECK(open["parts"].toList().size() == 4 && open["count"].toInt() == 1);
    const auto repeated = Fds::preview("&SURF ID='x', RGB=1,2,3,\n rgb=4,5,6 / &OBST XB=0,1,0,1,0,1, SURF_ID='x' /");
    CHECK(repeated["diagnostics"].toList().first().toMap()["line"].toInt() == 2);
    CHECK(repeated["parts"].toList().first().toMap()["tint"].value<QColor>() == QColor(4,5,6));
    return 0;
}
