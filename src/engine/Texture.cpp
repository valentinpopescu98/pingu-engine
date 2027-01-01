#include "Texture.h"
#include <iostream>
#include <utility>
#include <vector>

namespace
{
	bool CheckTextureErrors(const char* stage)
	{
		bool ok = true;
		for (GLenum error = glGetError(); error != GL_NO_ERROR; error = glGetError())
		{
			std::cerr << "[ERROR] [Texture] OpenGL error " << error << " " << stage << '\n';
			ok = false;
		}
		return ok;
	}
}

bool Texture::Create(const char* imagePath, GLuint, GLenum unit)
{
	bytes.reset();
	CheckTextureErrors("pending before texture creation");
	if (!imagePath) return false;
	stbi_set_flip_vertically_on_load(true);
	int channels = 0;
	bytes.reset(stbi_load(imagePath, &widthImage, &heightImage, &channels, 0));
	if (!bytes) return false;

	GLint limit = 0;
	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
	if (widthImage <= 0 || heightImage <= 0 || widthImage > limit || heightImage > limit ||
		channels < 1 || channels > 4)
	{
		bytes.reset();
		return false;
	}
	const GLenum formats[] = {GL_RED, GL_RG, GL_RGB, GL_RGBA};
	format = formats[channels - 1];
	glActiveTexture(unit);
    if (!CheckTextureErrors("selecting texture unit"))
    {
        bytes.reset();
        return false;
    }
    return true;
}

void Texture::Delete(GLuint id)
{
	glDeleteTextures(1, &id); // Delete texture by id
}

void Texture::Bind(GLenum dimension, GLuint id)
{
	this->dimension = dimension;
	glBindTexture(dimension, id); // Bind the texture as 2D texture
}

void Texture::Unbind()
{
	glBindTexture(dimension, 0); // Unbind texture
}

int Texture::GenerateMipmap(GLint interpType, GLint wrapType)
{
	// The caller can retry with a border color without decoding the image again.
	if (wrapType == GL_CLAMP_TO_BORDER) return -1;
	return Upload(interpType, wrapType, nullptr);
}

int Texture::GenerateMipmap(GLint interpType, const float (&borderColor)[4])
{
	return Upload(interpType, GL_CLAMP_TO_BORDER, borderColor);
}

int Texture::Upload(GLint interpType, GLint wrapType, const float* borderColor)
{
	if (!bytes) return -1;
	auto pixels = std::move(bytes);
	// A failed bind could otherwise overwrite the previously bound texture.
	if (!CheckTextureErrors("before upload")) return -1;

	// Swizzling also affects the sampled border. Keep compact RG for repeat,
	// but expand gray + alpha when all four border components must survive.
	GLenum uploadFormat = format;
	std::vector<stbi_uc> expanded;
	if (format == GL_RG && borderColor)
	{
		const size_t count = static_cast<size_t>(widthImage) * heightImage;
		expanded.resize(4 * count);
		for (size_t i = 0; i < count; ++i)
		{
			expanded[4 * i] = expanded[4 * i + 1] = expanded[4 * i + 2] = pixels.get()[2 * i];
			expanded[4 * i + 3] = pixels.get()[2 * i + 1];
		}
		uploadFormat = GL_RGBA;
	}

	glTexParameteri(dimension, GL_TEXTURE_MIN_FILTER, interpType);
	glTexParameteri(dimension, GL_TEXTURE_MAG_FILTER, interpType);
	glTexParameteri(dimension, GL_TEXTURE_WRAP_S, wrapType);
	glTexParameteri(dimension, GL_TEXTURE_WRAP_T, wrapType);
	if (borderColor) glTexParameterfv(dimension, GL_TEXTURE_BORDER_COLOR, borderColor);

	// stb stores gray + alpha in two channels. Restore the normal mapping on reuse.
	const GLint grayAlpha[] = {GL_RED, GL_RED, GL_RED, GL_GREEN};
	const GLint rgba[] = {GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA};
	glTexParameteriv(dimension, GL_TEXTURE_SWIZZLE_RGBA, uploadFormat == GL_RG ? grayAlpha : rgba);
	if (!CheckTextureErrors("setting texture parameters")) return -1;

	GLint alignment;
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(dimension, 0, uploadFormat, widthImage, heightImage, 0, uploadFormat, GL_UNSIGNED_BYTE,
		expanded.empty() ? pixels.get() : expanded.data());
	glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
	if (!CheckTextureErrors("uploading level 0")) return -1;
	glGenerateMipmap(dimension);
	return CheckTextureErrors("generating mipmaps") ? 0 : -1;
}