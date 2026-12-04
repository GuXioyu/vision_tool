#pragma once

#include "drawing/draw_contours/DrawContoursNode.h"

class PolylinesNode final : public DrawContoursNode
{
public:
    PolylinesNode() : DrawContoursNode(true) {}

    static QString Name() { return QStringLiteral("Polylines"); }
    QString name() const override { return Name(); }
    QString caption() const override { return QStringLiteral("绘制折线"); }
};
