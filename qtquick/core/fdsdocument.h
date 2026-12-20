#pragma once
#include <QHash>
#include <QList>
#include <QString>

namespace Fds {
struct CoordinateField {
    QString name;
    qsizetype start, end;
};

struct Reference {
    QString key, id;
    int line;
};

struct Assignment { QString key; qsizetype start, value, end; };

struct Record {
    QString kind;
    QHash<QString, QString> fields;
    qsizetype start = 0; // UTF-16 offsets, end is exclusive
    qsizetype end = 0;
    int line = 1;
    QList<CoordinateField> coordinates;
    QList<Reference> references;
    QList<Assignment> assignments;
    qsizetype idStart = -1, idEnd = -1;
};

struct Diagnostic {
    int line;
    QString message;
    QString category = "Preview";
    QString advice;
    qsizetype start = -1;
    qsizetype end = -1;
};

struct Document {
    QList<Record> records;
    bool incomplete=false;
    QList<Diagnostic> diagnostics;
};

QList<Diagnostic> validateModel(const Document &document);
Document parse(const QString &source);
}
