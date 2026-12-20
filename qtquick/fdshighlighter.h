#pragma once

#include <QSyntaxHighlighter>

class FDSHighlighter final : public QSyntaxHighlighter
{
public:
    explicit FDSHighlighter(QTextDocument *document);
    void setNight(bool value) { if (dark!=value) { dark=value; rehighlight(); } }
private:
    bool dark=false;

protected:
    void highlightBlock(const QString &text) override;
};
