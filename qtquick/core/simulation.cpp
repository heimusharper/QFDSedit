#include "simulation.h"
#include "fdsdocument.h"
#include <QCoreApplication>
#include <QDir>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <cmath>
#include <QThread>
#ifdef Q_OS_LINUX
#include <signal.h>
#include <unistd.h>
#endif

static QString binary(const QString &name)
{
    if (name.isEmpty()) return {};
    return QStandardPaths::findExecutable(name);
}

static double seconds(QString s)
{
    bool ok;
    const auto value = s.replace('D','E',Qt::CaseInsensitive).toDouble(&ok);
    return ok && std::isfinite(value) ? value : 0.;
}

Simulation::Simulation(QObject *parent) : QObject(parent)
{
    QSettings prefs("QFDSedit","QFDSedit");
    const auto mpi=binary("mpiexec");
    options = {{"launcher",prefs.value("run/launcher",mpi.isEmpty()?binary("mpirun"):mpi)},
               {"ranks",qBound(1,prefs.value("run/ranks",1).toInt(),1024)},
               {"threads",qBound(1,prefs.value("run/threads",1).toInt(),1024)},
               {"fds",prefs.value("run/fds",binary("fds"))},
               {"viewer",prefs.value("run/viewer",binary("smokeview"))},
               {"root",prefs.value("run/root",QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)+"/QFDSedit-runs")}};
#ifdef Q_OS_LINUX
    // Isolate this run from the editor before exec, including MPI workers
    // which inherit the launcher's local process group.
    process.setChildProcessModifier([]{ if (::setpgid(0,0)!=0) _exit(126); });
#endif
    process.setProcessChannelMode(QProcess::MergedChannels);
    poll.setInterval(750);
    connect(&poll,&QTimer::timeout,this,&Simulation::updateFiles);
    connect(&process,&QProcess::started,this,[this] {
        if (!stopRequested) label = QT_TR_NOOP("Running");
        stats.reset();
        stats.sample(process.processId());
        poll.start();
        emit changed();
    });
    connect(&process,&QProcess::readyReadStandardOutput,this,[this]{ consume(false); });
    connect(&process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            label = QT_TR_NOOP("Start failed");
            firstError=process.errorString();
            output += firstError;
            transcript.close();
            poll.stop();
            stopRequested = false;
            emit changed();
        }
    });
    connect(&process,&QProcess::finished,this,[this](int code, QProcess::ExitStatus exit) {
        poll.stop();
        duration=stats.seconds();
        consume(true);
        updateFiles();
        if (stopRequested) label = QT_TR_NOOP("Stopped");
        else if (exit == QProcess::CrashExit || code != 0 || !firstError.isEmpty()) {
            label = QT_TR_NOOP("Failed");
            if (firstError.isEmpty())
                firstError=exit==QProcess::CrashExit ? tr("Process crashed. Check console.log and the FDS output.") :
                    tr("Exit code %1. Check console.log and the FDS output.").arg(code);
        } else label = QT_TR_NOOP("Finished");
        output += tr("\nProcess exit code %1\n").arg(code);
        if (transcript.isOpen()) transcript.close();
        stopRequested = false;
        emit changed();
    });
}

void Simulation::configure(QString fds, QString viewer, QString root, QString launcher, int ranks, int threads)
{
    QSettings prefs("QFDSedit","QFDSedit");
    options = {{"launcher",launcher.trimmed()},{"ranks",qBound(1,ranks,1024)},
               {"threads",qBound(1,threads,1024)},{"fds",fds.trimmed()},{"viewer",viewer.trimmed()},{"root",root.trimmed()}};
    for (auto it = options.cbegin(); it != options.cend(); ++it)
        prefs.setValue("run/"+it.key(),it.value());
    prefs.sync();
    if (prefs.status() != QSettings::NoError) emit error(tr("Cannot save settings."));
    emit configured();
}

double Simulation::progress() const
{
    return end > begin ? qBound(0.,(elapsed-begin)/(end-begin),1.) : -1;
}

int Simulation::cores() const { return qMax(1,QThread::idealThreadCount()); }

static QString interval(double s)
{
    if (!std::isfinite(s) || s<0 || s>315360000) return "—";
    const auto n=qRound64(s);
    return QString("%1:%2:%3").arg(n/3600).arg(n/60%60,2,10,QChar('0')).arg(n%60,2,10,QChar('0'));
}

QString Simulation::metrics() const
{
    if (runMode.isEmpty()) return {};
    const auto wall=running()?stats.seconds():duration;
    const auto p=progress();
    const auto eta=running() && !stopping() && wall>=1 && p>0 && p<1 ? interval(wall*(1-p)/p) : QString("—");
    auto cpu=stats.cpu>=0?QString::number(stats.cpu,'f',0)+"%":QString("—");
    auto mem=stats.memory>=0?QString::number(stats.memory,'f',1)+" MiB":QString("—");
    const auto description=demoMode ? tr("DEMO · synthetic data") : tr("Processes: %1 · Threads each: %2").arg(activeRanks).arg(activeThreads);
    return tr("%1   ·   Wall %2   ·   ETA %3   ·   CPU %4   ·   RSS %5")
        .arg(description,interval(wall),eta,cpu,mem);
}

void Simulation::start(const QString &input) { launch(input,false); }

void Simulation::demoRun()
{
    launch("&HEAD CHID='monitor_demo' /\n&TIME T_END=30 /\n&TAIL /\n",true);
}

void Simulation::launch(const QString &input, bool demo)
{
    if (running()) return;
    const int ranks=demo?1:options["ranks"].toInt(), threads=demo?1:options["threads"].toInt();
    const auto launcher=binary(options["launcher"].toString());
    const auto executable=demo?QCoreApplication::applicationFilePath():binary(options["fds"].toString());
    if (ranks>1 && launcher.isEmpty()) {
        emit error(tr("Choose an MPI launcher in Settings or use one process."));
        return;
    }
    if (executable.isEmpty()) {
        emit error(tr("Select an executable FDS file in Simulation settings."));
        return;
    }
    const auto doc = Fds::parse(input);
    QString id;
    double t0 = 0, t1 = 0;
    int heads = 0, meshes = 0;
    bool replicated=false;
    for (const auto &r : doc.records) {
        if (r.kind=="MESH") {
            ++meshes;
            replicated |= r.fields.contains("MULT_ID");
        }
        if (r.kind == "HEAD") {
            ++heads;
            id = r.fields.value("CHID");
        }
        if (r.kind == "TIME") {
            t0 = seconds(r.fields.value("T_BEGIN"));
            t1 = seconds(r.fields.value("T_END"));
        }
    }
    static const QRegularExpression unsafe(R"([/\\\x00-\x1f])");
    if (heads != 1 || id.trimmed().isEmpty() || id.startsWith('-') || id == "." || id == ".." || id.contains(unsafe)) {
        emit error(tr("Provide one HEAD with a CHID suitable for a local file name."));
        return;
    }
    if (ranks>1 && !replicated && meshes>0 && ranks>meshes) {
        emit error(tr("Requested %1 MPI processes for %2 explicit MESH records. Reduce processes in Settings.").arg(ranks).arg(meshes));
        return;
    }
    const auto root = demo ? QDir::tempPath() : options["root"].toString();
    if (!QDir::isAbsolutePath(root) || !QDir().mkpath(root)) {
        emit error(tr("Select a writable absolute results folder."));
        return;
    }
    auto session=std::make_unique<QTemporaryDir>(QDir(root).filePath("run-XXXXXX"));
    auto &run=*session;
    if (!run.isValid()) {
        emit error(run.errorString());
        return;
    }
    QFile file(run.filePath("case.fds"));
    const auto bytes = input.toUtf8();
    if (!file.open(QIODevice::NewOnly | QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.flush()) {
        emit error(file.errorString());
        return;
    }
    file.close();
    transcript.setFileName(run.filePath("console.log"));
    if (!transcript.open(QIODevice::WriteOnly|QIODevice::NewOnly)) {
        emit error(transcript.errorString());
        return;
    }
    run.setAutoRemove(demo);
    directory = run.path();
    chid = id;
    elapsed = begin = t0;
    end = t1;
    label = QT_TR_NOOP("Starting");
    QStringList args{"case.fds"};
    if (demo) args.prepend("--monitor-demo-worker");
    if (ranks>1) args=QStringList{"-n",QString::number(ranks),executable,"case.fds"};
    const auto program=ranks>1?launcher:executable;
    demoMode=demo;
    activeRanks=ranks;
    activeThreads=threads;
    runMode=demo ? tr("DEMO · synthetic data") : tr("Processes: %1 · Threads each: %2").arg(ranks).arg(threads);
    output = runMode+"\n"+program+" "+args.join(" ")+"\n"+directory+"\n";
    firstError.clear();
    duration=0;
    stats=RunStats{};
    auto env=QProcessEnvironment::systemEnvironment();
    env.insert("OMP_NUM_THREADS",QString::number(threads));
    process.setProcessEnvironment(env);
    pending.clear();
    csvFiles.clear();
    chart.clear();
    autoPlot = true;
    stopRequested = false;
    process.setWorkingDirectory(directory);
    demoDir=std::move(session);
    process.start(program,args);
    emit changed();
}

void Simulation::consume(bool flush)
{
    const auto bytes=process.readAllStandardOutput();
    if (transcript.isOpen() && !bytes.isEmpty() &&
        (transcript.write(bytes)!=bytes.size() || !transcript.flush())) {
        output+=tr("\nCannot write console.log: %1\n").arg(transcript.errorString());
        transcript.close();
    }
    pending += bytes;
    pending.replace('\r','\n');
    const int size = flush || pending.size() > 32768 ? pending.size() : pending.lastIndexOf('\n')+1;
    if (!size) return;
    const auto text = QString::fromLocal8Bit(pending.left(size));
    pending.remove(0,size);
    output = (output+text).right(65536);
    static const QRegularExpression failureLine(
        R"((?:^|\n)[^\n]*?\b(?:ERROR(?:\s*\(\s*\d+\s*\)|\s+\d+)?\s*:|MPI_ABORT\b|forrtl:\s*severe|STOP:\s*FDS was improperly set up)[^\n]*)",
        QRegularExpression::CaseInsensitiveOption);
    if (firstError.isEmpty()) firstError=failureLine.match(text).captured().trimmed().left(512);
    static const QRegularExpression clock(R"((?:Simulation|Total)\s+Time\s*[:=]\s*([+-]?[\d.]+(?:[ED][+-]?\d+)?))",
                                          QRegularExpression::CaseInsensitiveOption);
    auto it = clock.globalMatch(text);
    while (it.hasNext()) elapsed = seconds(it.next().captured(1));
    emit changed();
}

void Simulation::stop()
{
    if (!running() || stopRequested) return;
    QFile stopFile(QDir(directory).filePath(chid+".stop"));
    const bool created = stopFile.open(QIODevice::WriteOnly | QIODevice::NewOnly);
    if (created) stopFile.close();
    stopRequested = true;
    if (created || QFileInfo(stopFile).isFile()) {
        label = QT_TR_NOOP("Stopping");
        output += tr("\nStop requested via %1.stop\n").arg(chid);
    } else {
        label = QT_TR_NOOP("Stop failed");
        output += tr("\nCould not create %1.stop: %2\n").arg(chid,stopFile.errorString());
        emit error(tr("Cannot create stop file. Force stop is available. %1").arg(stopFile.errorString()));
    }
    emit changed();
}

void Simulation::terminate()
{
    if (!running() || !stopRequested) return;
#ifdef Q_OS_LINUX
    const auto pid=process.processId();
    if (pid>1 && ::getpgid(pid)==pid && ::kill(-pid,SIGKILL)==0) return;
#endif
    process.kill();
}

bool Simulation::hasSmv() const
{
    return !directory.isEmpty() && QFileInfo(QDir(directory).filePath(chid+".smv")).isFile();
}

void Simulation::updateFiles()
{
    if (running()) stats.sample(process.processId());
    const QDir dir(directory);
    csvFiles = dir.entryList({"*.csv"},QDir::Files, QDir::Name);
    if (autoPlot && chart.path().isEmpty()) {
        for (const QString &suffix : {QString("_hrr.csv"),QString("_devc.csv")}) {
            if (csvFiles.contains(chid+suffix)) {
                chart.openCsv(url(dir.filePath(chid+suffix)), running());
                break;
            }
        }
    }
    if (running()) chart.refresh();
    else chart.finish();
    emit changed();
}

void Simulation::plot(int n)
{
    if (n < 0 || n >= csvFiles.size()) return;
    autoPlot = false;
    chart.openCsv(url(QDir(directory).filePath(csvFiles[n])), running());
}

void Simulation::example()
{
    chart.load(url(QCoreApplication::applicationDirPath()+"/example_hrr.csv"));
}

void Simulation::smokeview(const QUrl &file)
{
    const auto program = binary(options["viewer"].toString());
    const QFileInfo smv(file.isEmpty() ? QDir(directory).filePath(chid+".smv") : file.toLocalFile());
    if (program.isEmpty() || !smv.isFile() || smv.suffix().compare("smv",Qt::CaseInsensitive) ||
        smv.fileName().startsWith('-') || !QProcess::startDetached(program,{smv.fileName()},smv.absolutePath()))
        emit error(tr("Check the Smokeview executable and the selected .smv file."));
}
