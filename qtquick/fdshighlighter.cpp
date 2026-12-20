#include "fdshighlighter.h"
#include <QRegularExpression>
#include <QTextDocument>

FDSHighlighter::FDSHighlighter(QTextDocument *doc): QSyntaxHighlighter(doc) {}

void FDSHighlighter::highlightBlock(const QString &text)
{
    // A namelist can span several lines. Only an unquoted slash ends it.
    static const QRegularExpression token(
        R"fds((&[A-Z][A-Z0-9_]*)|('(?:[^']|'')*'?|"(?:[^"]|"")*"?)|(!.*)|(/)|(\b[A-Z_]\w*(?=\s*(?:\([^)]*\)\s*)?=))|(\.(?:TRUE|FALSE|T|F)\.|\b(?:TRUE|FALSE|T|F)\b)|((?<![\w.])[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[ED][+-]?\d+)?(?![\w.])))fds",
        QRegularExpression::CaseInsensitiveOption);
    const QColor comment(dark?"#90b99d":"#607568");
    bool inside = previousBlockState() == 1;
    int start = 0;
    auto matches = token.globalMatch(text);
    while (matches.hasNext()) {
        const auto match = matches.next();
        const int pos = match.capturedStart();
        const int len = match.capturedLength();
        const int group = match.lastCapturedIndex();
        if (group == 3) {
            setFormat(pos, len, comment);
            break;
        }
        if (group == 1) {
            if (!inside)
                setFormat(start, pos - start, comment);
            inside = true;
        }
        if (!inside)
            continue;
        switch (group) {
        case 1:
        case 4:
            setFormat(pos, len, QColor(dark?"#d8a2ff":"#7434aa"));
            if (group == 4) {
                inside = false;
                start = pos + len;
            }
            break;
        case 2: setFormat(pos, len, QColor(dark?"#85e5ac":"#087244")); break;
        case 5: setFormat(pos, len, QColor(dark?"#73befc":"#005bad")); break;
        case 6: setFormat(pos, len, QColor(dark?"#fa88c1":"#ae245d")); break;
        case 7: setFormat(pos, len, QColor(dark?"#ffac75":"#a34409")); break;
        }
    }
    if (!inside)
        setFormat(start, text.size() - start, comment);
    setCurrentBlockState(inside ? 1 : 0);
}
