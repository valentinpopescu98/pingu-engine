#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <stb/stb_image.h>
#include <memory>

class Texture
{
	public:
		bool Create(const char* imagePath, GLuint id, GLenum unit);
		void Delete(GLuint id);
		void Bind(GLenum dimension, GLuint id);
		void Unbind();
		int GenerateMipmap(GLint interpType, GLint wrapType);
		// A border color always supplies all four components, including alpha.
		int GenerateMipmap(GLint interpType, const float (&borderColor)[4]);

		GLenum dimension = GL_TEXTURE_2D;
	private:
		int Upload(GLint interpType, GLint wrapType, const float* borderColor);
		int widthImage = 0, heightImage = 0;
		GLenum format = 0;
		std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> bytes{nullptr, stbi_image_free};
};