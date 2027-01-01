#include "Model.h"
#include <stb/stb_image.h>
#include <fstream>
#include <memory>

namespace
{
    bool fail(std::string& error, const char* message)
    {
        error = message;
        return false;
    }

    bool upload(const std::vector<unsigned char>& bytes, GLuint& texture, std::string& error)
    {
        const int length = static_cast<int>(bytes.size());
        int w, h, channels;
        GLint limit = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
        if (!stbi_info_from_memory(bytes.data(), length, &w, &h, &channels) ||
            w <= 0 || h <= 0 || w > limit || h > limit || w > 33554432 / h)
            return fail(error, "Invalid image or texture too large (32 megapixels or GPU limit).");

        stbi_set_flip_vertically_on_load(true);
        std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
            stbi_load_from_memory(bytes.data(), length, &w, &h, &channels, STBI_rgb_alpha), stbi_image_free);
        if (!pixels) return fail(error, "Cannot decode this image.");

        GLint previous, alignment;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
        GLuint next = 0;
        glGenTextures(1, &next);
        if (!next) return fail(error, "Could not allocate a texture.");
        glBindTexture(GL_TEXTURE_2D, next);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.get());
        GLint uploaded = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &uploaded);
        glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
        glBindTexture(GL_TEXTURE_2D, previous);
        if (uploaded != w)
        {
            glDeleteTextures(1, &next);
            return fail(error, "Texture upload failed.");
        }
        if (texture) glDeleteTextures(1, &texture);
        texture = next;
        return true;
    }
}

void Model::RestoreGeometry()
{
    if (originalMeshes.empty()) return;
    for (auto& mesh : meshes) mesh.DeleteBuffers();
    meshes.clear();
    meshes.swap(originalMeshes);
}

bool Model::SetAsset(AssetKind kind, const ProjectFiles::Path& path, std::string& error, MapSlot slot)
{
    const auto index = static_cast<size_t>(slot);
    if (index >= MapCount) return fail(error, "Unknown material slot.");
    if (!alive || kind == AssetKind::Other || (meshes.empty() && (kind != AssetKind::Geometry || path.empty())))
        return fail(error, "Select a live mesh renderer.");
    if (path.empty())
    {
        if (kind == AssetKind::Geometry) RestoreGeometry();
        else overrides[index].reset();
        return true;
    }

    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const std::streamoff length = input.tellg();
    if (length <= 0 || length > 64 * 1024 * 1024)
        return fail(error, "Cannot read asset. Choose a nonempty file up to 64 MiB.");
    std::vector<unsigned char> bytes(static_cast<size_t>(length));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), length))
        return fail(error, "Incomplete asset read.");
    if (kind == AssetKind::Image)
    {
        auto next = std::make_shared<TextureName>();
        if (!upload(bytes, next->id, error)) return false;
        overrides[index] = std::move(next);
        return true;
    }

    Assimp::Importer importer;
    const auto* scene = importer.ReadFileFromMemory(bytes.data(), bytes.size(),
        aiProcess_Triangulate | aiProcess_GenNormals | aiProcess_ValidateDataStructure, "obj");
    if (!scene || !scene->HasMeshes()) return fail(error, "Invalid OBJ geometry.");
    for (unsigned i = 0; i < scene->mNumMeshes; ++i)
    {
        const auto* mesh = scene->mMeshes[i];
        if (!mesh->HasPositions() || !mesh->HasFaces()) return fail(error, "Empty OBJ mesh.");
        for (unsigned j = 0; j < mesh->mNumFaces; ++j)
            if (mesh->mFaces[j].mNumIndices != 3) return fail(error, "OBJ requires triangle faces.");
    }
    // A Project drag can start from an empty Model, before any XML import.
    origin.position = origin.rotation = glm::vec3(0);
    origin.scale = glm::vec3(1);
    std::vector<Mesh> next;
    next.reserve(scene->mNumMeshes);
    for (unsigned i = 0; i < scene->mNumMeshes; ++i)
        next.push_back(ProcessMesh(scene->mMeshes[i], scene));

    if (originalMeshes.empty()) originalMeshes.swap(meshes);
    else for (auto& mesh : meshes) mesh.DeleteBuffers();
    meshes = std::move(next);
    return true;
}
