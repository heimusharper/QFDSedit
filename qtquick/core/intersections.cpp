#include "geometry.h"
#include <QVector3D>
#include <QSet>
#include <algorithm>
#include <cmath>

QVariantMap Fds::intersections(const QVariantMap &scene, double tolerance)
{
    struct Box { QVector3D a, b; int start; };
    QList<Box> boxes;
    const auto solids = scene.value("solids").toList();
    for (const auto &solid : solids) {
        const auto m = solid.toMap();
        boxes.append({m["a"].value<QVector3D>(), m["b"].value<QVector3D>(), m["start"].toInt()});
    }
    std::sort(boxes.begin(), boxes.end(), [](const Box &a, const Box &b) { return a.a.x() < b.a.x(); });
    // Work on actual fragments after HOLE subtraction. Report a source pair only once.
    QVariantList pairs;
    QSet<QPair<int, int>> seen;
    const auto limit = qMax(0., tolerance);
    int comparisons = 0;
    for (int i = 0; i < boxes.size(); ++i) {
        const auto &a = boxes.at(i);
        for (int j = i + 1; j < boxes.size(); ++j) {
            const auto &b = boxes.at(j);
            if (b.a.x() >= a.b.x())
                break;
            if (++comparisons > 8000000 || pairs.size() >= 10000)
                return {{"pairs",pairs},{"partial",true}};
            if (a.start == b.start)
                continue;
            QVector3D overlap;
            for (int k = 0; k < 3; ++k)
                overlap[k] = qMin(a.b[k],b.b[k]) - qMax(a.a[k],b.a[k]);
            if (qMin(overlap.x(), qMin(overlap.y(),overlap.z())) <= limit)
                continue;
            const auto key = qMakePair(qMin(a.start,b.start),qMax(a.start,b.start));
            if (seen.contains(key))
                continue;
            seen.insert(key);
            pairs.append(QVariantMap{{"a", key.first}, {"b", key.second}, {"extent", overlap}});
        }
    }
    return {{"pairs", pairs}, {"partial", false}};
}
