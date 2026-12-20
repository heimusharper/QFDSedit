#pragma once
#include <QProcess>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include "series.h"
#include "runstats.h"
#include <QTemporaryDir>
#include <memory>

class Simulation : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString metrics READ metrics NOTIFY changed)
    Q_PROPERTY(QString failure READ failure NOTIFY changed)
    Q_PROPERTY(int cores READ cores CONSTANT)
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(bool stopping READ stopping NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString log READ log NOTIFY changed)
    Q_PROPERTY(QString folder READ folder NOTIFY changed)
    Q_PROPERTY(QString caseId READ caseId NOTIFY changed)
    Q_PROPERTY(double time READ time NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY configured)
    Q_PROPERTY(QStringList results READ results NOTIFY changed)
    Q_PROPERTY(bool hasSmv READ hasSmv NOTIFY changed)
public:
    explicit Simulation(QObject *parent = nullptr);
    QString metrics() const;
    QString failure() const { return firstError; }
    int cores() const;
    bool running() const { return process.state() != QProcess::NotRunning; }
    bool stopping() const { return stopRequested; }
    QString state() const { return tr(label); }
    QString log() const { return output; }
    QString folder() const { return directory; }
    QString caseId() const { return chid; }
    double time() const { return elapsed; }
    double progress() const;
    QVariantMap settings() const { return options; }
    QStringList results() const { return csvFiles; }
    bool hasSmv() const;
    Series chart;
    Q_INVOKABLE QString local(const QUrl &url) const { return url.toLocalFile(); }
    Q_INVOKABLE QUrl url(const QString &name) const { return QUrl::fromLocalFile(name); }
    Q_INVOKABLE void configure(QString fds, QString viewer, QString root, QString launcher={}, int ranks=1, int threads=1);
    Q_INVOKABLE void demoRun();
    Q_INVOKABLE void start(const QString &input);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void terminate();
    Q_INVOKABLE void smokeview(const QUrl &file);
    Q_INVOKABLE void plot(int n);
    Q_INVOKABLE void example();
signals:
    void changed();
    void configured();
    void error(const QString &message);
private:
    QProcess process;
    RunStats stats;
    QFile transcript;
    std::unique_ptr<QTemporaryDir> demoDir;
    QString firstError, runMode;
    int activeRanks=1, activeThreads=1;
    bool demoMode=false;
    double duration=0;
    void launch(const QString &input, bool demo);
    QTimer poll;
    const char *label = QT_TR_NOOP("Idle");
    QString output, directory, chid;
    QByteArray pending;
    double begin = 0, end = 0, elapsed = 0;
    bool stopRequested = false, autoPlot = true;
    QVariantMap options;
    QStringList csvFiles;
    void consume(bool flush);
    void updateFiles();
};
