#include "media/MediaNodes.h"
#include "media/CameraImageAdjustments.h"

#include <QCamera>
#include <QCameraDevice>
#include <QComboBox>
#include <QDir>
#include <QDialog>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QImageReader>
#include <QLabel>
#include <QMediaCaptureSession>
#include <QMediaMetaData>
#include <QMediaDevices>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QtMath>
#include <QVBoxLayout>
#include <QVideoFrame>

#include <algorithm>
#include <array>
#include <functional>
#include <limits>

static bool isUniformDarkFrame(const QImage &image)
{
    const QRgb reference = image.pixel(0, 0);
    if (qRed(reference) > 16 || qGreen(reference) > 16 || qBlue(reference) > 16) {
        return false;
    }
    // Sample across the frame without adding a second full-resolution pass.
    for (int row = 0; row <= 8; ++row) {
        const int y = qMin(image.height() - 1, image.height() * row / 8);
        for (int column = 0; column <= 8; ++column) {
            const int x = qMin(image.width() - 1, image.width() * column / 8);
            if (image.pixel(x, y) != reference) {
                return false;
            }
        }
    }
    return true;
}

class ImageAdjustmentControls final : public QGroupBox
{
public:
    ImageAdjustmentControls(QWidget *parent, const std::function<void()> &onChange)
        : QGroupBox(QStringLiteral("图像调节"), parent)
    {
        setObjectName(QStringLiteral("mediaImageAdjustments"));
        const QString captions[] = {
            QStringLiteral("亮度"), QStringLiteral("对比度"),
            QStringLiteral("饱和度"), QStringLiteral("色温")
        };
        auto *layout = new QFormLayout(this);
        for (std::size_t i = 0; i < settings_.size(); ++i) {
            auto &setting = settings_[i];
            auto *row = new QWidget(this);
            auto *rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            auto *slider = new QSlider(Qt::Horizontal, row);
            slider->setRange(-100, 100);
            slider->setAccessibleName(captions[i]);
            slider->setObjectName(QString::fromLatin1(setting.key));
            if (QLatin1String(setting.key) == QLatin1String("temperature")) {
                slider->setToolTip(QStringLiteral("负值偏冷，正值偏暖"));
            }
            auto *value = new QLabel(QStringLiteral("0"), row);
            value->setMinimumWidth(36);
            value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            rowLayout->addWidget(slider, 1);
            rowLayout->addWidget(value);
            layout->addRow(captions[i], row);
            setting.slider = slider;
            setting.value = value;
            connect(slider, &QSlider::valueChanged, this, [value, onChange](int level) {
                value->setText(QString::number(level));
                onChange();
            });
        }
        auto *reset = new QPushButton(QStringLiteral("重置图像调节"), this);
        layout->addRow(reset);
        connect(reset, &QPushButton::clicked, this, [this, onChange] {
            restore({});
            onChange();
        });
    }

    QJsonObject state() const
    {
        QJsonObject state;
        for (const auto &setting : settings_) {
            state.insert(QLatin1String(setting.key), setting.slider->value());
        }
        return state;
    }

    void restore(const QJsonObject &state)
    {
        for (const auto &setting : settings_) {
            const QSignalBlocker blocker(setting.slider);
            setting.slider->setValue(state.value(QLatin1String(setting.key)).toInt());
            setting.value->setText(QString::number(setting.slider->value()));
        }
    }

    QImage apply(const QImage &image) const
    {
        return VisionMaster::applyMediaFrameAdjustments(
            image, settings_[0].slider->value(), settings_[1].slider->value(),
            settings_[2].slider->value(), settings_[3].slider->value());
    }

private:
    struct Setting
    {
        const char *key;
        QSlider *slider = nullptr;
        QLabel *value = nullptr;
    };

    std::array<Setting, 4> settings_{{{"brightness"}, {"contrast"},
                                      {"saturation"}, {"temperature"}}};
};

ImageData::ImageData(QImage image)
    : image_(std::move(image))
{}

QtNodes::NodeDataType ImageData::type() const
{
    return {QStringLiteral("image"), QStringLiteral("Image")};
}

const QImage &ImageData::image() const
{
    return image_;
}

VideoFrameData::VideoFrameData(QImage image)
    : image_(std::move(image))
{}

QtNodes::NodeDataType VideoFrameData::type() const
{
    return ImageData().type();
}

const QImage &VideoFrameData::image() const
{
    return image_;
}

PictureNode::PictureNode()
{
    widget_ = new QWidget();
    preview_ = new QLabel(QStringLiteral("打开一张图片"));
    status_ = new QLabel(QStringLiteral("未载入"));
    previousButton_ = new QPushButton();
    nextButton_ = new QPushButton();
    auto *openButton = new QPushButton(QStringLiteral("打开图片"));
    previousButton_->setIcon(QIcon(QStringLiteral(":/navigation/chevron-left.svg")));
    nextButton_->setIcon(QIcon(QStringLiteral(":/navigation/chevron-right.svg")));
    previousButton_->setAccessibleName(QStringLiteral("上一张"));
    nextButton_->setAccessibleName(QStringLiteral("下一张"));
    previousButton_->setToolTip(previousButton_->accessibleName());
    nextButton_->setToolTip(nextButton_->accessibleName());
    for (auto *button : {previousButton_, nextButton_}) {
        button->setFixedSize(32, 30);
        button->setIconSize(QSize(18, 18));
        button->setObjectName(QStringLiteral("pictureStep"));
    }
    openButton->setObjectName(QStringLiteral("pictureOpen"));
    widget_->setStyleSheet(QStringLiteral(
        "QPushButton { border: 1px solid rgba(15,23,42,20); border-radius: 7px; padding: 5px 10px;"
        "  background: #F4F6FA; color: #1D1D1F; }"
        "QPushButton:hover { background: #E9EEF5; border-color: rgba(15,23,42,36); }"
        "QPushButton:pressed { background: #DCE4EE; }"
        "QPushButton#pictureStep { background: rgba(15,23,42,10); border-color: transparent; padding: 0; }"
        "QPushButton#pictureStep:hover:enabled { background: rgba(15,23,42,22); }"
        "QPushButton#pictureStep:pressed { background: rgba(15,23,42,34); }"
        "QPushButton#pictureOpen { background: rgba(0,122,255,24); color: #0066D6; border-color: rgba(0,122,255,64); }"
        "QPushButton#pictureOpen:hover { background: #007AFF; color: #FFFFFF; border-color: #007AFF; }"
        "QPushButton#pictureOpen:pressed { background: #0062CC; color: #FFFFFF; }"
        "QPushButton:focus { border-color: #007AFF; }"));

    preview_->setAlignment(Qt::AlignCenter);
    preview_->setObjectName(QStringLiteral("canvasThumbnail"));
    preview_->setMinimumSize(240, 160);
    preview_->setStyleSheet(QStringLiteral(
        "background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px;"));
    status_->setWordWrap(true);
    status_->setMinimumWidth(240);

    auto *navigation = new QHBoxLayout();
    navigation->setSpacing(4);
    navigation->addWidget(previousButton_);
    navigation->addWidget(nextButton_);
    navigation->addStretch();
    navigation->addWidget(openButton);

    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(preview_);
    layout->addWidget(status_);
    layout->addLayout(navigation);
    adjustments_ = new ImageAdjustmentControls(widget_, [this] { applyImageAdjustments(); });
    layout->addWidget(adjustments_);
    adjustments_->hide();
    layout->setContentsMargins(8, 8, 8, 8);

    QObject::connect(openButton, &QPushButton::clicked, widget_, [this] { openImage(); });
    QObject::connect(previousButton_, &QPushButton::clicked, widget_, [this] {
        showImageAt(imageIndex_ - 1);
    });
    QObject::connect(nextButton_, &QPushButton::clicked, widget_, [this] {
        showImageAt(imageIndex_ + 1);
    });
    refreshControls();
}

PictureNode::~PictureNode()
{
    delete widget_;
}

QString PictureNode::Name()
{
    return QStringLiteral("Picture");
}

QString PictureNode::caption() const
{
    return Name();
}

QString PictureNode::name() const
{
    return Name();
}

unsigned int PictureNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType PictureNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> PictureNode::outData(QtNodes::PortIndex)
{
    return std::make_shared<ImageData>(image_);
}

void PictureNode::setInData(std::shared_ptr<QtNodes::NodeData>, QtNodes::PortIndex)
{}

QWidget *PictureNode::embeddedWidget()
{
    return widget_;
}

void PictureNode::openImage()
{
    QFileDialog dialog(nullptr, QStringLiteral("打开图片"));
    dialog.setOption(QFileDialog::DontUseNativeDialog);
    dialog.setFileMode(QFileDialog::ExistingFile);
    dialog.setDirectory(QDir::homePath());
    dialog.setNameFilter(QStringLiteral("图片 (*.png *.jpg *.jpeg *.bmp *.gif *.tif *.tiff *.webp)"));
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    loadImageFile(dialog.selectedFiles().first());
}

bool PictureNode::supportsFile(const QString &fileName)
{
    const QStringList extensions = {QStringLiteral("png"),
                                    QStringLiteral("jpg"),
                                    QStringLiteral("jpeg"),
                                    QStringLiteral("bmp"),
                                    QStringLiteral("gif"),
                                    QStringLiteral("tif"),
                                    QStringLiteral("tiff"),
                                    QStringLiteral("webp")};
    return extensions.contains(QFileInfo(fileName).suffix(), Qt::CaseInsensitive);
}

void PictureNode::loadImageFile(const QString &fileName)
{
    const QFileInfo selectedFile(fileName);
    imageDirectory_ = selectedFile.absolutePath();
    const QStringList filters = {QStringLiteral("*.png"),
                                 QStringLiteral("*.jpg"),
                                 QStringLiteral("*.jpeg"),
                                 QStringLiteral("*.bmp"),
                                 QStringLiteral("*.gif"),
                                 QStringLiteral("*.tif"),
                                 QStringLiteral("*.tiff"),
                                 QStringLiteral("*.webp")};
    imageFiles_ = QDir(selectedFile.absolutePath())
                      .entryList(filters, QDir::Files, QDir::Name | QDir::IgnoreCase);

    const int selectedIndex = imageFiles_.indexOf(selectedFile.fileName());
    if (selectedIndex < 0) {
        imageFiles_ = {selectedFile.fileName()};
        showImageAt(0);
        return;
    }

    showImageAt(selectedIndex);
}

void PictureNode::loadBatchImageFile(const QString &fileName, const QJsonObject &state)
{
    adjustments_->restore(state);
    const QFileInfo file(fileName);
    imageDirectory_ = file.absolutePath();
    imageFiles_ = {file.fileName()};
    showImageAt(0);
}

QJsonObject PictureNode::workflowMedia() const
{
    auto state = adjustments_->state();
    if (imageIndex_ >= 0 && imageIndex_ < imageFiles_.size()) {
        state.insert(QStringLiteral("path"), QDir(imageDirectory_).filePath(imageFiles_.at(imageIndex_)));
    }
    return state;
}

void PictureNode::restoreWorkflowMedia(const QJsonObject &state)
{
    adjustments_->restore(state);
    const QString fileName = state.value(QStringLiteral("path")).toString();
    if (fileName.isEmpty()) {
        return;
    }
    const QFileInfo file(fileName);
    if (file.isFile()) {
        loadImageFile(file.absoluteFilePath());
        return;
    }

    imageDirectory_ = file.absolutePath();
    imageFiles_ = {file.fileName()};
    imageIndex_ = 0;
    rawImage_ = {};
    image_ = {};
    preview_->clear();
    preview_->setText(QStringLiteral("图片文件未找到"));
    preview_->setToolTip(fileName);
    status_->setText(QStringLiteral("请重新选择图片：%1").arg(file.fileName()));
    refreshControls();
    Q_EMIT dataInvalidated(0);
}

void PictureNode::showImageAt(int index)
{
    if (index < 0 || index >= imageFiles_.size()) {
        refreshControls();
        return;
    }

    const QString resolvedPath = QDir(imageDirectory_).filePath(imageFiles_.at(index));
    QImageReader reader(resolvedPath);
    const QImage nextImage = reader.read();
    if (nextImage.isNull()) {
        imageIndex_ = index;
        rawImage_ = {};
        image_ = {};
        preview_->setPixmap({});
        preview_->setText(QStringLiteral("无法打开图片"));
        status_->setText(QStringLiteral("无法打开图片：%1").arg(reader.errorString()));
        refreshControls();
        Q_EMIT dataUpdated(0);
        return;
    }

    imageIndex_ = index;
    rawImage_ = nextImage;
    preview_->setToolTip(resolvedPath);
    status_->setText(QStringLiteral("%1  (%2/%3)")
                         .arg(QFileInfo(resolvedPath).fileName())
                         .arg(imageIndex_ + 1)
                         .arg(imageFiles_.size()));
    refreshControls();
    applyImageAdjustments();
}

void PictureNode::applyImageAdjustments()
{
    if (rawImage_.isNull()) {
        return;
    }
    image_ = adjustments_->apply(rawImage_);
    preview_->setPixmap(QPixmap::fromImage(image_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    Q_EMIT dataUpdated(0);
}

void PictureNode::refreshControls()
{
    previousButton_->setEnabled(imageIndex_ > 0);
    nextButton_->setEnabled(imageIndex_ >= 0 && imageIndex_ + 1 < imageFiles_.size());
}

VideoNode::VideoNode()
{
    widget_ = new QWidget();
    preview_ = new QLabel(QStringLiteral("打开一个视频"));
    status_ = new QLabel(QStringLiteral("未载入"));
    seekSlider_ = new QSlider(Qt::Horizontal);
    seekSlider_->setAccessibleName(QStringLiteral("视频进度"));
    seekSlider_->setTracking(false);
    previousFrameButton_ = new QPushButton(QStringLiteral("上一帧"));
    nextFrameButton_ = new QPushButton(QStringLiteral("下一帧"));
    playButton_ = new QPushButton(QStringLiteral("播放"));
    auto *openButton = new QPushButton(QStringLiteral("打开视频"));

    preview_->setAlignment(Qt::AlignCenter);
    preview_->setObjectName(QStringLiteral("canvasThumbnail"));
    preview_->setMinimumSize(240, 160);
    preview_->setStyleSheet(QStringLiteral(
        "background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px;"));
    status_->setWordWrap(true);
    status_->setMinimumWidth(240);

    auto *controls = new QHBoxLayout();
    controls->addWidget(previousFrameButton_);
    controls->addWidget(playButton_);
    controls->addWidget(nextFrameButton_);
    controls->addWidget(openButton);

    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(preview_);
    layout->addWidget(seekSlider_);
    layout->addWidget(status_);
    layout->addLayout(controls);
    adjustments_ = new ImageAdjustmentControls(widget_, [this] { applyImageAdjustments(); });
    layout->addWidget(adjustments_);
    adjustments_->hide();
    layout->setContentsMargins(8, 8, 8, 8);

    player_ = new QMediaPlayer(this);
    videoSink_ = new QVideoSink(player_);
    player_->setVideoOutput(videoSink_);

    QObject::connect(openButton, &QPushButton::clicked, widget_, [this] { openVideo(); });
    QObject::connect(playButton_, &QPushButton::clicked, widget_, [this] {
        if (player_->playbackState() == QMediaPlayer::PlayingState) {
            player_->pause();
        } else {
            player_->play();
        }
    });
    QObject::connect(previousFrameButton_, &QPushButton::clicked, widget_, [this] {
        stepFrame(-1);
    });
    QObject::connect(nextFrameButton_, &QPushButton::clicked, widget_, [this] {
        stepFrame(1);
    });
    QObject::connect(seekSlider_, &QSlider::valueChanged, widget_, [this](int value) {
        const qint64 lastPosition = player_->duration() - 1;
        if (lastPosition > 0 && seekSlider_->maximum() > 0) {
            const qreal fraction = qreal(value) / seekSlider_->maximum();
            seekTo(qRound64(fraction * lastPosition));
        }
    });
    QObject::connect(videoSink_, &QVideoSink::videoFrameChanged, widget_, [this](const QVideoFrame &frame) {
        const QImage image = frame.toImage();
        if (!image.isNull()) {
            updatePreview(image);
        }
    });
    QObject::connect(player_, &QMediaPlayer::playbackStateChanged, widget_, [this] {
        updateControls();
    });
    QObject::connect(player_, &QMediaPlayer::mediaStatusChanged, widget_, [this] {
        updateControls();
    });
    QObject::connect(player_, &QMediaPlayer::seekableChanged, widget_, [this] {
        updateControls();
    });
    QObject::connect(player_, &QMediaPlayer::errorOccurred, widget_, [this](QMediaPlayer::Error, const QString &message) {
        showError(message);
    });
    QObject::connect(player_, &QMediaPlayer::durationChanged, widget_, [this] {
        updateControls();
    });
    QObject::connect(player_, &QMediaPlayer::positionChanged, widget_, [this](qint64 position) {
        updateControls();
        if (!player_->source().isEmpty()) {
            status_->setText(QStringLiteral("%1 ms / %2 ms").arg(position).arg(player_->duration()));
        }
    });
    updateControls();
}

VideoNode::~VideoNode()
{
    delete widget_;
}

QString VideoNode::Name()
{
    return QStringLiteral("Video");
}

QString VideoNode::caption() const
{
    return Name();
}

QString VideoNode::name() const
{
    return Name();
}

unsigned int VideoNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType VideoNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return VideoFrameData().type();
}

std::shared_ptr<QtNodes::NodeData> VideoNode::outData(QtNodes::PortIndex)
{
    return std::make_shared<VideoFrameData>(image_);
}

void VideoNode::setInData(std::shared_ptr<QtNodes::NodeData>, QtNodes::PortIndex)
{}

QWidget *VideoNode::embeddedWidget()
{
    return widget_;
}

void VideoNode::openVideo()
{
    const QString fileName = QFileDialog::getOpenFileName(
        widget_,
        QStringLiteral("打开视频"),
        QDir::homePath(),
        QStringLiteral("视频 (*.mp4 *.avi *.mov *.mkv *.wmv *.m4v)"));
    if (fileName.isEmpty()) {
        return;
    }

    loadVideoFile(fileName);
}

bool VideoNode::supportsFile(const QString &fileName)
{
    const QStringList extensions = {QStringLiteral("mp4"),
                                    QStringLiteral("avi"),
                                    QStringLiteral("mov"),
                                    QStringLiteral("mkv"),
                                    QStringLiteral("wmv"),
                                    QStringLiteral("m4v")};
    return extensions.contains(QFileInfo(fileName).suffix(), Qt::CaseInsensitive);
}

void VideoNode::loadVideoFile(const QString &fileName)
{
    player_->stop();
    videoFilePath_ = QFileInfo(fileName).absoluteFilePath();
    rawImage_ = {};
    image_ = {};
    preview_->clear();
    preview_->setText(QStringLiteral("正在载入视频…"));
    preview_->setToolTip(videoFilePath_);
    status_->setText(QFileInfo(fileName).fileName());
    Q_EMIT dataInvalidated(0);
    player_->setSource(QUrl::fromLocalFile(videoFilePath_));
    updateControls();
}

QJsonObject VideoNode::workflowMedia() const
{
    auto state = adjustments_->state();
    if (!videoFilePath_.isEmpty()) {
        state.insert(QStringLiteral("path"), videoFilePath_);
    }
    return state;
}

void VideoNode::restoreWorkflowMedia(const QJsonObject &state)
{
    adjustments_->restore(state);
    const QString fileName = state.value(QStringLiteral("path")).toString();
    if (fileName.isEmpty()) {
        return;
    }
    const QFileInfo file(fileName);
    if (file.isFile()) {
        loadVideoFile(file.absoluteFilePath());
        return;
    }

    player_->setSource({});
    videoFilePath_ = file.absoluteFilePath();
    rawImage_ = {};
    image_ = {};
    preview_->clear();
    preview_->setText(QStringLiteral("视频文件未找到"));
    preview_->setToolTip(fileName);
    status_->setText(QStringLiteral("请重新选择视频：%1").arg(file.fileName()));
    updateControls();
    Q_EMIT dataInvalidated(0);
}

void VideoNode::updatePreview(const QImage &image)
{
    rawImage_ = image;
    status_->setText(QStringLiteral("%1 ms / %2 ms")
                         .arg(player_->position())
                         .arg(player_->duration()));
    applyImageAdjustments();
}

void VideoNode::applyImageAdjustments()
{
    if (rawImage_.isNull()) {
        return;
    }
    image_ = adjustments_->apply(rawImage_);
    preview_->setPixmap(QPixmap::fromImage(image_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    Q_EMIT dataUpdated(0);
}

void VideoNode::stepFrame(int direction)
{
    if (player_->playbackState() == QMediaPlayer::PlayingState || !seekSlider_->isEnabled()) {
        return;
    }

    const qreal frameRate = player_->metaData().value(QMediaMetaData::VideoFrameRate).toReal();
    if (frameRate <= 0.0) {
        showError(QStringLiteral("视频未提供帧率，暂时无法逐帧切换。"));
        return;
    }

    const qint64 frameDuration = qMax<qint64>(1, qRound(1000.0 / frameRate));
    seekTo(player_->position() + direction * frameDuration);
}

void VideoNode::seekTo(qint64 position)
{
    if (!seekSlider_->isEnabled()) {
        return;
    }
    player_->setPosition(qBound<qint64>(0, position, player_->duration() - 1));
    if (player_->playbackState() == QMediaPlayer::StoppedState) {
        player_->pause();
    }
}

void VideoNode::updateControls()
{
    const bool hasVideo = !player_->source().isEmpty();
    const bool isPlaying = player_->playbackState() == QMediaPlayer::PlayingState;
    const qint64 lastPosition = player_->duration() - 1;
    const bool canSeek = hasVideo && player_->isSeekable() && lastPosition > 0
                         && player_->mediaStatus() != QMediaPlayer::LoadingMedia;
    seekSlider_->setEnabled(canSeek);
    if (!seekSlider_->isSliderDown()) {
        const QSignalBlocker blockSlider(seekSlider_);
        const int maximum = canSeek ? int(qMin<qint64>(lastPosition, std::numeric_limits<int>::max())) : 0;
        seekSlider_->setRange(0, maximum);
        seekSlider_->setSingleStep(qMax(1, maximum / 100));
        seekSlider_->setPageStep(qMax(1, maximum / 10));
        const qreal fraction = canSeek
                                   ? qreal(qMin(player_->position(), lastPosition)) / lastPosition
                                   : 0.0;
        seekSlider_->setValue(qRound(fraction * maximum));
    }
    playButton_->setText(isPlaying ? QStringLiteral("暂停") : QStringLiteral("播放"));
    playButton_->setEnabled(hasVideo);
    previousFrameButton_->setEnabled(canSeek && !isPlaying && player_->position() > 0);
    nextFrameButton_->setEnabled(canSeek && !isPlaying && player_->position() < lastPosition);
}

void VideoNode::showError(const QString &message)
{
    if (!message.isEmpty()) {
        status_->setText(QStringLiteral("视频错误：%1").arg(message));
    }
    updateControls();
}

CameraNode::CameraNode()
{
    widget_ = new QWidget();
    preview_ = new QLabel(QStringLiteral("等待摄像头"));
    status_ = new QLabel(QStringLiteral("未启动"));
    startButton_ = new QPushButton(QStringLiteral("启动摄像头"));

    preview_->setAlignment(Qt::AlignCenter);
    preview_->setObjectName(QStringLiteral("canvasThumbnail"));
    preview_->setMinimumSize(240, 160);
    preview_->setStyleSheet(QStringLiteral(
        "background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px;"));
    status_->setWordWrap(true);
    status_->setMinimumWidth(240);


    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(preview_);
    layout->addWidget(status_);
    layout->addWidget(startButton_);
    layout->setContentsMargins(8, 8, 8, 8);

    auto *propertyPanel = new QWidget(widget_);
    propertyWidget_ = propertyPanel;
    auto *propertyLayout = new QVBoxLayout(propertyPanel);
    auto *captureGroup = new QGroupBox(QStringLiteral("采集"), propertyPanel);
    auto *captureLayout = new QFormLayout(captureGroup);
    cameraSelector_ = new QComboBox(captureGroup);
    propertyStartButton_ = new QPushButton(QStringLiteral("启动摄像头"), captureGroup);
    grabFrameButton_ = new QPushButton(QStringLiteral("抓一帧到画布"), captureGroup);
    propertyStatus_ = new QLabel(status_->text(), captureGroup);
    propertyStatus_->setTextFormat(Qt::PlainText);
    propertyStatus_->setWordWrap(true);
    captureLayout->addRow(QStringLiteral("摄像头"), cameraSelector_);
    captureLayout->addRow(propertyStartButton_);
    captureLayout->addRow(grabFrameButton_);
    captureLayout->addRow(propertyStatus_);

    auto *exposureRow = new QWidget(captureGroup);
    auto *exposureLayout = new QHBoxLayout(exposureRow);
    exposureLayout->setContentsMargins(0, 0, 0, 0);
    exposureSlider_ = new QSlider(Qt::Horizontal, exposureRow);
    exposureSlider_->setAccessibleName(QStringLiteral("曝光补偿（硬件）"));
    exposureSlider_->setRange(-20, 20);
    exposureValue_ = new QLabel(QStringLiteral("0.0 EV"), exposureRow);
    exposureValue_->setMinimumWidth(44);
    exposureValue_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    exposureLayout->addWidget(exposureSlider_, 1);
    exposureLayout->addWidget(exposureValue_);
    captureLayout->addRow(QStringLiteral("曝光补偿（硬件）"), exposureRow);
    adjustments_ = new ImageAdjustmentControls(propertyPanel, [this] { applyImageAdjustments(); });
    propertyLayout->addWidget(captureGroup);
    propertyLayout->addWidget(adjustments_);
    propertyLayout->addStretch();
    propertyPanel->hide();

    captureSession_ = new QMediaCaptureSession(this);
    mediaDevices_ = new QMediaDevices(this);
    videoSink_ = new QVideoSink(this);
    captureSession_->setVideoSink(videoSink_);

    QObject::connect(startButton_, &QPushButton::clicked, this, [this] {
        if (camera_ && camera_->isActive()) {
            stopCamera();
        } else {
            startCamera();
        }
    });
    QObject::connect(propertyStartButton_, &QPushButton::clicked, startButton_, &QPushButton::click);
    QObject::connect(grabFrameButton_, &QPushButton::clicked, this, [this] {
        const QImage frame = image_;
        if (!frame.isNull()) {
            Q_EMIT frameGrabRequested(frame);
        }
    });
    QObject::connect(cameraSelector_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     this,
                     [this](int index) {
                         cameraDeviceId_ = cameraSelector_->itemData(index).toByteArray();
                         selectDevice(index);
                     });
    QObject::connect(mediaDevices_, &QMediaDevices::videoInputsChanged, this, [this] {
        refreshDevices();
    });
    QObject::connect(videoSink_, &QVideoSink::videoFrameChanged, this, &CameraNode::updatePreview);
    QObject::connect(exposureSlider_, &QSlider::valueChanged, this, [this](int value) {
        exposureValue_->setText(QStringLiteral("%1 EV").arg(value / 10.0, 0, 'f', 1));
        applyExposureCompensation();
    });
    refreshDevices();
}

CameraNode::~CameraNode()
{
    stopCamera();
    if (captureSession_) {
        captureSession_->setCamera(nullptr);
    }
    delete widget_;
}

QString CameraNode::Name()
{
    return QStringLiteral("Camera");
}

QString CameraNode::caption() const
{
    return QStringLiteral("实时摄像头");
}

QString CameraNode::name() const
{
    return Name();
}

unsigned int CameraNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType CameraNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return VideoFrameData().type();
}

std::shared_ptr<QtNodes::NodeData> CameraNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || image_.isNull()) {
        return {};
    }
    return std::make_shared<VideoFrameData>(image_);
}

void CameraNode::setInData(std::shared_ptr<QtNodes::NodeData>, QtNodes::PortIndex)
{}

QWidget *CameraNode::embeddedWidget()
{
    return widget_;
}

QWidget *CameraNode::propertyWidget()
{
    return propertyWidget_;
}

void CameraNode::restorePropertyWidget()
{
    if (!propertyWidget_) {
        return;
    }
    propertyWidget_->setParent(widget_);
    propertyWidget_->hide();
}

QJsonObject CameraNode::workflowMedia() const
{
    auto state = adjustments_->state();
    state.insert(QStringLiteral("deviceId"), QString::fromLatin1(cameraDeviceId_.toBase64()));
    state.insert(QStringLiteral("exposure"), exposureSlider_->value());
    return state;
}

void CameraNode::restoreWorkflowMedia(const QJsonObject &state)
{
    stopCamera();
    cameraDeviceId_ = QByteArray::fromBase64(state.value(QStringLiteral("deviceId")).toString().toLatin1());
    refreshDevices();
    exposureSlider_->setValue(state.value(QStringLiteral("exposure")).toInt());
    adjustments_->restore(state);
    applyImageAdjustments();
}

void CameraNode::refreshDevices()
{
    cameraDevices_ = QMediaDevices::videoInputs();

    const QSignalBlocker blockSelection(cameraSelector_);
    cameraSelector_->clear();
    for (const QCameraDevice &device : cameraDevices_) {
        cameraSelector_->addItem(device.description(), device.id());
    }

    if (cameraDevices_.isEmpty()) {
        cameraSelector_->setEnabled(false);
        cameraSelector_->setPlaceholderText(QStringLiteral("未找到摄像头"));
        selectDevice(-1);
        return;
    }

    cameraSelector_->setEnabled(true);
    int selectedIndex = cameraSelector_->findData(cameraDeviceId_);
    if (!cameraDeviceId_.isEmpty() && selectedIndex < 0) {
        cameraSelector_->setPlaceholderText(QStringLiteral("请重新选择摄像头"));
        cameraSelector_->setCurrentIndex(-1);
        selectDevice(-1);
        setCaptureStatus(QStringLiteral("工程的摄像头不可用，请重新选择"));
        return;
    }
    if (selectedIndex < 0) {
        selectedIndex = cameraSelector_->findData(QMediaDevices::defaultVideoInput().id());
    }
    if (selectedIndex < 0) {
        selectedIndex = 0;
    }
    cameraDeviceId_ = cameraDevices_.at(selectedIndex).id();
    cameraSelector_->setCurrentIndex(selectedIndex);
    selectDevice(selectedIndex);
}

void CameraNode::selectDevice(int index)
{
    if (index < 0 || index >= cameraDevices_.size()) {
        if (camera_) {
            stopCamera();
            captureSession_->setCamera(nullptr);
            delete camera_;
            camera_ = nullptr;
        }
        rawImage_ = {};
        image_ = {};
        preview_->setPixmap({});
        preview_->setText(QStringLiteral("未找到摄像头"));
        setCaptureStatus(QStringLiteral("未找到摄像头"));
        Q_EMIT dataInvalidated(0);
        updateCameraControls();
        return;
    }

    const QCameraDevice device = cameraDevices_.at(index);
    if (camera_ && camera_->cameraDevice().id() == device.id()) {
        return;
    }

    if (camera_) {
        stopCamera();
        captureSession_->setCamera(nullptr);
        delete camera_;
    }

    rawImage_ = {};
    image_ = {};
    preview_->setPixmap({});
    preview_->setText(QStringLiteral("等待摄像头"));
    setCaptureStatus(QStringLiteral("摄像头已就绪"));
    Q_EMIT dataInvalidated(0);

    camera_ = new QCamera(device, this);
    captureSession_->setCamera(camera_);
    QObject::connect(camera_, &QCamera::activeChanged, this, [this](bool active) {
        uniformDarkFrames_.invalidate();
        setCaptureStatus(active ? QStringLiteral("正在采集") : QStringLiteral("摄像头已停止"));
        if (active) {
            applyExposureCompensation();
        }
        updateCameraControls();
    });
    QObject::connect(camera_, &QCamera::supportedFeaturesChanged, this, [this] {
        updateCameraControls();
        applyExposureCompensation();
    });
    QObject::connect(camera_,
                     &QCamera::errorOccurred,
                     this,
                     [this](QCamera::Error, const QString &message) {
                         showError(message);
                     });
    updateCameraControls();
    applyExposureCompensation();
}

void CameraNode::startCamera()
{
    if (!camera_) {
        showError(QStringLiteral("没有可用的摄像头设备"));
        return;
    }
    uniformDarkFrames_.invalidate();
    setCaptureStatus(QStringLiteral("正在连接摄像头"));
    camera_->start();
    updateCameraControls();
}

void CameraNode::stopCamera()
{
    if (camera_ && camera_->isActive()) {
        camera_->stop();
    }
    updateCameraControls();
}

void CameraNode::updateCameraControls()
{
    const bool hasCamera = camera_ && camera_->isAvailable();
    const bool active = camera_ && camera_->isActive();
    const QString action = active ? QStringLiteral("停止摄像头")
                                  : QStringLiteral("启动摄像头");
    startButton_->setText(action);
    propertyStartButton_->setText(action);
    startButton_->setEnabled(hasCamera);
    propertyStartButton_->setEnabled(hasCamera);
    grabFrameButton_->setEnabled(!image_.isNull());

    const bool supportsExposure =
        camera_
        && camera_->supportedFeatures().testFlag(QCamera::Feature::ExposureCompensation);
    exposureSlider_->setEnabled(supportsExposure);
    exposureSlider_->setToolTip(
        supportsExposure ? QStringLiteral("调用摄像头硬件曝光补偿")
                         : QStringLiteral("当前设备不支持 Qt 曝光补偿"));
}

void CameraNode::applyExposureCompensation()
{
    if (camera_ && camera_->supportedFeatures().testFlag(QCamera::Feature::ExposureCompensation)) {
        camera_->setExposureCompensation(exposureSlider_->value() / 10.0);
    }
}

void CameraNode::updatePreview(const QVideoFrame &frame)
{
    const QImage frameImage = frame.toImage();
    if (frameImage.isNull()) {
        return;
    }
    rawImage_ = frameImage;
    if (isUniformDarkFrame(rawImage_)) {
        if (!uniformDarkFrames_.isValid()) {
            uniformDarkFrames_.start();
        }
    } else {
        uniformDarkFrames_.invalidate();
    }
    if (uniformDarkFrames_.isValid() && uniformDarkFrames_.hasExpired(1500)) {
        setCaptureStatus(QStringLiteral("持续收到全黑画面：请检查镜头是否被遮挡或隐私挡板是否关闭。"));
    } else {
        setCaptureStatus(QStringLiteral("采集中  %1 × %2")
                             .arg(rawImage_.width())
                             .arg(rawImage_.height()));
    }
    applyImageAdjustments();
}

void CameraNode::applyImageAdjustments()
{
    if (rawImage_.isNull()) {
        return;
    }

    image_ = adjustments_->apply(rawImage_);
    preview_->setPixmap(QPixmap::fromImage(image_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    grabFrameButton_->setEnabled(!image_.isNull());
    Q_EMIT dataUpdated(0);
}

void CameraNode::showError(const QString &message)
{
    setCaptureStatus(message.isEmpty()
                         ? QStringLiteral("摄像头启动失败")
                         : QStringLiteral("摄像头错误：%1").arg(message));
    updateCameraControls();
}

void CameraNode::setCaptureStatus(const QString &text)
{
    status_->setText(text);
    propertyStatus_->setText(text);
}
