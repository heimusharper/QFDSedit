#include "fdsscene.h"
#include <QColor>
#include <QVector3D>

#define CHECK(condition) do { if (!(condition)) { qCritical() << #condition; return 1; } } while (false)

int main()
{
    const auto scene = FdsScene::parse(R"(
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
    CHECK(FdsScene::parse(hole + box + " /")["parts"].toList().size() == 12);
    CHECK(FdsScene::parse(hole + box + ", PERMIT_HOLE=.FALSE. /")["parts"].toList().size() == 13);
    const auto partial = FdsScene::parse("&OBST XB=0,1 / &DEVC XYZ=1,2,3 / &MESH XB=0,");
    CHECK(partial["skipped"].toInt() == 2 && partial["count"].toInt() == 1);
    return 0;
}
