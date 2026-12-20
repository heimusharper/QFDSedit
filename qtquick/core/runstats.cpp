#include "runstats.h"
#include <QDir>
#include <QFile>
#ifdef Q_OS_LINUX
#include <unistd.h>
#endif

void RunStats::reset()
{
    cpu=memory=-1;
    members=0;
    lastMs=-1;
    wall.start();
}

void RunStats::sample(qint64 pid)
{
#ifdef Q_OS_LINUX
    if (pid<=1) return;
    const auto now=wall.elapsed();
    const auto hz=sysconf(_SC_CLK_TCK), page=sysconf(_SC_PAGESIZE);
    const auto dirs=QDir("/proc").entryList(QDir::Dirs|QDir::NoDotAndDotDot,QDir::Unsorted);
    qint64 ticks=0, pages=0;
    members=0;
    for (const auto &name : dirs) {
        if (!name.toLongLong()) continue;
        QFile file("/proc/"+name+"/stat");
        if (!file.open(QIODevice::ReadOnly)) continue;
        const auto line=file.readAll();
        // Field 2 (comm) can contain spaces and parentheses. The list starts at field 3.
        const auto fields=line.mid(line.lastIndexOf(')')+2).split(' ');
        if (fields.size()<22 || fields[2].toLongLong()!=pid) continue;
        ++members;
        ticks+=fields[11].toLongLong()+fields[12].toLongLong();
        pages+=fields[21].toLongLong();
    }
    memory=members && page>0 ? double(pages)*page/1048576. : -1;
    cpu=members && lastMs>=0 && hz>0 && now>lastMs && ticks>=lastTicks
        ? 100000.*(ticks-lastTicks)/hz/(now-lastMs) : -1;
    lastMs=members?now:-1;
    lastTicks=ticks;
#else
    Q_UNUSED(pid);
#endif
}
