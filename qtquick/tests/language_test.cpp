#include "preferences.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDebug>
#define CHECK(c) do { if (!(c)) { qCritical()<<__LINE__<<#c; return 1; } } while(false)

int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    qputenv("XDG_CONFIG_HOME",tmp.path().toUtf8());
    QSettings::setPath(QSettings::NativeFormat,QSettings::UserScope,tmp.path());
    const auto automatic=app.arguments().at(1);
    auto menu=[] { return QCoreApplication::translate("Main","Language"); };
    {
        Preferences preferences;
        CHECK(preferences.language()=="system" && preferences.effective()==automatic);
        CHECK(menu()==(automatic=="ru"?"Язык":"Language"));
        preferences.setLanguage("ru");
        CHECK(menu()=="Язык");
        CHECK(QCoreApplication::translate("Simulation","Idle")=="Ожидание");
        preferences.setLanguage("en");
        CHECK(menu()=="Language");
        preferences.setLanguage("ru");
        CHECK(menu()=="Язык");
    }
    {
        Preferences restored;
        CHECK(restored.language()=="ru" && menu()=="Язык");
        restored.setLanguage("system");
        CHECK(restored.effective()==automatic);
    }
    return 0;
}
