#include "preferences.h"
#include "core/simulation.h"
#include <QGuiApplication>
#include <QQmlContext>
#include <QFileInfo>
#include <QQmlApplicationEngine>

#include "core/geometry.h"
#include <QTextStream>
#include <QFile>
#include <cstring>
#include <QThread>
#include <cmath>

static int monitorDemo()
{
    QFile csv("monitor_demo_hrr.csv");
    if (!csv.open(QIODevice::WriteOnly|QIODevice::NewOnly)) return 2;
    csv.write("s,kW\nTime,Demo HRR\n");
    QTextStream log(stdout);
    log << "DEMO: synthetic data only. No FDS simulation.\n";
    for (int step=0;step<=60;++step) {
        if (QFile::exists("monitor_demo.stop")) return 0;
        double time=step*0.5;
        double y=std::sin(time*3.141592653589793/30.);
        csv.write(QByteArray::number(time)+","+QByteArray::number(200*y*y)+"\n");
        if (!csv.flush()) return 3;
        log << "Time Step: " << step << ", Simulation Time: " << time << " s" << Qt::endl;
        if (step<60) QThread::msleep(500);
    }
    return 0;
}

static int checkModel(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    Preferences preferences;
    QTextStream err(stderr), out(stdout);
    if (argc != 3) {
        err << QCoreApplication::translate("Cli","Usage: QFDSedit --check model.fds") << '\n';
        return 2;
    }
    QFile file(app.arguments().at(2));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        err << file.errorString() << '\n';
        return 2;
    }
    const auto input=file.readAll();
    if (file.error()!=QFile::NoError) {
        err << file.errorString() << '\n';
        return 2;
    }
    const auto scene = Fds::preview(QString::fromUtf8(input));
    const auto issues = scene.value("diagnostics").toList();
    out << QFileInfo(file).fileName() << "  |  "
        << QCoreApplication::translate("Cli","%1 objects  |  %2 diagnostics")
            .arg(scene.value("count").toInt()).arg(issues.size()) << '\n';
    for (const auto &item : issues) {
        const auto d=item.toMap();
        out << d["line"].toInt() << "  [" << QCoreApplication::translate("Diagnostics",d["category"].toByteArray().constData()) << "] " << d["message"].toString() << '\n';
        if (!d["advice"].toString().isEmpty()) out << "    " << d["advice"].toString() << '\n';
    }
    return issues.isEmpty() ? 0 : 1;
}

int main(int argc, char *argv[])
{
    if (argc==3 && std::strcmp(argv[1],"--monitor-demo-worker")==0 &&
        std::strcmp(argv[2],"case.fds")==0) return monitorDemo();
    if (argc > 1 && std::strcmp(argv[1],"--check")==0)
        return checkModel(argc, argv);
    QGuiApplication app(argc, argv);

    app.setOrganizationName("QFDSedit");
    app.setApplicationName("QFDSedit");
    Preferences preferences;
    Simulation simulation;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("prefs", &preferences);
    QObject::connect(&preferences,&Preferences::languageChanged,&engine,&QQmlEngine::retranslate);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    const auto args = app.arguments();
    const QUrl startup = args.size() > 1
        ? QUrl::fromLocalFile(QFileInfo(args.at(1)).absoluteFilePath()) : QUrl();
    engine.rootContext()->setContextProperty("startupFile", startup);
    engine.rootContext()->setContextProperty("runner", &simulation);
    engine.rootContext()->setContextProperty("seriesData", &simulation.chart);
    QObject::connect(&preferences,&Preferences::languageChanged,&simulation,&Simulation::changed);
    QObject::connect(&preferences,&Preferences::languageChanged,&simulation.chart,&Series::changed);
    engine.loadFromModule("FDSEdit", "Main");


    return app.exec();
}
