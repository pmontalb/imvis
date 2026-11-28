#pragma once

#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/FormatSpec.h"
#include "ImVis/Core/Types.h"
#include "ImVis/Data/Adapters.h"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace ImVis::Detail2D
{
	struct ContourSegment
	{
		double x0 = 0.0;
		double y0 = 0.0;
		double x1 = 0.0;
		double y1 = 0.0;
	};

	struct ContourLevelData
	{
		double level = 0.0;
		std::vector<ContourSegment> segments {};
	};

	struct ContourOptions
	{
		std::size_t numLevels = 10;
		std::span<const double> explicitLevels {};
		RangeD domainX { 0.0, 1.0 };
		RangeD domainY { 0.0, 1.0 };
		std::optional<Color4> color {};
		Colormap colormap = Colormap::Parula;
		float lineWidth = 1.5f;
		LinePattern pattern = LinePattern::Solid;
		bool dashedNegative = false; // Matplotlib convention: negative levels dashed, positive solid
		bool filled = false;
		bool inlineLabels = false;
	};

	struct QuiverOptions
	{
		RangeD domainX { 0.0, 1.0 };
		RangeD domainY { 0.0, 1.0 };
		std::size_t stride = 1;
		float scale = 1.0f;
		float lineWidth = 1.5f;
		float headSizePx = 7.0f;
		bool colorByMagnitude = true;
		Color4 fixedColor = Color4::Blue();
		Colormap colormap = Colormap::Parula;
	};

	struct StreamplotOptions
	{
		RangeD domainX { 0.0, 1.0 };
		RangeD domainY { 0.0, 1.0 };
		std::size_t seedGridX = 16;
		std::size_t seedGridY = 16;
		std::size_t maxSteps = 200;
		double stepSize = 0.015;
		float lineWidth = 1.6f;
		bool colorBySpeed = true;
		bool drawArrows = true;
		Color4 fixedColor = Color4::Blue();
		Colormap colormap = Colormap::Parula;
	};

	// Pure computational Marching Squares (unit-testable without OpenGL/ImGui)
	[[nodiscard]] std::vector<ContourLevelData> ExtractContoursHost(
		const double* values,
		std::size_t rows,
		std::size_t cols,
		std::size_t rowStride,
		std::size_t colStride,
		const ContourOptions& opts);

	// Screen-space arc-length dashed/dotted/dash-dot polyline inside active ImPlot
	void DrawStyledPolyline(
		std::span<const double> xs,
		std::span<const double> ys,
		const LineSpec& spec,
		Color4 resolvedColor);

	void DrawContoursImPlot(
		const double* values,
		std::size_t rows,
		std::size_t cols,
		std::size_t rowStride,
		std::size_t colStride,
		const ContourOptions& opts);

	void DrawQuiverImPlot(
		const double* uVals,
		const double* vVals,
		std::size_t rows,
		std::size_t cols,
		std::size_t rowStride,
		std::size_t colStride,
		const QuiverOptions& opts);

	struct BoxPlotStats
	{
		double whiskerLow = 0.0;
		double q1 = 0.0;
		double median = 0.0;
		double q3 = 0.0;
		double whiskerHigh = 0.0;
		std::vector<double> outliers {};
	};

	[[nodiscard]] BoxPlotStats ComputeBoxPlotStats(std::span<const double> samples);

	struct HexbinCell
	{
		double centerX = 0.0;
		double centerY = 0.0;
		std::size_t count = 0;
	};

	struct HexbinResult
	{
		std::vector<HexbinCell> cells {};
		double hexRadiusX = 0.1;
		double hexRadiusY = 0.1;
		std::size_t maxCount = 0;
		RangeD domainX { 0.0, 1.0 };
		RangeD domainY { 0.0, 1.0 };
	};

	struct HexbinOptions
	{
		std::size_t gridSize = 18;
		Colormap colormap = Colormap::Parula;
		bool showEdges = true;
		Color4 edgeColor = Color4::Black(0.25f);
	};

	[[nodiscard]] HexbinResult ComputeHexbinHost(std::span<const double> xs, std::span<const double> ys, std::size_t gridSize = 18);
	void DrawHexbinImPlot(std::span<const double> xs, std::span<const double> ys, const HexbinOptions& opts = {});

	void DrawBoxPlotImPlot(double xCenter, std::span<const double> samples, double width, Color4 color, float alpha = 0.35f);
	void DrawViolinPlotImPlot(double xCenter, std::span<const double> samples, double halfWidth, Color4 color, float alpha = 0.35f);
	void DrawPolarGridImPlot(double maxRadius, int radialRings = 4, int angleStepDeg = 30);

	void DrawStreamplotImPlot(
		const double* uVals,
		const double* vVals,
		std::size_t rows,
		std::size_t cols,
		std::size_t rowStride,
		std::size_t colStride,
		const StreamplotOptions& opts);
}	 // namespace ImVis::Detail2D
