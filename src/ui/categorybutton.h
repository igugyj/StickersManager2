#ifndef CATEGORYBUTTON_H
#define CATEGORYBUTTON_H

#include <QPushButton>
#include <QString>
#include <QPixmap>

class QLabel;

class CategoryButton : public QPushButton {
    Q_OBJECT

public:
    explicit CategoryButton(const QString &categoryName,
                            int buttonSize,
                            QWidget *parent = nullptr);

    void setThumbnail(const QPixmap &pixmap);
    void setStickerCount(int count);
    void setShowName(bool show);
    void setShowCount(bool show);
    void setShowClock(bool show);
    // 显示名可与内部类目 key 不同（如 Recent 的本地化名称）；搜索按显示名匹配。
    void setDisplayName(const QString &name);

    QString getCategoryName() const { return m_categoryName; }
    QString displayName() const { return m_displayName; }

    // 内存量化埋点：预览图像素字节
    qint64 pixmapBytes() const {
        return m_currentPixmap.isNull()
                   ? 0
                   : qint64(m_currentPixmap.width()) * m_currentPixmap.height() * m_currentPixmap.depth() / 8;
    }

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateIcon();
    void updateOverlayLabels();

    QString m_categoryName;
    QString m_displayName;
    int m_stickerCount = 0;
    int m_buttonSize;
    bool m_showName = true;
    bool m_showCount = true;
    bool m_showClock = false;
    QPixmap m_currentPixmap;
    QLabel *m_nameLabel;
    QLabel *m_countLabel;
};

#endif // CATEGORYBUTTON_H
