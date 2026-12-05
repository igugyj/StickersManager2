#pragma once

#include <QObject>
#include <QString>
#include <QVector>

class QTranslator;

// Owns the application/Qt translators. Language selection rules:
//   ""       -> follow the system UI language
//   "en"     -> English (source strings, no .qm needed)
//   "zh_CN"  -> Simplified Chinese (languages/zh_CN.ts -> language/zh_CN.qm)
// Anything unsupported resolves to English.
class LanguageManager : public QObject
{
    Q_OBJECT
public:
    struct LanguageInfo
    {
        QString code;
        QString nativeName;
    };

    static LanguageManager &instance();

    // Explicitly supported languages, in menu order (English first).
    static QVector<LanguageInfo> supportedLanguages();
    static QString nativeName(const QString &code);

    // Resolve a settings.json value ("", "en", "zh_CN", ...) to an effective
    // language code. Unknown values fall back to English.
    static QString resolve(const QString &setting);
    static QString systemLanguage();

    // Loads/reloads translators for the given setting. A missing or unreadable
    // app .qm falls back to English. Emits languageChanged() on every actual
    // (re)load; calling it twice with the same language and unchanged .qm is a
    // no-op.
    bool apply(const QString &setting);

    QString currentLanguage() const { return m_current; }

signals:
    void languageChanged(const QString &code);

private:
    explicit LanguageManager(QObject *parent = nullptr);
    ~LanguageManager() override;

    void removeTranslators();
    void notifyLanguageChange();
    bool loadQtTranslator(QTranslator *translator, const QString &code) const;

    QTranslator *m_appTranslator = nullptr;
    QTranslator *m_qtTranslator = nullptr;
    QString m_current = "en";
    qint64 m_appStamp = 0;
    bool m_initialized = false;
};
