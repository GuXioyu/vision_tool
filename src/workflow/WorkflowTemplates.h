#pragma once

#include <QUndoCommand>
#include <QUndoStack>

#include <utility>

// Included after the shared workflow restoration helpers in main.cpp.
namespace WorkflowTemplates
{
inline QJsonObject withoutLocalSources(QJsonObject node)
{
    auto media = node["media"].toObject();
    media.remove("path");
    media.remove("deviceId");
    node["media"] = media;

    auto internal = node["internal-data"].toObject();
    const auto modelName = internal["model-name"].toString();
    if (modelName == CameraCalibrationNode::Name()) {
        internal.remove("image-paths");
        node["internal-data"] = internal;
    } else if (modelName == YoloNode::Name() || modelName == DnnToolsNode::Name()) {
        auto controls = node["controls"].toObject();
        auto text = controls["text"].toArray();
        // The weights path is the first line edit; later DNN fields are not paths.
        if (!text.isEmpty()) {
            text.replace(0, QString{});
            controls["text"] = text;
            node["controls"] = controls;
        }
    }
    return node;
}

inline QJsonObject capture(CatalogGraphModel &graph, const QGraphicsView &canvas,
                           const QtNodes::BasicGraphicsScene &scene)
{
    QSet<QtNodes::NodeId> selected;
    for (const auto *node : scene.selectedNodes()) {
        selected.insert(node->nodeId());
    }
    for (const auto &[id, group] : scene.groups()) {
        if (group->groupGraphicsObject().isSelected()) {
            for (const auto member : group->nodeIDs()) selected.insert(member);
        }
    }
    if (selected.isEmpty()) return {};

    QJsonArray nodes;
    QJsonArray connections;
    for (const auto id : selected) {
        auto node = graph.saveNode(id);
        auto *model = graph.delegateModel<QtNodes::NodeDelegateModel>(id);
        node["controls"] = WorkflowFiles::controlState(model);
        node["media"] = WorkflowFiles::mediaState(model);
        nodes.append(withoutLocalSources(node));
        for (const auto &connection : graph.allConnectionIds(id)) {
            if (connection.outNodeId == id && selected.contains(connection.inNodeId)) {
                connections.append(QtNodes::toJson(connection));
            }
        }
    }

    QJsonArray groups;
    for (const auto &[id, group] : scene.groups()) {
        QJsonArray members;
        for (const auto member : group->nodeIDs()) {
            if (!selected.contains(member)) {
                members = {};
                break;
            }
            members.append(static_cast<qint64>(member));
        }
        if (!members.isEmpty()) {
            groups.append(QJsonObject{{"name", group->name()}, {"nodes", members},
                                      {"locked", group->groupGraphicsObject().locked()}});
        }
    }
    const auto center = canvas.mapToScene(canvas.viewport()->rect().center());
    const QJsonObject view{{"x", center.x()}, {"y", center.y()}, {"zoom", canvas.transform().m11()}};
    const QJsonObject fragment{{"nodes", nodes}, {"connections", connections}};
    return {{"format", WorkflowFiles::format}, {"version", WorkflowFiles::version},
            {"graph", fragment}, {"groups", groups}, {"view", view}};
}

class InsertCommand final : public QUndoCommand
{
public:
    InsertCommand(CatalogGraphModel &graph, QtNodes::BasicGraphicsScene &scene,
                  const NodeCatalog &catalog, QJsonObject contents, QJsonArray groups)
        : QUndoCommand(QStringLiteral("插入节点模板")),
          graph_(graph), scene_(scene), catalog_(catalog), contents_(std::move(contents)),
          nodes_(contents_["nodes"].toArray()), groups_(std::move(groups)),
          groupIds_(groups_.size(), QtNodes::InvalidGroupId)
    {
    }

    bool apply()
    {
        // QUndoStack calls redo() again on push, after the caller has checked the first insertion.
        if (applied_) return true;
        for (const auto &entry : nodes_) {
            if (graph_.nodeExists(WorkflowFiles::readId(entry.toObject()["id"]))) return false;
        }
        if (!restoreWorkflowGraph(graph_, contents_, catalog_, nullptr)) {
            undo();
            return false;
        }

        scene_.clearSelection();
        for (const auto &entry : nodes_) {
            const auto node = entry.toObject();
            const auto id = WorkflowFiles::readId(node["id"]);
            const auto media = node["media"].toObject();
            if (!media.isEmpty()) {
                WorkflowFiles::restoreMedia(graph_.delegateModel<QtNodes::NodeDelegateModel>(id), media);
            }
            if (auto *item = scene_.nodeGraphicsObject(id)) item->setSelected(true);
        }

        for (qsizetype i = 0; i < groups_.size(); ++i) {
            const auto group = groups_.at(i).toObject();
            std::vector<QtNodes::NodeGraphicsObject *> members;
            for (const auto &member : group["nodes"].toArray()) {
                members.push_back(scene_.nodeGraphicsObject(WorkflowFiles::readId(member)));
            }
            auto restored = scene_.createGroup(members, group["name"].toString(), groupIds_[i]).lock();
            if (restored) {
                groupIds_[i] = restored->id();
                auto &item = restored->groupGraphicsObject();
                const bool locked = group["locked"].toBool();
                item.lock(locked);
                if (locked) item.setSelected(true);
            }
        }

        applied_ = true;
        return true;
    }

    void redo() override
    {
        if (!apply()) setObsolete(true);
    }

    void undo() override
    {
        for (const auto &entry : nodes_) {
            const auto id = WorkflowFiles::readId(entry.toObject()["id"]);
            if (graph_.nodeExists(id)) graph_.deleteNode(id);
        }
        applied_ = false;
    }

private:
    CatalogGraphModel &graph_;
    QtNodes::BasicGraphicsScene &scene_;
    const NodeCatalog &catalog_;
    QJsonObject contents_;
    QJsonArray nodes_;
    QJsonArray groups_;
    QList<QtNodes::GroupId> groupIds_;
    bool applied_ = false;
};

inline QString insert(const QJsonObject &document, CatalogGraphModel &graph,
                      QtNodes::BasicGraphicsScene &scene, const NodeCatalog &catalog,
                      const QPointF &position)
{
    const auto contents = document["graph"].toObject();
    const auto sourceNodes = contents["nodes"].toArray();
    if (sourceNodes.isEmpty()) return QStringLiteral("模板没有可插入的节点。");
    if (!contents["connections"].isArray() || !document["groups"].isArray()) {
        return QStringLiteral("模板的连线或分组无效。");
    }
    const auto groups = document["groups"].toArray();

    QPointF center;
    QJsonArray portableNodes;
    for (const auto &entry : sourceNodes) {
        const auto node = entry.toObject();
        const auto point = node["position"].toObject();
        if (!WorkflowFiles::validPoint(point) || !node["media"].isObject()) {
            return QStringLiteral("模板的节点位置或输入参数无效。");
        }
        center += QPointF(point["x"].toDouble(), point["y"].toDouble());
        portableNodes.append(withoutLocalSources(node));
    }
    const auto offset = position - center / static_cast<double>(sourceNodes.size());
    QJsonArray nodes;
    for (const auto &entry : portableNodes) {
        auto node = entry.toObject();
        auto point = node["position"].toObject();
        point["x"] = point["x"].toDouble() + offset.x();
        point["y"] = point["y"].toDouble() + offset.y();
        node["position"] = point;
        nodes.append(node);
    }

    const QJsonObject portableGraph{{"nodes", nodes}, {"connections", contents["connections"]}};
    {
        CatalogGraphModel staged(catalog, true);
        if (!restoreWorkflowGraph(staged, portableGraph, catalog, nullptr)
            || !validateWorkflowGroups(groups, staged)) {
            return QStringLiteral("模板含有无效的节点、连线或分组。");
        }
    }

    QHash<QtNodes::NodeId, QtNodes::NodeId> ids;
    auto &graphIds = static_cast<QtNodes::AbstractGraphModel &>(graph);
    QJsonArray newNodes;
    for (const auto &entry : nodes) {
        auto node = entry.toObject();
        const auto newId = graphIds.newNodeId();
        if (newId > 0x7fffffff || graph.nodeExists(newId)) {
            return QStringLiteral("无法为模板分配节点编号。");
        }
        ids.insert(WorkflowFiles::readId(node["id"]), newId);
        node["id"] = static_cast<qint64>(newId);
        newNodes.append(node);
    }
    QJsonArray newConnections;
    for (const auto &entry : contents["connections"].toArray()) {
        auto edge = entry.toObject();
        edge["outNodeId"] = static_cast<qint64>(ids.value(WorkflowFiles::readId(edge["outNodeId"])));
        edge["inNodeId"] = static_cast<qint64>(ids.value(WorkflowFiles::readId(edge["inNodeId"])));
        newConnections.append(edge);
    }
    QJsonArray newGroups;
    for (const auto &entry : groups) {
        auto group = entry.toObject();
        QJsonArray members;
        for (const auto &member : group["nodes"].toArray()) {
            members.append(static_cast<qint64>(ids.value(WorkflowFiles::readId(member))));
        }
        group["nodes"] = members;
        newGroups.append(group);
    }

    QJsonObject remapped{{"nodes", newNodes}, {"connections", newConnections}};
    auto command = std::make_unique<InsertCommand>(graph, scene, catalog, std::move(remapped),
                                                   std::move(newGroups));
    if (!command->apply()) {
        return QStringLiteral("无法插入模板，原有画布未修改。");
    }
    scene.undoStack().push(command.release());
    return {};
}
}
