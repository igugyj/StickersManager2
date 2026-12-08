#ifndef FILEDIALOGHELPER_H
#define FILEDIALOGHELPER_H

#include <QString>
#include <functional>

class QWidget;

// 目录选择对话框收口：生产代码走 QFileDialog，测试可注入固定返回值。
// 三个调用点（新增库 / 换目录 / 失效路径回退）共用同一组选项。
namespace FileDialogHelper {

using DirectoryPicker =
    std::function<QString(QWidget *parent, const QString &title, const QString &initialDir)>;

// 传入空函数 = 恢复默认 QFileDialog 行为（测试 cleanup 里调用）。
void setDirectoryPicker(DirectoryPicker picker);

QString pickDirectory(QWidget *parent, const QString &title, const QString &initialDir = QString());

} // namespace FileDialogHelper

#endif // FILEDIALOGHELPER_H
