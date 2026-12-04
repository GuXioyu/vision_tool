#pragma once

#include <QImage>

namespace VisionMaster {

QImage applyMediaFrameAdjustments(const QImage &image, int brightness, int contrast,
                                  int saturation, int temperature);

}
