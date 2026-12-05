#pragma once

#include <QtNodes/NodeDelegateModel>

#include "PythonProcessEnvironment.h"
#include "media/MediaNodes.h"

#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFormLayout>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPointer>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWidget>

/// 单图输入/输出 CV 节点公共基类：统一封装常驻 Python 进程通信、图像编解码、状态与耗时显示及属性面板收发
class CvWorkerNodeBase : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    explicit CvWorkerNodeBase(const QString &inCaption = QStringLiteral("image"),
                              const QString &outCaption = QStringLiteral("output"))
        : inCaption_(inCaption)
        , outCaption_(outCaption)
    {
        widget_ = new QWidget();
        preview_ = new QLabel(QStringLiteral("等待图像"), widget_);
        preview_->setAlignment(Qt::AlignCenter);
        preview_->setMinimumSize(240, 160);
        preview_->setStyleSheet(QStringLiteral(
            "QLabel { background:#F2F4F8; color:#6E7482; "
            "border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
        status_ = new QLabel(QStringLiteral("等待图像"), widget_);
        status_->setWordWrap(true);

        auto *layout = new QVBoxLayout(widget_);
        layout->setContentsMargins(8, 8, 8, 8);
        layout->addWidget(preview_);
        layout->addWidget(status_);

        propertyWidget_ = new QWidget(widget_);
        form_ = new QFormLayout(propertyWidget_);
        propertyWidget_->hide();

        process_ = new PythonWorkerProcess(this);
        QObject::connect(process_, &PythonWorkerProcess::started, this, [this] {
            process_->write(runningRequest_);
            process_->closeWriteChannel();
        });
        QObject::connect(process_, &PythonWorkerProcess::finished,
                         this, &CvWorkerNodeBase::onProcessFinished);
        QObject::connect(process_, &PythonWorkerProcess::errorOccurred,
                         this, &CvWorkerNodeBase::onProcessError);
    }

    ~CvWorkerNodeBase() override
    {
        if (process_ && process_->state() != QProcess::NotRunning) {
            process_->kill();
            process_->waitForFinished(1000);
        }
        delete propertyWidget_.data();
        delete widget_;
    }

    QString portCaption(QtNodes::PortType portType, QtNodes::PortIndex portIndex) const override
    {
        if (portIndex != 0) return {};
        return portType == QtNodes::PortType::In ? inCaption_ : outCaption_;
    }

    bool portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const override { return true; }

    unsigned int nPorts(QtNodes::PortType portType) const override
    {
        return (portType == QtNodes::PortType::In || portType == QtNodes::PortType::Out) ? 1U : 0U;
    }

    QtNodes::NodeDataType dataType(QtNodes::PortType, QtNodes::PortIndex) const override
    {
        return ImageData().type();
    }

    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override
    {
        if (port != 0 || outputImage_.isNull()) return {};
        if (inputIsVideoFrame_) return std::make_shared<VideoFrameData>(outputImage_);
        return std::make_shared<ImageData>(outputImage_);
    }

    void setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port) override
    {
        if (port != 0) return;
        const auto video = std::dynamic_pointer_cast<VideoFrameData>(data);
        const auto image = std::dynamic_pointer_cast<ImageData>(data);
        inputIsVideoFrame_ = video != nullptr;
        inputImage_ = video ? video->image() : (image ? image->image() : QImage());
        requestProcessing();
    }

    QWidget *embeddedWidget() override { return widget_; }
    QWidget *propertyWidget() override { return propertyWidget_; }

    void restorePropertyWidget() override
    {
        if (!propertyWidget_) return;
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }

protected:
    /// 子类实现：返回相对程序运行目录的 Python 脚本路径（如 "/shared/cv_image_ops.py"）
    virtual QString scriptRelativePath() const = 0;

    /// 子类实现：将自身参数写入 JSON 请求（框架已自动注入 "image" Base64 PNG）
    virtual bool populateRequest(QJsonObject &request, QString &errorOut) const = 0;

    /// 子类实现：处理中提示文案
    virtual QString processingStatusText() const { return QStringLiteral("正在处理图像…"); }

    QFormLayout *parameterForm() const { return form_; }
    QWidget *propertyContainer() const { return propertyWidget_; }

    QSpinBox *addIntParam(const QString &label, int minVal, int maxVal, int defaultVal, int step = 1)
    {
        auto *spin = new QSpinBox(propertyWidget_);
        spin->setRange(minVal, maxVal);
        spin->setSingleStep(step);
        spin->setValue(defaultVal);
        form_->addRow(label, spin);
        connect(spin, qOverload<int>(&QSpinBox::valueChanged), this, [this] { requestProcessing(); });
        return spin;
    }

    QDoubleSpinBox *addDoubleParam(const QString &label,
                                   double minVal,
                                   double maxVal,
                                   double defaultVal,
                                   int decimals = 2,
                                   double step = 0.5)
    {
        auto *spin = new QDoubleSpinBox(propertyWidget_);
        spin->setRange(minVal, maxVal);
        spin->setDecimals(decimals);
        spin->setSingleStep(step);
        spin->setValue(defaultVal);
        form_->addRow(label, spin);
        connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged),
                this, [this] { requestProcessing(); });
        return spin;
    }

    QComboBox *addChoiceParam(const QString &label, const QStringList &items, int defaultIndex = 0)
    {
        auto *combo = new QComboBox(propertyWidget_);
        combo->addItems(items);
        if (defaultIndex >= 0 && defaultIndex < combo->count()) {
            combo->setCurrentIndex(defaultIndex);
        }
        form_->addRow(label, combo);
        connect(combo, qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this] { requestProcessing(); });
        return combo;
    }

    QCheckBox *addBoolParam(const QString &label, bool defaultVal = false)
    {
        auto *check = new QCheckBox(label, propertyWidget_);
        check->setChecked(defaultVal);
        form_->addRow(check);
        connect(check, &QCheckBox::toggled, this, [this] { requestProcessing(); });
        return check;
    }

    void requestProcessing()
    {
        outputImage_ = {};
        Q_EMIT dataInvalidated(0);

        if (inputImage_.isNull()) {
            pendingRequest_.clear();
            pendingRun_ = process_->state() != QProcess::NotRunning;
            preview_->clear();
            preview_->setText(QStringLiteral("等待图像"));
            setProperty("vm_lastElapsedMs", QVariant());
            setNodeProcessingStatus(QtNodes::NodeProcessingStatus::Empty);
            setValidationState(QtNodes::NodeValidationState{});
            setProgressValue({});
            status_->setText(QStringLiteral("等待图像"));
            Q_EMIT requestNodeUpdate();
            return;
        }

        QJsonObject request;
        QString paramError;
        if (!populateRequest(request, paramError)) {
            pendingRequest_.clear();
            pendingRun_ = process_->state() != QProcess::NotRunning;
            markFailed(paramError);
            return;
        }

        QByteArray imageBytes;
        QBuffer buffer(&imageBytes);
        if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
            pendingRequest_.clear();
            pendingRun_ = process_->state() != QProcess::NotRunning;
            markFailed(QStringLiteral("无法编码输入图像"));
            return;
        }

        request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
        pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);

        setNodeProcessingStatus(QtNodes::NodeProcessingStatus::Processing);
        setValidationState(QtNodes::NodeValidationState{});
        status_->setText(processingStatusText());
        Q_EMIT requestNodeUpdate();

        if (process_->state() == QProcess::NotRunning) {
            startWorker();
        } else {
            pendingRun_ = true;
        }
    }

private:
    void markFailed(const QString &msg)
    {
        outputImage_ = {};
        preview_->clear();
        preview_->setText(QStringLiteral("处理失败"));
        setProperty("vm_lastElapsedMs", QVariant());
        setProgressValue({});
        setNodeProcessingStatus(QtNodes::NodeProcessingStatus::Failed);
        setValidationState({QtNodes::NodeValidationState::State::Error, msg});
        status_->setText(msg);
        Q_EMIT requestNodeUpdate();
    }

    void startWorker()
    {
        if (pendingRequest_.isEmpty()) return;
        const QString scriptPath = QCoreApplication::applicationDirPath() + scriptRelativePath();
        if (!QFileInfo::exists(scriptPath)) {
            markFailed(QStringLiteral("找不到图像处理脚本：%1").arg(scriptPath));
            return;
        }
        runningRequest_ = pendingRequest_;
        pendingRequest_.clear();
        pendingRun_ = false;
        wallTimer_.restart();
        process_->setProcessEnvironment(pythonProcessEnvironment());
        process_->start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
    }

    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
    {
        const QByteArray output = process_->readAllStandardOutput();
        const QByteArray error = process_->readAllStandardError().trimmed();
        if (pendingRun_) {
            if (!pendingRequest_.isEmpty()) startWorker();
            return;
        }
        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            markFailed(QStringLiteral("%1失败：%2").arg(caption(), QString::fromUtf8(error)));
            return;
        }

        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(output, &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
            markFailed(QStringLiteral("Python 返回了无效结果"));
            return;
        }

        const QJsonObject result = doc.object();
        const QByteArray imageBytes =
            QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
        const QImage resultImage = QImage::fromData(imageBytes, "PNG");
        const QJsonArray shape = result.value(QStringLiteral("shape")).toArray();
        const int channels = result.value(QStringLiteral("channels")).toInt();
        if (resultImage.isNull() || (shape.size() != 2 && shape.size() != 3)
            || shape.at(0).toInt() != resultImage.height()
            || shape.at(1).toInt() != resultImage.width()
            || channels < 1 || channels > 4) {
            markFailed(QStringLiteral("Python 返回了无效结果图像"));
            return;
        }

        outputImage_ = resultImage;
        const double pyMs = process_->lastElapsedMs();
        const double ms = pyMs > 0.0 ? pyMs : static_cast<double>(wallTimer_.elapsed());
        setProperty("vm_lastElapsedMs", ms);
        setNodeProcessingStatus(QtNodes::NodeProcessingStatus::Updated);
        setValidationState(QtNodes::NodeValidationState{});
        setProgressValue(ms >= 10.0 ? QStringLiteral("%1 ms").arg(qRound(ms))
                                    : QStringLiteral("%1 ms").arg(ms, 0, 'f', 1));
        preview_->setText({});
        preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
            preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        status_->setText(QStringLiteral("输出：%1 × %2，%3 通道 %4")
                             .arg(outputImage_.width())
                             .arg(outputImage_.height())
                             .arg(channels)
                             .arg(result.value(QStringLiteral("dtype")).toString()));
        Q_EMIT dataUpdated(0);
        Q_EMIT requestNodeUpdate();
    }

    void onProcessError(QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart) {
            pendingRun_ = false;
            pendingRequest_.clear();
            markFailed(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    }

    QString inCaption_;
    QString outCaption_;
    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QFormLayout *form_ = nullptr;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    PythonWorkerProcess *process_ = nullptr;
    QElapsedTimer wallTimer_;
    QImage inputImage_;
    QImage outputImage_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool pendingRun_ = false;
    bool inputIsVideoFrame_ = false;
};
