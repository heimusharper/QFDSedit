#include "geometry.h"
#include <QDebug>
#define CHECK(x) do { if (!(x)) { qCritical()<<__LINE__<<#x; return 1; } } while(false)

int main() {
    auto check=[](QString s){ return Fds::validateModel(Fds::parse(s)); };
    const auto refs=check(R"(&OBST SURF_IDS='a,b', 'OPEN', 'a''b', ! SURF_ID='ignore'
        SURF_ID6(1)='bad', SURF_ID6(2)='bad' /
        &SURF ID='a,b', MATL_ID(1,1)='wood', RAMP_Q='fire' /
        &SURF ID='a''b' / &RAMP ID='fire', T=0 / &RAMP ID='fire', T=1 /
        &DEVC PROP_ID='missing' / &TAIL / &PROP ID='missing' /)");
    CHECK(refs.size()==3 && refs[0].line==2 && refs[0].start==0);
    CHECK(refs[1].message.contains("wood") && refs[2].message.contains("PROP"));
    CHECK(check("&PROP ID='p'/ &SURF ID='p'/ &PROP ID='p'/").size()==1);
    const QString m="&MESH XB=0,1,0,1,0,1 / &MESH XB=1,2,0,1,0,1 /";
    CHECK(check(m+"&OBST XB=0,2,0,1,0,1 / &VENT XB=2,2,0,1,0,1 / &DEVC XYZ=1,1,1 /").isEmpty());
    CHECK(check(m+"&DEVC XYZ=2.1,0,0 /").first().message.contains("outside all"));
    CHECK(check("&MESH XB=0,1,0,1,0,1 / &MESH XB=2,3,0,1,0,1 / &OBST XB=0,3,0,1,0,1 /").first().message.contains("partly"));
    CHECK(check("&MESH MULT_ID='a', XB=0,1,0,1,0,1 / &DEVC XYZ=2,0,0 /").isEmpty());
    CHECK(check("&DEVC XYZ=1,2,3/").isEmpty());
    const auto typo=check("&SURF ID='Brick'/ &OBST SURF_ID='Brik'/");
    CHECK(typo.size()==1 && typo.first().advice.contains("'Brick'"));
    const auto linked=Fds::preview("&SURF ID='s',RGB=1,2,3,RGB=3,2,1/ &VENT SURF_ID='s',XB=0,1,0,1,0,0/");
    CHECK(linked["diagnostics"].toList().first().toMap()["related"].toList().size()==1);
    return 0;
}
