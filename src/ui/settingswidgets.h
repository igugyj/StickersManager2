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
#include <QCoreApplication>
#include <QEvent>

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

// General/On/Off combo with stable item data. Display text is translated in
// place on LanguageChange; callers must compare currentData(), never
// currentText(), so stored config values never depend on the UI language.
class BoolCombo : public WheelSafe<QComboBox> {
public:
    explicit BoolCombo(QWidget *parent = nullptr) : WheelSafe<QComboBox>(parent) {
        addItem(QString(), QStringLiteral("general"));
        addItem(QString(), QStringLiteral("on"));
        addItem(QString(), QStringLiteral("off"));
        retranslateItems();
    }
protected:
    void changeEvent(QEvent *event) override {
        if (event->type() == QEvent::LanguageChange)
            retranslateItems();
        WheelSafe<QComboBox>::changeEvent(event);
    }
private:
    void retranslateItems() {
        setItemText(0, QCoreApplication::translate("App", "General"));
        setItemText(1, QCoreApplication::translate("App", "On"));
        setItemText(2, QCoreApplication::translate("App", "Off"));
    }
};

// Numeric spin box where 0 means "not overridden"; the special text follows
// the UI language.
class OverrideSpinBox : public WheelSafe<QSpinBox> {
public:
    explicit OverrideSpinBox(QWidget *parent = nullptr) : WheelSafe<QSpinBox>(parent) {
        setSpecialValueText(QCoreApplication::translate("App", "General"));
    }
protected:
    void changeEvent(QEvent *event) override {
        if (event->type() == QEvent::LanguageChange)
            setSpecialValueText(QCoreApplication::translate("App", "General"));
        WheelSafe<QSpinBox>::changeEvent(event);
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
    auto *sb = new OverrideSpinBox(parent);
    sb->setRange(min, max);
    sb->setValue(val);
    sb->setMinimumWidth(kSettingFieldMinWidth);
    return sb;
}

// general/on/off combo; unknown value falls back to "general".
static QComboBox *makeBoolCombo(const QString &current, QWidget *parent) {
    auto *cb = new BoolCombo(parent);
    int idx = cb->findData(current);
    if (idx < 0)
        idx = 0;
    cb->setCurrentIndex(idx);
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

// Stable item data, not display text ("general"/"on"/"off").
static QString boolToCombo(bool val) { return val ? QStringLiteral("on") : QStringLiteral("off"); }

// Flat warning-icon button showing an info dialog on click. Source strings are
// QT_TRANSLATE_NOOP literals so the popup follows the current language.
static QPushButton *makeInfoButton(const char *title, const char *text, QWidget *parent) {
    auto *btn = new QPushButton(parent);
    btn->setIcon(btn->style()->standardIcon(QStyle::SP_MessageBoxWarning));
    btn->setIconSize(QSize(16, 16));
    btn->setFixedSize(20, 20);
    btn->setFlat(true);
    btn->setCursor(Qt::PointingHandCursor);
    QObject::connect(btn, &QPushButton::clicked, parent, [parent, title, text]() {
        // Parent the box to the dialog: the Settings window may carry
        // Qt::WindowStaysOnTopHint, and a parentless modal box would open
        // underneath it and block the whole app.
        QWidget *owner = parent ? parent->window() : nullptr;
        QMessageBox::information(owner,
                                 QCoreApplication::translate("App", title),
                                 QCoreApplication::translate("App", text));
    });
    return btn;
}

#endif // SETTINGSWIDGETS_H
