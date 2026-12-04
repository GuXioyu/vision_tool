#pragma once

#include "ui/SpringMotion.h"

#include <QApplication>
#include <QComboBox>
#include <QEvent>
#include <QGraphicsProxyWidget>
#include <QMenu>
#include <QPropertyAnimation>
#include <QStyleOptionComboBox>

namespace DropdownMotion
{
class PopupFilter final : public QObject
{
public:
    explicit PopupFilter(QApplication &app) : QObject(&app) {}

protected:
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() != QEvent::Show && event->type() != QEvent::Hide) return false;

        auto *popup = qobject_cast<QWidget *>(object);
        if (!popup || popup->windowType() != Qt::Popup) return false;

        const bool isComboPopup = qobject_cast<QComboBox *>(popup->parentWidget()) != nullptr;
        const bool isMenuPopup = qobject_cast<QMenu *>(popup) != nullptr;
        if (!isComboPopup && !isMenuPopup) return false;

        const auto animationName = QStringLiteral("dropdownOpenMotion");
        auto *animation = popup->findChild<QPropertyAnimation *>(animationName, Qt::FindDirectChildrenOnly);
        if (animation) {
            animation->stop();
            if (auto *target = animation->targetObject()) {
                target->setProperty(animation->propertyName().constData(), 1.0);
            }
        }
        if (event->type() == QEvent::Hide) return false;

        auto *proxy = popup->graphicsProxyWidget();
        if (isComboPopup && !proxy) {
            auto *combo = qobject_cast<QComboBox *>(popup->parentWidget());
            QStyleOptionComboBox option;
            option.initFrom(combo);
            option.editable = combo->isEditable();
            if (QApplication::isEffectEnabled(Qt::UI_AnimateCombo)
                && !combo->style()->styleHint(QStyle::SH_ComboBox_Popup, &option, combo)) {
                return false;
            }
        }

        if (!animation) {
            animation = new QPropertyAnimation(popup);
            animation->setObjectName(animationName);
            animation->setEasingCurve(StudioMotion::appleSpringCurve());
        }
        if (proxy) {
            animation->setTargetObject(proxy);
            animation->setPropertyName("opacity");
        } else {
            animation->setTargetObject(popup);
            animation->setPropertyName("windowOpacity");
        }
        animation->setDuration(190);
        animation->setStartValue(0.72);
        animation->setEndValue(1.0);
        animation->start();
        return false;
    }
};

inline void install(QApplication &app)
{
    app.installEventFilter(new PopupFilter(app));
}
} // namespace DropdownMotion
