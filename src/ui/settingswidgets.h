#ifndef SETTINGSWIDGETS_H
#define SETTINGSWIDGETS_H

#include <QSpinBox>
#include <QComboBox>
#include <QPushButton>
#include <QStyle>
#include <QMessageBox>
#include <QSize>
#include <QHBoxLayout>
#include <QWheelEvent>

static const QStringList kBoolItems = {"General", "On", "Off"};

// Minimum width shared by every value-limited settings field.
static constexpr int kSettingFieldMinWidth = 110;

// Wheel only adjusts the value when the widget already has focus; otherwise the
// event is ignored and bubbles up to the surrounding QScrollArea, so scrolling
// a settings page never changes values by accident.
template <typename Base>
class WheelSafe : public Base {
public:
    explicit WheelSafe(QWidget *parent = nullptr) : Base(parent) {
        // QSpinBox/QComboBox default to Qt::WheelFocus, so QApplication grants
        // them keyboard focus before wheelEvent() runs. StrongFocus keeps
        // click/tab focus working but stops focus-on-wheel, so hasFocus() below
        // still tells whether the user had focused the field beforehand.
        this->setFocusPolicy(Qt::StrongFocus);
    }
protected:
    void wheelEvent(QWheelEvent *event) override {
        if (!this->hasFocus()) {
            event->ignore();
            return;
        }
        Base::wheelEvent(event);
    }
};

// Plain numeric spin box.
static QSpinBox *makeSpinBox(int min, int max, int val, QWidget *parent) {
    auto *sb = new WheelSafe<QSpinBox>(parent);
    sb->setRange(min, max);
    sb->setValue(val);
    sb->setMinimumWidth(kSettingFieldMinWidth);
    return sb;
}

// Numeric spin box where 0 means "not overridden" (rendered as "General").
static QSpinBox *makeOverrideSpinBox(int min, int max, int val, QWidget *parent) {
    auto *sb = new WheelSafe<QSpinBox>(parent);
    sb->setRange(min, max);
    sb->setValue(val);
    sb->setSpecialValueText("General");
    sb->setMinimumWidth(kSettingFieldMinWidth);
    return sb;
}

// General/On/Off combo; unknown value falls back to "General".
static QComboBox *makeBoolCombo(const QString &current, QWidget *parent) {
    auto *cb = new WheelSafe<QComboBox>(parent);
    cb->addItems(kBoolItems);
    int idx = kBoolItems.indexOf(current);
    cb->setCurrentIndex(idx < 0 ? 0 : idx);
    cb->setMinimumWidth(kSettingFieldMinWidth);
    return cb;
}

// Wrap a field so it keeps its natural/minimum width at the left of the row and
// a stretch (spring) eats the remaining space instead of widening the field.
static QWidget *makeFieldRow(QWidget *field, QWidget *parent) {
    auto *row = new QWidget(parent);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    layout->addWidget(field, 0, Qt::AlignLeft | Qt::AlignVCenter);
    layout->addStretch(1);
    return row;
}

static QString boolToCombo(bool val) { return val ? "On" : "Off"; }

// Flat warning-icon button showing an info dialog on click.
static QPushButton *makeInfoButton(const QString &title, const QString &text, QWidget *parent) {
    auto *btn = new QPushButton(parent);
    btn->setIcon(btn->style()->standardIcon(QStyle::SP_MessageBoxWarning));
    btn->setIconSize(QSize(16, 16));
    btn->setFixedSize(20, 20);
    btn->setFlat(true);
    btn->setCursor(Qt::PointingHandCursor);
    QObject::connect(btn, &QPushButton::clicked, parent, [title, text]() {
        QMessageBox::information(nullptr, title, text);
    });
    return btn;
}

#endif // SETTINGSWIDGETS_H
