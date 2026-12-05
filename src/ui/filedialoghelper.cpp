#include "filedialoghelper.h"

#include <QFileDialog>

namespace {

FileDialogHelper::DirectoryPicker &picker()
{
    static FileDialogHelper::DirectoryPicker instance;
    return instance;
}

} // namespace

namespace FileDialogHelper {

void setDirectoryPicker(DirectoryPicker picker)
{
    ::picker() = std::move(picker);
}

QString pickDirectory(QWidget *parent, const QString &title, const QString &initialDir)
{
    if (::picker())
        return ::picker()(parent, title, initialDir);
    return QFileDialog::getExistingDirectory(
        parent, title, initialDir,
        QFileDialog::ShowDirsOnly | QFileDialog::DontUseNativeDialog);
}

} // namespace FileDialogHelper
