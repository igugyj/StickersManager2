#include "animationmanager.h"

#include <QCoreApplication>
#include <QImageReader>
#include <QMetaObject>
#include <QPixmap>
#include <QRunnable>
#include <QThread>

namespace {
constexpr int kDecodeChunkFrames = 4;
constexpr qint64 kFrameMemoryBudgetBytes = 48LL * 1024 * 1024;
constexpr int kTimerIntervalMs = 16;

QImage prepareAnimationFrame(const QImage &source, const QSize &targetSize)
{
    if (source.isNull() || targetSize.isEmpty())
        return QImage();

    const QSize scaledSize = source.size().scaled(targetSize, Qt::KeepAspectRatio);
    QImage result;
    if (scaledSize == source.size())
        result = source;
    else
        result = source.scaled(scaledSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    if (result.format() != QImage::Format_ARGB32_Premultiplied)
        result = result.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    return result;
}
} // namespace

std::atomic<AnimationManager *> AnimationManager::s_instance{nullptr};

class AnimationDecodeTask : public QRunnable {
public:
    explicit AnimationDecodeTask(std::shared_ptr<AnimationManager::SharedState> state)
        : m_state(std::move(state))
    {
    }

    void run() override
    {
        auto state = m_state;
        bool cancelled = false;

        for (int i = 0; i < kDecodeChunkFrames; ++i) {
            {
                QMutexLocker locker(&state->mutex);
                if (state->cancelled) {
                    cancelled = true;
                    break;
                }
                if (state->finished || state->frames.size() >= state->queueLimit)
                    break;
            }

            if (!state->reader)
                state->reader = std::make_unique<QImageReader>(state->filePath);

            QImage image = state->reader->read();
            if (image.isNull()) {
                int totalDecoded = 0;
                {
                    QMutexLocker locker(&state->mutex);
                    totalDecoded = state->totalDecoded;
                }
                // 单帧 GIF（按扩展名被判为动画）：只显示首帧，不循环解码占 CPU
                if (totalDecoded <= 1) {
                    QMutexLocker locker(&state->mutex);
                    state->finished = true;
                    state->reader.reset();
                    break;
                }
                // 多帧动画：循环回到开头继续解码
                state->reader = std::make_unique<QImageReader>(state->filePath);
                image = state->reader->read();
                if (image.isNull()) {
                    QMutexLocker locker(&state->mutex);
                    state->finished = true;
                    state->reader.reset();
                    break;
                }
            }

            const int rawDelay = state->reader->nextImageDelay();
            QImage prepared = prepareAnimationFrame(image, state->targetSize);
            if (prepared.isNull())
                continue;

            const int delayMs = qBound(20, rawDelay > 0 ? rawDelay : 100, 1000);
            {
                QMutexLocker locker(&state->mutex);
                if (state->cancelled) {
                    cancelled = true;
                    break;
                }
                if (state->frames.size() >= state->queueLimit)
                    break;
                AnimationManager::Frame frame{std::move(prepared), delayMs};
                state->queuedBytes += static_cast<qint64>(frame.image.sizeInBytes());
                state->frames.enqueue(std::move(frame));
                ++state->totalDecoded;
            }
        }

        bool wake = false;
        {
            QMutexLocker locker(&state->mutex);
            state->decodeInFlight = false;
            cancelled = cancelled || state->cancelled;
            wake = !cancelled;
        }

        if (wake) {
            if (AnimationManager *manager = AnimationManager::s_instance.load(std::memory_order_acquire)) {
                QMetaObject::invokeMethod(manager, &AnimationManager::onWorkerReady,
                                          Qt::QueuedConnection);
            }
        }
    }

private:
    std::shared_ptr<AnimationManager::SharedState> m_state;
};

AnimationManager::AnimationManager(QObject *parent)
    : QObject(parent)
{
    m_clock.start();
    m_timer.setInterval(kTimerIntervalMs);
    m_timer.setTimerType(Qt::CoarseTimer);
    connect(&m_timer, &QTimer::timeout, this, &AnimationManager::onWorkerReady);
    m_pool.setMaxThreadCount(qBound(2, QThread::idealThreadCount() / 2, 4));
}

AnimationManager::~AnimationManager()
{
    m_timer.stop();
    for (auto it = m_players.begin(); it != m_players.end(); ++it) {
        QMutexLocker locker(&it.value().state->mutex);
        it.value().state->cancelled = true;
        it.value().state->frames.clear();
        it.value().state->queuedBytes = 0;
    }
    m_players.clear();
    m_pool.clear();
    m_pool.waitForDone();
    s_instance.store(nullptr, std::memory_order_release);
}

AnimationManager &AnimationManager::instance()
{
    AnimationManager *manager = s_instance.load(std::memory_order_acquire);
    if (!manager) {
        manager = new AnimationManager(QCoreApplication::instance());
        s_instance.store(manager, std::memory_order_release);
    }
    return *manager;
}

quint64 AnimationManager::startAnimation(const QString &filePath, const QSize &targetSize,
                                         FrameCallback onFrame)
{
    Player player;
    player.state = std::make_shared<SharedState>();
    player.state->filePath = filePath;
    player.state->targetSize = targetSize;
    player.onFrame = std::move(onFrame);

    const quint64 id = m_nextId++;
    m_players.insert(id, std::move(player));
    updateBudget();
    pump();
    return id;
}

void AnimationManager::stopAnimation(quint64 id)
{
    auto it = m_players.find(id);
    if (it == m_players.end())
        return;

    {
        QMutexLocker locker(&it.value().state->mutex);
        it.value().state->cancelled = true;
        it.value().state->frames.clear();
        it.value().state->queuedBytes = 0;
    }
    m_players.erase(it);

    if (m_players.isEmpty()) {
        m_timer.stop();
    } else {
        updateBudget();
    }
}

void AnimationManager::updateBudget()
{
    const int count = qMax(1, static_cast<int>(m_players.size()));
    const qint64 perPlayerBudget = kFrameMemoryBudgetBytes / count;
    for (auto it = m_players.begin(); it != m_players.end(); ++it) {
        Player &player = it.value();
        const qint64 bytesPerFrame = qMax<qint64>(
            1, qint64(player.state->targetSize.width()) *
                   qMax(1, player.state->targetSize.height()) * 4);
        const int highWater = qBound(2, static_cast<int>(perPlayerBudget / bytesPerFrame), 12);
        player.highWater = highWater;
        player.lowWater = qMax(1, highWater / 2);
        QMutexLocker locker(&player.state->mutex);
        player.state->queueLimit = highWater;
    }
}

void AnimationManager::onWorkerReady()
{
    pump();
}

void AnimationManager::pump()
{
    const qint64 now = m_clock.elapsed();
    const QList<quint64> ids = m_players.keys();
    bool needsTimer = false;

    for (quint64 id : ids) {
        auto it = m_players.find(id);
        if (it == m_players.end())
            continue;
        Player &player = it.value();
        SharedState &state = *player.state;

        Frame frame;
        bool showFrame = false;
        bool needDecode = false;

        {
            QMutexLocker locker(&state.mutex);
            if (state.cancelled)
                continue;

            if (!state.frames.isEmpty() &&
                (player.nextDueMs == 0 || now >= player.nextDueMs)) {
                // 播放落后时跳帧追进度，避免帧队列延迟越积越大
                if (player.nextDueMs != 0) {
                    while (state.frames.size() > 1) {
                        const int delayMs = state.frames.first().delayMs;
                        if (now - player.nextDueMs >= delayMs) {
                            state.queuedBytes -= static_cast<qint64>(
                                state.frames.first().image.sizeInBytes());
                            state.frames.dequeue();
                            player.nextDueMs += delayMs;
                        } else {
                            break;
                        }
                    }
                }
                if (!state.frames.isEmpty()) {
                    frame = state.frames.dequeue();
                    state.queuedBytes -= static_cast<qint64>(frame.image.sizeInBytes());
                    showFrame = true;
                    player.frameShown = true;
                    player.nextDueMs = now + frame.delayMs;
                }
            }

            if (!state.finished && !state.decodeInFlight &&
                state.frames.size() <= player.lowWater) {
                state.decodeInFlight = true;
                needDecode = true;
            }

            needsTimer = needsTimer || !state.finished || !state.frames.isEmpty();
        }

        if (needDecode)
            m_pool.start(new AnimationDecodeTask(player.state));

        if (showFrame) {
            QPixmap pixmap = QPixmap::fromImage(frame.image);
            FrameCallback callback = player.onFrame;
            if (callback)
                callback(pixmap);
        }
    }

    if (needsTimer) {
        if (!m_timer.isActive())
            m_timer.start();
    } else if (m_timer.isActive()) {
        m_timer.stop();
    }
}
