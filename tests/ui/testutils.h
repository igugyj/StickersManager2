#ifndef TEST_UTILS_H
#define TEST_UTILS_H

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTimer>
#include <QWidget>

namespace TestUtils {

// 1x1 透明 PNG：夹具内容有效但极简，不依赖 imageformats 插件
inline QByteArray tinyPng()
{
    return QByteArray::fromBase64(
        "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==");
}

// 2 帧 1x1 动画 GIF（NETSCAPE loop + 两帧），用于验证后台状态不启动 QMovie
inline QByteArray tinyGif()
{
    return QByteArray::fromBase64(
        "R0lGODlhAQABAIAAAAAAAP///yH/C05FVFNDQVBFMi4wAwEAAAAh+QQACgAAACwAAAAAAQABAAACAkQBACH5BAAKAAAALAAAAAABAAEAAAICRAEAOw==");
}

// 单帧 1x1 GIF：扩展名会被判为动画，但解码器只有一帧，播放器解码一次后必须停止
inline QByteArray tinySingleFrameGif()
{
    return QByteArray::fromBase64(
        "R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7");
}

inline QString makeDir(const QString &parent, const QString &relative)
{
    const QString path = QDir(parent).filePath(relative);
    QDir().mkpath(path);
    return QDir(path).canonicalPath();
}

inline QString writeFile(const QString &path, const QByteArray &data = tinyPng())
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return {};
    f.write(data);
    f.close();
    return path;
}

inline QString writeSticker(const QString &libraryPath, const QString &category,
                            const QString &fileName)
{
    return writeFile(QDir(libraryPath).filePath(category + '/' + fileName));
}

// 关掉接下来出现的模态框（QMessageBox::information/warning 会阻塞调用点）。
// 在触发动作之前调用；超时未出现则自动放弃。
inline void closeNextModal(int timeoutMs = 5000)
{
    auto *timer = new QTimer(qApp);
    auto *elapsed = new int(0);
    timer->setInterval(10);
    QObject::connect(timer, &QTimer::timeout, qApp, [timer, elapsed, timeoutMs]() {
        *elapsed += 10;
        if (QWidget *modal = QApplication::activeModalWidget()) {
            modal->close();
            timer->stop();
            timer->deleteLater();
            delete elapsed;
        } else if (*elapsed >= timeoutMs) {
            timer->stop();
            timer->deleteLater();
            delete elapsed;
        }
    });
    timer->start();
}

inline void flushDeferredDeletes()
{
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
}

} // namespace TestUtils

#endif // TEST_UTILS_H
