#include "edit.h"
#include "fdsdocument.h"
#include <QDebug>
#define CHECK(c) do { if (!(c)) { qCritical() << __LINE__ << #c; return 1; } } while(false)

int main()
{
    QTextDocument doc;
    const QString box = "&OBST ID='A''b', XB=0,1D0, ! width\n 2,3,4,5 /";
    const QString point = "&DEVC XYZ=1,2.000,3, ID='Exit' /";
    const QString text = "! &TAIL /\n" + box + " ! keep\n" + point + "\n&TAIL /\n! end";
    doc.setPlainText(text);
    QVariantList starts{int(text.indexOf(box)), int(text.indexOf(point))};
    QVariantMap op{{"starts",starts}, {"values",QStringList{"2","0","-1"}}};
    auto run = [&](QString action) {
        op["action"] = action;
        op["revision"] = doc.revision();
        return Edit::changeObjects(doc, op);
    };
    CHECK(run("move")["count"].toInt() == 2);
    CHECK(doc.toPlainText().contains("XB=2,3, ! width\n 2,3,3,4"));
    CHECK(doc.toPlainText().contains("XYZ=3,2.000,2"));
    CHECK(Edit::changeObjects(doc,op).contains("error"));
    doc.undo();
    CHECK(doc.toPlainText() == text);
    CHECK(run("duplicate")["count"].toInt() == 2);
    const auto parsed = Fds::parse(doc.toPlainText());
    CHECK(parsed.records.size() == 5 && parsed.records.last().kind == "TAIL");
    CHECK(parsed.records[2].fields.value("ID") == "A'b_copy");
    CHECK(parsed.records[3].fields.value("ID") == "Exit_copy");
    CHECK(run("duplicate")["count"].toInt() == 2);
    CHECK(doc.toPlainText().contains("Exit_copy2"));
    doc.undo();
    doc.undo();
    CHECK(doc.toPlainText() == text);
    CHECK(run("delete")["count"].toInt() == 2);
    CHECK(doc.toPlainText() == "! &TAIL /\n ! keep\n\n&TAIL /\n! end");
    doc.undo();
    CHECK(doc.toPlainText() == text);
    op["starts"] = QVariantList{starts[0],999};
    CHECK(run("move").contains("error"));
    CHECK(doc.toPlainText() == text);
    op = {{"kind","MESH"},{"id","mesh"},{"extra","60,40,30"},
          {"values",QStringList{"0","6","0","4","0","3"}}};
    CHECK(run("create")["count"].toInt() == 1);
    CHECK(run("create").contains("error"));
    CHECK(doc.toPlainText().endsWith("IJK=60,40,30 /\n&TAIL /\n! end"));
    doc.undo();
    CHECK(doc.toPlainText() == text);
    doc.setPlainText("&OBST XB=0,1,0,1,0,1 /");
    op = {{"starts",QVariantList{0}}, {"values",QStringList{"0","0","1"}}};
    CHECK(run("duplicate")["count"].toInt() == 1);
    CHECK(doc.toPlainText().contains("ID='OBST_copy', XB=0,1,0,1,1,2"));
    return 0;
}
