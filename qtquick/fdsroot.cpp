#include "core/edit.h"
#include <QTextCursor>
#include <QTextBlock>

#include "fdsroot.h"
#include "fdshighlighter.h"

#include <QFile>
#include <QGuiApplication>
#include <QInputMethod>
#include <QSaveFile>
#include <QDir>
#include <QDateTime>
#include <QStandardPaths>
#include <QUuid>

void FDSRoot::attach(QQuickTextDocument *document)
{
    if (!document || m_doc)
        return;
    m_doc = document->textDocument();
    auto highlighter=new FDSHighlighter(m_doc);
    highlighter->setNight(night);
    draftDir=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/drafts";
    const QDir dir(draftDir);
    for (const auto &name:dir.entryList({"*.fds"},QDir::Files|QDir::NoSymLinks,QDir::Time)) {
        const auto path=dir.filePath(name);
        QLockFile probe(path+".lock");
        probe.setStaleLockTime(0);
        if (probe.tryLock()) available << path;
    }
    emit draftsChanged();
    autosave.setSingleShot(true);
    autosave.setInterval(10000);
    connect(&autosave,&QTimer::timeout,this,&FDSRoot::writeDraft);
    connect(m_doc,&QTextDocument::contentsChanged,this,[this]{
        if (!autosave.isActive()) autosave.start();
    });
    connect(m_doc,&QTextDocument::modificationChanged,this,[this](bool changed){
        if (!changed) discardDraft();
    });
    m_doc->setModified(false);
    connect(m_doc, &QTextDocument::modificationChanged, this, &FDSRoot::modifiedChanged);
}

void FDSRoot::markSaved(const QUrl &url)
{
    discardDraft();
    m_doc->setModified(false);
    if (m_url != url) {
        m_url = url;
        emit fileUrlChanged();
    }
}

void FDSRoot::setNight(bool value)
{
    night=value;
    if (m_doc) for (auto *obj:m_doc->children())
        if (auto h=dynamic_cast<FDSHighlighter*>(obj)) h->setNight(value);
}

void FDSRoot::writeDraft()
{
    if (!m_doc || !modified()) return;
    if (draft.isEmpty()) {
        const auto name=QFileInfo(m_url.toLocalFile()).completeBaseName().left(48);
        draft=QDir(draftDir).filePath(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-")+
            name+"-"+QUuid::createUuid().toString(QUuid::Id128).left(10)+".fds");
        lock=std::make_unique<QLockFile>(draft+".lock");
        if (!QDir().mkpath(draftDir) || !lock->tryLock()) {
            lock.reset();
            draft.clear();
            emit error(tr("Cannot create recovery draft."));
            return;
        }
    }
    QSaveFile file(draft);
    const auto data=snapshot().toUtf8();
    if (!file.open(QIODevice::WriteOnly) ||
        !file.setPermissions(QFile::ReadOwner|QFile::WriteOwner) ||
        file.write(data)!=data.size() || !file.commit())
        emit error(tr("Cannot save recovery draft: %1").arg(file.errorString()));
}

void FDSRoot::discardDraft()
{
    autosave.stop();
    if (lock && lock->isLocked()) QFile::remove(draft);
    lock.reset();
    draft.clear();
}

void FDSRoot::restoreDraft(const QString &path)
{
    if (!available.contains(path)) return;
    auto guard=std::make_unique<QLockFile>(path+".lock");
    guard->setStaleLockTime(0);
    QFile file(path);
    if (!guard->tryLock() || !file.open(QIODevice::ReadOnly)) {
        emit error(tr("The draft is unavailable."));
        return;
    }
    const auto data=file.readAll();
    if (file.error()!=QFile::NoError || !data.isValidUtf8()) {
        emit error(tr("Cannot read the draft."));
        return;
    }
    clear();
    emit replaceText(QString::fromUtf8(data));
    m_doc->clearUndoRedoStacks();
    m_doc->setModified(true);
    draft=path;
    lock=std::move(guard);
    available.removeAll(path);
    emit draftsChanged();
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

int FDSRoot::lineStart(int line) const
{
    if (!m_doc || line < 1 || line > m_doc->blockCount())
        return -1;
    return m_doc->findBlockByNumber(line - 1).position();
}

int FDSRoot::lineAt(int pos) const
{
    return m_doc ? m_doc->findBlock(pos).blockNumber() + 1 : 1;
}

QVariantMap FDSRoot::complete(int pos) const
{
    return m_doc ? Edit::complete(*m_doc, pos) : QVariantMap{};
}

int FDSRoot::replaceAll(const QString &query, const QString &replacement)
{
    return m_doc ? Edit::replaceAll(*m_doc, query, replacement) : 0;
}

int FDSRoot::replaceRange(int start, int end, const QString &text)
{
    if (!m_doc || start < 0 || end < start || end >= m_doc->characterCount())
        return -1;
    QTextCursor cursor(m_doc);
    cursor.setPosition(start);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    cursor.insertText(text);
    return cursor.position();
}

QVariantMap FDSRoot::inspect(int start, int end) const
{
    return m_doc ? Edit::inspect(*m_doc, start, end) : QVariantMap{};
}

QString FDSRoot::applyCoordinates(const QVariantMap &snapshot, const QStringList &values)
{
    return m_doc ? Edit::applyCoordinates(*m_doc, snapshot, values) : tr("No document");
}

QVariantMap FDSRoot::changeObjects(const QVariantMap &request)
{
    if (!m_doc)
        return {{"error", "No document"}};
    return Edit::changeObjects(*m_doc, request);
}

QVariantMap FDSRoot::materials(int cursor) const
{
    return m_doc ? Edit::materials(*m_doc, cursor) : QVariantMap{};
}

QVariantMap FDSRoot::saveMaterial(const QVariantMap &request)
{
    return m_doc ? Edit::saveMaterial(*m_doc, request) : QVariantMap{{"error","No document"}};
}
