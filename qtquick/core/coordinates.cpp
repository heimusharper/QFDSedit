#include <QCoreApplication>
#include <QSet>
#include <algorithm>
#include "edit.h"
#include "fdsdocument.h"
#include <QRegularExpression>
#include <QTextCursor>
#include <QTextBlock>
#include <cmath>

namespace {
bool number(const QString &text, double &out)
{
    static const QRegularExpression decimal(R"(\A[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eEdD][+-]?\d+)?\z)");
    if (!decimal.match(text).hasMatch())
        return false;
    bool ok = false;
    out = QString(text).replace('D', 'E', Qt::CaseInsensitive).toDouble(&ok);
    return ok && std::isfinite(out) && std::abs(out) <= 1e15;
}

QString validate(const QString &kind, const QStringList &values)
{
    if (values.size() != 3 && values.size() != 6)
        return QCoreApplication::translate("Model","Expected three or six coordinates.");
    double coords[6] = {};
    for (int i = 0; i < values.size(); ++i)
        if (!number(values[i], coords[i]))
            return QCoreApplication::translate("Model","Enter a finite number using a decimal point.");
    if (values.size() == 6) {
        int flat = 0;
        for (int i = 0; i < 6; i += 2) {
            if (coords[i] > coords[i+1])
                return QCoreApplication::translate("Model","Each minimum must be at most its maximum.");
            flat += coords[i] == coords[i+1];
        }
        if (kind == "VENT" && flat != 1)
            return QCoreApplication::translate("Model","A VENT must be flat along exactly one axis.");
        if ((kind == "MESH" || kind == "HOLE") && flat)
            return QCoreApplication::translate("Model","MESH and HOLE need positive dimensions.");
    }
    return {};
}

struct Snapshot {
    QVariantMap fields;
    QList<int> positions;
};

Snapshot read(const QTextDocument &doc, int start, int end)
{
    if (start < 0 || start >= end || end >= doc.characterCount())
        return {};
    QTextCursor cursor(doc.findBlock(start));
    cursor.setPosition(start);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    const auto text = cursor.selectedText().replace(QChar::ParagraphSeparator, '\n');
    const auto parsed = Fds::parse(text);
    if (parsed.records.size() != 1 || !parsed.diagnostics.isEmpty())
        return {};
    const auto &record = parsed.records.first();
    if (record.start != 0 || record.end != text.size() || record.coordinates.size() != 1)
        return {};
    const auto &coord = record.coordinates.first();
    if (coord.name != "XB" && coord.name != "XYZ")
        return {};
    const auto raw = text.mid(coord.start, coord.end - coord.start);
    static const QRegularExpression token(R"(![^\n]*|[^!,\s]+)");
    auto it = token.globalMatch(raw);
    QStringList values;
    Snapshot result;
    while (it.hasNext()) {
        const auto m = it.next();
        if (m.capturedView().startsWith('!'))
            continue;
        double n;
        if (!number(m.captured(), n))
            return {};
        result.positions.append(start + coord.start + m.capturedStart());
        values.append(m.captured());
    }
    if (values.size() != (coord.name == "XB" ? 6 : 3))
        return {};
    result.fields = {{"start", start}, {"end", end}, {"source", text},
                     {"kind", record.kind}, {"key", coord.name}, {"values", values},
                     {"id", record.fields.value("ID")}, {"surface", record.fields.value("SURF_ID")},
                     {"quantity", record.fields.value("QUANTITY")}, {"revision", doc.revision()}};
    return result;
}
}

QVariantMap Edit::inspect(const QTextDocument &doc, int start, int end)
{
    return read(doc, start, end).fields;
}

QString Edit::applyCoordinates(QTextDocument &doc, const QVariantMap &snapshot, const QStringList &values)
{
    const auto current = read(doc, snapshot.value("start").toInt(), snapshot.value("end").toInt());
    const auto old = current.fields.value("values").toStringList();
    if (old.isEmpty() || old.size() != values.size() || current.fields != snapshot)
        return QCoreApplication::translate("Model","The object changed. Select it again.");
    const auto error = validate(current.fields.value("kind").toString(), values);
    if (!error.isEmpty())
        return error;
    if (values == old)
        return {};
    // Edit only numeric tokens, back to front so comments and offsets survive.
    QTextCursor c(&doc);
    c.setPosition(snapshot.value("start").toInt());
    c.beginEditBlock();
    for (int i = old.size() - 1; i >= 0; --i) {
        if (old[i] == values[i])
            continue;
        c.setPosition(current.positions[i]);
        c.setPosition(current.positions[i] + old[i].size(), QTextCursor::KeepAnchor);
        c.insertText(values[i]);
    }
    c.endEditBlock();
    return {};
}

namespace {
QVariantMap failure(const QString &message)
{
    return {{"error", message}};
}

QString quoted(QString text)
{
    return "'" + text.replace("'", "''") + "'";
}

struct Change {
    int start, end;
    QString text;
};
}

QVariantMap Edit::changeObjects(QTextDocument &doc, const QVariantMap &request)
{
    if (request.value("revision", -1).toInt() != doc.revision())
        return failure(QCoreApplication::translate("Model","The document changed. Select the objects again."));
    const auto action = request.value("action").toString();
    const auto values = request.value("values").toStringList();
    const auto source = doc.toPlainText();
    const auto parsed = Fds::parse(source);
    const QStringList types{"OBST","HOLE","VENT","DEVC","MESH"};
    QSet<QString> ids;
    QMap<int, const Fds::Record *> records;
    int insertion = source.size();
    for (const auto &r : parsed.records) {
        if (r.kind == "TAIL")
            insertion = r.start;
        if (types.contains(r.kind))
            records.insert(r.start, &r);
        if (r.fields.contains("ID"))
            ids.insert(r.fields.value("ID").toCaseFolded());
    }
    QList<Change> changes;
    QStringList additions;
    if (action == "create") {
        const auto kind = request.value("kind").toString();
        const auto id = request.value("id").toString().trimmed();
        const auto extra = request.value("extra").toString().trimmed();
        if (!types.contains(kind) || values.size() != (kind == "DEVC" ? 3 : 6))
            return failure(QCoreApplication::translate("Model","Choose a supported geometry type and its coordinates."));
        if (id.isEmpty() || ids.contains(id.toCaseFolded()))
            return failure(QCoreApplication::translate("Model","Enter a unique, non-empty ID."));
        static const QRegularExpression controls("[\\x00-\\x1f\\x7f\\x{2028}\\x{2029}]");
        if (id.contains(controls) || extra.contains(controls))
            return failure(QCoreApplication::translate("Model","Names must fit on one line."));
        const auto error = validate(kind, values);
        if (!error.isEmpty())
            return failure(error);
        QString text = "&" + kind + " ID=" + quoted(id) + (kind == "DEVC" ? ", XYZ=" : ", XB=")
                       + values.join(",");
        if (kind == "MESH") {
            static const QRegularExpression ijk(R"(^[1-9]\d{0,6}(?:,[1-9]\d{0,6}){2}$)");
            if (!ijk.match(extra).hasMatch())
                return failure(QCoreApplication::translate("Model","IJK needs three positive integers, for example 60,40,30."));
            text += ", IJK=" + extra;
        } else if (kind == "DEVC") {
            if (extra.isEmpty())
                return failure(QCoreApplication::translate("Model","Enter a device quantity."));
            text += ", QUANTITY=" + quoted(extra);
        } else if ((kind == "VENT" || kind == "OBST") && !extra.isEmpty()) {
            text += ", SURF_ID=" + quoted(extra);
        }
        additions << text + " /";
    } else {
        const bool remove = action == "delete";
        const bool copy = action == "duplicate";
        if (!remove && !copy && action != "move")
            return failure(QCoreApplication::translate("Model","Unknown action."));
        const auto starts = request.value("starts").toList();
        if (starts.isEmpty())
            return failure(QCoreApplication::translate("Model","Select at least one object."));
        double delta[3] = {};
        if (!remove) {
            if (values.size() != 3)
                return failure(QCoreApplication::translate("Model","Enter three offsets."));
            for (int i = 0; i < 3; ++i)
                if (!number(values[i], delta[i]))
                    return failure(QCoreApplication::translate("Model","Enter a numeric offset for each axis."));
            if (!copy && delta[0] == 0 && delta[1] == 0 && delta[2] == 0)
                return failure(QCoreApplication::translate("Model","Enter a non-zero offset."));
        }
        QSet<int> seen;
        for (const auto &key : starts) {
            bool valid = false;
            const int pos = key.toInt(&valid);
            const auto r = records.value(pos);
            if (!valid || !r || seen.contains(pos))
                return failure(QCoreApplication::translate("Model","Selection is no longer valid."));
            seen.insert(pos);
            if (remove) {
                changes.append({pos, int(r->end), {}});
                continue;
            }
            const auto data = read(doc, pos, r->end);
            if (data.fields.isEmpty())
                return failure(QCoreApplication::translate("Model","Check coordinates on line %1. Nothing changed.").arg(r->line));
            auto text = data.fields.value("source").toString();
            auto coords = data.fields.value("values").toStringList();
            // Replace the ID and the numeric tokens in descending source order.
            QList<Change> edits;
            for (int i = 0; i < coords.size(); ++i) {
                const double offset = delta[coords.size() == 6 ? i / 2 : i];
                if (offset == 0)
                    continue;
                double n = 0;
                if (!number(coords[i], n))
                    return failure(QCoreApplication::translate("Model","Invalid coordinate."));
                const auto next = QString::number(n + offset, 'g', 15);
                const auto at = data.positions[i] - pos;
                edits.append({at, at + int(coords[i].size()), next});
                coords[i] = next;
            }
            const auto error = validate(r->kind, coords);
            if (!error.isEmpty())
                return failure(QCoreApplication::translate("Model","Line %1: %2").arg(r->line).arg(error));
            if (copy) {
                const auto original = r->fields.value("ID", r->kind);
                QString id = original + "_copy";
                for (int n = 2; ids.contains(id.toCaseFolded()); ++n)
                    id = original + "_copy" + QString::number(n);
                ids.insert(id.toCaseFolded());
                if (r->idStart == -1) {
                    const int at = 1 + r->kind.size();
                    edits.append({at, at, " ID=" + quoted(id) + ","});
                } else {
                    if (r->idStart < 0)
                        return failure(QCoreApplication::translate("Model","Cannot copy a record with multiple IDs."));
                    static const QRegularExpression literal(R"re(^\s*('(?:[^']|'')*'|"(?:[^"]|"")*")\s*,?\s*(?:![^\n]*\s*)*$)re");
                    const auto m = literal.match(text.mid(r->idStart-pos, r->idEnd-r->idStart));
                    if (!m.hasMatch())
                        return failure(QCoreApplication::translate("Model","Check the ID on line %1.").arg(r->line));
                    edits.append({int(r->idStart-pos+m.capturedStart(1)),
                                  int(r->idStart-pos+m.capturedEnd(1)), quoted(id)});
                }
            }
            std::sort(edits.begin(), edits.end(), [](const Change &a, const Change &b){ return a.start > b.start; });
            for (const auto &edit : edits)
                text.replace(edit.start, edit.end - edit.start, edit.text);
            if (copy)
                additions << text;
            else
                changes.append({pos, int(r->end), text});
        }
    }

    // Validate the full request before touching the document.
    int start, end;
    if (!additions.isEmpty()) {
        if (parsed.incomplete)
                return failure(QCoreApplication::translate("Model","Close incomplete records before adding objects."));
        const QString prefix = insertion && source[insertion-1] != '\n' ? "\n" : "";
        start = insertion + prefix.size();
        end = start + additions.first().size();
        changes.append({insertion, insertion, prefix + additions.join("\n") + "\n"});
    } else {
        std::sort(changes.begin(), changes.end(), [](const Change &a, const Change &b){ return a.start > b.start; });
        start = changes.last().start;
        end = start + changes.last().text.size();
    }
    QTextCursor cursor(&doc);
    cursor.setPosition(changes.last().start);
    cursor.beginEditBlock();
    for (const auto &change : changes) {
        cursor.setPosition(change.start);
        cursor.setPosition(change.end, QTextCursor::KeepAnchor);
        cursor.insertText(change.text);
    }
    cursor.endEditBlock();
    return {{"start", start}, {"end", end}, {"count", additions.isEmpty() ? changes.size() : additions.size()}};
}
