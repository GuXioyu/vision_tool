#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QByteArray>
#include <QCamera>
#include <QCameraDevice>
#include <QElapsedTimer>
#include <QImage>
#include <QJsonObject>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QPointer>
#include <QStringList>
#include <QVideoSink>

#include <memory>

class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QVideoFrame;
class QWidget;
class ImageAdjustmentControls;

class ImageData final : public QtNodes::NodeData
{
public:
    explicit ImageData(QImage image = {});

    QtNodes::NodeDataType type() const override;
    const QImage &image() const;

private:
    QImage image_;
};

class VideoFrameData final : public QtNodes::NodeData
{
public:
    explicit VideoFrameData(QImage image = {});

    QtNodes::NodeDataType type() const override;
    const QImage &image() const;

private:
    QImage image_;
};

class PictureNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    PictureNode();
    ~PictureNode() override;

    static QString Name();
    QString caption() const override;
    QString name() const override;
    unsigned int nPorts(QtNodes::PortType portType) const override;
    QtNodes::NodeDataType dataType(QtNodes::PortType portType,
                                   QtNodes::PortIndex portIndex) const override;
    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override;
    void setInData(std::shared_ptr<QtNodes::NodeData> data,
                   QtNodes::PortIndex port) override;
    QWidget *embeddedWidget() override;
    void loadImageFile(const QString &fileName);
    void loadBatchImageFile(const QString &fileName, const QJsonObject &state);
    static bool supportsFile(const QString &fileName);
    QJsonObject workflowMedia() const;
    void restoreWorkflowMedia(const QJsonObject &state);

private:
    void openImage();
    void showImageAt(int index);
    void refreshControls();
    void applyImageAdjustments();

    QWidget *widget_ = nullptr;
    ImageAdjustmentControls *adjustments_ = nullptr;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QPushButton *previousButton_ = nullptr;
    QPushButton *nextButton_ = nullptr;
    QString imageDirectory_;
    QStringList imageFiles_;
    int imageIndex_ = -1;
    QImage rawImage_;
    QImage image_;
};

class VideoNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    VideoNode();
    ~VideoNode() override;

    static QString Name();
    QString caption() const override;
    QString name() const override;
    unsigned int nPorts(QtNodes::PortType portType) const override;
    QtNodes::NodeDataType dataType(QtNodes::PortType portType,
                                   QtNodes::PortIndex portIndex) const override;
    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override;
    void setInData(std::shared_ptr<QtNodes::NodeData> data,
                   QtNodes::PortIndex port) override;
    QWidget *embeddedWidget() override;
    void loadVideoFile(const QString &fileName);
    static bool supportsFile(const QString &fileName);
    QJsonObject workflowMedia() const;
    void restoreWorkflowMedia(const QJsonObject &state);

private:
    void openVideo();
    void updatePreview(const QImage &image);
    void applyImageAdjustments();
    void stepFrame(int direction);
    void seekTo(qint64 position);
    void updateControls();
    void showError(const QString &message);

    QWidget *widget_ = nullptr;
    ImageAdjustmentControls *adjustments_ = nullptr;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QSlider *seekSlider_ = nullptr;
    QPushButton *playButton_ = nullptr;
    QPushButton *previousFrameButton_ = nullptr;
    QPushButton *nextFrameButton_ = nullptr;
    QMediaPlayer *player_ = nullptr;
    QVideoSink *videoSink_ = nullptr;
    QString videoFilePath_;
    QImage rawImage_;
    QImage image_;
};

class CameraNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    CameraNode();
    ~CameraNode() override;

    static QString Name();
    QString caption() const override;
    QString name() const override;
    unsigned int nPorts(QtNodes::PortType portType) const override;
    QtNodes::NodeDataType dataType(QtNodes::PortType portType,
                                   QtNodes::PortIndex portIndex) const override;
    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override;
    void setInData(std::shared_ptr<QtNodes::NodeData> data,
                   QtNodes::PortIndex port) override;
    QWidget *embeddedWidget() override;
    QWidget *propertyWidget();
    void restorePropertyWidget();
    QJsonObject workflowMedia() const;
    void restoreWorkflowMedia(const QJsonObject &state);

Q_SIGNALS:
    void frameGrabRequested(const QImage &image);

private:
    void refreshDevices();
    void selectDevice(int index);
    void startCamera();
    void stopCamera();
    void updateCameraControls();
    void applyExposureCompensation();
    void updatePreview(const QVideoFrame &frame);
    void applyImageAdjustments();
    void showError(const QString &message);
    void setCaptureStatus(const QString &text);

    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    ImageAdjustmentControls *adjustments_ = nullptr;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *propertyStatus_ = nullptr;
    QPushButton *startButton_ = nullptr;
    QComboBox *cameraSelector_ = nullptr;
    QPushButton *propertyStartButton_ = nullptr;
    QPushButton *grabFrameButton_ = nullptr;
    QSlider *exposureSlider_ = nullptr;
    QLabel *exposureValue_ = nullptr;
    QCamera *camera_ = nullptr;
    QMediaCaptureSession *captureSession_ = nullptr;
    QMediaDevices *mediaDevices_ = nullptr;
    QVideoSink *videoSink_ = nullptr;
    QList<QCameraDevice> cameraDevices_;
    QByteArray cameraDeviceId_;
    QElapsedTimer uniformDarkFrames_;
    QImage rawImage_;
    QImage image_;
};
