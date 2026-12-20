#pragma once

#include <QPointer>
#include <QLockFile>
#include <QTimer>
#include <memory>
#include <QQuickTextDocument>
#include <QTextDocument>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

class FDSRoot : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QStringList drafts READ drafts NOTIFY draftsChanged)
    Q_PROPERTY(QUrl fileUrl READ fileUrl NOTIFY fileUrlChanged FINAL)
    Q_PROPERTY(bool modified READ modified NOTIFY modifiedChanged FINAL)

public:
    using QObject::QObject;
    QUrl fileUrl() const { return m_url; }
    bool modified() const { return m_doc && m_doc->isModified(); }
    Q_INVOKABLE void attach(QQuickTextDocument *document);
    Q_INVOKABLE QString snapshot() const { return m_doc ? m_doc->toPlainText() : QString(); }
    Q_INVOKABLE int revision() const { return m_doc ? m_doc->revision() : -1; }
    Q_INVOKABLE QVariantMap materials(int cursor) const;
    Q_INVOKABLE QVariantMap saveMaterial(const QVariantMap &request);
    Q_INVOKABLE QVariantMap changeObjects(const QVariantMap &request);
    Q_INVOKABLE QVariantMap inspect(int start, int end) const;
    Q_INVOKABLE QString applyCoordinates(const QVariantMap &snapshot, const QStringList &values);
    Q_INVOKABLE int lineStart(int line) const;
    Q_INVOKABLE int lineAt(int pos) const;
    Q_INVOKABLE QVariantMap complete(int pos) const;
    Q_INVOKABLE int replaceAll(const QString &query, const QString &replacement);
    Q_INVOKABLE int replaceRange(int start, int end, const QString &text);
    QStringList drafts() const { return available; }
    Q_INVOKABLE void discardDraft();
    Q_INVOKABLE void restoreDraft(const QString &path);
    Q_INVOKABLE void setNight(bool value);
    Q_INVOKABLE void clear();
    Q_INVOKABLE bool load(const QUrl &url);
    Q_INVOKABLE bool save(const QUrl &url);

signals:
    void draftsChanged();
    void fileUrlChanged();
    void modifiedChanged();
    void error(const QString &message);
    void replaceText(const QString &text);

private:
    void markSaved(const QUrl &url);
    QTimer autosave;
    bool night=false;
    QString draftDir, draft;
    QStringList available;
    std::unique_ptr<QLockFile> lock;
    void writeDraft();
    QPointer<QTextDocument> m_doc;
    QUrl m_url;
    bool m_bom = false;
    bool m_crlf = false;
};
