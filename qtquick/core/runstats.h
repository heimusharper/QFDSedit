#pragma once
#include <QElapsedTimer>
#include <QString>

class RunStats {
public:
    void reset();
    void sample(qint64 pid);
    double seconds() const { return wall.isValid()?wall.elapsed()/1000.:0; }
    double cpu=-1, memory=-1;
    int members=0;
private:
    QElapsedTimer wall;
    qint64 lastMs=-1, lastTicks=0;
};
