#pragma once

#include "ui/RuntimeTelemetry.h"
#include "ui/StudioChrome.h"

#include <QColor>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLinearGradient>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

namespace PreviewAnalytics
{

enum class ChannelMode {
    Composite = 0,
    Red,
    Green,
    Blue,
    Gray,
};

enum class ToolMode {
    Browse = 0,
    RoiSelect,
    RulerMeasure,
    SplitCompare,
};

/// 根据预览通道选择生成可视化副本（不改变流水线底层真实数据）
inline QImage applyChannelFilter(const QImage &src, ChannelMode mode)
{
    if (src.isNull() || mode == ChannelMode::Composite) {
        return src;
    }
    if (mode == ChannelMode::Gray) {
        return src.convertToFormat(QImage::Format_Grayscale8);
    }
    const QImage rgba = src.convertToFormat(QImage::Format_ARGB32);
    QImage out(rgba.size(), QImage::Format_ARGB32);
    if (rgba.isNull() || out.isNull()) {
        return src;
    }
    for (int y = 0; y < rgba.height(); ++y) {
        const auto *inRow = reinterpret_cast<const QRgb *>(rgba.constScanLine(y));
        auto *outRow = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < rgba.width(); ++x) {
            const QRgb px = inRow[x];
            const int a = qAlpha(px);
            int v = 0;
            if (mode == ChannelMode::Red) v = qRed(px);
            else if (mode == ChannelMode::Green) v = qGreen(px);
            else v = qBlue(px);
            outRow[x] = qRgba(v, v, v, a);
        }
    }
    return out;
}

/// 预览页图像直方图与统计看板（R / G / B / Luma 256 级分布与均值/标准差）
class HistogramWidget final : public QWidget
{
public:
    explicit HistogramWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMinimumHeight(104);
        setMaximumHeight(112);
    }

    void setImage(const QImage &image, ChannelMode mode)
    {
        mode_ = mode;
        hasData_ = false;
        binsR_.fill(0);
        binsG_.fill(0);
        binsB_.fill(0);
        binsL_.fill(0);
        minVal_ = 255;
        maxVal_ = 0;
        meanVal_ = 0.0;
        stdVal_ = 0.0;

        if (!image.isNull() && !image.size().isEmpty()) {
            const QImage img = image.convertToFormat(QImage::Format_RGB32);
            const int w = img.width();
            const int h = img.height();
            // 对超高分辨率大图均匀抽样，确保 UI 切换保持 240Hz 零卡顿
            const int step = qMax(1, qMax(w, h) / 480);
            double sum = 0.0;
            double sumSq = 0.0;
            qint64 count = 0;
            isGray_ = image.isGrayscale();

            for (int y = 0; y < h; y += step) {
                const auto *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
                for (int x = 0; x < w; x += step) {
                    const QRgb px = row[x];
                    const int r = qRed(px);
                    const int g = qGreen(px);
                    const int b = qBlue(px);
                    const int l = qGray(px);
                    binsR_[r]++;
                    binsG_[g]++;
                    binsB_[b]++;
                    binsL_[l]++;
                    int statVal = l;
                    if (mode == ChannelMode::Red) statVal = r;
                    else if (mode == ChannelMode::Green) statVal = g;
                    else if (mode == ChannelMode::Blue) statVal = b;
                    minVal_ = qMin(minVal_, statVal);
                    maxVal_ = qMax(maxVal_, statVal);
                    sum += statVal;
                    sumSq += static_cast<double>(statVal) * statVal;
                    ++count;
                }
            }
            if (count > 0) {
                hasData_ = true;
                meanVal_ = sum / count;
                const double var = qMax(0.0, sumSq / count - meanVal_ * meanVal_);
                stdVal_ = std::sqrt(var);
            }
        }
        update();
    }

    QString summaryText() const
    {
        if (!hasData_) return QStringLiteral("暂无直方图数据");
        return QStringLiteral("最小 %1  ·  最大 %2  ·  均值 %3  ·  标准差 %4")
            .arg(minVal_)
            .arg(maxVal_)
            .arg(meanVal_, 0, 'f', 1)
            .arg(stdVal_, 0, 'f', 1);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QRectF r = rect().adjusted(1, 1, -1, -1);
        p.setPen(QPen(QColor(15, 23, 42, 20), 1.0));
        p.setBrush(QColor("#F7F9FC"));
        p.drawRoundedRect(r, 9.0, 9.0);

        // 背景四等分参照竖线
        p.setPen(QPen(QColor(15, 23, 42, 12), 1.0, Qt::DashLine));
        for (int i = 1; i < 4; ++i) {
            const qreal gx = r.left() + r.width() * (i / 4.0);
            p.drawLine(QPointF(gx, r.top() + 4), QPointF(gx, r.bottom() - 4));
        }

        if (!hasData_) {
            p.setPen(QColor("#868B98"));
            p.drawText(r, Qt::AlignCenter, QStringLiteral("无图像直方图"));
            return;
        }

        const QRectF plot = r.adjusted(4, 6, -4, -4);
        const auto drawCurve = [&](const std::array<int, 256> &bins, const QColor &stroke, const QColor &fill) {
            int peak = 1;
            for (int v : bins) peak = qMax(peak, v);
            // 用对数压缩避免暗部或单峰霸占全部高度
            const double denom = std::log1p(static_cast<double>(peak));

            QPainterPath linePath;
            QPainterPath areaPath;
            areaPath.moveTo(plot.left(), plot.bottom());
            for (int i = 0; i < 256; ++i) {
                const qreal x = plot.left() + plot.width() * (i / 255.0);
                const qreal norm = denom > 0.0 ? std::log1p(bins[i]) / denom : 0.0;
                const qreal y = plot.bottom() - plot.height() * norm;
                if (i == 0) linePath.moveTo(x, y);
                else linePath.lineTo(x, y);
                areaPath.lineTo(x, y);
            }
            areaPath.lineTo(plot.right(), plot.bottom());
            areaPath.closeSubpath();

            p.setPen(Qt::NoPen);
            p.setBrush(fill);
            p.drawPath(areaPath);
            p.setPen(QPen(stroke, 1.35));
            p.setBrush(Qt::NoBrush);
            p.drawPath(linePath);
        };

        if (isGray_ || mode_ == ChannelMode::Gray) {
            drawCurve(binsL_, QColor("#4B5563"), QColor(75, 85, 99, 44));
        } else if (mode_ == ChannelMode::Red) {
            drawCurve(binsR_, QColor("#FF3B30"), QColor(255, 59, 48, 48));
        } else if (mode_ == ChannelMode::Green) {
            drawCurve(binsG_, QColor("#34C759"), QColor(52, 199, 89, 48));
        } else if (mode_ == ChannelMode::Blue) {
            drawCurve(binsB_, QColor("#007AFF"), QColor(0, 122, 255, 48));
        } else {
            drawCurve(binsR_, QColor("#FF3B30"), QColor(255, 59, 48, 28));
            drawCurve(binsG_, QColor("#34C759"), QColor(52, 199, 89, 28));
            drawCurve(binsB_, QColor("#007AFF"), QColor(0, 122, 255, 28));
        }
    }

private:
    ChannelMode mode_ = ChannelMode::Composite;
    bool hasData_ = false;
    bool isGray_ = false;
    std::array<int, 256> binsR_{};
    std::array<int, 256> binsG_{};
    std::array<int, 256> binsB_{};
    std::array<int, 256> binsL_{};
    int minVal_ = 0;
    int maxVal_ = 255;
    double meanVal_ = 0.0;
    double stdVal_ = 0.0;
};

/// 快捷键速查弹框（按 ? 或 F1 弹出）
class ShortcutHelpDialog final : public QDialog
{
public:
    explicit ShortcutHelpDialog(QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowTitle(QStringLiteral("快捷键与交互指南"));
        setModal(false);
        resize(540, 500);

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(18, 16, 18, 16);
        root->setSpacing(12);

        auto *title = new QLabel(QStringLiteral("VisionMaster Personal 交互快捷键"), this);
        title->setStyleSheet(QStringLiteral("font-size: 13pt; font-weight: 700; color: #1D1D1F;"));
        root->addWidget(title);

        auto *scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto *content = new QWidget(scroll);
        auto *grid = new QGridLayout(content);
        grid->setSpacing(8);
        grid->setColumnStretch(1, 1);

        int row = 0;
        const auto addSection = [&](const QString &heading) {
            auto *lbl = new QLabel(heading, content);
            lbl->setStyleSheet(QStringLiteral(
                "color: #007AFF; font-size: 9.5pt; font-weight: 700; padding-top: 6px;"));
            grid->addWidget(lbl, row++, 0, 1, 2);
        };
        const auto addRow = [&](const QString &key, const QString &desc) {
            auto *k = new QLabel(key, content);
            k->setStyleSheet(QStringLiteral(
                "background: #EEF1F6; color: #1D1D1F; border: 1px solid rgba(15,23,42,22);"
                "border-radius: 6px; padding: 3px 8px; font-weight: 600; font-size: 8.5pt;"));
            k->setAlignment(Qt::AlignCenter);
            auto *d = new QLabel(desc, content);
            d->setWordWrap(true);
            d->setStyleSheet(QStringLiteral("color: #3A3F4B; font-size: 9.5pt;"));
            grid->addWidget(k, row, 0, Qt::AlignLeft);
            grid->addWidget(d, row, 1, Qt::AlignVCenter);
            ++row;
        };

        addSection(QStringLiteral("流程画布"));
        addRow(QStringLiteral("Tab / 双击空白"), QStringLiteral("弹出快速搜索框并添加节点"));
        addRow(QStringLiteral("拖线至空白松手"), QStringLiteral("自动筛选兼容端口节点并创建连线"));
        addRow(QStringLiteral("右键节点 / 空白"), QStringLiteral("查看参数、旁路节点、复制/分组或新建节点"));
        addRow(QStringLiteral("单击节点"), QStringLiteral("进入该节点的大图预览与检查器"));
        addRow(QStringLiteral("Ctrl + C / V / X / D"), QStringLiteral("复制、粘贴、剪切、创建副本"));
        addRow(QStringLiteral("Ctrl + Z / Ctrl + Y"), QStringLiteral("撤销 / 重做画布修改"));
        addRow(QStringLiteral("Ctrl + O / S / Shift+S"), QStringLiteral("打开、保存、另存为工程文件"));
        addRow(QStringLiteral("? / F1"), QStringLiteral("打开或关闭本快捷键速查"));

        addSection(QStringLiteral("图像预览与开发辅助"));
        addRow(QStringLiteral("滚轮 / 拖拽"), QStringLiteral("锚定指针平滑缩放 / 平移大图"));
        addRow(QStringLiteral("按住 Space (空格)"), QStringLiteral("瞬时切换查看输入原图，松开恢复结果"));
        addRow(QStringLiteral("A/B 对比模式"), QStringLiteral("左右拖动中线实时对比输入与输出图像"));
        addRow(QStringLiteral("ROI 框选模式"), QStringLiteral("拖拽框选区域，可一键复制或写回 ROI 裁剪节点"));
        addRow(QStringLiteral("两点测距模式"), QStringLiteral("点击或拖拽测量像素距离、Δx/Δy 与角度"));
        addRow(QStringLiteral("单击像素"), QStringLiteral("复制当前光标位置的坐标、RGB 与 HSV 值"));
        addRow(QStringLiteral("Esc"), QStringLiteral("退出预览页返回流程画布"));

        grid->setRowStretch(row, 1);
        scroll->setWidget(content);
        root->addWidget(scroll, 1);

        auto *closeBtn = new QPushButton(QStringLiteral("关闭"), this);
        closeBtn->setProperty("accentPrimary", true);
        closeBtn->setCursor(Qt::PointingHandCursor);
        connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
        root->addWidget(closeBtn, 0, Qt::AlignRight);
    }
};

/// 流程画布可收起悬浮运行日志面板（展示耗时与错误原因，双击跳转定位节点）
class RuntimeLogDrawer final : public StudioChrome::FloatingIsland
{
public:
    explicit RuntimeLogDrawer(StudioTelemetry::RuntimeLogStore &store, QWidget *parent)
        : StudioChrome::FloatingIsland(parent, 16)
        , store_(store)
    {
        setFixedSize(410, 260);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 10, 12, 10);
        layout->setSpacing(8);

        auto *header = new QHBoxLayout;
        header->setSpacing(6);
        auto *title = new QLabel(QStringLiteral("执行日志"), this);
        title->setProperty("sectionTitle", true);
        errorFilterBtn_ = new QPushButton(QStringLiteral("仅错误"), this);
        errorFilterBtn_->setCheckable(true);
        errorFilterBtn_->setProperty("islandToggle", true);
        errorFilterBtn_->setCursor(Qt::PointingHandCursor);
        auto *clearBtn = new QPushButton(QStringLiteral("清空"), this);
        clearBtn->setProperty("islandGhost", true);
        clearBtn->setCursor(Qt::PointingHandCursor);
        closeBtn_ = new QPushButton(QStringLiteral("收起"), this);
        closeBtn_->setProperty("islandGhost", true);
        closeBtn_->setCursor(Qt::PointingHandCursor);
        header->addWidget(title);
        header->addStretch();
        header->addWidget(errorFilterBtn_);
        header->addWidget(clearBtn);
        header->addWidget(closeBtn_);

        list_ = new QListWidget(this);
        list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list_->setStyleSheet(QStringLiteral(
            "QListWidget { background: rgba(245, 247, 250, 200); border: 1px solid rgba(15,23,42,16); "
            "border-radius: 10px; padding: 4px; font-size: 8.5pt; }"
            "QListWidget::item { padding: 5px 8px; border-radius: 6px; }"
            "QListWidget::item:selected { background: rgba(0, 122, 255, 24); color: #0066D6; }"));

        layout->addLayout(header);
        layout->addWidget(list_, 1);

        connect(errorFilterBtn_, &QPushButton::toggled, this, [this] { refresh(); });
        connect(clearBtn, &QPushButton::clicked, this, [this] { store_.clear(); });
        connect(closeBtn_, &QPushButton::clicked, this, [this] {
            if (onCloseRequested) onCloseRequested();
        });
        connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
            if (!item || !onNodeLocateRequested) return;
            const qint64 nid = item->data(Qt::UserRole).toLongLong();
            if (nid >= 0) onNodeLocateRequested(nid);
        });
        refresh();
    }

    void refresh()
    {
        const QString filter = errorFilterBtn_->isChecked() ? QStringLiteral("error")
                                                            : QStringLiteral("all");
        const auto items = store_.query(filter, 120);
        list_->clear();
        for (qsizetype i = items.size() - 1; i >= 0; --i) {
            const auto &e = items.at(i);
            QString badge = QStringLiteral("●");
            QColor color("#1E8E3E");
            if (e.level == QStringLiteral("error")) {
                color = QColor("#D93025");
            } else if (e.level == QStringLiteral("warning") || e.level == QStringLiteral("bypass")) {
                color = QColor("#C96A00");
            }
            const QString timeStr =
                e.elapsedMs >= 0.0
                    ? QStringLiteral(" (%1 ms)").arg(e.elapsedMs >= 10.0 ? QString::number(qRound(e.elapsedMs))
                                                                         : QString::number(e.elapsedMs, 'f', 1))
                    : QString();
            const QString line = QStringLiteral("[%1] %2 %3%4 — %5")
                                     .arg(e.timestamp, badge, e.caption, timeStr, e.message);
            auto *row = new QListWidgetItem(line, list_);
            row->setForeground(color);
            row->setData(Qt::UserRole, e.nodeId);
            row->setToolTip(QStringLiteral("双击定位并聚焦节点"));
        }
    }

    std::function<void()> onCloseRequested;
    std::function<void(qint64)> onNodeLocateRequested;

private:
    StudioTelemetry::RuntimeLogStore &store_;
    QPushButton *errorFilterBtn_;
    QPushButton *closeBtn_;
    QListWidget *list_;
};

} // namespace PreviewAnalytics
