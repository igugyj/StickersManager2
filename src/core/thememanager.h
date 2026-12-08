#pragma once

#include <QString>
#include <QVector>

// Qt 原生样式（QStyleFactory key）的枚举/规范化/应用。
// 不引入第三方主题代码：列表完全由当前 Qt 环境已加载的样式插件决定，
// 本机可能多出 FluentUI3 等插件项，发布环境则只有 Qt 自带样式。
struct ThemeInfo
{
    QString key;         // QStyleFactory 规范 key（持久化用）
    QString displayName; // 界面显示名（样式名不翻译）
};

namespace ThemeManager
{
// Fusion 置顶，已知样式按固定顺序，其余按 key 排序；大小写不敏感去重。
QVector<ThemeInfo> availableThemes();

// 大小写不敏感匹配到规范 key；空/未知 → "Fusion"。
QString normalizeThemeKey(const QString &requested);

// 应用到 QApplication。相同 key 直接 no-op（避免每次 Save & Reload 重新 polish 全部控件）。
// 样式创建失败时回退 Fusion 并返回 false（调用方无需处理，日志里已有 qWarning）。
bool apply(const QString &requested);

// 最近一次成功应用的规范 key（"" = 尚未应用）。
QString currentThemeKey();
}
