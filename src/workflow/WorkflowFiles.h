#pragma once

// The node types and Qt widget headers are included by main.cpp.
namespace WorkflowFiles
{
inline constexpr int version = 1;
inline constexpr auto format = "VisionMasterWorkflow";
inline constexpr qsizetype maxFileSize = 16 * 1024 * 1024;

inline quint32 readId(QJsonValue value)
{
    const auto number = value.toInteger(-1);
    return number >= 0 && number < QtNodes::InvalidNodeId
               ? static_cast<quint32>(number)
               : QtNodes::InvalidNodeId;
}

inline bool validPoint(const QJsonObject &point)
{
    return point["x"].isDouble() && point["y"].isDouble()
           && std::abs(point["x"].toDouble()) <= 1.e8
           && std::abs(point["y"].toDouble()) <= 1.e8;
}

inline QJsonObject mediaState(QtNodes::NodeDelegateModel *model)
{
    if (auto *picture = dynamic_cast<PictureNode *>(model)) {
        return picture->workflowMedia();
    }
    if (auto *video = dynamic_cast<VideoNode *>(model)) {
        return video->workflowMedia();
    }
    if (auto *camera = dynamic_cast<CameraNode *>(model)) {
        return camera->workflowMedia();
    }
    return {};
}

inline void restoreMedia(QtNodes::NodeDelegateModel *model, const QJsonObject &state)
{
    if (auto *picture = dynamic_cast<PictureNode *>(model)) {
        picture->restoreWorkflowMedia(state);
    } else if (auto *video = dynamic_cast<VideoNode *>(model)) {
        video->restoreWorkflowMedia(state);
    } else if (auto *camera = dynamic_cast<CameraNode *>(model)) {
        camera->restoreWorkflowMedia(state);
    }
}

inline QString controlKind(QWidget *control, QtNodes::NodeDelegateModel *model)
{
    if (qobject_cast<QSpinBox *>(control)) return QStringLiteral("integer");
    if (qobject_cast<QDoubleSpinBox *>(control)) return QStringLiteral("decimal");
    if (qobject_cast<QComboBox *>(control)) return QStringLiteral("choice");
    if (qobject_cast<QCheckBox *>(control)) return QStringLiteral("flag");
    if (qobject_cast<QLineEdit *>(control) && !qobject_cast<QAbstractSpinBox *>(control->parent())
        && !qobject_cast<QComboBox *>(control->parent())) {
        return QStringLiteral("text");
    }
    // Paired sliders mirror spin boxes, which keep full precision.
    if (qobject_cast<QSlider *>(control)
        && control->objectName() != QLatin1String(ParameterSliders::sliderName)
        && !dynamic_cast<FindContoursNode *>(model)
        && !dynamic_cast<ApproxPolyDPNode *>(model)) {
        return QStringLiteral("slider");
    }
    return {};
}

inline QList<QWidget *> controls(QtNodes::NodeDelegateModel *model)
{
    if (!model || dynamic_cast<LogicNode *>(model) || dynamic_cast<CameraNode *>(model)
        || dynamic_cast<PictureNode *>(model) || dynamic_cast<VideoNode *>(model)) {
        return {};
    }
    QList<QWidget *> result;
    auto *widget = model->embeddedWidget();
    if (widget) {
        result = widget->findChildren<QWidget *>();
    }
    if (QWidget *prop = model->propertyWidget();
        prop && prop != widget && (!widget || !widget->isAncestorOf(prop))) {
        result.append(prop->findChildren<QWidget *>());
    }
    return result;
}

inline QJsonObject controlStateFromList(const QList<QWidget *> &widgetList,
                                          QtNodes::NodeDelegateModel *model = nullptr)
{
    QMap<QString, QJsonArray> values;
    for (auto *control : widgetList) {
        const auto kind = controlKind(control, model);
        if (kind.isEmpty()) continue;
        QJsonValue value;
        if (auto *spin = qobject_cast<QSpinBox *>(control)) {
            value = spin->value();
        } else if (auto *spin = qobject_cast<QDoubleSpinBox *>(control)) {
            value = spin->value();
        } else if (auto *combo = qobject_cast<QComboBox *>(control)) {
            const auto pending = combo->property("pendingWorkflowIndex");
            value = pending.isValid() ? pending.toInt() : combo->currentIndex();
        } else if (auto *check = qobject_cast<QCheckBox *>(control)) {
            value = check->isChecked();
        } else if (auto *edit = qobject_cast<QLineEdit *>(control)) {
            value = edit->text();
        } else if (auto *slider = qobject_cast<QSlider *>(control)) {
            value = slider->value();
        }
        values[kind].append(value);
    }
    QJsonObject result;
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        result.insert(it.key(), it.value());
    }
    return result;
}

inline QJsonObject controlState(QtNodes::NodeDelegateModel *model)
{
    return controlStateFromList(controls(model), model);
}

inline QJsonObject controlState(QWidget *root, QtNodes::NodeDelegateModel *model = nullptr)
{
    return root ? controlStateFromList(root->findChildren<QWidget *>(), model) : QJsonObject{};
}

inline void restoreChoice(QComboBox *combo, int index)
{
    if (index < 0) return;
    if (index < combo->count()) {
        combo->setCurrentIndex(index);
        return;
    }
    // Contour selectors populate only after upstream image processing completes.
    combo->setProperty("pendingWorkflowIndex", index);
    QObject::connect(combo->model(), &QAbstractItemModel::rowsInserted, combo,
                     [combo](const QModelIndex &, int first, int last) {
        const auto index = combo->property("pendingWorkflowIndex");
        if (!index.isValid() || index.toInt() < first || index.toInt() > last) return;
        QTimer::singleShot(0, combo, [combo] {
            const auto pending = combo->property("pendingWorkflowIndex");
            if (pending.isValid() && pending.toInt() < combo->count()) {
                combo->setProperty("pendingWorkflowIndex", QVariant());
                combo->setCurrentIndex(pending.toInt());
            }
        });
    });
    QObject::connect(combo, &QComboBox::activated, combo, [combo] {
        combo->setProperty("pendingWorkflowIndex", QVariant());
    });
}

inline void restoreControlsToList(const QList<QWidget *> &widgetList,
                                  QtNodes::NodeDelegateModel *model,
                                  const QJsonObject &state)
{
    if (state.isEmpty()) return;
    QMap<QString, int> indices;
    QList<QLineEdit *> pendingEdits;
    for (auto *control : widgetList) {
        const auto kind = controlKind(control, model);
        if (kind.isEmpty()) continue;
        const auto values = state[kind].toArray();
        const int index = indices[kind]++;
        if (index >= values.size()) continue;
        const auto value = values[index];
        if (auto *spin = qobject_cast<QSpinBox *>(control); spin && value.isDouble()) {
            spin->setValue(value.toInt(spin->value()));
        } else if (auto *spin = qobject_cast<QDoubleSpinBox *>(control); spin && value.isDouble()) {
            spin->setValue(value.toDouble());
        } else if (auto *combo = qobject_cast<QComboBox *>(control); combo && value.isDouble()) {
            restoreChoice(combo, value.toInt(-1));
        } else if (auto *check = qobject_cast<QCheckBox *>(control); check && value.isBool()) {
            check->setChecked(value.toBool());
        } else if (auto *edit = qobject_cast<QLineEdit *>(control); edit && value.isString()) {
            edit->setText(value.toString());
            if (!edit->isReadOnly()) pendingEdits.append(edit);
        } else if (auto *slider = qobject_cast<QSlider *>(control); slider && value.isDouble()) {
            slider->setValue(value.toInt(slider->value()));
        }
    }
    // 所有文本参数全部写回后再统一发出 editingFinished，避免多文本框节点触发“半新半旧”中间态
    for (auto *edit : pendingEdits) {
        Q_EMIT edit->editingFinished();
    }
}

inline void restoreControls(QtNodes::NodeDelegateModel *model, const QJsonObject &state)
{
    restoreControlsToList(controls(model), model, state);
}

inline void restoreControls(QWidget *root, const QJsonObject &state,
                            QtNodes::NodeDelegateModel *model = nullptr)
{
    if (root) restoreControlsToList(root->findChildren<QWidget *>(), model, state);
}

inline QJsonObject capture(QtNodes::DataFlowGraphModel &graph, const QGraphicsView &canvas,
                           const QtNodes::BasicGraphicsScene &scene,
                           const QSet<QtNodes::NodeId> &bypassedNodes = {})
{
    auto contents = graph.save();
    QJsonArray nodes;
    for (const auto &entry : contents["nodes"].toArray()) {
        auto node = entry.toObject();
        const auto nodeId = readId(node["id"]);
        auto *model = graph.delegateModel<QtNodes::NodeDelegateModel>(nodeId);
        node["controls"] = controlState(model);
        node["media"] = mediaState(model);
        if (bypassedNodes.contains(nodeId)) {
            node["bypassed"] = true;
        }
        nodes.append(node);
    }
    contents["nodes"] = nodes;
    QJsonArray groups;
    for (const auto &[id, group] : scene.groups()) {
        QJsonArray members;
        for (const auto node : group->nodeIDs()) {
            members.append(static_cast<qint64>(node));
        }
        groups.append(QJsonObject{{"name", group->name()}, {"nodes", members},
                                  {"locked", group->groupGraphicsObject().locked()}});
    }
    const auto center = canvas.mapToScene(canvas.viewport()->rect().center());
    return {{"format", format}, {"version", version}, {"graph", contents}, {"groups", groups},
            {"view", QJsonObject{{"x", center.x()}, {"y", center.y()},
                                 {"zoom", canvas.transform().m11()}}}};
}

inline QString read(const QString &path, QJsonObject &document)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return file.errorString();
    if (file.size() > maxFileSize) return QStringLiteral("工程文件超过 16 MB。");
    QJsonParseError error;
    const auto json = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError) return error.errorString();
    document = json.object();
    const auto view = document["view"].toObject();
    const double zoom = view["zoom"].toDouble();
    if (document["format"].toString() != QLatin1String(format)
        || document["version"].toInt() != version || !document["graph"].isObject()
        || !validPoint(view) || zoom < 0.01 || zoom > 8.0) {
        return QStringLiteral("工程格式、版本或画布视图无效。");
    }
    return {};
}

inline QString save(const QString &path, const QJsonObject &document)
{
    QSaveFile file(path);
    const QByteArray bytes = QJsonDocument(document).toJson();
    if (bytes.size() > maxFileSize) return QStringLiteral("工程文件超过 16 MB。");
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        return file.errorString();
    }
    return {};
}

inline QString exportPng(const QString &path, QGraphicsScene &scene)
{
    const QRectF bounds = scene.itemsBoundingRect();
    if (bounds.isEmpty()) return QStringLiteral("画布没有可导出的节点。");
    const QRectF source = bounds.adjusted(-22, -22, 22, 22);
    const double scale = qMin(1.0, 5600.0 / qMax(source.width(), source.height()));
    QImage image(QSize(qCeil(source.width() * scale), qCeil(source.height() * scale)),
                 QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) return QStringLiteral("无法分配画布图像。");
    image.fill(QColor("#F3F5F8"));
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    scene.render(&painter, QRectF(image.rect()), source);
    painter.end();

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return file.errorString();
    if (!image.save(&file, "PNG")) return QStringLiteral("无法写入 PNG 文件。");
    if (!file.commit()) return file.errorString();
    return {};
}
}
