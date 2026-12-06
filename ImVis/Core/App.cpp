#include "ImVis/Core/App.h"
#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/Export.h"
#include "ImVis/Core/ThirdParty.h"
#include "ImVis/Gpu/GlLoader.h"

#include "IgnoreWarning.h"

#if defined(IMVIS_HAS_GLFW) && IMVIS_HAS_GLFW
__START_IGNORING_WARNINGS__
#if defined(__clang__)
	__IGNORE_WARNING__("-Weverything")
#elif defined(_MSC_VER)
	__IGNORE_WARNING__(4100)
	__IGNORE_WARNING__(4244)
	__IGNORE_WARNING__(4464)
#else
	__IGNORE_WARNING__("-Wconversion")
	__IGNORE_WARNING__("-Wold-style-cast")
	__IGNORE_WARNING__("-Wshadow")
	__IGNORE_WARNING__("-Wzero-as-null-pointer-constant")
#endif
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
__STOP_IGNORING_WARNINGS__
#endif

#include <cstdio>

namespace ImVis
{
	App::App(const AppConfig& config)
		: _config(config)
	{
#if defined(IMVIS_HAS_GLFW) && IMVIS_HAS_GLFW
		if (glfwInit() == GLFW_FALSE)
		{
			std::fprintf(stderr, "ImVis::App: Failed to initialize GLFW.\n");
			return;
		}
		_glfwInitialized = true;

		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
		glfwWindowHint(GLFW_SAMPLES, _config.msaaSamples);
		glfwWindowHint(GLFW_VISIBLE, _config.visible ? GLFW_TRUE : GLFW_FALSE);

		_window = glfwCreateWindow(_config.width, _config.height, _config.title.c_str(), nullptr, nullptr);
		if (_window == nullptr)
		{
			glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
			glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
			_window = glfwCreateWindow(_config.width, _config.height, _config.title.c_str(), nullptr, nullptr);
		}
		if (_window == nullptr)
		{
			std::fprintf(stderr, "ImVis::App: Failed to create GLFW OpenGL 4.x window.\n");
			return;
		}

		glfwMakeContextCurrent(_window);
		glfwSwapInterval(_config.vsync ? 1 : 0);

		if (!Gpu::LoadGlFunctions(&glfwGetProcAddress))
		{
			std::fprintf(stderr, "ImVis::App: Warning — some OpenGL 4.x functions failed to load.\n");
		}

		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		if (_config.enableDocking)
		{
			io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		}
		if (_config.enableMultiViewports)
		{
			io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
		}

		ImGui_ImplGlfw_InitForOpenGL(_window, true);
		ImGui_ImplOpenGL3_Init("#version 430 core");
		_imguiInitialized = true;

		ImPlot::CreateContext();
		_implotInitialized = true;

		RegisterImPlotColormaps();
		ApplyTheme(Theme::MatlabDark());
#else
		std::fprintf(stderr, "ImVis::App: Built without GLFW windowing backend (install libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev and reconfigure).\n");
#endif
	}

	App::~App() noexcept
	{
#if defined(IMVIS_HAS_GLFW) && IMVIS_HAS_GLFW
		if (_implotInitialized)
		{
			ImPlot::DestroyContext();
			_implotInitialized = false;
		}
		if (_imguiInitialized)
		{
			ImGui_ImplOpenGL3_Shutdown();
			ImGui_ImplGlfw_Shutdown();
			ImGui::DestroyContext();
			_imguiInitialized = false;
		}
		if (_window != nullptr)
		{
			glfwDestroyWindow(_window);
			_window = nullptr;
		}
		if (_glfwInitialized)
		{
			glfwTerminate();
			_glfwInitialized = false;
		}
#endif
	}

	void App::SetTheme(const Theme& theme) noexcept
	{
		ApplyTheme(theme);
	}

	void App::RequestClose() noexcept
	{
#if defined(IMVIS_HAS_GLFW) && IMVIS_HAS_GLFW
		if (_window != nullptr)
		{
			glfwSetWindowShouldClose(_window, GLFW_TRUE);
		}
#endif
	}

	void App::RequestScreenshot(std::filesystem::path path)
	{
		_pendingScreenshot = std::move(path);
	}

	void App::StartRecording(std::filesystem::path path, const int fps, const std::uint16_t loopCount)
	{
		if (_gifRecorder.IsRecording())
		{
			_gifRecorder.End();
		}
		_recordingPath = std::move(path);
		_recordingFps = fps > 0 ? fps : 30;
		_recordingLoopCount = loopCount;
		_recordingLastCaptureTime = -1.0;
		_recordingActive = !_recordingPath.empty();
	}

	void App::StopRecording() noexcept
	{
		_recordingActive = false;
		_recordingLastCaptureTime = -1.0;
		if (_gifRecorder.IsRecording())
		{
			_gifRecorder.End();
		}
		_recordingPath.clear();
	}

	void App::Run(const std::function<void(const FrameContext&)>& onFrame)
	{
#if defined(IMVIS_HAS_GLFW) && IMVIS_HAS_GLFW
		if (_window == nullptr)
		{
			return;
		}

		double lastTime = glfwGetTime();
		std::uint64_t frameIndex = 0;

		while (glfwWindowShouldClose(_window) == GLFW_FALSE)
		{
			glfwPollEvents();

			const double now = glfwGetTime();
			const double dt = (now - lastTime) > 1e-9 ? (now - lastTime) : 1e-6;
			lastTime = now;

			int fbWidth = 0;
			int fbHeight = 0;
			glfwGetFramebufferSize(_window, &fbWidth, &fbHeight);

			const FrameContext ctx {
				.elapsedSeconds = now,
				.deltaSeconds = dt,
				.deltaMs = dt * 1000.0,
				.fps = 1.0 / dt,
				.frameIndex = frameIndex++,
				.framebufferWidth = fbWidth,
				.framebufferHeight = fbHeight
			};

			ImGui_ImplOpenGL3_NewFrame();
			ImGui_ImplGlfw_NewFrame();
			ImGui::NewFrame();

			if (onFrame)
			{
				onFrame(ctx);
			}

			ImGui::Render();

			const auto& gl = Gpu::Gl();
			if (gl.Viewport != nullptr)
			{
				gl.Viewport(0, 0, fbWidth, fbHeight);
				gl.ClearColor(_config.clearColor.r, _config.clearColor.g, _config.clearColor.b, _config.clearColor.a);
				gl.Clear(Gpu::GlColorBufferBit | Gpu::GlDepthBufferBit);
			}

			ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

			if (!_pendingScreenshot.empty())
			{
				const bool saved = SaveFig(_pendingScreenshot, fbWidth, fbHeight);
				if (!saved)
				{
					std::fprintf(stderr, "ImVis::App: Failed to save screenshot to %s\n", _pendingScreenshot.string().c_str());
				}
				_pendingScreenshot.clear();
			}

			if (_recordingActive)
			{
				if (!_gifRecorder.IsRecording())
				{
					if (!_gifRecorder.Begin(_recordingPath, fbWidth, fbHeight, _recordingFps, _recordingLoopCount))
					{
						std::fprintf(stderr, "ImVis::App: Failed to start GIF recording to %s\n", _recordingPath.string().c_str());
						_recordingActive = false;
						_recordingPath.clear();
					}
				}
				if (_gifRecorder.IsRecording())
				{
					const double framePeriod = 1.0 / static_cast<double>(_recordingFps);
					const bool firstFrame = _recordingLastCaptureTime < 0.0;
					if (firstFrame || (now - _recordingLastCaptureTime) >= framePeriod)
					{
						_recordingLastCaptureTime = now;
						if (!_gifRecorder.CaptureFramebuffer(fbWidth, fbHeight))
						{
							std::fprintf(stderr, "ImVis::App: Failed to capture GIF frame for %s\n", _recordingPath.string().c_str());
							StopRecording();
						}
					}
				}
			}

			if ((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) != 0)
			{
				GLFWwindow* backupContext = glfwGetCurrentContext();
				ImGui::UpdatePlatformWindows();
				ImGui::RenderPlatformWindowsDefault();
				glfwMakeContextCurrent(backupContext);
			}

			glfwSwapBuffers(_window);
		}
		StopRecording();
#else
		if (onFrame)
		{
			// No windowing backend in headless build
		}
#endif
	}
}	 // namespace ImVis
