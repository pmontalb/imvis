#include "ImVis/Gpu/GlObjects.h"

#include <array>
#include <cstdio>
#include <utility>

namespace ImVis::Gpu
{
	// ---- GlBuffer ----

	GlBuffer::GlBuffer(const GLenum target) noexcept
		: _target(target)
	{
		EnsureCreated(target);
	}

	GlBuffer::~GlBuffer() noexcept
	{
		Reset();
	}

	GlBuffer::GlBuffer(GlBuffer&& other) noexcept
		: _id(std::exchange(other._id, 0U))
		, _target(other._target)
		, _sizeBytes(std::exchange(other._sizeBytes, 0U))
	{
	}

	GlBuffer& GlBuffer::operator=(GlBuffer&& other) noexcept
	{
		if (this != &other)
		{
			Reset();
			_id = std::exchange(other._id, 0U);
			_target = other._target;
			_sizeBytes = std::exchange(other._sizeBytes, 0U);
		}
		return *this;
	}

	void GlBuffer::EnsureCreated(const GLenum target) noexcept
	{
		_target = target;
		if (_id == 0 && IsGlLoaded())
		{
			Gl().GenBuffers(1, &_id);
		}
	}

	void GlBuffer::Reset() noexcept
	{
		if (_id != 0 && IsGlLoaded())
		{
			Gl().DeleteBuffers(1, &_id);
		}
		_id = 0;
		_sizeBytes = 0;
	}

	void GlBuffer::Allocate(const std::size_t sizeBytes, const void* data, const GLenum usage) noexcept
	{
		EnsureCreated(_target);
		if (_id == 0)
		{
			return;
		}
		Gl().BindBuffer(_target, _id);
		Gl().BufferData(_target, static_cast<GLsizeiptr>(sizeBytes), data, usage);
		_sizeBytes = sizeBytes;
	}

	void GlBuffer::Upload(const std::size_t offsetBytes, const std::size_t sizeBytes, const void* data) noexcept
	{
		if (_id == 0 || data == nullptr || sizeBytes == 0)
		{
			return;
		}
		if (offsetBytes + sizeBytes > _sizeBytes)
		{
			Allocate(offsetBytes + sizeBytes, nullptr, GlDynamicDraw);
		}
		Gl().BindBuffer(_target, _id);
		Gl().BufferSubData(_target, static_cast<GLintptr>(offsetBytes), static_cast<GLsizeiptr>(sizeBytes), data);
	}

	void GlBuffer::UploadOrGrow(const std::size_t sizeBytes, const void* data, const GLenum usage) noexcept
	{
		if (data == nullptr || sizeBytes == 0)
		{
			return;
		}
		EnsureCreated(_target);
		if (_id == 0)
		{
			return;
		}
		Gl().BindBuffer(_target, _id);
		if (sizeBytes > _sizeBytes)
		{
			Gl().BufferData(_target, static_cast<GLsizeiptr>(sizeBytes), data, usage);
			_sizeBytes = sizeBytes;
		}
		else
		{
			Gl().BufferSubData(_target, 0, static_cast<GLsizeiptr>(sizeBytes), data);
		}
	}

	void GlBuffer::Bind() const noexcept
	{
		if (_id != 0 && IsGlLoaded())
		{
			Gl().BindBuffer(_target, _id);
		}
	}

	void GlBuffer::BindBase(const GLuint bindingIndex) const noexcept
	{
		if (_id != 0 && IsGlLoaded())
		{
			Gl().BindBufferBase(_target, bindingIndex, _id);
		}
	}

	// ---- GlVertexArray ----

	GlVertexArray::~GlVertexArray() noexcept
	{
		Reset();
	}

	GlVertexArray::GlVertexArray(GlVertexArray&& other) noexcept
		: _id(std::exchange(other._id, 0U))
	{
	}

	GlVertexArray& GlVertexArray::operator=(GlVertexArray&& other) noexcept
	{
		if (this != &other)
		{
			Reset();
			_id = std::exchange(other._id, 0U);
		}
		return *this;
	}

	void GlVertexArray::EnsureCreated() noexcept
	{
		if (_id == 0 && IsGlLoaded())
		{
			Gl().GenVertexArrays(1, &_id);
		}
	}

	void GlVertexArray::Reset() noexcept
	{
		if (_id != 0 && IsGlLoaded())
		{
			Gl().DeleteVertexArrays(1, &_id);
		}
		_id = 0;
	}

	void GlVertexArray::Bind() const noexcept
	{
		if (IsGlLoaded())
		{
			Gl().BindVertexArray(_id);
		}
	}

	// ---- GlShaderProgram ----

	GlShaderProgram::~GlShaderProgram() noexcept
	{
		Reset();
	}

	GlShaderProgram::GlShaderProgram(GlShaderProgram&& other) noexcept
		: _program(std::exchange(other._program, 0U))
		, _uniformCache(std::move(other._uniformCache))
	{
	}

	GlShaderProgram& GlShaderProgram::operator=(GlShaderProgram&& other) noexcept
	{
		if (this != &other)
		{
			Reset();
			_program = std::exchange(other._program, 0U);
			_uniformCache = std::move(other._uniformCache);
		}
		return *this;
	}

	namespace
	{
		[[nodiscard]] GLuint CompileStage(const GLenum type, const std::string_view src, std::string* errorLog)
		{
			const auto& gl = Gl();
			const GLuint shader = gl.CreateShader(type);
			const char* ptr = src.data();
			const auto len = static_cast<GLint>(src.size());
			gl.ShaderSource(shader, 1, &ptr, &len);
			gl.CompileShader(shader);

			GLint ok = 0;
			gl.GetShaderiv(shader, GlCompileStatus, &ok);
			if (ok == 0)
			{
				GLint logLen = 0;
				gl.GetShaderiv(shader, GlInfoLogLength, &logLen);
				std::string msg(static_cast<std::size_t>(logLen > 0 ? logLen : 1), '\0');
				if (logLen > 0)
				{
					gl.GetShaderInfoLog(shader, logLen, nullptr, msg.data());
				}
				if (errorLog != nullptr)
				{
					*errorLog = msg;
				}
				else
				{
					std::fprintf(stderr, "ImVis::Gpu shader compile error:\n%s\n", msg.c_str());
				}
				gl.DeleteShader(shader);
				return 0;
			}
			return shader;
		}
	}	 // namespace

	bool GlShaderProgram::Build(const std::string_view vertexSrc, const std::string_view fragmentSrc, std::string* errorLog)
	{
		Reset();
		if (!IsGlLoaded())
		{
			return false;
		}

		const GLuint vs = CompileStage(GlVertexShader, vertexSrc, errorLog);
		if (vs == 0)
		{
			return false;
		}
		const GLuint fs = CompileStage(GlFragmentShader, fragmentSrc, errorLog);
		if (fs == 0)
		{
			Gl().DeleteShader(vs);
			return false;
		}

		const auto& gl = Gl();
		const GLuint prog = gl.CreateProgram();
		gl.AttachShader(prog, vs);
		gl.AttachShader(prog, fs);
		gl.LinkProgram(prog);
		gl.DeleteShader(vs);
		gl.DeleteShader(fs);

		GLint ok = 0;
		gl.GetProgramiv(prog, GlLinkStatus, &ok);
		if (ok == 0)
		{
			GLint logLen = 0;
			gl.GetProgramiv(prog, GlInfoLogLength, &logLen);
			std::string msg(static_cast<std::size_t>(logLen > 0 ? logLen : 1), '\0');
			if (logLen > 0)
			{
				gl.GetProgramInfoLog(prog, logLen, nullptr, msg.data());
			}
			if (errorLog != nullptr)
			{
				*errorLog = msg;
			}
			else
			{
				std::fprintf(stderr, "ImVis::Gpu program link error:\n%s\n", msg.c_str());
			}
			gl.DeleteProgram(prog);
			return false;
		}

		_program = prog;
		return true;
	}

	void GlShaderProgram::Reset() noexcept
	{
		if (_program != 0 && IsGlLoaded())
		{
			Gl().DeleteProgram(_program);
		}
		_program = 0;
		_uniformCache.clear();
	}

	void GlShaderProgram::Use() const noexcept
	{
		if (_program != 0 && IsGlLoaded())
		{
			Gl().UseProgram(_program);
		}
	}

	GLint GlShaderProgram::UniformLocation(const char* name) const noexcept
	{
		if (_program == 0 || name == nullptr || !IsGlLoaded())
		{
			return -1;
		}
		const std::string_view key(name);
		for (const auto& entry : _uniformCache)
		{
			if (entry.first == key)
			{
				return entry.second;
			}
		}
		const GLint loc = Gl().GetUniformLocation(_program, name);
		_uniformCache.emplace_back(std::string(key), loc);
		return loc;
	}

	void GlShaderProgram::SetInt(const char* name, const int value) const noexcept
	{
		const GLint loc = UniformLocation(name);
		if (loc >= 0)
		{
			Gl().Uniform1i(loc, value);
		}
	}

	void GlShaderProgram::SetUInt(const char* name, const std::uint32_t value) const noexcept
	{
		const GLint loc = UniformLocation(name);
		if (loc >= 0)
		{
			Gl().Uniform1ui(loc, value);
		}
	}

	void GlShaderProgram::SetFloat(const char* name, const float value) const noexcept
	{
		const GLint loc = UniformLocation(name);
		if (loc >= 0)
		{
			Gl().Uniform1f(loc, value);
		}
	}

	void GlShaderProgram::SetVec2(const char* name, const Vec2 v) const noexcept
	{
		const GLint loc = UniformLocation(name);
		if (loc >= 0)
		{
			Gl().Uniform2f(loc, v.x, v.y);
		}
	}

	void GlShaderProgram::SetVec3(const char* name, const Vec3 v) const noexcept
	{
		const GLint loc = UniformLocation(name);
		if (loc >= 0)
		{
			Gl().Uniform3f(loc, v.x, v.y, v.z);
		}
	}

	void GlShaderProgram::SetColor(const char* name, const Color4 c) const noexcept
	{
		const GLint loc = UniformLocation(name);
		if (loc >= 0)
		{
			Gl().Uniform4f(loc, c.r, c.g, c.b, c.a);
		}
	}

	void GlShaderProgram::SetMat4(const char* name, const Mat4& m) const noexcept
	{
		const GLint loc = UniformLocation(name);
		if (loc >= 0)
		{
			Gl().UniformMatrix4fv(loc, 1, GlFalse, m.m.data());
		}
	}

	// ---- GlColormapTexture ----

	GlColormapTexture::~GlColormapTexture() noexcept
	{
		Reset();
	}

	GlColormapTexture::GlColormapTexture(GlColormapTexture&& other) noexcept
		: _tex(std::exchange(other._tex, 0U))
		, _loadedMap(other._loadedMap)
		, _hasUploaded(std::exchange(other._hasUploaded, false))
	{
	}

	GlColormapTexture& GlColormapTexture::operator=(GlColormapTexture&& other) noexcept
	{
		if (this != &other)
		{
			Reset();
			_tex = std::exchange(other._tex, 0U);
			_loadedMap = other._loadedMap;
			_hasUploaded = std::exchange(other._hasUploaded, false);
		}
		return *this;
	}

	void GlColormapTexture::Update(const Colormap map) noexcept
	{
		if (!IsGlLoaded())
		{
			return;
		}
		if (_hasUploaded && _loadedMap == map && _tex != 0)
		{
			return;
		}
		if (_tex == 0)
		{
			Gl().GenTextures(1, &_tex);
		}
		const auto lut = BuildColormapLut(map);
		Gl().BindTexture(GlTexture1D, _tex);
		Gl().TexParameteri(GlTexture1D, GlTextureMinFilter, GlLinear);
		Gl().TexParameteri(GlTexture1D, GlTextureMagFilter, GlLinear);
		Gl().TexParameteri(GlTexture1D, GlTextureWrapS, GlClampToEdge);
		Gl().TexImage1D(GlTexture1D, 0, static_cast<GLint>(GlRgba32f), 256, 0, GlRgba, GlFloat, lut.data());
		_loadedMap = map;
		_hasUploaded = true;
	}

	void GlColormapTexture::Bind(const GLuint textureUnit) const noexcept
	{
		if (_tex != 0 && IsGlLoaded())
		{
			Gl().ActiveTexture(GlTexture0 + textureUnit);
			Gl().BindTexture(GlTexture1D, _tex);
		}
	}

	void GlColormapTexture::Reset() noexcept
	{
		if (_tex != 0 && IsGlLoaded())
		{
			Gl().DeleteTextures(1, &_tex);
		}
		_tex = 0;
		_hasUploaded = false;
	}

	// ---- GlFramebufferMsaa ----

	GlFramebufferMsaa::~GlFramebufferMsaa() noexcept
	{
		Reset();
	}

	GlFramebufferMsaa::GlFramebufferMsaa(GlFramebufferMsaa&& other) noexcept
		: _msaaFbo(std::exchange(other._msaaFbo, 0U))
		, _msaaColorTex(std::exchange(other._msaaColorTex, 0U))
		, _msaaDepthRbo(std::exchange(other._msaaDepthRbo, 0U))
		, _resolveFbo(std::exchange(other._resolveFbo, 0U))
		, _resolveColorTex(std::exchange(other._resolveColorTex, 0U))
		, _width(std::exchange(other._width, 0))
		, _height(std::exchange(other._height, 0))
		, _samples(other._samples)
	{
	}

	GlFramebufferMsaa& GlFramebufferMsaa::operator=(GlFramebufferMsaa&& other) noexcept
	{
		if (this != &other)
		{
			Reset();
			_msaaFbo = std::exchange(other._msaaFbo, 0U);
			_msaaColorTex = std::exchange(other._msaaColorTex, 0U);
			_msaaDepthRbo = std::exchange(other._msaaDepthRbo, 0U);
			_resolveFbo = std::exchange(other._resolveFbo, 0U);
			_resolveColorTex = std::exchange(other._resolveColorTex, 0U);
			_width = std::exchange(other._width, 0);
			_height = std::exchange(other._height, 0);
			_samples = other._samples;
		}
		return *this;
	}

	void GlFramebufferMsaa::EnsureSize(const int width, const int height, const int samples) noexcept
	{
		if (!IsGlLoaded() || width <= 0 || height <= 0)
		{
			return;
		}
		if (_width == width && _height == height && _samples == samples && Valid())
		{
			return;
		}

		Reset();
		_width = width;
		_height = height;
		_samples = samples > 1 ? samples : 1;

		const auto& gl = Gl();

		// MSAA render FBO
		gl.GenFramebuffers(1, &_msaaFbo);
		gl.BindFramebuffer(GlFramebuffer, _msaaFbo);

		gl.GenTextures(1, &_msaaColorTex);
		gl.BindTexture(GlTexture2DMultisample, _msaaColorTex);
		gl.TexImage2DMultisample(GlTexture2DMultisample, _samples, GlRgba8, _width, _height, GlTrue);
		gl.FramebufferTexture2D(GlFramebuffer, GlColorAttachment0, GlTexture2DMultisample, _msaaColorTex, 0);

		gl.GenRenderbuffers(1, &_msaaDepthRbo);
		gl.BindRenderbuffer(GlRenderbuffer, _msaaDepthRbo);
		gl.RenderbufferStorageMultisample(GlRenderbuffer, _samples, GlDepth24Stencil8, _width, _height);
		gl.FramebufferRenderbuffer(GlFramebuffer, GlDepthStencilAttachment, GlRenderbuffer, _msaaDepthRbo);

		// Resolve FBO (single-sampled texture for ImGui::Image)
		gl.GenFramebuffers(1, &_resolveFbo);
		gl.BindFramebuffer(GlFramebuffer, _resolveFbo);

		gl.GenTextures(1, &_resolveColorTex);
		gl.BindTexture(GlTexture2D, _resolveColorTex);
		gl.TexImage2D(GlTexture2D, 0, static_cast<GLint>(GlRgba8), _width, _height, 0, GlRgba, GlUnsignedByte, nullptr);
		gl.TexParameteri(GlTexture2D, GlTextureMinFilter, GlLinear);
		gl.TexParameteri(GlTexture2D, GlTextureMagFilter, GlLinear);
		gl.FramebufferTexture2D(GlFramebuffer, GlColorAttachment0, GlTexture2D, _resolveColorTex, 0);

		gl.BindFramebuffer(GlFramebuffer, 0);
	}

	void GlFramebufferMsaa::BindForDrawing() const noexcept
	{
		if (Valid() && IsGlLoaded())
		{
			Gl().BindFramebuffer(GlFramebuffer, _msaaFbo);
			Gl().Viewport(0, 0, _width, _height);
		}
	}

	void GlFramebufferMsaa::ResolveAndUnbind() const noexcept
	{
		if (Valid() && IsGlLoaded())
		{
			const auto& gl = Gl();
			gl.BindFramebuffer(GlReadFramebuffer, _msaaFbo);
			gl.BindFramebuffer(GlDrawFramebuffer, _resolveFbo);
			gl.BlitFramebuffer(0, 0, _width, _height, 0, 0, _width, _height, GlColorBufferBit, GlNearest);
			gl.BindFramebuffer(GlFramebuffer, 0);
		}
	}

	void GlFramebufferMsaa::Reset() noexcept
	{
		if (IsGlLoaded())
		{
			const auto& gl = Gl();
			if (_msaaFbo != 0)
			{
				gl.DeleteFramebuffers(1, &_msaaFbo);
			}
			if (_msaaColorTex != 0)
			{
				gl.DeleteTextures(1, &_msaaColorTex);
			}
			if (_msaaDepthRbo != 0)
			{
				gl.DeleteRenderbuffers(1, &_msaaDepthRbo);
			}
			if (_resolveFbo != 0)
			{
				gl.DeleteFramebuffers(1, &_resolveFbo);
			}
			if (_resolveColorTex != 0)
			{
				gl.DeleteTextures(1, &_resolveColorTex);
			}
		}
		_msaaFbo = 0;
		_msaaColorTex = 0;
		_msaaDepthRbo = 0;
		_resolveFbo = 0;
		_resolveColorTex = 0;
		_width = 0;
		_height = 0;
	}
}	 // namespace ImVis::Gpu
