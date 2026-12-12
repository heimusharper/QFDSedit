#include "fdsscene.h"
#include <QtConcurrentRun>
#include <QColor>
#include <QRegularExpression>
#include <QVector3D>
#include <algorithm>
#include <cmath>

FdsScene::FdsScene(QObject *parent) : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(110);
    connect(&m_timer, &QTimer::timeout, this, &FdsScene::refresh);
    connect(&m_worker, &QFutureWatcher<QVariantMap>::finished, this, [this] {
        m_busy = false;
        const auto result = m_worker.result();
        if (result != m_scene) {
            m_scene = result;
            emit sceneChanged();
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
        if ((removed || added) && !m_timer.isActive())
            m_timer.start();
    });
    refresh();
}

void FdsScene::refresh()
{
    if (!m_document)
        return;
    m_dirty = m_busy;
    if (!m_busy) {
        m_busy = true;
        m_worker.setFuture(QtConcurrent::run(&FdsScene::parse, m_document->toPlainText()));
    }
}

namespace {
using Fields = QHash<QString, QString>;
struct Shape {
    QString kind;
    QVector3D low, high;
    QColor color;
    QString surface;
    bool removable = true;
};

// Peel off up to six disjoint slabs surrounding the intersection.
void subtractHole(const Shape &box, const Shape &hole, QList<Shape> &out)
{
    for (int i = 0; i < 3; ++i) {
        if (qMin(box.high[i], hole.high[i]) <= qMax(box.low[i], hole.low[i])) {
            out.append(box);
            return;
        }
    }
    Shape core = box;
    for (int i = 0; i < 3; ++i) {
        if (core.low[i] < hole.low[i]) {
            Shape slab = core;
            slab.high[i] = hole.low[i];
            out.append(slab);
            core.low[i] = hole.low[i];
        }
        if (core.high[i] > hole.high[i]) {
            Shape slab = core;
            slab.low[i] = hole.high[i];
            out.append(slab);
            core.high[i] = hole.high[i];
        }
    }
}

QList<float> numbers(QString value, int count)
{
    static const QRegularExpression separator(R"([,\s]+)");
    const auto parts = value.replace('D', 'E', Qt::CaseInsensitive).split(separator, Qt::SkipEmptyParts);
    if (parts.size() != count)
        return {};
    QList<float> result;
    for (const auto &part : parts) {
        bool ok;
        const float n = part.toFloat(&ok);
        if (!ok || !std::isfinite(n) || std::abs(n) > 1e15f)
            return {};
        result.append(n);
    }
    return result;
}

QColor colorOf(const Fields &fields)
{
    const auto rgb = numbers(fields.value("RGB"), 3);
    if (!rgb.isEmpty() && std::all_of(rgb.begin(), rgb.end(), [](float v) {
            return v >= 0 && v <= 255 && std::floor(v) == v;
        }))
        return QColor(int(rgb[0]), int(rgb[1]), int(rgb[2]));
    return QColor(fields.value("COLOR").remove(' '));
}
}

QVariantMap FdsScene::parse(const QString &source)
{
    // Match strings before delimiters so quoted !, / and assignments remain data.
    static const QRegularExpression tokens(
        R"re('(?:[^'\n]|'')*'?|"(?:[^"\n]|"")*"?|![^\n]*|&(\w+)|/|\b([A-Za-z_]\w*)\s*=)re");
    QList<Shape> shapes;
    QHash<QString, QColor> surfaces;
    Fields fields;
    QString kind, key, value;
    int skipped = 0;
    auto finishField = [&] {
        if (!key.isEmpty()) {
            value = value.trimmed();
            while (value.endsWith(','))
                value.chop(1);
            fields.insert(key, value.trimmed());
        }
        key.clear();
        value.clear();
    };
    auto finishRecord = [&] {
        if (kind == "SURF") {
            if (fields.contains("ID"))
                surfaces.insert(fields.value("ID"), colorOf(fields));
            return;
        }
        if (kind != "MESH" && kind != "OBST" && kind != "HOLE" &&
            kind != "VENT" && kind != "DEVC")
            return;
        const bool point = kind == "DEVC" && fields.contains("XYZ");
        const auto coords = point ? numbers(fields.value("XYZ"), 3) : numbers(fields.value("XB"), 6);
        if (coords.isEmpty()) {
            ++skipped;
            return;
        }
        Shape shape{kind, {}, {}, colorOf(fields), fields.value("SURF_ID")};
        for (int i = 0; i < 3; ++i) {
            float a = coords[point ? i : 2*i], b = coords[point ? i : 2*i+1];
            shape.low[i] = qMin(a,b);
            shape.high[i] = qMax(a,b);
        }
        const auto removable = fields.value("PERMIT_HOLE").toUpper().remove('.');
        shape.removable = removable != "FALSE" && removable != "F";
        shapes.append(shape);
    };
    auto it = tokens.globalMatch(source);
    qsizetype end = 0;
    while (it.hasNext()) {
        const auto m = it.next();
        if (!key.isEmpty())
            value += QStringView(source).mid(end, m.capturedStart() - end);
        end = m.capturedEnd();
        const auto token = m.capturedView();
        if (token.startsWith('&')) {
            if (!kind.isEmpty())
                ++skipped;
            kind = m.captured(1).toUpper();
            fields.clear();
            key.clear();
            value.clear();
        } else if (kind.isEmpty()) {
            continue;
        } else if (token == u"/") {
            finishField();
            finishRecord();
            if (kind == "TAIL")
                break;
            kind.clear();
        } else if (m.hasCaptured(2)) {
            finishField();
            key = m.captured(2).toUpper();
        } else if (token.startsWith('!')) {
            value += ' ';
        } else if (!key.isEmpty()) {
            value += token.sliced(1, qMax<qsizetype>(0, token.size()-2));
        }
    }
    if (!kind.isEmpty() && kind != "TAIL")
        ++skipped;

    QVector3D lo, hi;
    if (!shapes.isEmpty()) {
        lo = shapes.first().low;
        hi = shapes.first().high;
    }
    for (const auto &s : shapes)
        for (int i = 0; i < 3; ++i) {
            lo[i] = qMin(lo[i], s.low[i]);
            hi[i] = qMax(hi[i], s.high[i]);
        }

    // FDS Z points up. Fit the bounding sphere into a 300-unit scene.
    const auto center = (lo + hi) / 2;
    const auto span = hi - lo;
    const float factor = span.length() > 1e-10f ? 300.f / span.length() : 1.f;
    QVariantList parts;
    auto add = [&](QVector3D p, QVector3D size, QColor color, bool sphere = false) {
        p = (p - center) * factor;
        parts.append(QVariantMap{
            {"pos", QVector3D(p.x(), p.z(), -p.y())},
            {"scale", QVector3D(size.x(), size.z(), size.y()) / 100.f},
            {"tint", color}, {"sphere", sphere}});
    };
    QList<Shape> holes, visible;
    for (const auto &shape : shapes)
        if (shape.kind == "HOLE")
            holes.append(shape);
    for (const auto &shape : shapes) {
        if (shape.kind != "OBST" || !shape.removable || holes.isEmpty()) {
            visible.append(shape);
            continue;
        }
        QList<Shape> fragments{shape};
        for (const auto &hole : holes) {
            QList<Shape> next;
            for (const auto &fragment : fragments)
                subtractHole(fragment, hole, next);
            fragments.swap(next);
            if (fragments.isEmpty())
                break;
        }
        visible.append(fragments);
    }
    for (const auto &s : visible) {
        auto size = (s.high - s.low) * factor;
        const auto mid = (s.low + s.high) / 2;
        if (s.kind == "MESH" || s.kind == "HOLE") {
            const QColor line(s.kind == "MESH" ? "#7498bf" : "#ff7659");
            for (int i = 0; i < 3; ++i) {
                QVector3D bar(0.85f, 0.85f, 0.85f);
                bar[i] = qMax(bar[i], size[i]);
                for (int j = 0; j < 4; ++j) {
                    auto p = mid;
                    for (int k = 0; k < 2; ++k) {
                        const int axis = (i+k+1)%3;
                        p[axis] = (j & (1<<k)) ? s.high[axis] : s.low[axis];
                    }
                    add(p, bar, line);
                }
            }
        } else {
            QColor color = s.color.isValid() ? s.color : surfaces.value(s.surface);
            const bool point = s.kind == "DEVC" && size.isNull();
            if (!color.isValid())
                color = QColor(s.kind == "DEVC" ? "#ffc456" :
                               s.kind == "VENT" ? "#27d3c4" : "#abbdd4");
            for (int i = 0; i < 3; ++i)
                size[i] = point ? 6.f : qMax(size[i], s.kind == "VENT" ? 0.9f : 0.35f);
            add(mid, size, color, point);
        }
    }
    return {{"parts", parts}, {"count", int(shapes.size())}, {"skipped", skipped},
            {"span", span}};
}

