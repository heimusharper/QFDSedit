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
public:
    explicit FdsScene(QObject *parent = nullptr);
    Q_INVOKABLE void attach(QQuickTextDocument *document);
    QVariantMap scene() const { return m_scene; }
    static QVariantMap parse(const QString &source);

signals:
    void sceneChanged();

private:
    QPointer<QTextDocument> m_document;
    QTimer m_timer;
    QFutureWatcher<QVariantMap> m_worker;
    QVariantMap m_scene;
    bool m_busy = false;
    bool m_dirty = false;
    void refresh();
};
