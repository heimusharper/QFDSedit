#include "edit.h"
#include "fdsdocument.h"
#include <QDebug>
#define CHECK(x) do { if (!(x)) { qCritical()<<__LINE__<<#x; return 1; } } while(false)

int main()
{
    QTextDocument doc;
    const QString text="! тест 🧱\n&VENT ID='V', XB=0,1,0,1,0,0, SURF_ID='Flame' /\n"
        "&MATL ID='wood', DENSITY=422. ! leave me\n A=1D20, HEAT_OF_COMBUSTION(1)=20305/\n"
        "&SURF ID='Flame', RGB=204,8,5, ! keep\n RGB=204,15,5, HRRPUA=1.0D2 /\n"
        "&TAIL /\n";
    doc.setPlainText(text);
    const auto list=Edit::materials(doc,text.indexOf("&VENT"));
    CHECK(list["index"].toInt()==1);
    auto req=list["entries"].toList().at(1).toMap();
    CHECK(req["rgb"].toStringList().size()==2 && req["uses"].toInt()==1);
    req["revision"]=doc.revision();
    req["values"]=QVariantMap{{"HRRPUA","120"}};
    CHECK(!Edit::saveMaterial(doc,req).contains("error"));
    CHECK(doc.toPlainText()==QString(text).replace("1.0D2","120"));
    CHECK(Edit::saveMaterial(doc,req).contains("error"));
    doc.undo();
    CHECK(doc.toPlainText()==text);
    req["revision"]=doc.revision();
    req["values"]=QVariantMap{{"RGB","255,1,2"}};
    CHECK(Edit::saveMaterial(doc,req).contains("error"));
    req["collapse"]=true;
    CHECK(!Edit::saveMaterial(doc,req).contains("error"));
    CHECK(doc.toPlainText().contains("! keep\n RGB=255,1,2"));
    CHECK(Fds::parse(doc.toPlainText()).diagnostics.isEmpty());
    doc.undo();
    auto material=list["entries"].toList().first().toMap();
    material["revision"]=doc.revision();
    material["values"]=QVariantMap{{"DENSITY","0"},{"EMISSIVITY","1.2"}};
    CHECK(Edit::saveMaterial(doc,material).contains("error"));
    CHECK(doc.toPlainText()==text);
    material["values"]=QVariantMap{{"DENSITY","4.1D2"}};
    CHECK(!Edit::saveMaterial(doc,material).contains("error"));
    CHECK(doc.toPlainText()==QString(text).replace("422.","4.1D2"));
    doc.undo();
    QVariantMap add{{"kind","SURF"},{"start",-1},{"revision",doc.revision()},{"id","Joe's"},
                    {"object",list["object"]},{"values",QVariantMap{{"MATL_ID","wood"},{"THICKNESS","0.01"}}}};
    auto result=Edit::saveMaterial(doc,add);
    CHECK(!result.contains("error"));
    CHECK(doc.toPlainText().indexOf("&SURF ID='Joe''s'")==result["start"].toInt());
    CHECK(doc.toPlainText().contains("SURF_ID='Joe''s'") && doc.toPlainText().endsWith("&TAIL /\n"));
    CHECK(Fds::validateModel(Fds::parse(doc.toPlainText())).isEmpty());
    doc.undo();
    CHECK(doc.toPlainText()==text);
    doc.setPlainText("&SURF ID='layer', THICKNESS(1)=0.1, MATL_ID='a','b'/");
    auto layered=Edit::materials(doc,0)["entries"].toList().first().toMap();
    layered["revision"]=doc.revision();
    layered["values"]=QVariantMap{{"THICKNESS","0.2"}};
    CHECK(Edit::saveMaterial(doc,layered).contains("error"));
    return 0;
}
