#pragma once

#include <QObject>
#include <QEvent>
#include <QLabel>
#include <QAbstractButton>
#include <QGroupBox>
#include <QLineEdit>
#include <QTabWidget>
#include <QWidget>
#include <functional>
#include <utility>

// Qt only re-runs changeEvent()/retranslateUi() for classes that implement it.
// UI text in this project is mostly created in C++ constructors, so this tiny
// helper binds a widget to a translation callback: the callback is executed
// once immediately and again every time Qt delivers QEvent::LanguageChange.
//
// The binding is parented to the target widget, so it is destroyed with it and
// QWidget::event()'s recursive LanguageChange dispatch reaches it automatically.
class LanguageChangeBinding : public QObject
{
public:
    LanguageChangeBinding(QObject *parent, std::function<void()> apply)
        : QObject(parent), m_apply(std::move(apply))
    {
        m_apply();
    }

protected:
    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::LanguageChange)
            m_apply();
        return QObject::event(event);
    }

private:
    std::function<void()> m_apply;
};

inline void bindTranslation(QObject *target, std::function<void()> apply)
{
    new LanguageChangeBinding(target, std::move(apply));
}

inline void bindText(QLabel *label, std::function<QString()> text)
{
    bindTranslation(label, [label, text = std::move(text)]() { label->setText(text()); });
}

inline void bindText(QAbstractButton *button, std::function<QString()> text)
{
    bindTranslation(button, [button, text = std::move(text)]() { button->setText(text()); });
}

inline void bindTitle(QGroupBox *group, std::function<QString()> title)
{
    bindTranslation(group, [group, title = std::move(title)]() { group->setTitle(title()); });
}

inline void bindToolTip(QWidget *widget, std::function<QString()> tip)
{
    bindTranslation(widget, [widget, tip = std::move(tip)]() { widget->setToolTip(tip()); });
}

inline void bindPlaceholder(QLineEdit *edit, std::function<QString()> text)
{
    bindTranslation(edit, [edit, text = std::move(text)]() { edit->setPlaceholderText(text()); });
}

inline void bindWindowTitle(QWidget *widget, std::function<QString()> title)
{
    bindTranslation(widget, [widget, title = std::move(title)]() { widget->setWindowTitle(title()); });
}

inline void bindTabText(QTabWidget *tabs, int index, std::function<QString()> text)
{
    bindTranslation(tabs, [tabs, index, text = std::move(text)]() {
        if (index >= 0 && index < tabs->count())
            tabs->setTabText(index, text());
    });
}

inline QLabel *makeBoundLabel(QWidget *parent, std::function<QString()> text)
{
    auto *label = new QLabel(parent);
    bindText(label, std::move(text));
    return label;
}
