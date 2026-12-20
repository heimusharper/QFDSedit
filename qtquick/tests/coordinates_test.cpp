#include "edit.h"
#include <QDebug>
#include <QTextCursor>
#define CHECK(c) do { if (!(c)) { qCritical() << __LINE__ << #c; return 1; } } while(false)

int main()
{
    QTextDocument doc;
    const QString prefix = "! 🧱\n";
    const QString box = "&OBST ID='XB=9/!', xb = 0,1D0, ! 23, /\n 0,2, 0,3, SURF_ID='brick' /";
    doc.setPlainText(prefix + box + "\n&TAIL /");
    const auto before = doc.toPlainText();
    const auto snapshot = Edit::inspect(doc, prefix.size(), prefix.size()+box.size());
    auto values = snapshot["values"].toStringList();
    CHECK(values.size() == 6 && values[1] == "1D0");
    values[1] = "-1";
    CHECK(!Edit::applyCoordinates(doc, snapshot, values).isEmpty());
    values[1] = "2,3";
    CHECK(!Edit::applyCoordinates(doc, snapshot, values).isEmpty());
    CHECK(doc.toPlainText() == before);
    values[1] = "12.5";
    values[5] = "4.5";
    CHECK(Edit::applyCoordinates(doc, snapshot, values).isEmpty());
    CHECK(doc.toPlainText() == QString(before).replace("1D0","12.5").replace("0,3,","0,4.5,"));
    CHECK(!Edit::applyCoordinates(doc, snapshot, values).isEmpty());
    QTextCursor restored(&doc);
    doc.undo(&restored);
    CHECK(restored.position() == prefix.size());
    CHECK(doc.toPlainText() == before);
    auto inspect = [&](QString text) {
        doc.setPlainText(text);
        return Edit::inspect(doc, 0, text.size());
    };
    CHECK(inspect("&OBST XB=0,1,0,1,0,1, XB=1,2,3,4,5,6 /").isEmpty());
    const auto vent = inspect("&VENT XB=0,0,1,2,3,4 /");
    CHECK(!Edit::applyCoordinates(doc, vent, {"0","1","1","2","3","4"}).isEmpty());
    const auto device = inspect("&DEVC XYZ=1.000000000000000,2,.3 /");
    CHECK(Edit::applyCoordinates(doc, device, {"1.000000000000000","2","-4D0"}).isEmpty());
    CHECK(doc.toPlainText() == "&DEVC XYZ=1.000000000000000,2,-4D0 /");
    return 0;
}
