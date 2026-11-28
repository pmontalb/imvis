#include "ImVis/Gpu/GlLoader.h"
#include "IgnoreWarning.h"

namespace ImVis::Gpu
{
	namespace
	{
		GlFunctions g_gl {};
		bool g_loaded = false;

		template<typename FnPtrT>
		bool LoadOne(GlProcLoader loader, const char* name, FnPtrT& target) noexcept
		{
			const GlProc proc = loader(name);
			if (proc == nullptr)
			{
				target = nullptr;
				return false;
			}
			// OpenGL function pointer lookup requires converting generic GlProc to typed function pointer.
			__START_IGNORING_WARNINGS__
			#if defined(__clang__)
				__IGNORE_WARNING__("-Wcast-function-type-strict")
			#endif
			// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
			target = reinterpret_cast<FnPtrT>(proc);
			__STOP_IGNORING_WARNINGS__
			return true;
		}
	}	 // namespace

	bool LoadGlFunctions(GlProcLoader loader) noexcept
	{
		if (loader == nullptr)
		{
			return false;
		}

		bool ok = true;
		ok = LoadOne(loader, "glViewport", g_gl.Viewport) && ok;
		ok = LoadOne(loader, "glClearColor", g_gl.ClearColor) && ok;
		ok = LoadOne(loader, "glClear", g_gl.Clear) && ok;
		ok = LoadOne(loader, "glEnable", g_gl.Enable) && ok;
		ok = LoadOne(loader, "glDisable", g_gl.Disable) && ok;
		ok = LoadOne(loader, "glCullFace", g_gl.CullFace) && ok;
		ok = LoadOne(loader, "glBlendFunc", g_gl.BlendFunc) && ok;
		ok = LoadOne(loader, "glDepthFunc", g_gl.DepthFunc) && ok;
		ok = LoadOne(loader, "glDepthMask", g_gl.DepthMask) && ok;
		ok = LoadOne(loader, "glPolygonMode", g_gl.PolygonMode) && ok;
		ok = LoadOne(loader, "glPolygonOffset", g_gl.PolygonOffset) && ok;
		ok = LoadOne(loader, "glLineWidth", g_gl.LineWidth) && ok;
		ok = LoadOne(loader, "glDrawArrays", g_gl.DrawArrays) && ok;
		ok = LoadOne(loader, "glDrawArraysInstanced", g_gl.DrawArraysInstanced) && ok;
		ok = LoadOne(loader, "glDrawElements", g_gl.DrawElements) && ok;
		ok = LoadOne(loader, "glMemoryBarrier", g_gl.MemoryBarrier) && ok;
		ok = LoadOne(loader, "glReadPixels", g_gl.ReadPixels) && ok;

		ok = LoadOne(loader, "glGenVertexArrays", g_gl.GenVertexArrays) && ok;
		ok = LoadOne(loader, "glDeleteVertexArrays", g_gl.DeleteVertexArrays) && ok;
		ok = LoadOne(loader, "glBindVertexArray", g_gl.BindVertexArray) && ok;
		ok = LoadOne(loader, "glEnableVertexAttribArray", g_gl.EnableVertexAttribArray) && ok;
		ok = LoadOne(loader, "glVertexAttribPointer", g_gl.VertexAttribPointer) && ok;

		ok = LoadOne(loader, "glGenBuffers", g_gl.GenBuffers) && ok;
		ok = LoadOne(loader, "glDeleteBuffers", g_gl.DeleteBuffers) && ok;
		ok = LoadOne(loader, "glBindBuffer", g_gl.BindBuffer) && ok;
		ok = LoadOne(loader, "glBindBufferBase", g_gl.BindBufferBase) && ok;
		ok = LoadOne(loader, "glBufferData", g_gl.BufferData) && ok;
		ok = LoadOne(loader, "glBufferSubData", g_gl.BufferSubData) && ok;

		ok = LoadOne(loader, "glCreateShader", g_gl.CreateShader) && ok;
		ok = LoadOne(loader, "glDeleteShader", g_gl.DeleteShader) && ok;
		ok = LoadOne(loader, "glShaderSource", g_gl.ShaderSource) && ok;
		ok = LoadOne(loader, "glCompileShader", g_gl.CompileShader) && ok;
		ok = LoadOne(loader, "glGetShaderiv", g_gl.GetShaderiv) && ok;
		ok = LoadOne(loader, "glGetShaderInfoLog", g_gl.GetShaderInfoLog) && ok;

		ok = LoadOne(loader, "glCreateProgram", g_gl.CreateProgram) && ok;
		ok = LoadOne(loader, "glDeleteProgram", g_gl.DeleteProgram) && ok;
		ok = LoadOne(loader, "glAttachShader", g_gl.AttachShader) && ok;
		ok = LoadOne(loader, "glLinkProgram", g_gl.LinkProgram) && ok;
		ok = LoadOne(loader, "glUseProgram", g_gl.UseProgram) && ok;
		ok = LoadOne(loader, "glGetProgramiv", g_gl.GetProgramiv) && ok;
		ok = LoadOne(loader, "glGetProgramInfoLog", g_gl.GetProgramInfoLog) && ok;
		ok = LoadOne(loader, "glGetUniformLocation", g_gl.GetUniformLocation) && ok;
		ok = LoadOne(loader, "glUniform1i", g_gl.Uniform1i) && ok;
		ok = LoadOne(loader, "glUniform1ui", g_gl.Uniform1ui) && ok;
		ok = LoadOne(loader, "glUniform1f", g_gl.Uniform1f) && ok;
		ok = LoadOne(loader, "glUniform2f", g_gl.Uniform2f) && ok;
		ok = LoadOne(loader, "glUniform3f", g_gl.Uniform3f) && ok;
		ok = LoadOne(loader, "glUniform4f", g_gl.Uniform4f) && ok;
		ok = LoadOne(loader, "glUniformMatrix4fv", g_gl.UniformMatrix4fv) && ok;

		ok = LoadOne(loader, "glGenTextures", g_gl.GenTextures) && ok;
		ok = LoadOne(loader, "glDeleteTextures", g_gl.DeleteTextures) && ok;
		ok = LoadOne(loader, "glActiveTexture", g_gl.ActiveTexture) && ok;
		ok = LoadOne(loader, "glBindTexture", g_gl.BindTexture) && ok;
		ok = LoadOne(loader, "glTexParameteri", g_gl.TexParameteri) && ok;
		ok = LoadOne(loader, "glTexImage1D", g_gl.TexImage1D) && ok;
		ok = LoadOne(loader, "glTexImage2D", g_gl.TexImage2D) && ok;
		ok = LoadOne(loader, "glTexImage2DMultisample", g_gl.TexImage2DMultisample) && ok;

		ok = LoadOne(loader, "glGenFramebuffers", g_gl.GenFramebuffers) && ok;
		ok = LoadOne(loader, "glDeleteFramebuffers", g_gl.DeleteFramebuffers) && ok;
		ok = LoadOne(loader, "glBindFramebuffer", g_gl.BindFramebuffer) && ok;
		ok = LoadOne(loader, "glFramebufferTexture2D", g_gl.FramebufferTexture2D) && ok;
		ok = LoadOne(loader, "glFramebufferRenderbuffer", g_gl.FramebufferRenderbuffer) && ok;
		ok = LoadOne(loader, "glCheckFramebufferStatus", g_gl.CheckFramebufferStatus) && ok;
		ok = LoadOne(loader, "glBlitFramebuffer", g_gl.BlitFramebuffer) && ok;

		ok = LoadOne(loader, "glGenRenderbuffers", g_gl.GenRenderbuffers) && ok;
		ok = LoadOne(loader, "glDeleteRenderbuffers", g_gl.DeleteRenderbuffers) && ok;
		ok = LoadOne(loader, "glBindRenderbuffer", g_gl.BindRenderbuffer) && ok;
		ok = LoadOne(loader, "glRenderbufferStorageMultisample", g_gl.RenderbufferStorageMultisample) && ok;

		g_loaded = ok;
		return ok;
	}

	bool IsGlLoaded() noexcept
	{
		return g_loaded;
	}

	const GlFunctions& Gl() noexcept
	{
		return g_gl;
	}
}	 // namespace ImVis::Gpu
