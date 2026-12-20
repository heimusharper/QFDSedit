#pragma once
#include <QTextDocument>
#include <QVariantMap>

namespace Edit {
QVariantMap materials(const QTextDocument &doc, int cursor);
QVariantMap saveMaterial(QTextDocument &doc, const QVariantMap &request);
QVariantMap changeObjects(QTextDocument &doc, const QVariantMap &request);
QVariantMap inspect(const QTextDocument &doc, int start, int end);
QString applyCoordinates(QTextDocument &doc, const QVariantMap &snapshot, const QStringList &values);
QVariantMap complete(const QTextDocument &doc, int pos);
int replaceAll(QTextDocument &doc, const QString &query, const QString &replacement);
}
