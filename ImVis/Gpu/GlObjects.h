#pragma once

#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/Types.h"
#include "ImVis/Gpu/GlLoader.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ImVis::Gpu
{
	class GlBuffer
	{
	public:
		GlBuffer() noexcept = default;
		explicit GlBuffer(GLenum target) noexcept;
		~GlBuffer() noexcept;

		GlBuffer(const GlBuffer&) = delete;
		GlBuffer& operator=(const GlBuffer&) = delete;
		GlBuffer(GlBuffer&& other) noexcept;
		GlBuffer& operator=(GlBuffer&& other) noexcept;

		void EnsureCreated(GLenum target) noexcept;
		void Reset() noexcept;

		void Allocate(std::size_t sizeBytes, const void* data = nullptr, GLenum usage = GlDynamicDraw) noexcept;
		void Upload(std::size_t offsetBytes, std::size_t sizeBytes, const void* data) noexcept;
		void UploadOrGrow(std::size_t sizeBytes, const void* data, GLenum usage = GlDynamicDraw) noexcept;
		void Bind() const noexcept;
		void BindBase(GLuint bindingIndex) const noexcept;

		[[nodiscard]] GLuint Id() const noexcept { return _id; }
		[[nodiscard]] std::size_t SizeBytes() const noexcept { return _sizeBytes; }
		[[nodiscard]] bool Valid() const noexcept { return _id != 0; }

	private:
		GLuint _id = 0;
		GLenum _target = GlShaderStorageBuffer;
		std::size_t _sizeBytes = 0;
	};

	class GlVertexArray
	{
	public:
		GlVertexArray() noexcept = default;
		~GlVertexArray() noexcept;

		GlVertexArray(const GlVertexArray&) = delete;
		GlVertexArray& operator=(const GlVertexArray&) = delete;
		GlVertexArray(GlVertexArray&& other) noexcept;
		GlVertexArray& operator=(GlVertexArray&& other) noexcept;

		void EnsureCreated() noexcept;
		void Reset() noexcept;
		void Bind() const noexcept;

		[[nodiscard]] GLuint Id() const noexcept { return _id; }

	private:
		GLuint _id = 0;
	};

	class GlShaderProgram
	{
	public:
		GlShaderProgram() noexcept = default;
		~GlShaderProgram() noexcept;

		GlShaderProgram(const GlShaderProgram&) = delete;
		GlShaderProgram& operator=(const GlShaderProgram&) = delete;
		GlShaderProgram(GlShaderProgram&& other) noexcept;
		GlShaderProgram& operator=(GlShaderProgram&& other) noexcept;

		[[nodiscard]] bool Build(std::string_view vertexSrc, std::string_view fragmentSrc, std::string* errorLog = nullptr);
		void Reset() noexcept;
		void Use() const noexcept;

		void SetInt(const char* name, int value) const noexcept;
		void SetUInt(const char* name, std::uint32_t value) const noexcept;
		void SetFloat(const char* name, float value) const noexcept;
		void SetVec2(const char* name, Vec2 v) const noexcept;
		void SetVec3(const char* name, Vec3 v) const noexcept;
		void SetColor(const char* name, Color4 c) const noexcept;
		void SetMat4(const char* name, const Mat4& m) const noexcept;

		[[nodiscard]] GLuint Id() const noexcept { return _program; }
		[[nodiscard]] bool Valid() const noexcept { return _program != 0; }

	private:
		[[nodiscard]] GLint UniformLocation(const char* name) const noexcept;

		GLuint _program = 0;
		mutable std::vector<std::pair<std::string, GLint>> _uniformCache {};
	};

	class GlColormapTexture
	{
	public:
		GlColormapTexture() noexcept = default;
		~GlColormapTexture() noexcept;

		GlColormapTexture(const GlColormapTexture&) = delete;
		GlColormapTexture& operator=(const GlColormapTexture&) = delete;
		GlColormapTexture(GlColormapTexture&& other) noexcept;
		GlColormapTexture& operator=(GlColormapTexture&& other) noexcept;

		void Update(Colormap map) noexcept;
		void Bind(GLuint textureUnit = 0) const noexcept;
		void Reset() noexcept;

		[[nodiscard]] GLuint Id() const noexcept { return _tex; }

	private:
		GLuint _tex = 0;
		Colormap _loadedMap = Colormap::Parula;
		bool _hasUploaded = false;
	};

	class GlFramebufferMsaa
	{
	public:
		GlFramebufferMsaa() noexcept = default;
		~GlFramebufferMsaa() noexcept;

		GlFramebufferMsaa(const GlFramebufferMsaa&) = delete;
		GlFramebufferMsaa& operator=(const GlFramebufferMsaa&) = delete;
		GlFramebufferMsaa(GlFramebufferMsaa&& other) noexcept;
		GlFramebufferMsaa& operator=(GlFramebufferMsaa&& other) noexcept;

		void EnsureSize(int width, int height, int samples = 4) noexcept;
		void BindForDrawing() const noexcept;
		void ResolveAndUnbind() const noexcept;
		void Reset() noexcept;

		[[nodiscard]] GLuint ResolvedColorTexture() const noexcept { return _resolveColorTex; }
		[[nodiscard]] int Width() const noexcept { return _width; }
		[[nodiscard]] int Height() const noexcept { return _height; }
		[[nodiscard]] bool Valid() const noexcept { return _msaaFbo != 0 && _resolveFbo != 0; }

	private:
		GLuint _msaaFbo = 0;
		GLuint _msaaColorTex = 0;
		GLuint _msaaDepthRbo = 0;
		GLuint _resolveFbo = 0;
		GLuint _resolveColorTex = 0;
		int _width = 0;
		int _height = 0;
		int _samples = 4;
	};
}	 // namespace ImVis::Gpu
