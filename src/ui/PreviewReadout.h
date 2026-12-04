#pragma once

#include <QImage>

inline QString previewPixelText(const QImage &image, QPoint pixel, bool mask = false)
{
    if (!image.rect().contains(pixel)) return {};
    const auto position = QStringLiteral("X: %1   Y: %2").arg(pixel.x()).arg(pixel.y());
    if (image.format() == QImage::Format_Grayscale16) {
        const auto *row = reinterpret_cast<const quint16 *>(image.constScanLine(pixel.y()));
        return position + QStringLiteral("   Gray: %1").arg(row[pixel.x()]);
    }
    if (image.format() == QImage::Format_Grayscale8) {
        return position + QStringLiteral("   Gray: %1").arg(image.constScanLine(pixel.y())[pixel.x()]);
    }
    if (mask) return position + QStringLiteral("   Gray: %1").arg(qGray(image.pixel(pixel)));

    const QColor color = image.pixelColor(pixel);
    auto result = position + QStringLiteral("   R: %1   G: %2   B: %3")
                                .arg(color.red()).arg(color.green()).arg(color.blue());
    if (image.hasAlphaChannel()) result += QStringLiteral("   A: %1").arg(color.alpha());
    return result;
}
