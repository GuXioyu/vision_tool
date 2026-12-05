#pragma once

#include <QImage>

/// 格式化预览像素读数（彩色图像同时显示 RGB 与 OpenCV/标准 HSV 参考值）
inline QString previewPixelText(const QImage &image, QPoint pixel, bool mask = false)
{
    if (!image.rect().contains(pixel)) return {};
    const auto position = QStringLiteral("X:%1 Y:%2").arg(pixel.x()).arg(pixel.y());
    if (image.format() == QImage::Format_Grayscale16) {
        const auto *row = reinterpret_cast<const quint16 *>(image.constScanLine(pixel.y()));
        return position + QStringLiteral("   Gray: %1").arg(row[pixel.x()]);
    }
    if (image.format() == QImage::Format_Grayscale8) {
        return position + QStringLiteral("   Gray: %1").arg(image.constScanLine(pixel.y())[pixel.x()]);
    }
    if (mask) return position + QStringLiteral("   Gray: %1").arg(qGray(image.pixel(pixel)));

    const QColor color = image.pixelColor(pixel);
    const int hDeg = qMax(0, color.hsvHue());
    const int sPct = qRound(color.hsvSaturation() * 100.0 / 255.0);
    const int vPct = qRound(color.value() * 100.0 / 255.0);
    auto result = position
                  + QStringLiteral("   RGB(%1,%2,%3)   HSV(%4°,%5%,%6%)")
                        .arg(color.red())
                        .arg(color.green())
                        .arg(color.blue())
                        .arg(hDeg)
                        .arg(sPct)
                        .arg(vPct);
    if (image.hasAlphaChannel()) result += QStringLiteral("   A:%1").arg(color.alpha());
    return result;
}
