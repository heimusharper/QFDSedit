#pragma once
#include <QObject>
#include <QFile>
#include <QPointF>
#include <QVariantList>
#include <QUrl>

class Series : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList channels READ channels NOTIFY changed)
    Q_PROPERTY(QString path READ path NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(int column READ column NOTIFY changed)
    Q_PROPERTY(QVariantList points READ points NOTIFY changed)
public:
    using QObject::QObject;
    QStringList channels() const { return m_channels; }
    QString path() const { return file.fileName(); }
    int column() const { return index; }
    QString status() const;
    QVariantList points() const { return samples; }
    Q_INVOKABLE void load(const QUrl &url);
    Q_INVOKABLE void select(int n);
    Q_INVOKABLE void refresh();
    void clear();
    void openCsv(const QUrl &url, bool growing);
    void finish() { live = false; refresh(); }
signals:
    void changed();
private:
    QFile file;
    bool live = false;
    int index = 0;
    QStringList units, m_channels;
    QString message;
    QVariantList samples;
    qint64 dataStart = 0, stride = 1, rows = 0;
    void readBatch();
};
