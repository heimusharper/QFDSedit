#include "fdsroot.h"
#include "fdshighlighter.h"

#include <QFile>
#include <QGuiApplication>
#include <QInputMethod>
#include <QSaveFile>

void FDSRoot::attach(QQuickTextDocument *document)
{
    if (!document || m_doc)
        return;
    m_doc = document->textDocument();
    new FDSHighlighter(m_doc);
    m_doc->setModified(false);
    connect(m_doc, &QTextDocument::modificationChanged, this, &FDSRoot::modifiedChanged);
}

void FDSRoot::markSaved(const QUrl &url)
{
    m_doc->setModified(false);
    if (m_url != url) {
        m_url = url;
        emit fileUrlChanged();
    }
}

void FDSRoot::clear()
{
    if (!m_doc)
        return;
    m_crlf = m_bom = false;
    emit replaceText({});
    m_doc->clearUndoRedoStacks();
    markSaved({});
}

bool FDSRoot::load(const QUrl &url)
{
    if (!m_doc || !url.isLocalFile()) {
        emit error(tr("Select a local file."));
        return false;
    }
    QFile file(url.toLocalFile());
    if (!file.open(QIODevice::ReadOnly)) {
        emit error(file.errorString());
        return false;
    }
    const QByteArray data = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        emit error(file.errorString());
        return false;
    }
    if (!data.isValidUtf8() || data.contains('\0')) {
        emit error(tr("Cannot open this file as UTF-8 text."));
        return false;
    }
    m_bom = data.startsWith("\xef\xbb\xbf");
    m_crlf = data.contains("\r\n");
    emit replaceText(QString::fromUtf8(data).replace("\r\n", "\n").replace('\r', '\n'));
    m_doc->clearUndoRedoStacks();
    markSaved(url);
    return true;
}

bool FDSRoot::save(const QUrl &url)
{
    if (!m_doc || !url.isLocalFile()) {
        emit error(tr("Select a local file."));
        return false;
    }
    QGuiApplication::inputMethod()->commit();
    QSaveFile file(url.toLocalFile());
    if (!file.open(QIODevice::WriteOnly)) {
        emit error(file.errorString());
        return false;
    }
    QByteArray data = m_doc->toRawText().replace(QChar::ParagraphSeparator, '\n').toUtf8();
    if (m_crlf)
        data.replace("\n", "\r\n");
    if (m_bom)
        data.prepend("\xef\xbb\xbf");
    if (file.write(data) != data.size() || !file.commit()) {
        emit error(file.errorString());
        return false;
    }
    markSaved(url);
    return true;
}
