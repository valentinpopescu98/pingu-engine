#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <vector>
#include <optional>
#include <iostream>

#include "ProjectFiles.h"
#include "Utils.h"
#include "Mesh.h"
#include "Texture.h"

class Culler;

class Model
{
	friend struct RegressionAccess;
    friend class Culler;
    friend class Placement;
    friend class XmlParser;
	public:
		void Import(Model& parent, std::string modelPath, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale, glm::vec3 color);
		void Import(Model& parent, std::string modelPath, std::string texturesDirPath, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale, glm::vec3 color);
		void DeleteBuffers();
        void Retire();
        bool ContainsDescendant(const Model& other) const
        {
            return preorder < other.preorder && other.preorder < branchEnd;
        }
        bool SetAsset(AssetKind kind, const ProjectFiles::Path& path, std::string& error);
		bool CreateTextures(GLuint firstTextureID, GLuint program = 0);
		void DeleteTextures();
		void Draw(GLuint shaderID, const Culler* frustum = nullptr);

		glm::vec3 position;
		glm::vec3 rotation{0};
		glm::vec3 scale;
		glm::vec3 color;
        bool alive = true, visible = true, ancestorsVisible = true;
        std::optional<glm::vec3> markerTint;
        glm::mat4 parentWorld{1};
        glm::mat4 TransformMatrix() const;
        glm::vec3 inheritedStretch{1};
        glm::vec3 WorldScale() const { return inheritedStretch * glm::abs(scale); }

		GLuint nextTextureID;
	private:
		int CheckErrors(const aiScene* scene, Assimp::Importer& importer);
		std::vector<TextureStruct> ReadTexturesOfType(aiMaterial* mat, aiTextureType type, std::string typeName);
		Mesh ProcessMesh(aiMesh* mesh, const aiScene* scene);
		void ProcessNode(aiNode* node, const aiScene* scene);

		// Variables for Model class
		std::vector<TextureStruct> textures;
        std::vector<Mesh> meshes, originalMeshes;
        GLuint diffuseOverride = 0;
        size_t preorder = 0, branchEnd = 0;
        void RestoreGeometry();
		std::string texturesDirPath;

		Mesh origin;
};