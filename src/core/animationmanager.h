#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QImageReader>
#include <QMap>
#include <QMutex>
#include <QObject>
#include <QQueue>
#include <QSize>
#include <QString>
#include <QThreadPool>
#include <QTimer>

#include <atomic>
#include <functional>
#include <memory>

class AnimationDecodeTask;

// 异步 GIF/动画播放器：工作线程池解码 + 缩放帧，主线程只做共享定时器贴图。
// 每个 StickerCell 只持有一个 player id；隐藏/滚出视口立即 stopAnimation 取消解码并释放帧队列。
class AnimationManager : public QObject {
    Q_OBJECT

public:
    using FrameCallback = std::function<void(const QPixmap &)>;

    static AnimationManager &instance();

    quint64 startAnimation(const QString &filePath, const QSize &targetSize,
                           FrameCallback onFrame);
    void stopAnimation(quint64 id);
    int activeAnimationCount() const { return static_cast<int>(m_players.size()); }

    ~AnimationManager() override;

public slots:
    void onWorkerReady();

private:
    friend class AnimationDecodeTask;

    struct Frame {
        QImage image;
        int delayMs = 100;
    };

    struct SharedState {
        QString filePath;
        QSize targetSize;
        QMutex mutex;
        QQueue<Frame> frames;
        qint64 queuedBytes = 0;
        std::unique_ptr<QImageReader> reader; // 仅由单飞 worker 任务访问
        bool decodeInFlight = false;
        bool cancelled = false;
        bool finished = false;
        int totalDecoded = 0;
        int queueLimit = 4;
    };

    struct Player {
        std::shared_ptr<SharedState> state;
        FrameCallback onFrame;
        qint64 nextDueMs = 0;
        int highWater = 4;
        int lowWater = 2;
        bool frameShown = false;
    };

    explicit AnimationManager(QObject *parent = nullptr);
    void pump();
    void updateBudget();

    static std::atomic<AnimationManager *> s_instance;

    QTimer m_timer;
    QElapsedTimer m_clock;
    QThreadPool m_pool;
    QMap<quint64, Player> m_players;
    quint64 m_nextId = 1;
};
