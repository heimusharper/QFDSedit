#include "edit.h"
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>

QVariantMap Edit::complete(const QTextDocument &doc, int pos)
{
    static const QMap<QString, QString> keys = {
        {"HEAD", "CHID TITLE"}, {"TIME", "T_END T_BEGIN DT"},
        {"MESH", "IJK XB ID MULT_ID"}, {"OBST", "XB ID SURF_ID SURF_IDS SURF_ID6 RGB COLOR PERMIT_HOLE MULT_ID"},
        {"HOLE", "XB ID MULT_ID"}, {"VENT", "XB ID SURF_ID MB RGB COLOR"},
        {"DEVC", "ID XYZ XB QUANTITY IOR SETPOINT PROP_ID"},
        {"SURF", "ID COLOR RGB MATL_ID THICKNESS HRRPUA TMP_FRONT VEL"},
        {"SLCF", "QUANTITY PBX PBY PBZ VECTOR"}, {"BNDF", "QUANTITY"},
        {"MATL", "ID DENSITY CONDUCTIVITY SPECIFIC_HEAT"},
        {"MULT", "ID DX DY DZ I_UPPER J_UPPER K_UPPER"}, {"TAIL", ""}
    };
    const auto block = doc.findBlock(pos);
    if (!block.isValid())
        return {};
    // Scan backwards across continuation lines, ignoring quoted delimiters.
    static const QRegularExpression token(R"re('(?:[^']|'')*'?|"(?:[^"]|"")*"?|!.*|&\w*|/)re");
    static const QRegularExpression word(R"(&?\w*$)");
    const auto line = block.text().left(pos - block.position());
    const auto prefix = word.match(line).captured().toUpper();
    QString context;
    for (auto b = block; b.isValid(); b = b.previous()) {
        const auto text = b == block ? line : b.text();
        auto it = token.globalMatch(text);
        while (it.hasNext()) {
            const auto part = it.next().captured();
            if (part.startsWith('&') || part == "/")
                context = part.toUpper();
            else if (b == block && (part.startsWith('!') || part.size() == 1 || part.back() != part.front()))
                return {};
        }
        if (!context.isEmpty())
            break;
    }
    QStringList choices;
    if (prefix.startsWith('&')) {
        for (auto it = keys.cbegin(); it != keys.cend(); ++it)
            if (it.key().startsWith(prefix.mid(1)))
                choices << "&" + it.key() + (it.key() == "TAIL" ? " /" : " ");
    } else {
        const auto names = keys.value(context.mid(1)).split(' ', Qt::SkipEmptyParts);
        for (const auto &name : names)
            if (name.startsWith(prefix))
                choices << name + "=";
    }
    int end = pos;
    while (doc.characterAt(end).isLetterOrNumber() || doc.characterAt(end) == '_')
        ++end;
    if (!prefix.startsWith('&') && doc.characterAt(end) == '=')
        ++end;
    return {{"start", pos - prefix.size()}, {"end", end}, {"choices", choices}};
}

int Edit::replaceAll(QTextDocument &doc, const QString &query, const QString &replacement)
{
    if (query.isEmpty() || query == replacement)
        return 0;
    QTextCursor batch(&doc);
    batch.beginEditBlock();
    int count = 0, pos = 0;
    while (true) {
        auto match = doc.find(query, pos, QTextDocument::FindCaseSensitively);
        if (match.isNull())
            break;
        match.insertText(replacement);
        pos = match.position();
        ++count;
    }
    batch.endEditBlock();
    return count;
}
