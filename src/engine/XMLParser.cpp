#include "XMLParser.h"
#include "pugixml/pugixml.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace
{
    using Node = pugi::xml_node;
    using Names = std::initializer_list<std::string>;

    void validate(Node node, Names attributes, Names children = {}, Names repeat = {})
    {
        std::unordered_set<std::string> seen;
        for (auto attr : node.attributes())
            if (std::find(attributes.begin(), attributes.end(), attr.name()) == attributes.end() ||
                !seen.insert(attr.name()).second)
                throw std::runtime_error(node.path() + " unexpected or repeated attribute " + attr.name());
        seen.clear();
        for (auto child : node.children())
        {
            if (std::find(repeat.begin(), repeat.end(), child.name()) != repeat.end()) continue;
            if (std::find(children.begin(), children.end(), child.name()) == children.end() ||
                !seen.insert(child.name()).second)
                throw std::runtime_error(node.path() + " unexpected or repeated child <" + child.name() + ">");
        }
    }

    std::string required(Node node, const char* key)
    {
        std::string value = node.attribute(key).value();
        if (value.find_first_not_of(" \t\r\n") == std::string::npos)
            throw std::runtime_error(node.path() + " requires " + key);
        return value;
    }

    float number(Node node, const char* key)
    {
        std::istringstream input(required(node, key));
        input.imbue(std::locale::classic());
        float value;
        char extra;
        if (!(input >> value) || (input >> extra) || !std::isfinite(value))
            throw std::runtime_error(node.path() + " invalid number for " + key);
        return value;
    }

    glm::vec3 vector3(Node node, bool rgb = false)
    {
        const char *x = rgb ? "r" : "x", *y = rgb ? "g" : "y", *z = rgb ? "b" : "z";
        validate(node, {x, y, z});
        return {number(node, x), number(node, y), number(node, z)};
    }

    struct Reader
    {
        std::unordered_set<std::string> ids;
        std::vector<GameObject> nodes;
        std::vector<ScriptingSystem::Attachment> attachments;
        size_t lights = 0, models = 0, groups = 0;

        void read(Node xml, std::optional<size_t> parent = {}, unsigned depth = 0)
        {
            if (depth >= 256) throw std::runtime_error("scene exceeds 256 levels");
            validate(xml, {"id", "name", "visible"}, {"transform", "components", "children"});
            GameObject item;
            item.id = required(xml, "id");
            if (!ids.insert(item.id).second) throw std::runtime_error("duplicate id " + item.id);
            item.name = xml.attribute("name").value();
            item.parent = parent;
            const std::string visible = xml.attribute("visible").as_string("true");
            if (visible != "true" && visible != "false") throw std::runtime_error("invalid visible on " + item.id);
            item.visible = visible == "true";
            item.effectiveVisible = item.visible && (!parent || nodes[*parent].effectiveVisible);

            auto transform = xml.child("transform");
            validate(transform, {}, {"position", "rotation", "scale"});
            auto& local = item.local;
            if (auto v = transform.child("position")) local.position = vector3(v);
            if (auto v = transform.child("rotation")) local.rotation = vector3(v);
            if (auto v = transform.child("scale")) local.scale = vector3(v);
            item.world = (parent ? nodes[*parent].world : glm::mat4(1)) *
                Mesh::Transform(local.position, local.rotation, local.scale);

            auto components = xml.child("components");
            validate(components, {}, {"meshRenderer", "light"}, {"script"});
            if (auto mesh = components.child("meshRenderer"))
            {
                validate(mesh, {"model", "texturePath", "geometryAsset", "diffuseAsset", "specularAsset", "normalAsset", "heightAsset"}, {"color"});
                auto& renderer = item.renderer.emplace();
                renderer.model = required(mesh, "model");
                renderer.texturePath = mesh.attribute("texturePath").value();
                renderer.geometryAsset = mesh.attribute("geometryAsset").value();
                for (size_t i = 0; i < MapCount; ++i)
                    renderer.images[i] = mesh.attribute(ImageAttributes[i]).value();
                if (auto color = mesh.child("color")) renderer.tint = vector3(color, true);
            }
            if (auto light = components.child("light"))
            {
                validate(light, {}, {"color"});
                item.light.emplace();
                if (auto color = light.child("color")) item.light->color = vector3(color, true);
            }
            item.authored.local = item.local;
            item.authored.visible = item.visible;
            if (item.renderer) item.authored.tint = item.renderer->tint;
            if (item.light) item.authored.lightColor = item.light->color;
            item.slot = item.light ? lights++ : item.renderer ? models++ : groups++;
            for (auto script : components.children("script"))
            {
                validate(script, {"path"});
                auto file = required(script, "path");
                if (!ScriptingSystem::ValidFilename(file) ||
                    std::find(item.scripts.begin(), item.scripts.end(), file) != item.scripts.end())
                    throw std::runtime_error("invalid or duplicate script on " + item.id);
                item.scripts.push_back(file);
                attachments.push_back({file, item.Kind(), item.id, static_cast<int>(item.slot + 1)});
            }

            const auto index = nodes.size();
            if (parent) nodes[*parent].children.push_back(index);
            nodes.push_back(std::move(item));
            auto children = xml.child("children");
            validate(children, {}, {}, {"gameObject"});
            for (auto child : children.children()) read(child, index, depth + 1);
        }
    };
}

bool XmlParser::Init(const char* path, GLuint first)
{
    try
    {
        pugi::xml_document doc;
        std::ifstream input(std::filesystem::u8path(path), std::ios::binary);
        if (!input) throw std::runtime_error("cannot open scene");
        auto result = doc.load(input);
        if (!result) throw std::runtime_error(result.description());
        auto root = doc.child("scene");
        if (!root || doc.first_child() != root || root.next_sibling() ||
            std::string(root.attribute("version").value()) != "2")
            throw std::runtime_error("expected <scene version=\"2\"> with <gameObject> children");
        validate(root, {"version"}, {}, {"gameObject"});
        Reader reader;
        for (auto child : root.children()) reader.read(child);
        nodes = std::move(reader.nodes);
        attachments = std::move(reader.attachments);
        groups.clear();
        firstTextureID = first;
        ++generation;
        return true;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Invalid scene " << path << ": " << e.what() << '\n';
        return false;
    }
}

bool XmlParser::CreateModels(std::vector<Model>& lights, std::vector<Model>& objects, GLuint program,
                             const ProjectFiles* project)
{
    assetWarning.clear();
    Model origin{};
    origin.position = origin.rotation = glm::vec3(0);
    origin.scale = glm::vec3(1);
    auto texture = firstTextureID;
    for (const auto& node : nodes)
    {
        auto& view = node.light ? lights : node.renderer ? objects : groups;
        auto& model = view.emplace_back();
        model.position = glm::vec3(node.world[3]);
        model.rotation = node.local.rotation;
        model.scale = node.local.scale;
        model.visible = node.visible;
        model.color = node.light ? node.light->color : glm::vec3(1);
        if (!node.renderer) continue;
        const auto& mesh = *node.renderer;
        if (node.light) model.markerTint = mesh.tint;
        else model.color = mesh.tint.value_or(glm::vec3(1));
        auto restore = [&](AssetKind kind, const std::string& relative, MapSlot slot = MapSlot::Diffuse) {
            ProjectFiles::Path file;
            std::string error;
            if (project && !relative.empty() &&
                project->Resolve(std::filesystem::u8path(relative), file, error) &&
                ProjectFiles::Kind(file) == kind && model.SetAsset(kind, file, error, slot)) return;
            assetWarning += node.id + " / " + relative + " - " +
                (error.empty() ? "invalid project asset" : error) + "\n";
        };
        if (mesh.model.rfind("Assets/", 0) == 0)
            restore(AssetKind::Geometry, mesh.model.substr(7));
        else if (mesh.texturePath.empty())
            model.Import(origin, mesh.model, model.position, model.rotation, model.scale, model.color);
        else
        {
            model.Import(origin, mesh.model, mesh.texturePath, model.position, model.rotation, model.scale, model.color);
            if (!model.CreateTextures(texture, program))
                assetWarning += node.id + " / " + mesh.model + " - some material maps unavailable\n";
            texture = model.nextTextureID;
        }
        if (!mesh.geometryAsset.empty()) restore(AssetKind::Geometry, mesh.geometryAsset);
        for (size_t i = 0; i < MapCount; ++i)
            if (!mesh.images[i].empty()) restore(AssetKind::Image, mesh.images[i], static_cast<MapSlot>(i));
    }
    IndexBranches(objects);
    Sync(lights, objects);
    return assetWarning.empty();
}

// Index only on topology changes. Each subtree occupies one contiguous interval,
// even when groups and lights separate two renderers in the hierarchy.
void XmlParser::IndexBranches(std::vector<Model>& objects)
{
    auto visit = [&](auto& recurse, size_t index) -> size_t {
        const auto& node = nodes[index];
        size_t end = index + 1;
        for (auto child : node.children) end = recurse(recurse, child);
        if (node.renderer && !node.light)
        {
            auto& model = objects.at(node.slot);
            model.preorder = index;
            model.branchEnd = end;
        }
        return end;
    };
    for (size_t i = 0; i < nodes.size(); ) i = visit(visit, i);
}

void XmlParser::Sync(std::vector<Model>& lights, std::vector<Model>& objects)
{
    // Preorder guarantees that the parent's new world matrix is available.
    for (auto& node : nodes)
    {
        auto& model = (node.light ? lights : node.renderer ? objects : groups).at(node.slot);
        const auto* parent = node.parent ? &nodes[*node.parent] : nullptr;
        const auto basis = parent ? parent->world : glm::mat4(1);
        // Lua and physics write world positions. Keep the local offset on inherited motion.
        if (model.position != glm::vec3(node.world[3]) && glm::determinant(basis) != 0.f)
            node.local.position = glm::vec3(glm::inverse(basis) * glm::vec4(model.position, 1));
        node.local.rotation = model.rotation;
        node.local.scale = model.scale;
        node.world = basis * Mesh::Transform(node.local.position, model.rotation, model.scale);
        model.position = glm::vec3(node.world[3]);
        model.parentWorld = basis;
        // Compute inherited stretch once per pose, outside the collision pair loops.
        if (parent)
        {
            const auto axes = basis * Mesh::Transform(glm::vec3(0), model.rotation, glm::vec3(1));
            for (int i = 0; i < 3; ++i) model.inheritedStretch[i] = glm::length(glm::vec3(axes[i]));
        }
        else model.inheritedStretch = glm::vec3(1);
        model.ancestorsVisible = !parent || parent->effectiveVisible;
        node.visible = model.visible;
        node.effectiveVisible = model.visible && model.ancestorsVisible;
        if (node.light) node.light->color = model.color;
        else if (node.renderer) node.renderer->tint = model.color;
    }
}
