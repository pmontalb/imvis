#pragma once

#include "ImVis/Core/FormatSpec.h"
#include "ImVis/Core/Types.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ImVis
{
	// Zero-dependency RGBA8 PNG writer (top-down row order, 4 bytes per pixel)
	[[nodiscard]] bool WritePngRgba(const std::filesystem::path& path, int width, int height, std::span<const std::uint8_t> rgbaPixels);

	// Captures the currently bound OpenGL framebuffer (or sub-rectangle) and saves it as a PNG file
	[[nodiscard]] bool SaveFig(const std::filesystem::path& path, int x, int y, int width, int height);
	[[nodiscard]] bool SaveFig(const std::filesystem::path& path, int width, int height);

	// Zero-dependency streaming RGBA8 -> GIF89a animated GIF recorder
	class GifRecorder
	{
	public:
		GifRecorder() = default;
		~GifRecorder() noexcept;

		GifRecorder(const GifRecorder&) = delete;
		GifRecorder& operator=(const GifRecorder&) = delete;
		GifRecorder(GifRecorder&&) noexcept = default;
		GifRecorder& operator=(GifRecorder&&) noexcept = default;

		[[nodiscard]] bool Begin(const std::filesystem::path& path, int width, int height, int fps = 30, std::uint16_t loopCount = 0);
		[[nodiscard]] bool AddFrameRgba(std::span<const std::uint8_t> rgbaPixels, int width, int height, int delayCentiseconds = -1);
		[[nodiscard]] bool CaptureFramebuffer(int x, int y, int width, int height, int delayCentiseconds = -1);
		[[nodiscard]] bool CaptureFramebuffer(int width, int height, int delayCentiseconds = -1);
		bool End() noexcept;

		[[nodiscard]] bool IsRecording() const noexcept { return _recording; }
		[[nodiscard]] std::size_t FrameCount() const noexcept { return _frameCount; }

	private:
		std::ofstream _ofs {};
		std::vector<std::uint8_t> _captureBuf {};
		std::vector<std::uint8_t> _indexBuf {};
		int _width = 0;
		int _height = 0;
		int _defaultDelayCs = 3;
		std::size_t _frameCount = 0;
		bool _recording = false;
	};

	// Zero-dependency Publication-Quality 2D Vector SVG 1.1 Exporter
	class SvgPlot2D
	{
	public:
		explicit SvgPlot2D(int widthPx = 800, int heightPx = 520) noexcept;

		SvgPlot2D& Title(std::string_view title) IMVIS_LIFETIMEBOUND;
		SvgPlot2D& XLabel(std::string_view label) IMVIS_LIFETIMEBOUND;
		SvgPlot2D& YLabel(std::string_view label) IMVIS_LIFETIMEBOUND;
		SvgPlot2D& XLim(double minVal, double maxVal) noexcept IMVIS_LIFETIMEBOUND;
		SvgPlot2D& YLim(double minVal, double maxVal) noexcept IMVIS_LIFETIMEBOUND;
		SvgPlot2D& Background(Color4 bg, Color4 fg) noexcept IMVIS_LIFETIMEBOUND;

		SvgPlot2D& Plot(std::span<const double> xs, std::span<const double> ys, const LineSpec& spec = {}) IMVIS_LIFETIMEBOUND;
		SvgPlot2D& Plot(std::span<const double> xs, std::span<const double> ys, std::string_view fmt, LineSpec spec = {}) IMVIS_LIFETIMEBOUND;
		SvgPlot2D& Scatter(std::span<const double> xs, std::span<const double> ys, LineSpec spec = {}) IMVIS_LIFETIMEBOUND;
		SvgPlot2D& FillBetween(std::span<const double> xs, std::span<const double> y1, std::span<const double> y2, Color4 color, float alpha = 0.30f) IMVIS_LIFETIMEBOUND;

		[[nodiscard]] std::string ToSvgString() const;
		[[nodiscard]] bool Save(const std::filesystem::path& path) const;

	private:
		struct Series
		{
			std::vector<double> xs {};
			std::vector<double> ys {};
			LineSpec spec {};
			Color4 color {};
		};

		struct FillRegion
		{
			std::vector<double> xs {};
			std::vector<double> y1 {};
			std::vector<double> y2 {};
			Color4 color {};
			float alpha = 0.30f;
		};

		int _width = 800;
		int _height = 520;
		std::string _title {};
		std::string _xLabel {};
		std::string _yLabel {};
		std::optional<RangeD> _xLim {};
		std::optional<RangeD> _yLim {};
		Color4 _bg = Color4::White();
		Color4 _fg = Color4::Black();
		std::vector<Series> _series {};
		std::vector<FillRegion> _fills {};
	};
}	 // namespace ImVis
