#include <QCoreApplication>
#include "fdsdocument.h"
#include <QRegularExpression>
#include <utility>

namespace Fds {
Document parse(const QString &source)
{
    // Match strings and comments before delimiters. Keep array indices in the key.
    static const QRegularExpression tokens(
        R"re('(?:[^'\n]|'')*'?|"(?:[^"\n]|"")*"?|![^\n]*|&(\w+)|/|\b([A-Za-z_]\w*)(?:\s*\(([\d,:+\s-]+)\))?\s*=)re");
    Document doc;
    Record record;
    QString key, value;
    int keyLine = 1;
    qsizetype valueStart = 0, fieldStart = 0;
    auto finishField = [&](qsizetype limit) {
        if (key.isEmpty())
            return;
        if (record.kind == "MATL" || record.kind == "SURF" || key.startsWith("SURF_ID"))
            record.assignments.append({key, fieldStart, valueStart, limit});
        if (key == "ID") {
            record.idStart = record.idStart == -1 ? valueStart : -2;
            record.idEnd = limit;
        }
        if (key == "XYZ" || key == "XB" || key.startsWith("XB(") || key.startsWith("XYZ("))
            record.coordinates.append({key, valueStart, limit});
        value = value.trimmed();
        while (value.endsWith(','))
            value.chop(1);
        if (key == "RGB" && record.fields.contains(key))
            doc.diagnostics.append({keyLine, "&" + record.kind + QCoreApplication::translate("Model"," duplicate RGB; preview uses last value"),
                "Preview", QCoreApplication::translate("Model","Keep a single RGB assignment with the intended colour."),record.start});
        record.fields.insert(key, value.trimmed());
        key.clear();
        value.clear();
    };
    auto incomplete = [&] {
        if (!record.kind.isEmpty()) {
            doc.incomplete=true;
            doc.diagnostics.append({record.line, "&" + record.kind + QCoreApplication::translate("Model"," missing /")});
        }
    };
    auto it = tokens.globalMatch(source);
    qsizetype end = 0;
    int line = 1;
    const QStringView input(source);
    while (it.hasNext()) {
        const auto m = it.next();
        auto gap = input.mid(end, m.capturedStart() - end);
        line += gap.count(u'\n');
        if (!key.isEmpty())
            value += gap;
        end = m.capturedEnd();
        const auto token = m.capturedView();
        if (token.startsWith('&')) {
            incomplete();
            record = {m.captured(1).toUpper(), {}, m.capturedStart(), 0, line};
            key.clear();
            value.clear();
        } else if (!record.kind.isEmpty()) {
            if (token == u"/") {
                finishField(m.capturedStart());
                record.end = end;
                const bool tail = record.kind == "TAIL";
                doc.records.append(std::move(record));
                record = {};
                if (tail)
                    break;
            } else if (m.hasCaptured(2)) {
                finishField(m.capturedStart());
                valueStart = m.capturedEnd();
                fieldStart = m.capturedStart();
                keyLine = line;
                key = m.captured(2).toUpper();
                if (m.hasCaptured(3))
                    key += "(" + m.captured(3).simplified().remove(' ') + ")";
            } else if (!key.isEmpty()) {
                if (token.startsWith('!')) {
                    value += ' ';
                } else {
                    const QChar quote = token.front();
                    const bool closed = token.size() > 1 && token.back() == quote;
                    auto text = token.mid(1, token.size() - (closed ? 2 : 1)).toString();
                    text.replace(QString(2, quote), QString(quote));
                    value += text;
                    if (closed && !text.trimmed().isEmpty() && (key.startsWith("SURF_ID") ||
                        key.startsWith("MATL_ID") || key.startsWith("PROP_ID") || key.startsWith("RAMP_")))
                        record.references.append({key, text.trimmed(), line});
                }
            }
        }
        line += token.count(u'\n');
    }
    incomplete();
    return doc;
}
}
