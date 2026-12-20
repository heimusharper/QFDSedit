#pragma once
#include <QFutureWatcher>
#include <QPointer>
#include <QQuickTextDocument>
#include <QTextDocument>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class FdsScene : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariantMap scene READ scene NOTIFY sceneChanged FINAL)
    Q_PROPERTY(bool current READ current NOTIFY currentChanged FINAL)
public:
    bool current() const { return m_publishedRevision == m_revision; }
    explicit FdsScene(QObject *parent = nullptr);
    Q_INVOKABLE QVariantMap intersections(double tolerance) const;
    Q_INVOKABLE QVariantMap section(double low, double high, bool roof, bool exterior, bool grid, bool splitAlpha) const;
    Q_INVOKABLE void retranslate() { ++m_revision; refresh(); }
    Q_INVOKABLE void attach(QQuickTextDocument *document);
    QVariantMap scene() const { return m_scene; }

signals:
    void sceneChanged();
    void currentChanged();

private:
    QPointer<QTextDocument> m_document;
    QTimer m_timer;
    QFutureWatcher<QVariantMap> m_worker;
    QVariantMap m_scene;
    quint64 m_publishedRevision = 0;
    quint64 m_revision = 1;
    quint64 m_runningRevision = 0;
    bool m_busy = false;
    bool m_dirty = false;
    void refresh();
};
