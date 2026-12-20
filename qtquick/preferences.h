#pragma once
#include <QObject>
#include <QSettings>
#include <QTranslator>
#include <QUrl>
#include <QVariantMap>

class Preferences : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QString effective READ effective NOTIFY languageChanged)
    Q_PROPERTY(QString systemName READ systemName CONSTANT)
    Q_PROPERTY(bool dark READ dark WRITE setDark NOTIFY darkChanged)
    Q_PROPERTY(QStringList recent READ recent NOTIFY recentChanged)
public:
    Preferences();
    QString language() const { return choice; }
    QString effective() const { return code; }
    QString systemName() const;
    void setLanguage(const QString &value);
    bool dark() const { return night; }
    void setDark(bool enabled);
    QStringList recent() const { return files; }
    Q_INVOKABLE void remember(const QUrl &file);
    Q_INVOKABLE void clearRecent();
    Q_INVOKABLE void saveView(const QUrl &file,const QVariantMap &state);
    Q_INVOKABLE QVariantMap loadView(const QUrl &file) const;
signals:
    void languageChanged();
    void darkChanged();
    void recentChanged();
private:
    QSettings settings{"QFDSedit","QFDSedit"};
    QTranslator base, declarative, app;
    QString choice,code;
    bool night=false;
    QStringList files;
};
