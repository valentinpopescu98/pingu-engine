#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <iostream>

#include "Utils.h"
#include "Shader.h"
#include "Texture.h"
#include "Camera.h"
#include "VAO.h"
#include "VBO.h"
#include "EBO.h"

class Mesh
{
	friend struct RegressionAccess;
    friend class Culler;
	public:
        void CreateBuffers(std::vector<VertexStruct> vertices, std::vector<GLuint> indices,
            Mesh& parent, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale, glm::vec3 color);
        void CreateBuffers(std::vector<VertexStruct> vertices, std::vector<GLuint> indices, std::vector<TextureStruct> textures,
            Mesh& parent, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale, glm::vec3 color);
        void CreateBuffers(std::vector<VertexStruct> vertices, std::vector<GLuint> indices);
        void CreateBuffers(std::vector<VertexStruct> vertices, std::vector<GLuint> indices, std::vector<TextureStruct> textures);
        void DeleteBuffers();
        bool CreateTextures(GLuint shaderID, GLuint firstTextureID, GLenum textureDimension, GLint interpType, GLint wrapType);
        bool CreateTextures(GLuint shaderID, GLuint firstTextureID, GLenum textureDimension, GLint interpType, glm::vec3 borderColor);
        void DeleteTextures();
        bool IntersectsBounds(const glm::mat4& world, glm::vec3 start, glm::vec3 direction, float distance) const;
        static glm::mat4 Transform(glm::vec3 position, glm::vec3 rotation, glm::vec3 scale);
        void Draw(GLuint shaderID);
        void Draw(GLuint shaderID, const glm::mat4& model, glm::vec3 tint, GLuint diffuseOverride = 0);
        void Draw(GLuint shaderID, Mesh& parent, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale, glm::vec3 color);

        // Mesh data
        std::vector<VertexStruct> vertices;
        std::vector<GLuint> indices;
        std::vector<TextureStruct> textures;

        glm::vec3 position;
        glm::vec3 rotation;
        glm::vec3 scale;
        glm::vec3 color;
        bool visible = true;        
    private:
        void UpdateBounds();
        glm::vec3 boundsMin{0.0f}, boundsMax{0.0f};
        bool hasBounds = false;

        // Render data
        VAO vao;
        VBO vbo;
        EBO ebo;

        bool UploadTextures(GLuint shaderID, GLuint firstTextureID, GLenum textureDimension, GLint interpType,
                            GLint wrapType, const float (*borderColor)[4]);
        bool hasTexture = false;
        GLenum textureDimension;
        GLuint firstTextureID;
};