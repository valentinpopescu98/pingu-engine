#include "Mesh.h"

void Mesh::CreateBuffers(std::vector<VertexStruct> vertices, std::vector<GLuint> indices,
    Mesh& parent, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale, glm::vec3 color)
{
    this->vertices = vertices;
    UpdateBounds();
    this->indices = indices;

    this->position = position + parent.position;
    this->rotation = rotation + parent.rotation;
    this->scale = scale * parent.scale;
    this->color = color;

    // Create buffers
    vao.Create(); // Create VAO and bind it
    vbo.Create(vertices); // Create VBO, bind and send buffers to GPU
    ebo.Create(indices); // Create EBO, bind and send buffers to GPU

    vao.LinkVBO(vbo, 0, sizeof(VertexStruct), (void*)0); // Link VBOs to location 0
    vao.LinkVBO(vbo, 1, sizeof(VertexStruct), (void*)offsetof(VertexStruct, normals)); // Link VBOs to location 1
    vao.LinkVBO(vbo, 2, sizeof(VertexStruct), (void*)offsetof(VertexStruct, textCoords), 2); // Link VBOs to location 2
    vao.LinkVBO(vbo, 3, sizeof(VertexStruct), (void*)offsetof(VertexStruct, colors)); // Link VBOs to location 3

    vao.Unbind(); // Unbind VAO
    vbo.Unbind(); // Unbind VBO
    ebo.Unbind(); // Unbind EBO
}

void Mesh::CreateBuffers(std::vector<VertexStruct> vertices, std::vector<GLuint> indices, std::vector<TextureStruct> textures,
    Mesh& parent, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale, glm::vec3 color)
{
    this->vertices = vertices;
    UpdateBounds();
    this->indices = indices;
    this->textures = textures;

    this->position = position + parent.position;
    this->rotation = rotation + parent.rotation;
    this->scale = scale * parent.scale;
    this->color = color;

    // Create buffers
    vao.Create(); // Create VAO and bind it
    vbo.Create(vertices); // Create VBO, bind and send buffers to GPU
    ebo.Create(indices); // Create EBO, bind and send buffers to GPU

    vao.LinkVBO(vbo, 0, sizeof(VertexStruct), (void*)0); // Link VBOs to location 0
    vao.LinkVBO(vbo, 1, sizeof(VertexStruct), (void*)offsetof(VertexStruct, normals)); // Link VBOs to location 1
    vao.LinkVBO(vbo, 2, sizeof(VertexStruct), (void*)offsetof(VertexStruct, textCoords), 2); // Link VBOs to location 2
    vao.LinkVBO(vbo, 3, sizeof(VertexStruct), (void*)offsetof(VertexStruct, colors)); // Link VBOs to location 3

    vao.Unbind(); // Unbind VAO
    vbo.Unbind(); // Unbind VBO
    ebo.Unbind(); // Unbind EBO
}

void Mesh::CreateBuffers(std::vector<VertexStruct> vertices, std::vector<GLuint> indices)
{
    this->vertices = vertices;
    UpdateBounds();
    this->indices = indices;

    // Create buffers
    vao.Create(); // Create VAO and bind it
    vbo.Create(vertices); // Create VBO, bind and send buffers to GPU
    ebo.Create(indices); // Create EBO, bind and send buffers to GPU

    vao.LinkVBO(vbo, 0, sizeof(VertexStruct), (void*)0); // Link VBOs to location 0
    vao.LinkVBO(vbo, 1, sizeof(VertexStruct), (void*)offsetof(VertexStruct, normals)); // Link VBOs to location 1
    vao.LinkVBO(vbo, 2, sizeof(VertexStruct), (void*)offsetof(VertexStruct, textCoords), 2); // Link VBOs to location 2
    vao.LinkVBO(vbo, 3, sizeof(VertexStruct), (void*)offsetof(VertexStruct, colors)); // Link VBOs to location 3

    vao.Unbind(); // Unbind VAO
    vbo.Unbind(); // Unbind VBO
    ebo.Unbind(); // Unbind EBO
}

void Mesh::CreateBuffers(std::vector<VertexStruct> vertices, std::vector<GLuint> indices, std::vector<TextureStruct> textures)
{
    this->vertices = vertices;
    UpdateBounds();
    this->indices = indices;
    this->textures = textures;

    // Create buffers
    vao.Create(); // Create VAO and bind it
    vbo.Create(vertices); // Create VBO, bind and send buffers to GPU
    ebo.Create(indices); // Create EBO, bind and send buffers to GPU

    vao.LinkVBO(vbo, 0, sizeof(VertexStruct), (void*)0); // Link VBOs to location 0
    vao.LinkVBO(vbo, 1, sizeof(VertexStruct), (void*)offsetof(VertexStruct, normals)); // Link VBOs to location 1
    vao.LinkVBO(vbo, 2, sizeof(VertexStruct), (void*)offsetof(VertexStruct, textCoords), 2); // Link VBOs to location 2
    vao.LinkVBO(vbo, 3, sizeof(VertexStruct), (void*)offsetof(VertexStruct, colors)); // Link VBOs to location 3

    vao.Unbind(); // Unbind VAO
    vbo.Unbind(); // Unbind VBO
    ebo.Unbind(); // Unbind EBO
}

void Mesh::DeleteBuffers()
{
    vao.Delete(); // Delete VAO
    vbo.Delete(); // Delete VBO
    ebo.Delete(); // Delete EBO
}

bool Mesh::CreateTextures(GLuint shaderID, GLuint firstTextureID, GLenum textureDimension, GLint interpType, GLint wrapType)
{
    return UploadTextures(shaderID, firstTextureID, textureDimension, interpType, wrapType, nullptr);
}

bool Mesh::CreateTextures(GLuint shaderID, GLuint firstTextureID, GLenum textureDimension, GLint interpType, glm::vec3 borderColor)
{
    const float color[4] = {borderColor.r, borderColor.g, borderColor.b, 1.0f};
    return UploadTextures(shaderID, firstTextureID, textureDimension, interpType, GL_CLAMP_TO_BORDER, &color);
}

bool Mesh::UploadTextures(GLuint, GLuint, GLenum target, GLint filter,
                          GLint wrap, const float (*border)[4], ImageCache* cache)
{
    DeleteTextures();
    if (target != GL_TEXTURE_2D || (wrap == GL_CLAMP_TO_BORDER && !border)) return false;
    GLint active, previous;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    bool success = true;
    for (const auto& source : textures)
    {
        size_t slot = 0;
        while (slot < MapCount && source.type != MapNames[slot]) ++slot;
        if (slot == MapCount || maps[slot]) { success = false; continue; }

        if (cache)
        {
            auto found = cache->find(source.path);
            if (found != cache->end())
            {
                maps[slot] = found->second;
                continue;
            }
        }
        Texture image;
        auto name = std::make_shared<TextureName>();
        if (image.Create(source.path.c_str(), 0, GL_TEXTURE0))
        {
            glGenTextures(1, &name->id);
            if (name->id)
            {
                image.Bind(target, name->id);
                const int result = border ? image.GenerateMipmap(filter, *border)
                                          : image.GenerateMipmap(filter, wrap);
                if (result == 0)
                {
                    if (cache) cache->emplace(source.path, name);
                    maps[slot] = std::move(name);
                    continue;
                }
            }
        }
        std::cerr << "[WARNING] [Mesh] Cannot load " << source.type << " " << source.path << '\n';
        success = false;
    }
    glBindTexture(GL_TEXTURE_2D, previous);
    glActiveTexture(active);
    hasTexture = bool(maps[0]);
    return success;
}

void Mesh::DeleteTextures()
{
    maps = {};
    hasTexture = false;
}

// Match the uploaded geometry, including meshes whose origin lies outside the box.
void Mesh::UpdateBounds()
{
    hasBounds = !vertices.empty();
    if (!hasBounds) return;
    boundsMin = boundsMax = vertices.front().coords;
    for (const auto& vertex : vertices)
    {
        boundsMin = glm::min(boundsMin, vertex.coords);
        boundsMax = glm::max(boundsMax, vertex.coords);
    }
}

// Conservative ray rejection before testing the individual triangles.
bool Mesh::IntersectsBounds(const glm::mat4& world, glm::vec3 start, glm::vec3 direction, float distance) const
{
    if (!hasBounds) return true;
    const auto center = glm::vec3(world * glm::vec4((boundsMin + boundsMax) * .5f, 1));
    const auto half = (boundsMax - boundsMin) * .5f;
    const auto extent = glm::abs(glm::vec3(world[0])) * half.x +
                        glm::abs(glm::vec3(world[1])) * half.y +
                        glm::abs(glm::vec3(world[2])) * half.z + glm::vec3(1e-5f);
    float nearT = 0, farT = distance;
    for (int i = 0; i < 3; ++i)
    {
        const auto offset = center[i] - start[i];
        if (direction[i] == 0.f)
        {
            if (glm::abs(offset) > extent[i]) return false;
            continue;
        }
        const float a = (offset - extent[i]) / direction[i];
        const float b = (offset + extent[i]) / direction[i];
        nearT = glm::max(nearT, glm::min(a, b));
        farT = glm::min(farT, glm::max(a, b));
        if (nearT > farT) return false;
    }
    return true;
}

glm::mat4 Mesh::Transform(glm::vec3 position, glm::vec3 rotation, glm::vec3 scale)
{
    return glm::translate(glm::mat4(1.0f), position) *
        glm::rotate(glm::mat4(1.0f), glm::radians(rotation.x), glm::vec3(1.0f, 0.0f, 0.0f)) *
        glm::rotate(glm::mat4(1.0f), glm::radians(rotation.y), glm::vec3(0.0f, 1.0f, 0.0f)) *
        glm::rotate(glm::mat4(1.0f), glm::radians(rotation.z), glm::vec3(0.0f, 0.0f, 1.0f)) *
        glm::scale(glm::mat4(1.0f), scale);
}

void Mesh::Draw(GLuint shaderID)
{
    Draw(shaderID, Transform(position, rotation, scale), color);
}

void Mesh::Draw(GLuint shaderID, Mesh& parent, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale, glm::vec3 color)
{
    Draw(shaderID, Transform(position + parent.position, rotation + parent.rotation, scale * parent.scale), color);
}

void Mesh::Draw(GLuint shaderID, const glm::mat4& model, glm::vec3 tint, const MaterialMaps* overrides)
{
    Utils::SendMatrix4x4_Uniform(shaderID, "model", model);
    Utils::Send3f_Uniform(shaderID, "objColor", tint);
    static constexpr const char* flags[] = {"hasTexture", "hasSpecular", "hasNormal", "hasHeight"};
    static constexpr const char* samplers[] = {"texture_diffuse1", "texture_specular1", "texture_normal1", "texture_height1"};
    GLint active = 0, previous[MapCount]{};
    bool bound[MapCount]{};
    for (size_t i = 0; i < MapCount; ++i)
    {
        const auto& map = overrides && (*overrides)[i] ? (*overrides)[i] : maps[i];
        Utils::Send1i_Uniform(shaderID, flags[i], map ? 1 : 0);
        if (!map) continue;
        if (!active) glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
        glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(i));
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous[i]);
        bound[i] = true;
        glBindTexture(GL_TEXTURE_2D, map->id);
        Utils::Send1i_Uniform(shaderID, samplers[i], static_cast<int>(i));
    }
    vao.Bind();
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_INT, nullptr);
    vao.Unbind();
    for (size_t i = 0; i < MapCount; ++i)
        if (bound[i])
        {
            glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(i));
            glBindTexture(GL_TEXTURE_2D, previous[i]);
        }
    if (active) glActiveTexture(active);
}
