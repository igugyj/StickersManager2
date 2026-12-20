#ifndef STICKERCELL_H
#define STICKERCELL_H

#include <QFrame>
#include <QString>
#include <QPixmap>

class StickerCell : public QFrame {
    Q_OBJECT

public:
    explicit StickerCell(const QString &filePath, int cellSize, QWidget *parent = nullptr);

    ~StickerCell();

    QString getFilePath() const { return m_filePath; }

    // 内存量化埋点：当前缩略图像素字节 + GIF 动画是否驻留（hide/show 日志用）
    qint64 pixmapBytes() const {
        return m_currentPixmap.isNull()
                   ? 0
                   : qint64(m_currentPixmap.width()) * m_currentPixmap.height() * m_currentPixmap.depth() / 8;
    }
    bool isAnimationLoaded() const { return m_animationId != 0; }

    void setThumbnail(const QPixmap &pixmap);

    void clearHighlight();
    void setHighlighted(bool on);

    // 设置占位图（只在构造函数中调用一次）
    void setPlaceholder();

    void setAnimateEnabled(bool enabled);
    void setInViewport(bool visible);
    void setShowTag(bool show);
    void setShowFileName(bool show);
    void setShowFileSize(bool show);
    void setHighlightEnabled(bool enabled) { m_highlightEnabled = enabled; }
    void setCopyOnDoubleClick(bool enabled) { m_copyOnDblClick = enabled; }

signals:
    void clicked(const QString &filePath);

    void doubleClicked(const QString &filePath);

    void rightClicked(const QString &filePath);

    // 中键：打开所在文件夹并选中该文件（动作由 MainWindow::onStickerMiddleClicked 执行）
    void middleClicked(const QString &filePath);

protected:
    void mousePressEvent(QMouseEvent *event) override;

    void mouseDoubleClickEvent(QMouseEvent *event) override;

    void paintEvent(QPaintEvent *event) override;

private:
    void loadAnimation();
    void unloadAnimation();
    void buildOverlayPixmaps();

    QString m_filePath;
    QString m_fileNameText;
    QString m_sizeText;
    QString m_tagText;
    QPixmap m_currentPixmap; // 当前显示图（缩略图或动画帧）
    // 角标预渲染成小 QPixmap：动画帧重绘时只做贴图，不再每帧排版文字/圆角
    QPixmap m_nameOverlay;
    QPixmap m_tagOverlay;
    QPixmap m_sizeOverlay;
    bool m_isHighlighted;
    int m_cellSize;
    bool m_hasRealThumbnail; // 标记是否有真实缩略图
    bool m_animateEnabled = false;
    bool m_inViewport = false; // 默认不在可见视口：隐藏/未显示窗口不会启动动画
    bool m_showTag = true;
    bool m_showFileName = true;
    bool m_showFileSize = true;
    bool m_highlightEnabled = true;
    bool m_copyOnDblClick = true;
    quint64 m_animationId = 0; // AnimationManager 播放器 id（0 = 未加载）
};

// 内存量化埋点：动画播放器创建/销毁全局计数（沿用原 QMovie 埋点命名，
// [mem] 行输出 mCreated/mDestroyed，差值 > 0 即存在未释放的动画）
int animationMoviesCreated();
int animationMoviesDestroyed();

#endif // STICKERCELL_H
