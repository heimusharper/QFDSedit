#include "preferences.h"
#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QFileInfo>

static QString automaticLanguage()
{
    for (const auto &tag : QLocale::system().uiLanguages()) {
        const auto language=QLocale(tag).language();
        if (language==QLocale::Russian) return "ru";
        if (language==QLocale::English) return "en";
    }
    return "en";
}

Preferences::Preferences()
{
    files=settings.value("ui/recent").toStringList();
    night=settings.value("ui/dark",false).toBool();
    const auto path=QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    const bool hasBase=base.load("qtbase_ru",path);
    const bool hasDeclarative=declarative.load("qtdeclarative_ru",path);
    Q_UNUSED(hasBase);
    Q_UNUSED(hasDeclarative);
    if (!app.load(":/i18n/qfdsedit_ru.qm"))
        qWarning("Cannot load Russian catalogue");
    setLanguage(settings.value("ui/language","system").toString());
}

QString Preferences::systemName() const
{
    return automaticLanguage()=="ru" ? "Русский" : "English";
}

void Preferences::setLanguage(const QString &value)
{
    const QString next=(value=="en" || value=="ru") ? value : "system";
    if (choice==next) return;
    choice=next;
    const auto resolved=choice=="system" ? automaticLanguage() : choice;
    if (code!=resolved) {
        if (code=="ru") {
            QCoreApplication::removeTranslator(&app);
            QCoreApplication::removeTranslator(&declarative);
            QCoreApplication::removeTranslator(&base);
        }
        code=resolved;
        if (code=="ru") {
            if (!base.isEmpty()) QCoreApplication::installTranslator(&base);
            if (!declarative.isEmpty()) QCoreApplication::installTranslator(&declarative);
            QCoreApplication::installTranslator(&app);
        }
    }
    settings.setValue("ui/language",choice);
    settings.sync();
    emit languageChanged();
}

void Preferences::setDark(bool enabled)
{
    if (night==enabled) return;
    night=enabled;
    settings.setValue("ui/dark",night);
    emit darkChanged();
}

static QString viewKey(const QString &path)
{
    return "views/"+QString::fromLatin1(path.toUtf8().toBase64(QByteArray::Base64UrlEncoding));
}

void Preferences::remember(const QUrl &file)
{
    if (!file.isLocalFile()) return;
    const auto path=QFileInfo(file.toLocalFile()).absoluteFilePath();
    files.removeAll(path);
    files.prepend(path);
    while (files.size()>10) settings.remove(viewKey(files.takeLast()));
    settings.setValue("ui/recent",files);
    emit recentChanged();
}

void Preferences::clearRecent()
{
    files.clear();
    settings.remove("ui/recent");
    settings.remove("views");
    emit recentChanged();
}

void Preferences::saveView(const QUrl &file,const QVariantMap &state)
{
    if (files.contains(file.toLocalFile())) settings.setValue(viewKey(file.toLocalFile()),state);
}

QVariantMap Preferences::loadView(const QUrl &file) const
{
    if (!file.isLocalFile()) return {};
    return settings.value(viewKey(file.toLocalFile())).toMap();
}
