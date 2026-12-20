#include <QCoreApplication>
#include "geometry.h"
#include <QColor>
#include <QRegularExpression>
#include <QVector3D>
#include <algorithm>
#include <cmath>
#include <QSet>
#include <utility>

namespace {
using Fields = QHash<QString, QString>;
struct Shape {
    QString kind;
    QVector3D low, high;
    QColor color;
    QString surface;
    qsizetype start, end;
    bool removable = true;
    QString id, group;
    float alpha = -1;
    int line = 0;
    QVector3D cells;
    bool roof = false, exterior = false, fire = false;
};

bool overlaps(const Shape &box, const Shape &hole)
{
    for (int i = 0; i < 3; ++i) {
        if (qMin(box.high[i], hole.high[i]) <= qMax(box.low[i], hole.low[i]))
            return false;
    }
    return true;
}

// Peel off up to six disjoint slabs surrounding the intersection.
void subtractHole(const Shape &box, const Shape &hole, QList<Shape> &out)
{
    if (!overlaps(box, hole)) {
        out.append(box);
        return;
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

QVariantMap Fds::preview(const QString &source)
{
    return buildScene(parse(source));
}

QVariantMap Fds::buildScene(const Document &document)
{
    QList<Shape> shapes;
    QHash<QString, QColor> surfaces;
    QHash<QString, float> opacity;
    QSet<QString> burners;
    static const QRegularExpression suffix("_[0-9]+$");
    static const QRegularExpression floorName("^Floor[0-9]+$", QRegularExpression::CaseInsensitiveOption);
    auto alpha = [](const Fields &f) {
        const auto values = numbers(f.value("TRANSPARENCY"), 1);
        return values.isEmpty() ? -1.f : qBound(0.f, values.front(), 1.f);
    };
    auto issues = document.diagnostics;
    for (const auto &record : document.records) {
        const auto &kind = record.kind;
        const auto &fields = record.fields;
        if (kind == "GEOM" || kind == "MULT") {
            issues.append({record.line, "&" + kind + QCoreApplication::translate("Model"," unsupported in preview")});
            continue;
        }
        if (kind == "SURF") {
            if (fields.contains("ID")) {
                const auto id = fields.value("ID");
                surfaces.insert(id, colorOf(fields));
                opacity.insert(id, alpha(fields));
                if (fields.contains("HRRPUA") || fields.contains("MLRPUA"))
                    burners.insert(id);
            }
            continue;
        }
        if (kind != "MESH" && kind != "OBST" && kind != "HOLE" &&
            kind != "VENT" && kind != "DEVC")
            continue;
        const bool point = kind == "DEVC" && fields.contains("XYZ");
        const auto coords = point ? numbers(fields.value("XYZ"), 3) : numbers(fields.value("XB"), 6);
        if (coords.isEmpty()) {
            issues.append({record.line, "&" + kind + (point ? QCoreApplication::translate("Model"," invalid XYZ") : QCoreApplication::translate("Model"," invalid XB"))});
            continue;
        }
        Shape shape{kind, {}, {}, colorOf(fields), fields.value("SURF_ID"), record.start, record.end};
        for (int i = 0; i < 3; ++i) {
            float a = coords[point ? i : 2*i], b = coords[point ? i : 2*i+1];
            shape.low[i] = qMin(a,b);
            shape.high[i] = qMax(a,b);
        }
        shape.id = fields.value("ID");
        shape.group = QString(shape.id).remove(suffix);
        shape.line = record.line;
        shape.alpha = alpha(fields);
        shape.roof = shape.surface.compare("Roof", Qt::CaseInsensitive) == 0
                  || shape.group.startsWith("Roof", Qt::CaseInsensitive);
        shape.exterior = shape.surface.compare("ExtWall", Qt::CaseInsensitive) == 0
                      || shape.group.startsWith("WallExt", Qt::CaseInsensitive);
        if (kind == "MESH") {
            const auto cells = numbers(fields.value("IJK"), 3);
            if (cells.size() == 3 && std::all_of(cells.cbegin(), cells.cend(),
                    [](float x){ return x >= 1 && x <= 10000000 && std::floor(x) == x; }))
                shape.cells = QVector3D(cells[0], cells[1], cells[2]);
        }
        const auto removable = fields.value("PERMIT_HOLE").toUpper().remove('.');
        shape.removable = removable != "FALSE" && removable != "F";
        shapes.append(shape);
    }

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
    QVariantList parts, objects, meshes, floors, solids;
    QMap<float, QString> levels;
    for (auto &s : shapes) {
        s.fire = burners.contains(s.surface);
        if (s.alpha < 0)
            s.alpha = opacity.value(s.surface, -1);
        if (s.kind == "OBST" && floorName.match(s.group).hasMatch())
            levels.insert(s.low.z(), s.group);
        if (!s.cells.isNull())
            meshes.append(QVariantMap{{"low", s.low}, {"high", s.high}, {"cells", s.cells}});
        objects.append(QVariantMap{{"minimum", s.low}, {"kind", s.kind}, {"id", s.id}, {"group", s.group},
                       {"start", s.start}, {"end", s.end}, {"line", s.line}, {"fire", s.fire},
                       {"roof", s.roof}, {"exterior", s.exterior},
                       {"low", s.low.z()}, {"high", s.high.z()},
                       {"target", ((s.low + s.high) / 2 - center) * factor}});
    }
    for (auto it = levels.cbegin(); it != levels.cend(); ++it) {
        const auto next = std::next(it);
        floors.append(QVariantMap{{"name", it.value()}, {"low", it.key()},
                       {"high", next == levels.cend() ? hi.z() : next.key()}});
    }
    auto add = [&](const Shape &shape, QVector3D p, QVector3D size, QColor color, bool sphere = false) {
        const bool wire = shape.kind == "MESH" || shape.kind == "HOLE"
                       || (shape.kind == "VENT" && shape.surface == "OPEN");
        const auto lower = wire ? p.z() - size.z() / (2 * factor) : shape.low.z();
        const auto upper = wire ? p.z() + size.z() / (2 * factor) : shape.high.z();
        if (!wire && shape.alpha >= 0)
            color.setAlphaF(shape.alpha);
        p = (p - center) * factor;
        parts.append(QVariantMap{
            {"pos", QVector3D(p.x(), p.z(), -p.y())},
            {"scale", QVector3D(size.x(), size.z(), size.y()) / 100.f},
            {"start", shape.start}, {"end", shape.end}, {"kind", shape.kind},
            {"low", lower}, {"high", upper}, {"roof", shape.roof}, {"exterior", shape.exterior},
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
            // Every fragment lies inside the original obstacle.
            if (!overlaps(shape, hole))
                continue;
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
        if (s.kind == "OBST")
            solids.append(QVariantMap{{"a", s.low}, {"b", s.high}, {"start",s.start}});
        auto size = (s.high - s.low) * factor;
        const auto mid = (s.low + s.high) / 2;
        // Open domain faces must not obscure the model or intercept interior picks.
        if (s.kind == "VENT" && s.surface == "OPEN") {
            for (int axis = 0; axis < 3; ++axis) {
                if (size[axis] <= 0)
                    continue;
                QVector3D bar(0.65f, 0.65f, 0.65f);
                bar[axis] = size[axis];
                for (int other = 0; other < 3; ++other) {
                    if (axis == other || size[other] <= 0)
                        continue;
                    for (float edge : {s.low[other], s.high[other]}) {
                        auto p = mid;
                        p[other] = edge;
                        add(s, p, bar, QColor("#27d3c4"));
                    }
                }
            }
        } else if (s.kind == "MESH" || s.kind == "HOLE") {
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
                    add(s, p, bar, line);
                }
            }
        } else {
            QColor color = s.color.isValid() ? s.color : surfaces.value(s.surface);
            const bool point = s.kind == "DEVC" && size.isNull();
            if (!color.isValid() && s.group.startsWith("Floor", Qt::CaseInsensitive))
                color = QColor("#485f79");
            if (!color.isValid())
                color = QColor(s.kind == "DEVC" ? "#ffc456" :
                               s.kind == "VENT" ? "#27d3c4" : "#abbdd4");
            for (int i = 0; i < 3; ++i)
                size[i] = point ? 6.f : qMax(size[i], s.kind == "VENT" ? 0.9f : 0.35f);
            add(s, mid, size, color, point);
        }
    }
    const int skipped = issues.size();
    issues += validateModel(document);
    std::stable_sort(issues.begin(), issues.end(), [](const auto &a, const auto &b) {
        return a.line < b.line;
    });
    QHash<qsizetype,QString> surfaceNames;
    QHash<QString,QVariantList> uses;
    for (const auto &record : document.records) {
        if (record.kind=="SURF" && !record.fields.value("ID").isEmpty())
            surfaceNames.insert(record.start,record.fields.value("ID"));
        if (record.kind=="OBST" || record.kind=="VENT")
            for (const auto &ref : record.references)
                if (ref.key.startsWith("SURF_ID")) uses[ref.id].append(record.start);
    }
    QVariantList diagnostics;
    for (const auto &issue : std::as_const(issues))
        diagnostics.append(QVariantMap{{"line", issue.line}, {"message", issue.message},
            {"related",uses.value(surfaceNames.value(issue.start))},{"category",issue.category},{"advice",issue.advice},{"start",issue.start},{"end",issue.end}});
    return {{"parts", parts}, {"count", int(shapes.size())}, {"skipped", skipped},
            {"diagnostics", diagnostics}, {"span", span}, {"center", center}, {"factor", factor},
            {"solids", solids}, {"objects", objects}, {"meshes", meshes}, {"floors", floors},
            {"minZ", lo.z()}, {"maxZ", hi.z()}};
}
