#pragma once

#include "shared/CvNodeBase.h"

class GaussianBlurNode final : public CvWorkerNodeBase
{
    Q_OBJECT

public:
    GaussianBlurNode();

    static QString Name();
    QString caption() const override;
    QString name() const override;

protected:
    QString scriptRelativePath() const override;
    bool populateRequest(QJsonObject &request, QString &errorOut) const override;
    QString processingStatusText() const override;

private:
    QSpinBox *kernelSize_ = nullptr;
    QDoubleSpinBox *sigmaX_ = nullptr;
};
