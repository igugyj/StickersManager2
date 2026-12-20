#include "stickercell.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QClipboard>
#include <QMimeData>
#include <QTimer>
#include <QFontMetrics>
#include <QPointer>
#include <QtMath>
#include "animationmanager.h"
#include "tray.h"
#include "imageloader.h"
#include "fsutil.hpp"
#include <atomic>

// 异步动画播放器创建/销毁计数（[mem] 埋点）：created − destroyed > 0 ⇒ 有泄漏的活跃播放器
static std::atomic<int> g_moviesCreated{0};
static std::atomic<int> g_moviesDestroyed{0};
int animationMoviesCreated() { return g_moviesCreated.load(); }
int animationMoviesDestroyed() { return g_moviesDestroyed.load(); }

StickerCell::StickerCell(const QString &filePath, int cellSize, QWidget *parent)
    : QFrame(parent)
      , m_filePath(filePath)
      , m_cellSize(cellSize)
      , m_isHighlighted(false)
      , m_hasRealThumbnail(false) {
    setFixedSize(cellSize, cellSize);
    // 整个 cell 由 paintEvent 自绘（背景 + 图像 + 三个角标），单 widget 重绘：
    // 避免多个重叠 QLabel 每帧连带重绘，显著降低最大化多 GIF 时的主线程开销。
    setAttribute(Qt::WA_OpaquePaintEvent, true);

    const QFileInfo fi(m_filePath);
    m_fileNameText = fi.completeBaseName();
    m_sizeText = formatBytes(fi.size());
    m_tagText = formatFileType(m_filePath);
    buildOverlayPixmaps();

    setPlaceholder();
}

static QPixmap makeOverlayPixmap(const QFont &baseFont, const QString &text, qreal dpr)
{
    QFont overlayFont = baseFont;
    overlayFont.setPixelSize(10);
    const QFontMetrics fm(overlayFont);
    const int w = fm.horizontalAdvance(text) + 10;
    const int h = fm.height() + 2;

    QPixmap pixmap(QSize(qCeil(w * dpr), qCeil(h * dpr)));
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);

    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 150));
    p.drawRoundedRect(QRectF(0, 0, w, h), 3, 3);
    p.setPen(Qt::white);
    p.setFont(overlayFont);
    p.drawText(QRectF(5, 1, w - 10, h - 2), Qt::AlignVCenter | Qt::AlignLeft, text);
    return pixmap;
}

void StickerCell::buildOverlayPixmaps()
{
    const qreal dpr = devicePixelRatioF();
    const QFont baseFont = font();
    QFont overlayFont = baseFont;
    overlayFont.setPixelSize(10);
    const QFontMetrics fm(overlayFont);
    const QString elided = fm.elidedText(m_fileNameText, Qt::ElideRight, m_cellSize - 24);
    m_nameOverlay = makeOverlayPixmap(baseFont, elided, dpr);
    m_tagOverlay = makeOverlayPixmap(baseFont, m_tagText, dpr);
    m_sizeOverlay = makeOverlayPixmap(baseFont, m_sizeText, dpr);
}

StickerCell::~StickerCell() {
    // 注销异步播放器：取消后台解码任务并释放帧队列，回调里用 QPointer 防悬空
    unloadAnimation();
}

void StickerCell::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);

    const QColor baseColor = palette().color(QPalette::Base);
    if (m_isHighlighted) {
        const QColor hl = palette().color(QPalette::Highlight);
        painter.fillRect(rect(), hl.lighter(180));
        painter.setPen(QPen(hl, 2));
        painter.drawRect(rect().adjusted(1, 1, -1, -1));
    } else {
        painter.fillRect(rect(), baseColor);
    }

    const QRect imageArea(5, 5, m_cellSize - 10, m_cellSize - 10);
    if (!m_currentPixmap.isNull()) {
        const QSize pixSize = m_currentPixmap.size();
        const QPoint topLeft(imageArea.x() + (imageArea.width() - pixSize.width()) / 2,
                             imageArea.y() + (imageArea.height() - pixSize.height()) / 2);
        painter.drawPixmap(topLeft, m_currentPixmap);
    } else {
        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(imageArea, Qt::AlignCenter, QStringLiteral("..."));
    }

    // 角标：预渲染小贴图（10px 白字 + 半透明黑底圆角），动画重绘只做 alpha 贴图
    const auto overlaySize = [](const QPixmap &pm) {
        return pm.deviceIndependentSize().toSize();
    };
    if (m_showFileName && !m_nameOverlay.isNull()) {
        painter.drawPixmap(QPoint(7, 7), m_nameOverlay);
    }
    if (m_showTag && m_hasRealThumbnail && !m_tagOverlay.isNull()) {
        const QSize sz = overlaySize(m_tagOverlay);
        painter.drawPixmap(QPoint(7, m_cellSize - sz.height() - 7), m_tagOverlay);
    }
    if (m_showFileSize && !m_sizeOverlay.isNull()) {
        const QSize sz = overlaySize(m_sizeOverlay);
        painter.drawPixmap(QPoint(m_cellSize - sz.width() - 7, m_cellSize - sz.height() - 7),
                           m_sizeOverlay);
    }
}

void StickerCell::setThumbnail(const QPixmap &pixmap) {
    if (pixmap.isNull()) {
        qWarning() << "Attempting to set empty thumbnail to cell:" << m_filePath;
        return;
    }

    m_currentPixmap = pixmap;
    m_hasRealThumbnail = true;
    update();

    if (m_animateEnabled && m_inViewport && isVisible() && ImageLoader::isAnimated(m_filePath)) {
        loadAnimation();
    }
}

void StickerCell::setPlaceholder() {
    m_currentPixmap = QPixmap();
    m_hasRealThumbnail = false;
    update();
}

void StickerCell::loadAnimation() {
    if (m_animationId) return;
    if (!m_animateEnabled || !m_inViewport || !isVisible()) return;
    if (!ImageLoader::isAnimated(m_filePath)) return;

    const QSize targetSize(m_cellSize - 10, m_cellSize - 10);
    if (targetSize.isEmpty()) return;

    QPointer<StickerCell> self(this);
    m_animationId = AnimationManager::instance().startAnimation(
        m_filePath, targetSize, [self](const QPixmap &frame) {
            if (!self || !self->m_animationId || frame.isNull()) return;
            self->m_currentPixmap = frame;
            self->update();
        });
    if (!m_animationId) return;
    ++g_moviesCreated;
}

void StickerCell::unloadAnimation() {
    if (!m_animationId) return;
    const quint64 id = m_animationId;
    m_animationId = 0;
    AnimationManager::instance().stopAnimation(id);
    ++g_moviesDestroyed;
}

void StickerCell::setAnimateEnabled(bool enabled) {
    m_animateEnabled = enabled;
    if (!enabled) {
        unloadAnimation();
    }
}

void StickerCell::setInViewport(bool visible) {
    // 只有"在可见视口内"才算激活：未显示/隐藏/最小化的窗口不启动 GIF 动画
    const bool active = visible && isVisible();
    if (m_inViewport == active) return;
    m_inViewport = active;
    if (active && m_animateEnabled) {
        if (ImageLoader::isAnimated(m_filePath)) {
            loadAnimation();
        }
    } else {
        unloadAnimation();
    }
}

void StickerCell::setShowTag(bool show) {
    if (m_showTag == show) return;
    m_showTag = show;
    update();
}

void StickerCell::setShowFileName(bool show) {
    if (m_showFileName == show) return;
    m_showFileName = show;
    update();
}

void StickerCell::setShowFileSize(bool show) {
    if (m_showFileSize == show) return;
    m_showFileSize = show;
    update();
}

void StickerCell::setHighlighted(bool on) {
    if (m_isHighlighted == on) return;
    m_isHighlighted = on;
    update();
}

void StickerCell::clearHighlight() {
    setHighlighted(false);
}

void StickerCell::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::RightButton)
        emit rightClicked(m_filePath);
    else if (event->button() == Qt::MiddleButton)
        emit middleClicked(m_filePath);
    else
        emit clicked(m_filePath);
}

void StickerCell::mouseDoubleClickEvent(QMouseEvent *event) {
    if (!m_copyOnDblClick) return;

    // 仅左键双击 = 复制；中键语义是"打开所在位置"，双击不再触发复制
    if (event->button() != Qt::LeftButton)
    {
        return;
    }

    if (!QFile::exists(m_filePath)) {
        qWarning() << "File does not exist:" << m_filePath;
        TrayIcon::showMessage(tr("Warning"), tr("File not found: %1").arg(m_filePath));
        return;
    }

    // 检查文件是否可读
    QFileInfo fileInfo(m_filePath);
    if (!fileInfo.isReadable()) {
        qWarning() << "File is not readable:" << m_filePath;
        TrayIcon::showMessage(tr("Warning"), tr("File not accessible: %1").arg(m_filePath));
        return;
    }

    // 获取剪贴板
    QClipboard *clipboard = QApplication::clipboard();
    if (!clipboard) {
        qWarning() << "Cannot get clipboard";
        return;
    }

    // 清理剪贴板内容（可选，防止冲突）
    clipboard->clear();

    // 创建MIME数据
    QMimeData *mimeData = new QMimeData();

    // 设置文件URL（支持文件拖拽/粘贴）
    QList<QUrl> urls;
    urls.append(QUrl::fromLocalFile(m_filePath));
    mimeData->setUrls(urls);
    // 设置文本（作为备份）
    mimeData->setText(QDir::toNativeSeparators(m_filePath));

    // 设置剪贴板数据 - 使用QApplication::clipboard()而不是局部变量
    QApplication::clipboard()->setMimeData(mimeData);

    // 验证复制是否成功
    QTimer::singleShot(50, this, [this]() {
        const QMimeData *clipboardData = QApplication::clipboard()->mimeData();
        if (clipboardData && clipboardData->hasUrls()) {
            QString firstUrl = clipboardData->urls().first().toLocalFile();
            if (QFileInfo(firstUrl).canonicalFilePath() == QFileInfo(m_filePath).canonicalFilePath()) {
                qDebug() << "Successfully copied file to clipboard:" << m_filePath;
                TrayIcon::showMessage(tr("Info"),
                                      tr("File copied to clipboard: %1")
                                          .arg(QFileInfo(m_filePath).fileName()));
            } else {
                qWarning() << "Clipboard content mismatch";
            }
        } else {
            qWarning() << "Clipboard does not contain file URL";
        }
    });

    // 发射双击信号
    emit doubleClicked(m_filePath);
}
