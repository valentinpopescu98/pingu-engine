#include "Culler.h"
#include "Model.h"
#include <filesystem>
#include <algorithm>
#include <cctype>

// Import mesh. Use with render method without texture parameters
void Model::Import(Model& parent, std::string modelPath, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale, glm::vec3 color)
{
    origin.position = glm::vec3(0.0f, 0.0f, 0.0f);
    origin.rotation = glm::vec3(0.0f, 0.0f, 0.0f);
    origin.scale = glm::vec3(1.0f, 1.0f, 1.0f);

    this->position = position + parent.position;
    this->rotation = rotation + parent.rotation;
    this->scale = scale * parent.scale;
    this->color = color;

    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(modelPath, aiProcess_Triangulate | aiProcess_GenNormals);

    if (CheckErrors(scene, importer))
    {
        return;
    }

    ProcessNode(scene->mRootNode, scene);
}

// Import mesh and textures from a physical directory. Use with render method with texture parameters
void Model::Import(Model& parent, std::string modelPath, std::string texturesDirPath, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale, glm::vec3 color)
{
    origin.position = glm::vec3(0.0f, 0.0f, 0.0f);
    origin.rotation = glm::vec3(0.0f, 0.0f, 0.0f);
    origin.scale = glm::vec3(1.0f, 1.0f, 1.0f);

    this->position = position + parent.position;
    this->rotation = rotation + parent.rotation;
    this->scale = scale * parent.scale;
    this->color = color;

    this->texturesDirPath = texturesDirPath;

    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(modelPath, aiProcess_Triangulate | aiProcess_GenNormals | aiProcess_FlipUVs);

    if (CheckErrors(scene, importer))
    {
        return;
    }

    ProcessNode(scene->mRootNode, scene);
    this->texturesDirPath.clear();
}

// Create textures for imported models
bool Model::CreateTextures(GLuint firstTextureID, GLuint program)
{
    // One cache per import pass so reloading re-reads edited files.
    Mesh::ImageCache cache;
    bool success = true;
    for (GLuint i = 0; i < meshes.size(); i++)
    {
        // Visit every mesh so a failed reload also clears later meshes' stale maps.
        if (!meshes[i].UploadTextures(program, firstTextureID, GL_TEXTURE_2D, GL_LINEAR, GL_REPEAT, nullptr, &cache))
            success = false;
    }

    nextTextureID = firstTextureID + 1; // Give texture index for the next model
    return success;
}

// Delete all buffers for all the meshes
void Model::DeleteBuffers()
{
    RestoreGeometry();
    overrides = {};
    for (GLuint i = 0; i < meshes.size(); i++)
    {
        meshes[i].DeleteBuffers();
    }
}

void Model::Retire()
{
    if (!alive) return;
    alive = visible = false;
    DeleteBuffers();
    DeleteTextures();
    for (auto& mesh : meshes)
    {
        std::vector<VertexStruct>().swap(mesh.vertices);
        std::vector<GLuint>().swap(mesh.indices);
    }
}

// Delete all textures for all the meshes
void Model::DeleteTextures()
{
    overrides = {};
    for (auto& mesh : originalMeshes) mesh.DeleteTextures();
    for (GLuint i = 0; i < meshes.size(); i++)
    {
        meshes[i].DeleteTextures();
    }
}

glm::mat4 Model::TransformMatrix() const
{
    auto matrix = parentWorld * Mesh::Transform(glm::vec3(0), rotation, scale);
    matrix[3] = glm::vec4(position, 1);
    return matrix;
}

// Render meshes. Use with import method without texture parameters
void Model::Draw(GLuint shaderID, const Culler* frustum)
{
    // Use the current pose, including any collision response since import.
    if (!alive || !visible || !ancestorsVisible) return;
    const auto transform = TransformMatrix();
    for (auto& mesh : meshes)
        if (!frustum || frustum->Visible(mesh, transform))
            mesh.Draw(shaderID, transform, markerTint.value_or(color), &overrides);
}

int Model::CheckErrors(const aiScene* scene, Assimp::Importer& importer)
{
    if (!scene or scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE or !scene->mRootNode)
    {
        std::cout << "ASSIMP ERROR: " << importer.GetErrorString() << std::endl;
        return -1;
    }
    return 0;
}

Mesh Model::ProcessMesh(aiMesh* mesh, const aiScene* scene)
{
    std::vector<VertexStruct> vertices;
    std::vector<GLuint> indices;
    std::vector<TextureStruct> textures;

    for (GLuint i = 0; i < mesh->mNumVertices; i++)
    {
        VertexStruct vertex;

        // Process vertex positions, normals, texture coordinates and colors
        glm::vec2 vector2;
        glm::vec3 vector3;

        vector3.x = mesh->mVertices[i].x;
        vector3.y = mesh->mVertices[i].y;
        vector3.z = mesh->mVertices[i].z;
        vertex.coords = vector3;

        if (mesh->HasNormals())
        {
            const auto& normal = mesh->mNormals[i];
            vertex.normals = glm::vec3(normal.x, normal.y, normal.z);
        }
        else
        {
            vertex.normals = glm::vec3(0.0f, 0.0f, 1.0f);
        }

        // Check if the mesh contains texture coordinates
        if (mesh->mTextureCoords[0])
        {
            vector2.x = mesh->mTextureCoords[0][i].x;
            vector2.y = mesh->mTextureCoords[0][i].y;
            vertex.textCoords = vector2;
        }
        else
        {
            vertex.textCoords = glm::vec2(0.0f, 0.0f);
        }

        // Check if the mesh contains colors
        if (mesh->mColors[0])
        {
            vector3.x = mesh->mColors[0][i].r;
            vector3.y = mesh->mColors[0][i].g;
            vector3.z = mesh->mColors[0][i].b;
            vertex.colors = vector3;
        }
        else
        {
            vertex.colors = glm::vec3(0.0f, 0.0f, 0.0f);
        }

        vertices.push_back(vertex);
    }

    // Process indices
    for (GLuint i = 0; i < mesh->mNumFaces; i++)
    {
        const aiFace& face = mesh->mFaces[i];
        for (GLuint j = 0; j < face.mNumIndices; j++)
            indices.push_back(face.mIndices[j]);
    }

    // Each Assimp mesh refers to its own material, including nested nodes.
    if (!texturesDirPath.empty() && mesh->mMaterialIndex < scene->mNumMaterials)
    {
        const auto* material = scene->mMaterials[mesh->mMaterialIndex];
        auto add = [&](aiTextureType type, MapSlot slot) {
            aiString file;
            if (material->GetTexture(type, 0, &file) != AI_SUCCESS) return;
            std::string relative = file.C_Str();
            std::replace(relative.begin(), relative.end(), '\\', '/');
            auto path = std::filesystem::u8path(relative).lexically_normal();
            if (path.empty() || path.has_root_path() || *path.begin() == "..") return;
            // Many OBJ exporters put tangent-space normals in map_Bump.
            auto stem = path.stem().u8string();
            std::transform(stem.begin(), stem.end(), stem.begin(),
                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (type == aiTextureType_HEIGHT && (stem.find("normal") != std::string::npos ||
                stem.find("_nrm") != std::string::npos)) slot = MapSlot::Normal;
            const auto* key = MapNames[static_cast<size_t>(slot)];
            for (const auto& existing : textures) if (existing.type == key) return;
            textures.push_back({key, (std::filesystem::u8path(texturesDirPath) / path).generic_u8string()});
        };
        add(aiTextureType_DIFFUSE, MapSlot::Diffuse);
        add(aiTextureType_SPECULAR, MapSlot::Specular);
        add(aiTextureType_NORMALS, MapSlot::Normal);
        add(aiTextureType_HEIGHT, MapSlot::Height);
        add(aiTextureType_DISPLACEMENT, MapSlot::Height);
    }
    Mesh meshObj;
    meshObj.CreateBuffers(vertices, indices, textures,
        origin, this->position, this->rotation, this->scale, this->color);

    return meshObj;
}

void Model::ProcessNode(aiNode* node, const aiScene* scene)
{
    // Process all the node's meshes (if any)
    for (GLuint i = 0; i < node->mNumMeshes; i++)
    {
        aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
        meshes.push_back(ProcessMesh(mesh, scene));
    }
    // Do the same for each of its children
    for (GLuint i = 0; i < node->mNumChildren; i++)
    {
        ProcessNode(node->mChildren[i], scene);
    }
}