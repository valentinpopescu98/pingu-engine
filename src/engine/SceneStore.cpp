#include "SceneStore.h"
#include "XMLParser.h"
#include "pugixml/pugixml.hpp"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;
namespace
{
    std::optional<std::string> readScene(const fs::path& path)
    {
        if (!fs::exists(path)) return std::nullopt;
        if (!fs::is_regular_file(path) || fs::is_symlink(path))
            throw std::runtime_error("Scene path is not a regular file.");
        std::ifstream input(path, std::ios::binary);
        if (!input) throw std::runtime_error("Cannot read project scene.");
        std::ostringstream bytes;
        bytes << input.rdbuf();
        if (input.bad()) throw std::runtime_error("Could not read the entire scene.");
        return bytes.str();
    }

    void vector(pugi::xml_node parent, const char* name, glm::vec3 value, bool color = false)
    {
        auto element = parent.append_child(name);
        for (int i = 0; i < 3; ++i)
        {
            std::ostringstream number;
            number.imbue(std::locale::classic());
            number << std::setprecision(std::numeric_limits<float>::max_digits10) << value[i];
            const char* xyz[] = {"x", "y", "z"};
            const char* rgb[] = {"r", "g", "b"};
            element.append_attribute(color ? rgb[i] : xyz[i]) = number.str().c_str();
        }
    }

    void writeNode(pugi::xml_node parent, const XmlParser& scene, const GameObject& node)
    {
        auto out = parent.append_child("gameObject");
        out.append_attribute("id") = node.id.c_str();
        if (!node.name.empty()) out.append_attribute("name") = node.name.c_str();
        const auto& saved = node.authored;
        out.append_attribute("visible") = saved.visible ? "true" : "false";
        auto transform = out.append_child("transform");
        vector(transform, "position", saved.local.position);
        vector(transform, "rotation", saved.local.rotation);
        vector(transform, "scale", saved.local.scale);
        if (node.renderer || node.light || !node.scripts.empty())
        {
            auto components = out.append_child("components");
            if (node.renderer)
            {
                const auto& mesh = *node.renderer;
                auto renderer = components.append_child("meshRenderer");
                renderer.append_attribute("model") = mesh.model.c_str();
                if (!mesh.texturePath.empty()) renderer.append_attribute("texturePath") = mesh.texturePath.c_str();
                if (!mesh.geometryAsset.empty()) renderer.append_attribute("geometryAsset") = mesh.geometryAsset.c_str();
                for (size_t i = 0; i < MapCount; ++i)
                    if (!mesh.images[i].empty()) renderer.append_attribute(ImageAttributes[i]) = mesh.images[i].c_str();
                if (saved.tint) vector(renderer, "color", *saved.tint, true);
            }
            if (node.light) vector(components.append_child("light"), "color", saved.lightColor, true);
            for (const auto& file : node.scripts)
                components.append_child("script").append_attribute("path") = file.c_str();
        }
        if (!node.children.empty())
        {
            auto children = out.append_child("children");
            for (auto index : node.children) writeNode(children, scene, scene.nodes.at(index));
        }
    }
}

bool SceneStore::Open(XmlParser& scene, const ProjectFiles& files, unsigned firstTexture)
{
    *this = SceneStore{};
    try
    {
        if (files.Root().empty()) throw std::runtime_error("No project directory available.");
        path = files.Root().parent_path() / "Scenes" / "scene.xml";
        original = readScene(path);
        if (original)
        {
            if (scene.Init(path.u8string().c_str(), firstTexture))
            {
                baseline = scene.nodes;
                return true;
            }
            throw std::runtime_error("Invalid project XML. Repair the file and restart.");
        }
    }
    catch (const std::exception& e)
    {
        blocked = true;
        error = std::string("Saving disabled. ") + e.what();
        std::cerr << error << " " << path.u8string() << '\n';
    }
    if (!scene.Init("src/xml/scene.xml", firstTexture)) return false;
    baseline = scene.nodes;
    return true;
}

bool SceneStore::Same(const GameObject& a, const GameObject& b)
{
    const auto& x = a.authored;
    const auto& y = b.authored;
    return a.id == b.id && a.name == b.name && a.parent == b.parent && a.scripts == b.scripts &&
        x.visible == y.visible && x.local.position == y.local.position &&
        x.local.rotation == y.local.rotation && x.local.scale == y.local.scale &&
        a.light.has_value() == b.light.has_value() && (!a.light || x.lightColor == y.lightColor) &&
        a.renderer.has_value() == b.renderer.has_value() && (!a.renderer ||
            (x.tint == y.tint && a.renderer->model == b.renderer->model &&
             a.renderer->texturePath == b.renderer->texturePath &&
             a.renderer->geometryAsset == b.renderer->geometryAsset &&
             a.renderer->images == b.renderer->images));
}

void SceneStore::Changed(const XmlParser& scene)
{
    // Compare authored fields only on edits. No per-frame serialization or disk I/O.
    dirty = !std::equal(scene.nodes.begin(), scene.nodes.end(), baseline.begin(), baseline.end(), Same);
    if (!dirty && !blocked) error.clear();
}

bool SceneStore::Update(const XmlParser& scene)
{
    if (!requested) return false;
    requested = false;
    return Save(scene);
}

bool SceneStore::Save(const XmlParser& scene)
{
    if (blocked) return false;
    fs::path temporary;
    try
    {
        fs::create_directories(path.parent_path());
        pugi::xml_document doc;
        auto root = doc.append_child("scene");
        root.append_attribute("version") = "2";
        for (const auto& node : scene.nodes)
            if (!node.parent) writeNode(root, scene, node);

        auto candidate = path;
        candidate += ".tmp";
        if (fs::exists(fs::symlink_status(candidate)))
            throw std::runtime_error("A pending scene.xml.tmp exists. Check it before retrying.");
        std::ofstream out(candidate, std::ios::binary);
        if (!out) throw std::runtime_error("Cannot create the temporary scene file.");
        temporary = candidate;
        doc.save(out, "    ", pugi::format_default, pugi::encoding_utf8);
        out.close();
        if (!out) throw std::runtime_error("Incomplete scene write.");
        XmlParser validation;
        if (!validation.Init(temporary.u8string().c_str(), 0) || validation.nodes.size() != scene.nodes.size())
            throw std::runtime_error("Scene validation failed.");
        auto saved = readScene(temporary);
        if (!saved || readScene(path) != original)
            throw std::runtime_error("Scene changed on disk. Save blocked to protect external edits.");
        fs::rename(temporary, path);
        original = std::move(saved);
        baseline = scene.nodes;
        dirty = false;
        error.clear();
        return true;
    }
    catch (const std::exception& e)
    {
        std::error_code ignored;
        if (!temporary.empty()) fs::remove(temporary, ignored);
        error = e.what();
        std::cerr << "Scene save failed " << path.u8string() << " - " << error << '\n';
        return false;
    }
}
