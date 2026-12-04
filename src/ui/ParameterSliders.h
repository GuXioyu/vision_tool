#pragma once

#include <QDoubleSpinBox>
#include <QEvent>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QWheelEvent>

#include <cmath>
#include <functional>
#include <limits>
#include <type_traits>

namespace ParameterSliders
{
inline constexpr auto sliderName = "parameterSlider";

class Slider final : public QSlider
{
public:
    explicit Slider(QAbstractSpinBox *spin)
        : QSlider(Qt::Horizontal, spin->parentWidget()), spin_(spin)
    {
        setObjectName(QString::fromLatin1(sliderName));
        setMinimumWidth(44);
        setFocusPolicy(Qt::StrongFocus);
        setEnabled(spin->isEnabled());
        setVisible(!spin->isHidden());
        spin->installEventFilter(this);
    }

    std::function<void()> refresh;

protected:
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (object == spin_) {
            if (event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent) {
                setVisible(!spin_->isHidden());
            } else if (event->type() == QEvent::EnabledChange) {
                setEnabled(spin_->isEnabled());
            } else if (event->type() == QEvent::Paint && refresh) {
                // Some nodes update the spin range with signals blocked.
                refresh();
            }
        }
        return QSlider::eventFilter(object, event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (refresh) refresh();
        QSlider::mousePressEvent(event);
    }

    void wheelEvent(QWheelEvent *event) override
    {
        if (hasFocus()) {
            QSlider::wheelEvent(event);
        } else {
            event->ignore();
        }
    }

private:
    QAbstractSpinBox *spin_;
};

// Insert a layout, not a QWidget, so the existing control keeps its QObject
// parent and its position in workflow parameter order.
inline QHBoxLayout *insertSliderRow(QLayout *layout, QWidget *field)
{
    if (!layout) return nullptr;
    for (int index = 0; index < layout->count(); ++index) {
        auto *item = layout->itemAt(index);
        if (item->widget() != field) {
            if (auto *row = insertSliderRow(item->layout(), field)) return row;
            continue;
        }

        auto *row = new QHBoxLayout;
        row->setSpacing(10);
        if (auto *form = qobject_cast<QFormLayout *>(layout)) {
            int formRow;
            QFormLayout::ItemRole role;
            form->getItemPosition(index, &formRow, &role);
            if (const auto *label = qobject_cast<QLabel *>(form->labelForField(field));
                label && field->accessibleName().isEmpty()) {
                field->setAccessibleName(label->text());
            }
            delete form->takeAt(index);
            form->setLayout(formRow, role, row);
        } else if (auto *box = qobject_cast<QBoxLayout *>(layout)) {
            const int stretch = box->stretch(index);
            delete box->takeAt(index);
            box->insertLayout(index, row, stretch);
        } else if (auto *grid = qobject_cast<QGridLayout *>(layout)) {
            int gridRow, column, rowSpan, columnSpan;
            grid->getItemPosition(index, &gridRow, &column, &rowSpan, &columnSpan);
            delete grid->takeAt(index);
            grid->addLayout(row, gridRow, column, rowSpan, columnSpan);
        } else {
            delete row;
            return nullptr;
        }
        return row;
    }
    return nullptr;
}

template <typename SpinBox>
void addSlider(SpinBox *spin)
{
    if (spin->isReadOnly() || spin->maximum() <= spin->minimum()) return;
    using Value = decltype(spin->value());
    const double span = double(spin->maximum()) - spin->minimum();
    if (!std::isfinite(span) || spin->minimum() == std::numeric_limits<Value>::lowest()
        || spin->maximum() == std::numeric_limits<Value>::max()) {
        spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
        return;
    }
    auto *row = insertSliderRow(spin->parentWidget()->layout(), spin);
    if (!row) return;

    auto *slider = new Slider(spin);
    slider->setAccessibleName(spin->accessibleName());
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    spin->setMaximumWidth(98);
    row->addWidget(slider, 1);
    row->addWidget(spin);

    slider->refresh = [spin, slider] {
        const double span = double(spin->maximum()) - spin->minimum();
        double step = spin->singleStep();
        if constexpr (std::is_same_v<SpinBox, QDoubleSpinBox>) {
            step = std::pow(10.0, -spin->decimals());
        }
        if (step <= 0) step = 1;
        const int ticks = int(qBound(1.0, std::ceil(span / step), 1000.0));
        const QSignalBlocker blocker(slider);
        slider->setRange(0, ticks);
        const double fraction = span > 0 ? (double(spin->value()) - spin->minimum()) / span : 0;
        slider->setValue(qRound(fraction * ticks));
    };

    QObject::connect(spin, &SpinBox::valueChanged, slider, slider->refresh);
    QObject::connect(slider, &QSlider::valueChanged, spin, [spin, slider](int value) {
        const double minimum = spin->minimum();
        const double span = double(spin->maximum()) - minimum;
        const double offset = span * (double(value) / slider->maximum());
        if constexpr (std::is_same_v<SpinBox, QSpinBox>) {
            const int step = qMax(1, spin->singleStep());
            const double snapped = minimum + std::round(offset / step) * step;
            spin->setValue(value == slider->maximum() ? spin->maximum()
                                                     : int(qMin(snapped, double(spin->maximum()))));
        } else {
            spin->setValue(minimum + offset);
        }
        slider->refresh();
    });
    slider->refresh();
}

inline void enhance(QWidget *panel)
{
    if (panel->property("parameterSlidersReady").toBool()) return;
    panel->setProperty("parameterSlidersReady", true);

    // These panels already provide the native slider/field combinations.
    if (panel->findChild<QSlider *>()) return;
    for (auto *spin : panel->findChildren<QSpinBox *>()) addSlider(spin);
    for (auto *spin : panel->findChildren<QDoubleSpinBox *>()) addSlider(spin);
}
}
