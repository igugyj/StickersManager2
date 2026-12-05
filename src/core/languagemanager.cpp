#include "languagemanager.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>
#include <QWidget>

namespace
{
constexpr const char *kEnglish = "en";
constexpr const char *kSimplifiedChinese = "zh_CN";

QString appLanguageDir()
{
    return QCoreApplication::applicationDirPath() + "/language";
}

// mtime + size: picks up a rebuilt .qm when the user hits Save & Reload, but
// does not cause a retranslation on every save when nothing changed.
qint64 fileStamp(const QString &path)
{
    const QFileInfo fi(path);
    if (!fi.exists())
        return -1;
    return fi.lastModified().toMSecsSinceEpoch() * 31 + fi.size();
}

bool isChinese(const QString &localeName)
{
    return localeName.startsWith("zh", Qt::CaseInsensitive);
}
} // namespace

LanguageManager &LanguageManager::instance()
{
    static LanguageManager manager;
    return manager;
}

LanguageManager::LanguageManager(QObject *parent)
    : QObject(parent)
{
}

LanguageManager::~LanguageManager()
{
    removeTranslators();
}

QVector<LanguageManager::LanguageInfo> LanguageManager::supportedLanguages()
{
    return {
        {QString::fromLatin1(kEnglish), QStringLiteral("English")},
        {QString::fromLatin1(kSimplifiedChinese), QStringLiteral("简体中文")},
    };
}

QString LanguageManager::nativeName(const QString &code)
{
    for (const LanguageInfo &info : supportedLanguages())
        if (info.code.compare(code, Qt::CaseInsensitive) == 0)
            return info.nativeName;
    return QString::fromLatin1(kEnglish);
}

QString LanguageManager::systemLanguage()
{
    // uiLanguages() follows the Windows display language; QLocale::name() is
    // only a fallback (it reflects the regional format locale).
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &language : uiLanguages)
    {
        const QString normalized = language;
        if (isChinese(normalized))
            return QString::fromLatin1(kSimplifiedChinese);
        if (normalized.startsWith("en", Qt::CaseInsensitive))
            return QString::fromLatin1(kEnglish);
    }

    if (isChinese(QLocale::system().name()))
        return QString::fromLatin1(kSimplifiedChinese);
    return QString::fromLatin1(kEnglish);
}

QString LanguageManager::resolve(const QString &setting)
{
    const QString value = setting.trimmed();
    if (value.isEmpty())
        return systemLanguage();

    if (value.compare("en", Qt::CaseInsensitive) == 0)
        return QString::fromLatin1(kEnglish);
    if (value.compare("zh_CN", Qt::CaseInsensitive) == 0 ||
        value.compare("zh-CN", Qt::CaseInsensitive) == 0 ||
        isChinese(value))
        return QString::fromLatin1(kSimplifiedChinese);

    // Unsupported explicit language: English fallback per product requirement.
    return QString::fromLatin1(kEnglish);
}

bool LanguageManager::loadQtTranslator(QTranslator *translator, const QString &code) const
{
    // windeployqt --translations zh_CN writes into <exe>/translations. In a
    // developer build without deployment, fall back to the Qt installation.
    const QStringList dirs = {
        QCoreApplication::applicationDirPath() + "/translations",
        QLibraryInfo::path(QLibraryInfo::TranslationsPath),
    };
    // Qt installs ship qtbase_<code>.qm; windeployqt names the deployed
    // umbrella file qt_<code>.qm (it contains the qtbase strings).
    for (const QString &dir : dirs)
    {
        for (const QString &baseName : {"qtbase_" + code, "qt_" + code})
            if (translator->load(baseName, dir))
                return true;
    }
    qInfo() << "Qt translation not found: qtbase_" << code << "/ qt_" << code;
    return false;
}

void LanguageManager::removeTranslators()
{
    if (m_appTranslator)
    {
        QCoreApplication::removeTranslator(m_appTranslator);
        delete m_appTranslator;
        m_appTranslator = nullptr;
    }
    if (m_qtTranslator)
    {
        QCoreApplication::removeTranslator(m_qtTranslator);
        delete m_qtTranslator;
        m_qtTranslator = nullptr;
    }
}

void LanguageManager::notifyLanguageChange()
{
    // installTranslator() normally sends LanguageChange to the application
    // (which forwards it to all top-level widgets), but removeTranslator() is
    // not guaranteed to do so. Sending it explicitly is idempotent and also
    // covers switching back to English.
    const QWidgetList widgets = QApplication::topLevelWidgets();
    QEvent event(QEvent::LanguageChange);
    for (QWidget *widget : widgets)
        QCoreApplication::sendEvent(widget, &event);
}

bool LanguageManager::apply(const QString &setting)
{
    const QString code = resolve(setting);
    const QString appQm = appLanguageDir() + "/" + code + ".qm";
    const qint64 stamp = (code == QString::fromLatin1(kEnglish)) ? 0 : fileStamp(appQm);

    if (m_initialized && code == m_current && stamp == m_appStamp)
        return true;
    m_initialized = true;

    removeTranslators();

    if (code != QString::fromLatin1(kEnglish))
    {
        auto *appTranslator = new QTranslator;
        if (!appTranslator->load(appQm))
        {
            qWarning() << "Language file not found or invalid:" << appQm
                       << "- falling back to English";
            delete appTranslator;
            m_current = QString::fromLatin1(kEnglish);
            m_appStamp = 0;
            notifyLanguageChange();
            emit languageChanged(m_current);
            return false;
        }

        // Qt standard dialogs (QMessageBox buttons, non-native QFileDialog).
        // Optional: the application strings are what matters.
        auto *qtTranslator = new QTranslator;
        if (loadQtTranslator(qtTranslator, code))
        {
            m_qtTranslator = qtTranslator;
            QCoreApplication::installTranslator(m_qtTranslator);
        }
        else
        {
            delete qtTranslator;
        }

        m_appTranslator = appTranslator;
        QCoreApplication::installTranslator(m_appTranslator);
    }

    m_current = code;
    m_appStamp = stamp;
    notifyLanguageChange();
    qInfo() << "Language applied:" << m_current;
    emit languageChanged(m_current);
    return true;
}
