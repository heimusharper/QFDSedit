#include "series.h"
#include <QTimer>
#include <cmath>

static QStringList splitCsv(const QString &line)
{
    QStringList result;
    QString value;
    bool quoted = false;
    for (int i = 0; i < line.size(); ++i) {
        const auto c = line.at(i);
        if (c == '"') {
            if (quoted && i+1 < line.size() && line[i+1] == '"') {
                value += c;
                ++i;
            } else quoted = !quoted;
        } else if (c == ',' && !quoted) {
            result << value.trimmed();
            value.clear();
        } else value += c;
    }
    result << value.trimmed();
    return result;
}

void Series::clear()
{
    file.close();
    file.setFileName({});
    message.clear();
    m_channels.clear();
    units.clear();
    samples.clear();
    rows = dataStart = index = 0;
    stride = 1;
    emit changed();
}

void Series::load(const QUrl &url)
{
    openCsv(url, false);
}

void Series::openCsv(const QUrl &url, bool growing)
{
    clear();
    live = growing;
    file.setFileName(url.toLocalFile());
    if (!url.isLocalFile() || !file.open(QIODevice::ReadOnly)) {
        message = file.errorString();
        emit changed();
        return;
    }
    refresh();
}

void Series::select(int n)
{
    if (n < 0 || n >= m_channels.size() || n == index || !file.seek(dataStart))
        return;
    index = n;
    samples.clear();
    stride = 1;
    rows = 0;
    readBatch();
}

void Series::refresh()
{
    if (!file.isOpen()) return;
    if (file.size() < file.pos()) {
        openCsv(QUrl::fromLocalFile(path()),live);
        return;
    }
    if (m_channels.isEmpty()) {
        file.seek(0);
        units.clear();
        for (int i = 0; i < 2; ++i) {
            const auto line = file.readLine(1024*1024);
            if (live && !line.endsWith('\n')) return;
            const auto header = splitCsv(QString::fromUtf8(line).trimmed());
            if (header.size() >= 2 && header.first().compare("Time",Qt::CaseInsensitive) == 0) {
                for (int j = 1; j < header.size(); ++j) {
                    auto label = header[j];
                    if (label.compare("HRR", Qt::CaseInsensitive) == 0) index = j-1;
                    if (!units.value(j).isEmpty()) label += " [" + units[j] + "]";
                    m_channels << label;
                }
                dataStart = file.pos();
                break;
            }
            units = header;
        }
        if (m_channels.isEmpty()) {
            message = QT_TR_NOOP("Expected a CSV header starting with Time");
            emit changed();
            return;
        }
    }
    if (!file.atEnd() || !rows) readBatch();
}

void Series::readBatch()
{
    if (!file.isOpen() || m_channels.isEmpty()) return;
    const auto until = file.pos() + 256*1024;
    while (!file.atEnd() && file.pos() < until) {
        const auto pos = file.pos();
        QByteArray line = file.readLine(1024*1024);
        if (line.isEmpty()) break;
        if (live && !line.endsWith('\n') && file.atEnd()) {
            file.seek(pos);
            break;
        }
        line.replace('D','E').replace('d','e');
        const auto columns = line.split(',');
        if (columns.size() <= index+1) continue;
        bool okX, okY;
        const double x = columns[0].trimmed().replace("\"","").toDouble(&okX);
        const double y = columns[index+1].trimmed().replace("\"","").toDouble(&okY);
        if (!okX || !okY || !std::isfinite(x) || !std::isfinite(y)) continue;
        if (rows++ % stride == 0) samples.append(QPointF(x,y));
        if (samples.size() > 4096) {
            QVariantList smaller;
            for (int j = 0; j < samples.size(); j+=2) smaller.append(samples[j]);
            samples.swap(smaller);
            stride *= 2;
        }
    }
    message.clear();
    emit changed();
    if (file.pos() >= until && !file.atEnd())
        QTimer::singleShot(0,this,&Series::readBatch);
}

QString Series::status() const
{
    if (!file.isOpen()) return message;
    if (m_channels.isEmpty()) return message.isEmpty() ? QString() : tr("Expected a CSV header starting with Time");
    return rows ? tr("%1 samples").arg(rows) : tr("Waiting for numeric data");
}
