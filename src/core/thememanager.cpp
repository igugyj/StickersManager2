#include "thememanager.h"

#include <QApplication>
#include <QDebug>
#include <QStyle>
#include <QStyleFactory>
#include <algorithm>

namespace
{
QString displayNameForKey(const QString &key)
{
    // 样式名是产品名，不翻译。Qt 自带的原生样式用易读写法，
    // 其余（含本机安装的第三方插件）原样显示。
    const QString lower = key.toLower();
    if (lower == QLatin1String("windows11"))
        return QStringLiteral("Windows 11");
    if (lower == QLatin1String("windowsvista"))
        return QStringLiteral("Windows Vista");
    if (lower == QLatin1String("windows"))
        return QStringLiteral("Windows (Classic)");
    return key;
}

QString s_currentKey;
} // namespace

QVector<ThemeInfo> ThemeManager::availableThemes()
{
    const QStringList keys = QStyleFactory::keys();

    // 固定顺序：Fusion 永远第一（默认值），已知原生样式随后。
    static const QStringList preferredOrder{
        QStringLiteral("Fusion"),
        QStringLiteral("windows11"),
        QStringLiteral("windowsvista"),
        QStringLiteral("Windows"),
    };

    QVector<ThemeInfo> result;
    QVector<QString> used; // 小写 key，去重

    auto addKey = [&](const QString &key) {
        const QString lower = key.toLower();
        if (used.contains(lower))
            return;
        used.append(lower);
        result.append(ThemeInfo{key, displayNameForKey(key)});
    };

    for (const QString &wanted : preferredOrder) {
        for (const QString &key : keys) {
            if (key.compare(wanted, Qt::CaseInsensitive) == 0) {
                addKey(key);
                break;
            }
        }
    }

    QStringList rest;
    for (const QString &key : keys) {
        if (!used.contains(key.toLower()))
            rest.append(key);
    }
    std::sort(rest.begin(), rest.end(), [](const QString &a, const QString &b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    for (const QString &key : rest)
        addKey(key);

    // QStyleFactory 理论上总有 Fusion（Qt 内置）；防御性兜底保证下拉永不为空。
    if (result.isEmpty())
        result.append(ThemeInfo{QStringLiteral("Fusion"), QStringLiteral("Fusion")});
    return result;
}

QString ThemeManager::normalizeThemeKey(const QString &requested)
{
    const QString wanted = requested.trimmed();
    if (wanted.isEmpty())
        return QStringLiteral("Fusion");

    for (const ThemeInfo &info : availableThemes()) {
        if (info.key.compare(wanted, Qt::CaseInsensitive) == 0)
            return info.key;
    }
    return QStringLiteral("Fusion");
}

bool ThemeManager::apply(const QString &requested)
{
    const QString key = normalizeThemeKey(requested);
    if (key == s_currentKey && QApplication::style())
        return true;

    const QString trimmed = requested.trimmed();
    if (!trimmed.isEmpty() && trimmed.compare(key, Qt::CaseInsensitive) != 0)
        qWarning() << "[Theme] unavailable theme, falling back to Fusion:" << requested;

    QStyle *style = QApplication::setStyle(key);
    if (!style) {
        qWarning() << "[Theme] failed to create style:" << key;
        if (key != QLatin1String("Fusion")) {
            s_currentKey.clear();
            return apply(QStringLiteral("Fusion"));
        }
        return false;
    }

    s_currentKey = key;
    qInfo() << "[Theme] applied:" << key;
    return true;
}

QString ThemeManager::currentThemeKey()
{
    return s_currentKey;
}
