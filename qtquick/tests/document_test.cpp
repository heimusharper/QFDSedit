#include "fdsdocument.h"
#include <QDebug>

#define CHECK(condition) do { if (!(condition)) { qCritical() << __LINE__ << #condition; return 1; } } while (false)

int main()
{
    const QString source = "! comment\n&obst XB=0,1,0,1,0,1, surf_id6 ( 1 )='a/!b',\n"
                           " SURF_ID6(2)='it''s', A(1:3, 2)=1,2,3 /\n"
                           "&DEVC XYZ=1,2,3 / &TAIL / &OBST /";
    const auto doc = Fds::parse(source);
    CHECK(doc.diagnostics.isEmpty());
    CHECK(doc.records.size() == 3);
    const auto &wall = doc.records.first();
    CHECK(wall.line == 2 && wall.kind == "OBST");
    CHECK(source.mid(wall.start, wall.end - wall.start).endsWith("1,2,3 /"));
    CHECK(wall.start == source.indexOf("&obst"));
    CHECK(wall.fields.value("XB") == "0,1,0,1,0,1");
    CHECK(wall.fields.value("SURF_ID6(1)") == "a/!b");
    CHECK(wall.fields.value("SURF_ID6(2)") == "it's");
    CHECK(wall.fields.value("A(1:3,2)") == "1,2,3");
    CHECK(doc.records[1].line == 4);
    const auto partial = Fds::parse("\n&MESH XB=0,\n&DEVC XYZ=1,2,3 /\n&OBST");
    CHECK(partial.records.size() == 1 && partial.records.first().line == 3);
    CHECK(partial.diagnostics.size() == 2);
    CHECK(partial.diagnostics.first().line == 2 && partial.diagnostics.last().line == 4);
    return 0;
}
