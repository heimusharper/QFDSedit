#include "simulation.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QThread>
#include <QSettings>
#include <QDebug>
#include <QDir>
#include <cstdio>

#define CHECK(c) do { if (!(c)) { qCritical() << __LINE__ << #c; return 1; } } while(false)

static bool waitFor(std::function<bool()> done)
{
    QElapsedTimer clock;
    clock.start();
    while (!done() && clock.elapsed()<5000) {
        QCoreApplication::processEvents();
        QThread::msleep(10);
    }
    return done();
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc,argv);
    if (argc==5) {
        const auto args=app.arguments();
        CHECK(args[1]=="-n" && args[2]=="2" && args[3]==app.applicationFilePath() && args[4]=="case.fds");
        CHECK(qgetenv("OMP_NUM_THREADS")=="3");
        QProcess workers[2];
        for (int i=0;i<2;++i) {
            workers[i].start(args[3],{"--worker",QString::number(i)});
            CHECK(workers[i].waitForStarted());
        }
        CHECK(waitFor([]{return QFile::exists("ready0") && QFile::exists("ready1");}));
        fprintf(stderr,"Time Step: 5, Simulation Time: 5.0 s\n");
        for (auto &worker:workers) {
            if (worker.state()!=QProcess::NotRunning) CHECK(worker.waitForFinished(6000));
            CHECK(worker.exitCode()==0);
        }
        return 0;
    }
    if (argc==3 && app.arguments()[1]=="--worker") {
        CHECK(qgetenv("OMP_NUM_THREADS")=="3");
        const auto rank=app.arguments()[2];
        QFile file("ready"+rank);
        CHECK(file.open(QIODevice::NewOnly|QIODevice::WriteOnly));
        file.close();
        CHECK(waitFor([]{return QFile::exists("probe.stop");}));
        QThread::msleep(200);
        file.setFileName("exited"+rank);
        CHECK(file.open(QIODevice::NewOnly|QIODevice::WriteOnly));
        return 0;
    }
    if (argc==2) {
        const auto arg = app.arguments()[1];
        if (arg=="probe.smv") {
            QFile marker("viewer-opened");
            return marker.open(QIODevice::WriteOnly) ? 0 : 1;
        }
        CHECK(arg=="case.fds");
        QFile input(arg);
        CHECK(input.open(QIODevice::ReadOnly));
        const auto data=input.readAll();
        if (data.contains("BAD_INPUT")) {
            fprintf(stderr,"ERROR(101): invalid input field\n");
            for (int i=0;i<2200;++i) printf("Additional details from the other ranks\n");
            return 0;
        }
        if (data.contains("FAIL")) return 5;
        QFile smv("probe.smv");
        CHECK(smv.open(QIODevice::WriteOnly));
        QFile csv("probe_hrr.csv");
        CHECK(csv.open(QIODevice::WriteOnly));
        csv.write("s,kW,K\nTime,HRR,\"Temp, 1\"\n0,0,20\n5,1.2D2,65\n");
        csv.close();
        fprintf(stderr,"Time Step: 5, Simulation ");
        fflush(stderr);
        QThread::msleep(50);
        fprintf(stderr,"Time: 5.0 s\n");
        if (data.contains("WAIT"))
            CHECK(waitFor([]{return QFile::exists("probe.stop");}));
        else printf("Total Time: 10 s\n");
        return 0;
    }
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    qputenv("XDG_CONFIG_HOME",tmp.path().toUtf8());
    QSettings::setPath(QSettings::NativeFormat,QSettings::UserScope,tmp.path());
    QFile growing(tmp.filePath("live.csv"));
    CHECK(growing.open(QIODevice::WriteOnly));
    growing.write("Time,H");
    CHECK(growing.flush());
    Series series;
    series.openCsv(QUrl::fromLocalFile(growing.fileName()),true);
    CHECK(series.channels().isEmpty());
    growing.write("RR\n0,1\n1,12");
    CHECK(growing.flush());
    series.refresh();
    CHECK(series.channels().first()=="HRR" && series.points().size()==1);
    growing.write("3.4\n2,10");
    CHECK(growing.flush());
    series.refresh();
    CHECK(series.points().size()==2 && series.points().last().toPointF().y()==123.4);
    series.finish();
    CHECK(series.points().size()==3);
    Simulation sim;
    auto bin=app.applicationFilePath();
    sim.configure(bin,bin,tmp.path()+"/results folder");
    Simulation restored;
    CHECK(restored.settings()==sim.settings());
    QString message;
    QObject::connect(&sim,&Simulation::error,[&](QString text){message=text;});
    sim.start("&HEAD CHID='../x' /");
    CHECK(!message.isEmpty() && !sim.running());
    const QString text="&HEAD CHID='probe' /\n&TIME T_END=1D1 /\n&TAIL /\n";
    sim.start(text+"! WAIT");
    CHECK(waitFor([&]{return sim.running() && sim.progress()==0.5 && sim.hasSmv() && !sim.results().isEmpty();}));
    CHECK(sim.chart.points().size()==2);
    CHECK(sim.chart.points().last().toPointF().y()==120);
    sim.chart.select(1);
    CHECK(sim.chart.channels()[1]=="Temp, 1 [K]" && sim.chart.points().last().toPointF().y()==65);
    sim.stop();
    CHECK(waitFor([&]{return !sim.running() && sim.state()=="Stopped";}));
    const auto old=sim.folder();
    sim.smokeview({});
    CHECK(waitFor([&]{return QFile::exists(old+"/viewer-opened");}));
    sim.start(text);
    CHECK(waitFor([&]{return !sim.running() && sim.state()=="Finished";}));
    CHECK(old!=sim.folder() && sim.progress()==1 && sim.log().contains("Total Time"));
    sim.start(text+"! WAIT");
    CHECK(waitFor([&]{return sim.running() && sim.progress()==0.5;}));
    sim.stop();
    sim.terminate();
    CHECK(waitFor([&]{return !sim.running() && sim.state()=="Stopped";}));
    sim.start(text+"! FAIL");
    CHECK(waitFor([&]{return !sim.running() && sim.state()=="Failed";}));
    sim.start(text+"! BAD_INPUT");
    CHECK(waitFor([&]{return !sim.running() && sim.state()=="Failed";}));
    CHECK(sim.failure().startsWith("ERROR(101)") && !sim.log().contains("ERROR(101)"));
    QFile log(sim.folder()+"/console.log");
    CHECK(log.open(QIODevice::ReadOnly) && log.readAll().contains("ERROR(101)"));
    const QString multi="&HEAD CHID='probe' /\n&TIME T_END=10 /\n&MESH XB=0,1,0,1,0,1 /\n&MESH XB=1,2,0,1,0,1 /\n&TAIL /\n";
    const auto env=qgetenv("OMP_NUM_THREADS");
    sim.configure(bin,bin,tmp.path()+"/results folder",bin,2,3);
    Simulation persisted;
    CHECK(persisted.settings()==sim.settings());
    message.clear();
    sim.start("&HEAD CHID='probe' / &MESH XB=0,1,0,1,0,1 /");
    CHECK(!sim.running() && message.contains("MESH"));
    sim.start(multi);
    CHECK(waitFor([&]{return sim.running() && sim.progress()==0.5 && !sim.metrics().contains("ETA —");}));
#ifdef Q_OS_LINUX
    CHECK(!sim.metrics().contains("CPU —") && !sim.metrics().contains("RSS —"));
#endif
    CHECK(qgetenv("OMP_NUM_THREADS")==env);
    sim.stop();
    CHECK(waitFor([&]{return !sim.running() && sim.state()=="Stopped";}));
    CHECK(QFile::exists(sim.folder()+"/exited0") && QFile::exists(sim.folder()+"/exited1"));
#ifdef Q_OS_LINUX
    sim.start(multi);
    CHECK(waitFor([&]{return sim.running() && sim.progress()==0.5;}));
    sim.stop();
    sim.terminate();
    CHECK(waitFor([&]{return !sim.running();}));
    QThread::msleep(400);
    CHECK(!QFile::exists(sim.folder()+"/exited0") && !QFile::exists(sim.folder()+"/exited1"));
#endif
    return 0;
}
