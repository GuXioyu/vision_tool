#include "filtering/GaussianBlurNode.h"

#include <QSignalBlocker>

GaussianBlurNode::GaussianBlurNode()
    : CvWorkerNodeBase(QStringLiteral("image"), QStringLiteral("blur"))
{
    kernelSize_ = addIntParam(QStringLiteral("核尺寸 ksize（正奇数）"), 1, 99, 5, 2);
    sigmaX_ = addDoubleParam(QStringLiteral("sigmaX（水平标准差）"), 0.0, 100.0, 0.0, 2, 0.5);
    propertyContainer()->setToolTip(
        QStringLiteral("ksize 同时作为宽和高；sigmaX 为 0 时由核尺寸推算。"));

    kernelSize_->disconnect(this);
    QObject::connect(kernelSize_, qOverload<int>(&QSpinBox::valueChanged), this, [this](int val) {
        if (val % 2 == 0) {
            const QSignalBlocker blocker(kernelSize_);
            kernelSize_->setValue(qMin(99, val + 1));
        }
        requestProcessing();
    });
}

QString GaussianBlurNode::Name() { return QStringLiteral("GaussianBlur"); }
QString GaussianBlurNode::caption() const { return QStringLiteral("高斯滤波"); }
QString GaussianBlurNode::name() const { return Name(); }

QString GaussianBlurNode::scriptRelativePath() const
{
    return QStringLiteral("/shared/cv_image_ops.py");
}

QString GaussianBlurNode::processingStatusText() const
{
    return QStringLiteral("正在进行高斯滤波…");
}

bool GaussianBlurNode::populateRequest(QJsonObject &request, QString &errorOut) const
{
    const int k = kernelSize_->value();
    if (k < 1 || k % 2 == 0) {
        errorOut = QStringLiteral("核尺寸 ksize 必须为正奇数");
        return false;
    }
    request.insert(QStringLiteral("operation"), QStringLiteral("gaussian_blur"));
    request.insert(QStringLiteral("ksize"), k);
    request.insert(QStringLiteral("sigma_x"), sigmaX_->value());
    return true;
}
