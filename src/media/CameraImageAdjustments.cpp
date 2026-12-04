#include "media/CameraImageAdjustments.h"

#include <QtGlobal>

namespace VisionMaster {

QImage applyMediaFrameAdjustments(const QImage &image, int brightness, int contrast,
                                  int saturation, int temperature)
{
    if (image.isNull() || (brightness == 0 && contrast == 0
                          && saturation == 0 && temperature == 0)) {
        return image;
    }

    QImage adjusted = image.convertToFormat(QImage::Format_ARGB32);
    const qreal contrastFactor =
        259.0 * (contrast + 255.0) / (255.0 * (259.0 - contrast));
    const qreal brightnessOffset = brightness * 2.55;
    const qreal saturationFactor = 1.0 + saturation / 100.0;
    const qreal temperatureOffset = temperature * 0.45;
    const auto adjustChannel = [contrastFactor, brightnessOffset, saturationFactor](
                                   int channel, int gray, qreal colorOffset) {
        const qreal mixed = gray + (channel - gray) * saturationFactor;
        const qreal adjustedValue = (mixed - 128) * contrastFactor + 128
                                    + brightnessOffset + colorOffset;
        return qBound(0, qRound(adjustedValue), 255);
    };

    for (int y = 0; y < adjusted.height(); ++y) {
        auto *row = reinterpret_cast<QRgb *>(adjusted.scanLine(y));
        for (int x = 0; x < adjusted.width(); ++x) {
            const QRgb pixel = row[x];
            const int gray = qGray(pixel);
            const int red = adjustChannel(qRed(pixel), gray, temperatureOffset);
            const int green = adjustChannel(qGreen(pixel), gray, 0);
            const int blue = adjustChannel(qBlue(pixel), gray, -temperatureOffset);
            row[x] = qRgba(red, green, blue, qAlpha(pixel));
        }
    }

    return adjusted;
}

}
