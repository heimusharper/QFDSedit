#pragma once

#include <QPointer>
#include <QQuickTextDocument>
#include <QTextDocument>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

class FDSRoot : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl fileUrl READ fileUrl NOTIFY fileUrlChanged FINAL)
    Q_PROPERTY(bool modified READ modified NOTIFY modifiedChanged FINAL)

public:
    using QObject::QObject;
    QUrl fileUrl() const { return m_url; }
    bool modified() const { return m_doc && m_doc->isModified(); }
    Q_INVOKABLE void attach(QQuickTextDocument *document);
    Q_INVOKABLE void clear();
    Q_INVOKABLE bool load(const QUrl &url);
    Q_INVOKABLE bool save(const QUrl &url);

signals:
    void fileUrlChanged();
    void modifiedChanged();
    void error(const QString &message);
    void replaceText(const QString &text);

private:
    void markSaved(const QUrl &url);
    QPointer<QTextDocument> m_doc;
    QUrl m_url;
    bool m_bom = false;
    bool m_crlf = false;
};
