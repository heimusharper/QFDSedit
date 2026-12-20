#include "fdsscene.h"
#include <QtConcurrentRun>
#include "core/geometry.h"

FdsScene::FdsScene(QObject *parent) : QObject(parent)
{
    m_timer.setSingleShot(true);

    connect(&m_timer, &QTimer::timeout, this, &FdsScene::refresh);
    connect(&m_worker, &QFutureWatcher<QVariantMap>::finished, this, [this] {
        m_busy = false;
        const auto result = m_worker.result();
        if (m_runningRevision == m_revision && result != m_scene) {
            m_scene = result;
            emit sceneChanged();
        }
        if (m_runningRevision == m_revision) {
            m_publishedRevision = m_revision;
            emit currentChanged();
        }
        if (m_dirty)
            refresh();
    });
}

void FdsScene::attach(QQuickTextDocument *document)
{
    if (!document || m_document)
        return;
    m_document = document->textDocument();
    connect(m_document, &QTextDocument::contentsChange, this, [this](int, int removed, int added) {
        if (!removed && !added)
            return;
        ++m_revision;
        emit currentChanged();
        // Coalesce a stream of single keystrokes, but do not delay a load,
        // paste, or completed replacement until the typing timer expires.
        if (added>1 || removed>1 || (added && removed))
            m_timer.start(0);
        else if (!m_timer.isActive())
            m_timer.start(110);
    });
    refresh();
}

void FdsScene::refresh()
{
    if (!m_document)
        return;
    m_dirty = m_busy;
    if (!m_busy) {
        m_timer.stop();
        m_runningRevision = m_revision;
        m_busy = true;
        m_worker.setFuture(QtConcurrent::run(&Fds::preview, m_document->toPlainText()));
    }
}

QVariantMap FdsScene::section(double low, double high, bool roof, bool exterior, bool grid, bool splitAlpha) const
{
    return Fds::section(m_scene, low, high, roof, exterior, grid, splitAlpha);
}

QVariantMap FdsScene::intersections(double tolerance) const
{
    return Fds::intersections(m_scene, tolerance);
}
