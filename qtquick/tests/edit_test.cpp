#include "edit.h"
#include <QDebug>
#define CHECK(c) do { if (!(c)) { qCritical() << __LINE__ << #c; return 1; } } while(false)

int main()
{
    QTextDocument doc;
    auto choices = [&](QString s) {
        doc.setPlainText(s);
        return Edit::complete(doc, s.size()).value("choices").toStringList();
    };
    CHECK(choices("&obs").contains("&OBST "));
    CHECK(choices("&OBST ID='a/!b', ! /\n sur").contains("SURF_ID="));
    CHECK(choices("&MESH IJ").contains("IJK="));
    CHECK(choices("&OBST ! XB").isEmpty());
    CHECK(choices("&OBST ID='sur").isEmpty());
    CHECK(choices("&OBST / XB").isEmpty());
    doc.setPlainText("aaA\na");
    CHECK(Edit::replaceAll(doc, "a", "aa") == 3);
    CHECK(doc.toPlainText() == "aaaaA\naa");
    doc.undo();
    CHECK(doc.toPlainText() == "aaA\na");
    CHECK(Edit::replaceAll(doc, "a", "") == 3);
    CHECK(doc.toPlainText() == "A\n");
    CHECK(Edit::replaceAll(doc, "", "x") == 0);
    return 0;
}
