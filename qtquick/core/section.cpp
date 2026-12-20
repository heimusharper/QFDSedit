#include "geometry.h"
#include <QColor>
#include <QVector3D>
#include <cmath>

QVariantMap Fds::section(const QVariantMap &scene, double low, double high,
                         bool roof, bool exterior, bool grid, bool splitAlpha)
{
    const QVector3D center = scene.value("center").value<QVector3D>();
    const float factor = scene.value("factor").toFloat();
    const float bottom = low, top = high;
    QMap<QString, QVariantList> layers;
    const auto parts = scene.value("parts").toList();
    const bool clipping = bottom > scene.value("minZ").toFloat() || top < scene.value("maxZ").toFloat();
    for (const auto &part : parts) {
        auto p = part.toMap();
        if ((!roof && p.value("roof").toBool()) || (!exterior && p.value("exterior").toBool()))
            continue;
        if (clipping) {
            const float a = p.value("low").toFloat(), b = p.value("high").toFloat();
            const float from = qMax(a, bottom), to = qMin(b, top);
            if (from > to || (from == to && a != b))
                continue;
            if (from != a || to != b) {
                auto pos = p.value("pos").value<QVector3D>();
                auto scale = p.value("scale").value<QVector3D>();
                pos.setY(((from + to) / 2 - center.z()) * factor);
                scale.setY((to - from) * factor / 100);
                p["pos"] = pos;
                p["scale"] = scale;
            }
        }
        auto key = p.value("sphere").toBool() ? QStringLiteral("POINT") : p.value("kind").toString();
        // An instanced transparent batch does not write opaque depth.
        if (splitAlpha && p.value("tint").value<QColor>().alphaF() < 1.f)
            key += QStringLiteral("_ALPHA");
        layers[key].append(p);
    }
    // XY grid at the cut plane, with a bounded number of bars for dense meshes.
    QVariantList lines;
    const auto meshes = grid ? scene.value("meshes").toList() : QVariantList{};
    for (const auto &mesh : meshes) {
        const auto m = mesh.toMap();
        const auto a = m.value("low").value<QVector3D>();
        const auto b = m.value("high").value<QVector3D>();
        const auto n = m.value("cells").value<QVector3D>();
        if (top < a.z() || bottom > b.z())
            continue;
        for (int axis = 0; axis < 2; ++axis) {
            const int count = int(n[axis]);
            const int stride = (count + 511) / 512;
            for (int i = 0; ; i = qMin(count, i + stride)) {
                auto mid = (a + b) / 2;
                mid[axis] = a[axis] + (b[axis] - a[axis]) * i / count;
                mid.setZ(qMin(top, b.z()));
                mid = (mid - center) * factor;
                QVector3D size(.19f,.19f,.19f);
                size[axis ? 0 : 2] = (b[1-axis] - a[1-axis]) * factor;
                lines.append(QVariantMap{{"pos", QVector3D(mid.x(), mid.z(), -mid.y())},
                    {"scale", size / 100}, {"start", -2}, {"end", -1},
                    {"tint", QColor(112,201,246,112)}, {"kind","GRID"}});
                if (i == count)
                    break;
            }
        }
    }
    QVariantMap result;
    for (auto it = layers.cbegin(); it != layers.cend(); ++it)
        result.insert(it.key(), it.value());
    if (grid)
        result.insert("GRID", lines);
    return result;
}
