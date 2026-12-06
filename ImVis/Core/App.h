#pragma once

#include "ImVis/Core/Export.h"
#include "ImVis/Core/Theme.h"
#include "ImVis/Core/Types.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

struct GLFWwindow;

namespace ImVis
{
	struct AppConfig
	{
		std::string title = "ImVis";
		int width = 1440;
		int height = 900;
		bool vsync = true;
		bool visible = true;
		bool enableDocking = true;
		bool enableMultiViewports = false;
		int msaaSamples = 4;
		Color4 clearColor = Color4::Hex(0x0D1117U);
	};

	struct FrameContext
	{
		double elapsedSeconds = 0.0;
		double deltaSeconds = 0.0;
		double deltaMs = 0.0;
		double fps = 0.0;
		std::uint64_t frameIndex = 0;
		int framebufferWidth = 0;
		int framebufferHeight = 0;
	};

	class App
	{
	public:
		explicit App(const AppConfig& config = {});
		~App() noexcept;

		App(const App&) = delete;
		App& operator=(const App&) = delete;
		App(App&&) = delete;
		App& operator=(App&&) = delete;

		[[nodiscard]] bool IsValid() const noexcept { return _window != nullptr; }
		void SetTheme(const Theme& theme) noexcept;
		void RequestClose() noexcept;
		void RequestScreenshot(std::filesystem::path path);
		void StartRecording(std::filesystem::path path, int fps = 30, std::uint16_t loopCount = 0);
		void StopRecording() noexcept;
		[[nodiscard]] bool IsRecording() const noexcept { return _recordingActive || _gifRecorder.IsRecording(); }
		[[nodiscard]] std::size_t RecordedFrameCount() const noexcept { return _gifRecorder.FrameCount(); }

		void Run(const std::function<void(const FrameContext&)>& onFrame);

	private:
		GLFWwindow* _window = nullptr;
		AppConfig _config {};
		std::filesystem::path _pendingScreenshot {};
		GifRecorder _gifRecorder {};
		std::filesystem::path _recordingPath {};
		int _recordingFps = 30;
		std::uint16_t _recordingLoopCount = 0;
		double _recordingLastCaptureTime = -1.0;
		bool _recordingActive = false;
#if defined(IMVIS_HAS_GLFW) && IMVIS_HAS_GLFW
		bool _imguiInitialized = false;
		bool _implotInitialized = false;
		bool _glfwInitialized = false;
#endif
	};
}	 // namespace ImVis
