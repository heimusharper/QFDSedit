#pragma once
#include "fdsdocument.h"
#include <QVariantMap>

namespace Fds {
QVariantMap intersections(const QVariantMap &scene, double tolerance);
QVariantMap section(const QVariantMap &scene, double low, double high,
                    bool roof, bool exterior, bool grid, bool splitAlpha = false);
QVariantMap buildScene(const Document &document);
QVariantMap preview(const QString &source);
}
