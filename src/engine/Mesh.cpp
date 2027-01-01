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

bool Mesh::UploadTextures(GLuint shaderID, GLuint firstTextureID, GLenum textureDimension, GLint interpType,
                          GLint wrapType, const float (*borderColor)[4])
{
    hasTexture = false;
    if (wrapType == GL_CLAMP_TO_BORDER && !borderColor) return false;
    this->textureDimension = textureDimension;
    this->firstTextureID = firstTextureID;

    // Mesh copies never need to share an in-progress decode.
    Texture texture;
    GLuint diffuseNr = 1;
    for (GLuint i = 0; i < textures.size(); i++)
    {
        if (!texture.Create(textures[i].path.c_str(), i + firstTextureID, GL_TEXTURE0 + i))
        {
            std::cerr << "[ERROR] [Mesh] Cannot load texture " << textures[i].path << '\n';
            return false;
        }

        texture.Bind(textureDimension, i + firstTextureID);
        const int status = borderColor ? texture.GenerateMipmap(interpType, *borderColor)
                                       : texture.GenerateMipmap(interpType, wrapType);
        texture.Unbind();
        if (status != 0)
        {
            std::cerr << "[ERROR] [Mesh] Cannot upload texture " << textures[i].path << '\n';
            return false;
        }

        std::string name = textures[i].type;
        if (name == "texture_diffuse") name += std::to_string(diffuseNr++);
        Utils::Send1i_Uniform(shaderID, name.c_str(), i);
    }
    hasTexture = !textures.empty();
    return hasTexture;
}

void Mesh::DeleteTextures()
{
    Texture texture;
    for (GLuint i = 0; i < textures.size(); i++)
    {
        texture.Delete(i); // Delete proper texture from memory
    }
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

void Mesh::Draw(GLuint shaderID, const glm::mat4& model, glm::vec3 tint, GLuint diffuseOverride)
{
    Utils::Send1i_Uniform(shaderID, "hasTexture", diffuseOverride != 0 || hasTexture);
    Utils::SendMatrix4x4_Uniform(shaderID, "model", model); // Send view matrix as uniform to the GPU
    Utils::Send3f_Uniform(shaderID, "objColor", tint); // Send color as uniform to the GPU

    if (diffuseOverride)
    {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, diffuseOverride);
        Utils::Send1i_Uniform(shaderID, "texture_diffuse1", 0);
        vao.Bind();
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_INT, nullptr);
        vao.Unbind();
        glBindTexture(GL_TEXTURE_2D, 0);
        return;
    }

    // Draw mesh
    Texture texture;
    vao.Bind();
    for (GLuint i = 0; hasTexture && i < textures.size(); i++)
    {
        texture.Bind(textureDimension, i + firstTextureID); // Bind proper texture to the GPU
    }
    glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
    vao.Unbind();
    for (GLuint i = 0; hasTexture && i < textures.size(); i++)
    {
        texture.Unbind(); // Unbind texture
    }
    glActiveTexture(GL_TEXTURE0); // Reset to default texture
}
