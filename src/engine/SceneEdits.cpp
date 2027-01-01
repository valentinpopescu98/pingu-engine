#include "XMLParser.h"
#include "Placement.h"
#include <algorithm>
#include <cmath>

namespace
{
    bool reject(std::string& error, const char* message)
    {
        error = message;
        return false;
    }

    bool closeMatrix(const glm::mat4& a, const glm::mat4& b)
    {
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                if (!std::isfinite(a[i][j]) || !std::isfinite(b[i][j]) ||
                    std::abs(a[i][j] - b[i][j]) > 1e-4f * (1.f + std::abs(b[i][j]))) return false;
        return true;
    }

    // Invert the exact T * Rx * Ry * Rz * S convention in Mesh::Transform.
    bool decompose(const glm::mat4& m, LocalTransform& pose)
    {
        pose.position = glm::vec3(m[3]);
        glm::mat3 r(m);
        for (int i = 0; i < 3; ++i)
        {
            pose.scale[i] = glm::length(r[i]);
            if (!(pose.scale[i] > 1e-7f)) return false;
            r[i] /= pose.scale[i];
        }
        if (glm::determinant(r) < 0)
        {
            pose.scale.x *= -1;
            r[0] = -r[0];
        }
        const float cy = std::hypot(r[0][0], r[1][0]);
        float x, y = std::atan2(r[2][0], cy), z = 0;
        if (cy > 1e-6f)
        {
            x = std::atan2(-r[2][1], r[2][2]);
            z = std::atan2(-r[1][0], r[0][0]);
        }
        else x = std::atan2(r[1][2], r[1][1]);
        pose.rotation = glm::degrees(glm::vec3(x, y, z));
        return closeMatrix(Mesh::Transform(pose.position, pose.rotation, pose.scale), m);
    }
}

const GameObject* XmlParser::Find(const std::string& id) const
{
    for (const auto& node : nodes)
        if (node.id == id) return &node;
    return nullptr;
}

size_t XmlParser::BranchSize(const GameObject& node) const
{
    size_t size = 1;
    for (auto child : node.children) size += BranchSize(nodes[child]);
    return size;
}

bool XmlParser::CanMove(const std::string& id, const std::string& parent,
                        LocalTransform& result, std::string& error) const
{
    const auto* source = Find(id);
    const auto* target = Find(parent);
    if (!source || (!parent.empty() && !target)) return reject(error, "Object no longer exists.");
    size_t depth = 0;
    for (auto* p = target; p; p = p->parent ? &nodes[*p->parent] : nullptr)
    {
        if (p == source) return reject(error, "Cannot move an object into its own branch.");
        ++depth;
    }
    const auto basis = target ? target->world : glm::mat4(1);
    if (std::abs(glm::determinant(basis)) < 1e-8f)
        return reject(error, "Cannot move under a singular transform.");
    if (!decompose(glm::inverse(basis) * source->world, result))
        return reject(error, "Move would require shear or a degenerate scale.");

    // Check the whole subtree before changing any links, including deep chains.
    auto verify = [&](auto& visit, const GameObject& node, const glm::mat4& world, size_t level) -> bool {
        if (level >= 256 || !closeMatrix(world, node.world)) return false;
        for (auto i : node.children)
        {
            const auto& t = nodes[i].local;
            if (!visit(visit, nodes[i], world * Mesh::Transform(t.position, t.rotation, t.scale), level + 1))
                return false;
        }
        return true;
    };
    const auto world = basis * Mesh::Transform(result.position, result.rotation, result.scale);
    return verify(verify, *source, world, depth) ||
           reject(error, "Move exceeds the depth limit or cannot preserve world transforms.");
}

bool XmlParser::Apply(const SceneEdit& edit, std::vector<Model>& lights, std::vector<Model>& objects,
                      ScriptingSystem& scripts, ScriptingSystem::Frame& frame, std::string& error,
                      const ProjectFiles* project, bool retainDeleted)
{
    error.clear();
    const auto* source = Find(edit.id);
    if (!source || edit.generation != generation) return reject(error, "Scene changed. Try again.");
    const size_t index = static_cast<size_t>(source - nodes.data());
    auto& node = nodes[index];
    auto view = [&](const GameObject& n) -> Model& {
        return (n.light ? lights : n.renderer ? objects : groups).at(n.slot);
    };
    if (edit.kind == SceneEdit::Kind::Visibility)
    {
        node.authored.visible = view(node).visible = edit.visible;
        Sync(lights, objects);
        return true;
    }

    if (edit.kind == SceneEdit::Kind::Inspect)
    {
        const auto& change = edit.changes;
        auto finite = [](glm::vec3 v) {
            return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        };
        if (change.lightColor && (!node.light || !finite(*change.lightColor)))
            return reject(error, "Invalid light color or missing light.");
        if (change.tint && (!node.renderer || !finite(*change.tint)))
            return reject(error, "Invalid tint or missing renderer.");
        if (change.followLight && (!node.renderer || !node.light || change.tint))
            return reject(error, "Only light markers can follow the light color.");
        if (change.transform)
        {
            const auto& t = *change.transform;
            if (!finite(t.position) || !finite(t.rotation) || !finite(t.scale))
                return reject(error, "Transform values must be finite.");
            if (t.scale != node.local.scale &&
                (std::abs(t.scale.x) < 1e-6f || std::abs(t.scale.y) < 1e-6f || std::abs(t.scale.z) < 1e-6f))
                return reject(error, "Scale cannot be zero. Use visibility to hide the object.");
            const auto parent = node.parent ? nodes[*node.parent].world : glm::mat4(1);
            const auto world = parent * Mesh::Transform(t.position, t.rotation, t.scale);
            auto validBranch = [&](auto& visit, const GameObject& current, const glm::mat4& matrix) -> bool {
                for (int i = 0; i < 4; ++i)
                    if (!finite(glm::vec3(matrix[i]))) return false;
                for (auto index : current.children)
                {
                    const auto& child = nodes[index];
                    const auto& local = child.local;
                    if (!visit(visit, child, matrix * Mesh::Transform(local.position, local.rotation, local.scale)))
                        return false;
                }
                return true;
            };
            if (!validBranch(validBranch, node, world))
                return reject(error, "Transform exceeds world coordinate range.");
        }

        auto& model = view(node);
        if (change.assetKind != AssetKind::Other)
        {
            if (!node.renderer || !project) return reject(error, "Select a project and a mesh renderer.");
            ProjectFiles::Path path;
            if (!change.assetPath.empty())
            {
                if (!project->Resolve(std::filesystem::u8path(change.assetPath), path, error)) return false;
                if (ProjectFiles::Kind(path) != change.assetKind) return reject(error, "Wrong asset type.");
            }
            if (!model.SetAsset(change.assetKind, path, error, change.slot)) return false;
            auto& field = change.assetKind == AssetKind::Geometry ? node.renderer->geometryAsset : node.renderer->images.at(static_cast<size_t>(change.slot));
            field = change.assetPath;
        }
        if (change.name) node.name = *change.name;
        if (change.transform)
        {
            // A script may animate other axes while a field is being dragged.
            auto record = [&](glm::vec3& saved, glm::vec3 before, glm::vec3 after) {
                for (int i = 0; i < 3; ++i)
                    if (change.resetTransform || before[i] != after[i]) saved[i] = after[i];
            };
            record(node.authored.local.position, node.local.position, change.transform->position);
            record(node.authored.local.rotation, node.local.rotation, change.transform->rotation);
            record(node.authored.local.scale, node.local.scale, change.transform->scale);
            node.local = *change.transform;
            model.rotation = node.local.rotation;
            model.scale = node.local.scale;
        }
        if (change.lightColor) node.authored.lightColor = model.color = *change.lightColor;
        if (change.tint || change.followLight)
        {
            node.authored.tint = node.renderer->tint = change.tint;
            if (node.light) model.markerTint = change.tint;
            else model.color = *change.tint;
        }
        Sync(lights, objects);
        return true;
    }

    std::vector<size_t> roots;
    for (size_t i = 0; i < nodes.size(); ++i)
        if (!nodes[i].parent) roots.push_back(i);
    auto& siblings = node.parent ? nodes[*node.parent].children : roots;
    if (edit.kind == SceneEdit::Kind::Move)
    {
        LocalTransform pose;
        if (!CanMove(edit.id, edit.parent, pose, error)) return false;
        const auto* target = Find(edit.parent);
        siblings.erase(std::find(siblings.begin(), siblings.end(), index));
        node.parent.reset();
        if (target) node.parent = static_cast<size_t>(target - nodes.data());
        (node.parent ? nodes[*node.parent].children : roots).push_back(index);
        node.authored.local = node.local = pose;
        view(node).rotation = pose.rotation;
        view(node).scale = pose.scale;
    }
    else
    {
        siblings.erase(std::find(siblings.begin(), siblings.end(), index));
        // Preorder keeps descendants contiguous. Retire from leaves to root.
        for (size_t end = index + BranchSize(node); end > index; )
        {
            const auto& dead = nodes[--end];
            scripts.Detach(dead.Kind(), static_cast<int>(dead.slot + 1), frame);
            attachments.erase(std::remove_if(attachments.begin(), attachments.end(),
                [&](const auto& a) { return a.id == dead.id; }), attachments.end());
            if (retainDeleted)
            {
                // Slots stay inaccessible while the deletion is undoable.
                auto& model = view(dead);
                model.alive = model.visible = false;
            }
            else view(dead).Retire();
        }
    }

    // Rebuild preorder and adjacency indices. Gameplay slots never move or get reused.
    std::vector<GameObject> ordered;
    ordered.reserve(nodes.size());
    auto append = [&](auto& visit, size_t old, std::optional<size_t> parent) -> void {
        const auto next = ordered.size();
        auto children = std::move(nodes[old].children);
        ordered.push_back(std::move(nodes[old]));
        ordered.back().children.clear();
        ordered.back().parent = parent;
        if (parent) ordered[*parent].children.push_back(next);
        for (auto child : children) visit(visit, child, next);
    };
    for (auto root : roots) append(append, root, std::nullopt);
    nodes.swap(ordered);
    IndexBranches(objects);
    Sync(lights, objects);
    return true;
}

// No target means a viewport drop. An empty target string means the Scene row.
std::string XmlParser::Place(Placement& placement, const std::optional<std::string>& target,
                             std::vector<Model>& lights, std::vector<Model>& objects, std::string& error)
{
    error.clear();
    if (!placement.Active() || placement.Generation() != generation)
    {
        error = "Placement expired. Drag the asset again.";
        return {};
    }
    GameObject node;
    size_t serial = objects.size() + 1;
    do { node.id = "placed-" + std::to_string(serial++); } while (Find(node.id));
    const auto id = node.id;
    const auto asset = placement.Asset();
    node.name = std::filesystem::u8path(asset).stem().u8string();
    auto& renderer = node.renderer.emplace();
    renderer.model = "Assets/" + asset;
    size_t insert = nodes.size();
    if (target && !target->empty())
    {
        const auto* parent = Find(*target);
        if (!parent) { error = "Parent no longer exists."; return {}; }
        size_t depth = 0;
        for (auto* p = parent; p; p = p->parent ? &nodes[*p->parent] : nullptr)
            if (++depth >= 256) { error = "Scene depth limit reached."; return {}; }
        node.parent = static_cast<size_t>(parent - nodes.data());
        insert = *node.parent + BranchSize(*parent);
    }
    if (!target)
    {
        node.local.position = placement.Preview().position;
        node.local.rotation = placement.Preview().rotation;
    }
    node.authored.local = node.local;
    node.slot = objects.size();
    objects.push_back(placement.Take());
    auto& model = objects.back();
    model.position = node.local.position;
    model.rotation = node.local.rotation;
    // Sync distinguishes world-space edits from inherited parent motion.
    node.world[3] = glm::vec4(model.position, 1);
    for (auto& existing : nodes)
    {
        if (existing.parent && *existing.parent >= insert) ++*existing.parent;
        for (auto& child : existing.children) if (child >= insert) ++child;
    }
    if (node.parent) nodes[*node.parent].children.push_back(insert);
    nodes.insert(nodes.begin() + insert, std::move(node));
    IndexBranches(objects);
    Sync(lights, objects);
    return id;
}
