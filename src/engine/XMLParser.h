#pragma once
#include "Model.h"
#include "ScriptingSystem.h"
#include <optional>
#include <string>
#include <vector>

struct LocalTransform
{
    glm::vec3 position{0}, rotation{0}, scale{1};
};

inline constexpr const char* ImageAttributes[] = {"diffuseAsset", "specularAsset", "normalAsset", "heightAsset"};

struct MeshRenderer
{
    std::string model, texturePath;
    std::string geometryAsset;
    std::array<std::string, MapCount> images{};
    std::optional<glm::vec3> tint;
};

struct LightComponent
{
    glm::vec3 color{1};
};

struct GameObject
{
    std::string id, name;
    std::optional<size_t> parent;
    std::vector<size_t> children;
    LocalTransform local;
    // Simulation changes local/visible/color every frame. Only editor commands
    // change the corresponding values serialized to the project.
    struct Authored
    {
        LocalTransform local;
        bool visible = true;
        glm::vec3 lightColor{1};
        std::optional<glm::vec3> tint;
    } authored;
    glm::mat4 world{1};
    bool visible = true, effectiveVisible = true;
    std::optional<MeshRenderer> renderer;
    std::optional<LightComponent> light;
    std::vector<std::string> scripts;

    // Index in the corresponding gameplay view, independent of tree depth.
    size_t slot = 0;
    const char* Kind() const { return light ? "light" : renderer ? "model" : "group"; }
};

struct InspectorChanges
{
    std::optional<std::string> name;
    std::optional<LocalTransform> transform;
    std::optional<glm::vec3> lightColor, tint;
    bool followLight = false, resetTransform = false;
    MapSlot slot = MapSlot::Diffuse;
    AssetKind assetKind = AssetKind::Other;
    std::string assetPath; // Empty restores the scene default for this slot.
};

struct SceneEdit
{
    enum class Kind { Visibility, Move, Delete, Inspect };
    Kind kind;
    size_t generation;
    std::string id, parent;
    bool visible = true;
    InspectorChanges changes{};
};

class Placement;

class XmlParser
{
public:
    bool Init(const char* path, GLuint firstTextureID);
    bool CreateModels(std::vector<Model>& lights, std::vector<Model>& objects, GLuint program = 0,
                      const ProjectFiles* project = nullptr);
    std::string assetWarning;
    void Sync(std::vector<Model>& lights, std::vector<Model>& objects);
    std::string Place(Placement& placement, const std::optional<std::string>& parent,
                      std::vector<Model>& lights, std::vector<Model>& objects, std::string& error);
    size_t generation = 0;
    const GameObject* Find(const std::string& id) const;
    size_t BranchSize(const GameObject& node) const;
    bool CanMove(const std::string& id, const std::string& parent, LocalTransform& result, std::string& error) const;
    bool Apply(const SceneEdit& edit, std::vector<Model>& lights, std::vector<Model>& objects,
               ScriptingSystem& scripts, ScriptingSystem::Frame& frame, std::string& error,
               const ProjectFiles* project = nullptr, bool retainDeleted = false);
    std::vector<GameObject> nodes;
    std::vector<Model> groups;
    std::vector<ScriptingSystem::Attachment> attachments;
private:
    friend class World;
    void IndexBranches(std::vector<Model>& objects);
    GLuint firstTextureID = 0;
};
