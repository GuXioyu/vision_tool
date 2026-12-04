#pragma once

#include <QDir>
#include <QEventLoop>
#include <QProgressDialog>
#include <QTemporaryFile>

#include <algorithm>

// Included by main.cpp after restoreWorkflowGraph.
namespace WorkflowBatch
{
struct Output
{
    QtNodes::NodeId node;
    QtNodes::PortIndex port;
    QString label;
};

struct Result
{
    int exported = 0;
    QString error;
    QStringList failures;
    bool cancelled = false;
};

inline const QSet<QString> &processorTypes()
{
    // These processors produce a fresh result automatically from one image.
    static const QSet<QString> types{
        GrayscaleNode::Name(), CvtColorNode::Name(), SplitNode::Name(),
        EqualizeHistNode::Name(), CLAHENode::Name(), NormalizeNode::Name(),
        GaussianBlurNode::Name(), MedianBlurNode::Name(), BilateralFilterNode::Name(),
        MeanBlurNode::Name(), ErodeNode::Name(), DilateNode::Name(), MorphologyExNode::Name(),
        ImageFlipNode::Name(), ImageRotateNode::Name(), ImageResizeNode::Name(),
        CopyMakeBorderNode::Name(), RoiCropNode::Name(), ThresholdNode::Name(),
        InRangeNode::Name(), FloodFillNode::Name(), CannyNode::Name(), RectangleNode::Name()
    };
    return types;
}

inline QString eligibility(const CatalogGraphModel &graph)
{
    int pictureCount = 0;
    for (const auto id : graph.allNodeIds()) {
        const QString type = graph.nodeData(id, QtNodes::NodeRole::Type).toString();
        pictureCount += type == PictureNode::Name();
        if (type == VideoNode::Name() || type == CameraNode::Name()) {
            return QStringLiteral("图片批处理不支持带视频或摄像头输入的工程。");
        }
    }
    if (pictureCount != 1) {
        return QStringLiteral("图片批处理需要且只能有一个图片输入节点。");
    }
    return {};
}

inline QList<Output> outputs(const CatalogGraphModel &graph)
{
    if (!eligibility(graph).isEmpty()) return {};

    QList<QtNodes::NodeId> reachable;
    for (const auto id : graph.allNodeIds()) {
        if (graph.nodeData(id, QtNodes::NodeRole::Type).toString() == PictureNode::Name()) {
            reachable.append(id);
            break;
        }
    }
    QSet<QtNodes::NodeId> visited{reachable.first()};
    const auto out = QtNodes::PortType::Out;
    const auto imageType = ImageData().type();
    for (qsizetype i = 0; i < reachable.size(); ++i) {
        const auto id = reachable.at(i);
        for (const auto &edge : graph.allConnectionIds(id)) {
            const auto target = edge.inNodeId;
            const auto type = graph.nodeData(target, QtNodes::NodeRole::Type).toString();
            if (edge.outNodeId != id || visited.contains(target) || !processorTypes().contains(type)
                || graph.nodeData(target, QtNodes::NodeRole::InPortCount).toUInt() != 1
                || graph.portData(id, out, edge.outPortIndex, QtNodes::PortRole::DataType)
                       .value<QtNodes::NodeDataType>().id != imageType.id) {
                continue;
            }
            visited.insert(target);
            reachable.append(target);
        }
    }

    std::sort(reachable.begin(), reachable.end());
    QList<Output> choices;
    for (const auto id : reachable) {
        const auto count = graph.nodeData(id, QtNodes::NodeRole::OutPortCount).toUInt();
        const auto caption = graph.nodeData(id, QtNodes::NodeRole::Caption).toString();
        for (QtNodes::PortIndex port = 0; port < count; ++port) {
            if (graph.portData(id, out, port, QtNodes::PortRole::DataType)
                    .value<QtNodes::NodeDataType>().id != imageType.id) {
                continue;
            }
            QString title = graph.portData(id, out, port, QtNodes::PortRole::Caption).toString();
            if (title.isEmpty()) title = QStringLiteral("输出 %1").arg(port + 1);
            choices.append({id, port, QStringLiteral("%1 #%2 · %3").arg(caption).arg(id).arg(title)});
        }
    }
    return choices;
}

inline QJsonObject selectedPath(const QJsonObject &graphJson, QtNodes::NodeId target,
                                QtNodes::NodeId &source, QJsonObject &sourceMedia)
{
    QHash<QtNodes::NodeId, QJsonObject> nodesById;
    for (const auto &entry : graphJson["nodes"].toArray()) {
        const auto node = entry.toObject();
        const auto id = WorkflowFiles::readId(node["id"]);
        const auto name = node["internal-data"].toObject()["model-name"].toString();
        if (name == VideoNode::Name() || name == CameraNode::Name()) return {};
        if (name == PictureNode::Name()) {
            if (source != QtNodes::InvalidNodeId) return {};
            source = id;
            sourceMedia = node["media"].toObject();
        }
        nodesById.insert(id, node);
    }
    if (source == QtNodes::InvalidNodeId) return {};

    QHash<QtNodes::NodeId, QList<QJsonObject>> inputs;
    for (const auto &entry : graphJson["connections"].toArray()) {
        const auto edge = entry.toObject();
        inputs[WorkflowFiles::readId(edge["inNodeId"])].append(edge);
    }
    QJsonArray nodes;
    QJsonArray edges;
    QSet<QtNodes::NodeId> visited;
    while (nodesById.contains(target) && !visited.contains(target)) {
        const auto node = nodesById.value(target);
        nodes.append(node);
        if (target == source) return {{"nodes", nodes}, {"connections", edges}};

        const auto name = node["internal-data"].toObject()["model-name"].toString();
        const auto incoming = inputs.value(target);
        if (!processorTypes().contains(name) || incoming.size() != 1) return {};
        visited.insert(target);
        const auto edge = incoming.first();
        edges.append(edge);
        target = WorkflowFiles::readId(edge["outNodeId"]);
    }
    return {};
}

inline QImage imageOutput(QtNodes::NodeDelegateModel *node, QtNodes::PortIndex port)
{
    const auto image = std::dynamic_pointer_cast<ImageData>(node->outData(port));
    return image ? image->image() : QImage{};
}

inline QString writeResult(const QDir &directory, const QString &name, const QImage &image)
{
    const QString destination = directory.filePath(name);
    if (QFileInfo::exists(destination)) return QStringLiteral("输出文件已存在");

    // Publish a complete PNG without replacing an existing file, even if one appears mid-write.
    QTemporaryFile file(directory.filePath(QStringLiteral(".visionmaster-batch-XXXXXX")));
    if (!file.open()) return file.errorString();
    if (!image.save(&file, "PNG")) return QStringLiteral("无法编码输出 PNG");
    if (!file.flush()) return file.errorString();
    file.close();
    if (!file.rename(destination)) return file.errorString();
    file.setAutoRemove(false);
    return {};
}

inline Result run(QWidget *parent, const NodeCatalog &catalog, const QJsonObject &graphJson,
                  const Output &output, const QString &inputFolder, const QString &outputFolder)
{
    Result result;
    QtNodes::NodeId source = QtNodes::InvalidNodeId;
    QJsonObject sourceMedia;
    const auto path = selectedPath(graphJson, output.node, source, sourceMedia);
    if (path.isEmpty()) {
        result.error = QStringLiteral("请选择由单个图片输入和受支持的单图处理节点组成的输出。");
        return result;
    }

    const QDir input(inputFolder);
    const QDir outputDirectory(outputFolder);
    if (!input.exists() || !outputDirectory.exists()
        || input.canonicalPath() == outputDirectory.canonicalPath()) {
        result.error = QStringLiteral("请选择两个不同且存在的文件夹，避免把导出结果当成输入图片。");
        return result;
    }
    QFileInfoList images;
    for (const auto &entry : input.entryInfoList(QDir::Files, QDir::Name | QDir::IgnoreCase)) {
        if (PictureNode::supportsFile(entry.fileName())) images.append(entry);
    }
    if (images.isEmpty()) {
        result.error = QStringLiteral("输入文件夹里没有支持的图片。");
        return result;
    }

    QProgressDialog progress(QString(), QStringLiteral("取消"), 0, static_cast<int>(images.size()), parent);
    progress.setWindowTitle(QStringLiteral("图片批处理"));
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    progress.setMinimumDuration(0);
    progress.show();

    for (int index = 0; index < images.size(); ++index) {
        const auto &entry = images.at(index);
        progress.setLabelText(entry.fileName());
        progress.setValue(index);
        if (progress.wasCanceled()) break;
        const QString destination = entry.fileName() + QStringLiteral(".png");
        const auto fail = [&](const QString &reason) {
            result.failures.append(QStringLiteral("%1：%2").arg(entry.fileName(), reason));
        };
        if (QFileInfo::exists(outputDirectory.filePath(destination))) {
            fail(QStringLiteral("输出文件已存在"));
            continue;
        }

        CatalogGraphModel graph(catalog);
        if (!restoreWorkflowGraph(graph, path, catalog, nullptr)) {
            result.error = QStringLiteral("无法为批处理重建所选流程。");
            return result;
        }
        auto *picture = graph.delegateModel<PictureNode>(source);
        auto *target = graph.delegateModel<QtNodes::NodeDelegateModel>(output.node);
        const auto out = QtNodes::PortType::Out;
        if (!picture || !target || output.port >= target->nPorts(out)
            || target->dataType(out, output.port).id != ImageData().type().id) {
            result.error = QStringLiteral("所选输出不是有效的图像端口。");
            return result;
        }

        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        QObject::connect(&progress, &QProgressDialog::canceled, &loop, &QEventLoop::quit);
        QString processingError;
        for (const auto id : graph.allNodeIds()) {
            auto *node = graph.delegateModel<QtNodes::NodeDelegateModel>(id);
            QObject::connect(node, &QtNodes::NodeDelegateModel::requestNodeUpdate, &loop, [&, node] {
                if (node->processingStatus() != QtNodes::NodeProcessingStatus::Failed) return;
                auto state = node->validationState();
                processingError = state.message();
                if (processingError.isEmpty()) processingError = QStringLiteral("节点处理失败");
                loop.quit();
            });
        }
        QObject::connect(target, &QtNodes::NodeDelegateModel::dataUpdated, &loop,
                         [&](QtNodes::PortIndex port) {
            if (port == output.port && !imageOutput(target, port).isNull()) loop.quit();
        });

        picture->loadBatchImageFile(entry.absoluteFilePath(), sourceMedia);
        if (imageOutput(picture, 0).isNull()) {
            fail(QStringLiteral("无法读取图片"));
            continue;
        }
        if (imageOutput(target, output.port).isNull() && processingError.isEmpty()
            && !progress.wasCanceled()) {
            timer.start(30000);
            loop.exec();
        }
        if (progress.wasCanceled()) break;

        const QImage image = imageOutput(target, output.port);
        if (image.isNull()) {
            fail(processingError.isEmpty()
                     ? QStringLiteral("所选端口未在 30 秒内产出图像，请检查节点参数或输入格式")
                     : processingError);
            continue;
        }
        const auto error = writeResult(outputDirectory, destination, image);
        if (error.isEmpty()) ++result.exported;
        else fail(error);
    }

    result.cancelled = progress.wasCanceled();
    return result;
}
}
