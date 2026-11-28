#pragma once

#include <cstddef>
#include <cstdint>

namespace ImVis::Gpu
{
	using GLenum = std::uint32_t;
	using GLboolean = std::uint8_t;
	using GLbitfield = std::uint32_t;
	using GLint = std::int32_t;
	using GLuint = std::uint32_t;
	using GLsizei = std::int32_t;
	using GLfloat = float;
	using GLdouble = double;
	using GLchar = char;
	using GLsizeiptr = std::ptrdiff_t;
	using GLintptr = std::ptrdiff_t;

	inline constexpr GLboolean GlFalse = 0;
	inline constexpr GLboolean GlTrue = 1;

	inline constexpr GLenum GlPoints = 0x0000;
	inline constexpr GLenum GlLines = 0x0001;
	inline constexpr GLenum GlLineLoop = 0x0002;
	inline constexpr GLenum GlLineStrip = 0x0003;
	inline constexpr GLenum GlTriangles = 0x0004;
	inline constexpr GLenum GlTriangleStrip = 0x0005;

	inline constexpr GLenum GlDepthTest = 0x0B71;
	inline constexpr GLenum GlBlend = 0x0BE2;
	inline constexpr GLenum GlMultisample = 0x809D;
	inline constexpr GLenum GlProgramPointSize = 0x8642;
	inline constexpr GLenum GlLineSmooth = 0x0B20;
	inline constexpr GLenum GlCullFace = 0x0B44;
	inline constexpr GLenum GlPolygonOffsetFill = 0x8037;

	inline constexpr GLenum GlSrcAlpha = 0x0302;
	inline constexpr GLenum GlOneMinusSrcAlpha = 0x0303;
	inline constexpr GLenum GlLess = 0x0201;
	inline constexpr GLenum GlLequal = 0x0203;

	inline constexpr GLenum GlFront = 0x0404;
	inline constexpr GLenum GlBack = 0x0405;
	inline constexpr GLenum GlFrontAndBack = 0x0408;
	inline constexpr GLenum GlLine = 0x1B01;
	inline constexpr GLenum GlFill = 0x1B02;

	inline constexpr GLbitfield GlDepthBufferBit = 0x00000100;
	inline constexpr GLbitfield GlColorBufferBit = 0x00004000;

	inline constexpr GLenum GlUnsignedByte = 0x1401;
	inline constexpr GLenum GlUnsignedInt = 0x1405;
	inline constexpr GLenum GlFloat = 0x1406;
	inline constexpr GLenum GlDouble = 0x140A;

	inline constexpr GLenum GlRed = 0x1903;
	inline constexpr GLenum GlRgba = 0x1908;
	inline constexpr GLenum GlRgba8 = 0x8058;
	inline constexpr GLenum GlR32f = 0x822E;
	inline constexpr GLenum GlRgba32f = 0x8814;
	inline constexpr GLenum GlDepth24Stencil8 = 0x88F0;

	inline constexpr GLenum GlTexture1D = 0x0DE0;
	inline constexpr GLenum GlTexture2D = 0x0DE1;
	inline constexpr GLenum GlTexture2DMultisample = 0x9100;
	inline constexpr GLenum GlTexture0 = 0x84C0;
	inline constexpr GLenum GlTexture1 = 0x84C1;
	inline constexpr GLenum GlTextureMagFilter = 0x2800;
	inline constexpr GLenum GlTextureMinFilter = 0x2801;
	inline constexpr GLenum GlTextureWrapS = 0x2802;
	inline constexpr GLenum GlTextureWrapT = 0x2803;
	inline constexpr GLint GlNearest = 0x2600;
	inline constexpr GLint GlLinear = 0x2601;
	inline constexpr GLint GlClampToEdge = 0x812F;

	inline constexpr GLenum GlArrayBuffer = 0x8892;
	inline constexpr GLenum GlElementArrayBuffer = 0x8893;
	inline constexpr GLenum GlShaderStorageBuffer = 0x90D2;
	inline constexpr GLenum GlStaticDraw = 0x88E4;
	inline constexpr GLenum GlDynamicDraw = 0x88E8;
	inline constexpr GLenum GlStreamDraw = 0x88E0;

	inline constexpr GLenum GlFragmentShader = 0x8B30;
	inline constexpr GLenum GlVertexShader = 0x8B31;
	inline constexpr GLenum GlCompileStatus = 0x8B81;
	inline constexpr GLenum GlLinkStatus = 0x8B82;
	inline constexpr GLenum GlInfoLogLength = 0x8B84;

	inline constexpr GLenum GlFramebuffer = 0x8D40;
	inline constexpr GLenum GlReadFramebuffer = 0x8CA8;
	inline constexpr GLenum GlDrawFramebuffer = 0x8CA9;
	inline constexpr GLenum GlRenderbuffer = 0x8D41;
	inline constexpr GLenum GlColorAttachment0 = 0x8CE0;
	inline constexpr GLenum GlDepthStencilAttachment = 0x821A;
	inline constexpr GLenum GlFramebufferComplete = 0x8CD5;

	inline constexpr GLbitfield GlShaderStorageBarrierBit = 0x00002000;
	inline constexpr GLbitfield GlBufferUpdateBarrierBit = 0x00000200;

	using GlProc = void (*)();
	using GlProcLoader = GlProc (*)(const char*);

	struct GlFunctions
	{
		void (*Viewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
		void (*ClearColor)(GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;
		void (*Clear)(GLbitfield) = nullptr;
		void (*Enable)(GLenum) = nullptr;
		void (*Disable)(GLenum) = nullptr;
		void (*CullFace)(GLenum) = nullptr;
		void (*BlendFunc)(GLenum, GLenum) = nullptr;
		void (*DepthFunc)(GLenum) = nullptr;
		void (*DepthMask)(GLboolean) = nullptr;
		void (*PolygonMode)(GLenum, GLenum) = nullptr;
		void (*PolygonOffset)(GLfloat, GLfloat) = nullptr;
		void (*LineWidth)(GLfloat) = nullptr;
		void (*DrawArrays)(GLenum, GLint, GLsizei) = nullptr;
		void (*DrawArraysInstanced)(GLenum, GLint, GLsizei, GLsizei) = nullptr;
		void (*DrawElements)(GLenum, GLsizei, GLenum, const void*) = nullptr;
		void (*MemoryBarrier)(GLbitfield) = nullptr;
		void (*ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) = nullptr;

		void (*GenVertexArrays)(GLsizei, GLuint*) = nullptr;
		void (*DeleteVertexArrays)(GLsizei, const GLuint*) = nullptr;
		void (*BindVertexArray)(GLuint) = nullptr;
		void (*EnableVertexAttribArray)(GLuint) = nullptr;
		void (*VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;

		void (*GenBuffers)(GLsizei, GLuint*) = nullptr;
		void (*DeleteBuffers)(GLsizei, const GLuint*) = nullptr;
		void (*BindBuffer)(GLenum, GLuint) = nullptr;
		void (*BindBufferBase)(GLenum, GLuint, GLuint) = nullptr;
		void (*BufferData)(GLenum, GLsizeiptr, const void*, GLenum) = nullptr;
		void (*BufferSubData)(GLenum, GLintptr, GLsizeiptr, const void*) = nullptr;

		GLuint (*CreateShader)(GLenum) = nullptr;
		void (*DeleteShader)(GLuint) = nullptr;
		void (*ShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*) = nullptr;
		void (*CompileShader)(GLuint) = nullptr;
		void (*GetShaderiv)(GLuint, GLenum, GLint*) = nullptr;
		void (*GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;

		GLuint (*CreateProgram)() = nullptr;
		void (*DeleteProgram)(GLuint) = nullptr;
		void (*AttachShader)(GLuint, GLuint) = nullptr;
		void (*LinkProgram)(GLuint) = nullptr;
		void (*UseProgram)(GLuint) = nullptr;
		void (*GetProgramiv)(GLuint, GLenum, GLint*) = nullptr;
		void (*GetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
		GLint (*GetUniformLocation)(GLuint, const GLchar*) = nullptr;
		void (*Uniform1i)(GLint, GLint) = nullptr;
		void (*Uniform1ui)(GLint, GLuint) = nullptr;
		void (*Uniform1f)(GLint, GLfloat) = nullptr;
		void (*Uniform2f)(GLint, GLfloat, GLfloat) = nullptr;
		void (*Uniform3f)(GLint, GLfloat, GLfloat, GLfloat) = nullptr;
		void (*Uniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;
		void (*UniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat*) = nullptr;

		void (*GenTextures)(GLsizei, GLuint*) = nullptr;
		void (*DeleteTextures)(GLsizei, const GLuint*) = nullptr;
		void (*ActiveTexture)(GLenum) = nullptr;
		void (*BindTexture)(GLenum, GLuint) = nullptr;
		void (*TexParameteri)(GLenum, GLenum, GLint) = nullptr;
		void (*TexImage1D)(GLenum, GLint, GLint, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
		void (*TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
		void (*TexImage2DMultisample)(GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLboolean) = nullptr;

		void (*GenFramebuffers)(GLsizei, GLuint*) = nullptr;
		void (*DeleteFramebuffers)(GLsizei, const GLuint*) = nullptr;
		void (*BindFramebuffer)(GLenum, GLuint) = nullptr;
		void (*FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = nullptr;
		void (*FramebufferRenderbuffer)(GLenum, GLenum, GLenum, GLuint) = nullptr;
		GLenum (*CheckFramebufferStatus)(GLenum) = nullptr;
		void (*BlitFramebuffer)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum) = nullptr;

		void (*GenRenderbuffers)(GLsizei, GLuint*) = nullptr;
		void (*DeleteRenderbuffers)(GLsizei, const GLuint*) = nullptr;
		void (*BindRenderbuffer)(GLenum, GLuint) = nullptr;
		void (*RenderbufferStorageMultisample)(GLenum, GLsizei, GLenum, GLsizei, GLsizei) = nullptr;
	};

	[[nodiscard]] bool LoadGlFunctions(GlProcLoader loader) noexcept;
	[[nodiscard]] bool IsGlLoaded() noexcept;
	[[nodiscard]] const GlFunctions& Gl() noexcept;
}	 // namespace ImVis::Gpu
