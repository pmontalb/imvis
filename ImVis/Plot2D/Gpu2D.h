#pragma once

#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/Types.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ImVis::Detail2D
{
	enum class ShadingMode : std::uint8_t
	{
		Flat,
		Faceted,
		Interp
	};

	struct PColorOptions
	{
		RangeD domainX { 0.0, 1.0 };
		RangeD domainY { 0.0, 1.0 };
		double scaleMin = 0.0;
		double scaleMax = 0.0; // If scaleMin >= scaleMax, auto-computed from host data
		Colormap colormap = Colormap::Parula;
		ShadingMode shading = ShadingMode::Faceted;
		Color4 edgeColor = Color4::Black(0.55f);
		bool overlayContours = false;
		int contourLevels = 12;
		float contourWidth = 1.0f;
		int textureWidth = 512;
		int textureHeight = 512;
		RenderBackend backend = RenderBackend::Auto;
	};

	struct GpuImagescOptions
	{
		RangeD domainX { 0.0, 1.0 };
		RangeD domainY { 0.0, 1.0 };
		double scaleMin = 0.0;
		double scaleMax = 1.0;
		Colormap colormap = Colormap::Parula;
		bool overlayContours = false;
		int contourLevels = 12;
		float contourWidth = 1.0f;
		int textureWidth = 512;
		int textureHeight = 512;
	};

	struct GpuQuiverOptions
	{
		RangeD domainX { 0.0, 1.0 };
		RangeD domainY { 0.0, 1.0 };
		std::size_t stride = 4;
		float scale = 1.0f;
		float lineWidth = 1.0f;
		float maxMagnitude = 1.0f;
		bool colorByMagnitude = true;
		Color4 fixedColor = Color4::Blue();
		Colormap colormap = Colormap::Parula;
		int textureWidth = 512;
		int textureHeight = 512;
	};

	struct LicOptions
	{
		RangeD domainX { 0.0, 1.0 };
		RangeD domainY { 0.0, 1.0 };
		Colormap colormap = Colormap::Parula;
		float contrast = 2.2f;
		float stepLength = 0.0022f;
		int kernelHalfSteps = 22;
		float maxSpeed = 1.0f;
		int textureWidth = 512;
		int textureHeight = 512;
		RenderBackend backend = RenderBackend::GpuShader;
	};

	// CPU LIC renderer (for comparison with GPU shader or CPU-only fallback)
	void RenderLicCpu(
		std::string_view id,
		const double* uVals,
		const double* vVals,
		std::size_t rows,
		std::size_t cols,
		std::size_t rowStride,
		std::size_t colStride,
		const LicOptions& opts);

	struct GpuLine1DOptions
	{
		RangeD domainX { 0.0, 1.0 };
		RangeD domainY { -1.0, 1.0 };
		Color4 color = Color4::Blue();
		float lineWidth = 2.0f;
		int textureWidth = 768;
		int textureHeight = 512;
	};

	// True zero-copy GPU 1D line plot pulling (x, y) directly from GL/CUDA SSBOs
	void RenderLine1DGpu(
		std::string_view id,
		std::uint32_t glBufferX,
		std::uint32_t glBufferY,
		bool isFp64,
		std::size_t count,
		const GpuLine1DOptions& opts);

	// GPU & CPU PColor for general curvilinear / non-uniform (X, Y, C) grids
	void RenderPColorCurvilinearGpu(
		std::string_view id,
		const double* xCoords,
		const double* yCoords,
		const double* cVals,
		std::size_t rows,
		std::size_t cols,
		const PColorOptions& opts);

	void RenderPColorCurvilinearCpu(
		const double* xCoords,
		const double* yCoords,
		const double* cVals,
		std::size_t rows,
		std::size_t cols,
		const PColorOptions& opts);

	// Renders a 2D scalar field SSBO (zero-copy GL buffer OR host-uploaded SSBO) into an FBO texture
	// and displays it inside the active ImPlot via ImPlot::PlotImage (full zoom/pan/fit support).
	void RenderImagescGpu(
		std::string_view id,
		bool isGlZeroCopy,
		std::uint32_t glBufferId,
		const void* hostData,
		bool isFp64,
		std::size_t rows,
		std::size_t cols,
		std::size_t rowStride,
		std::size_t colStride,
		const GpuImagescOptions& opts);

	// GPU-instanced 2D Quiver arrows rendered directly from U, V SSBOs (zero-copy for GlCudaMatrix).
	void RenderQuiverGpu(
		std::string_view id,
		bool isGlZeroCopy,
		std::uint32_t glBufferU,
		std::uint32_t glBufferV,
		const void* hostU,
		const void* hostV,
		bool isFp64,
		std::size_t rows,
		std::size_t cols,
		std::size_t rowStride,
		std::size_t colStride,
		const GpuQuiverOptions& opts);

	// Real-time GPU Line Integral Convolution (LIC) velocity field renderer from U, V SSBOs.
	void RenderLicGpu(
		std::string_view id,
		bool isGlZeroCopy,
		std::uint32_t glBufferU,
		std::uint32_t glBufferV,
		const void* hostU,
		const void* hostV,
		bool isFp64,
		std::size_t rows,
		std::size_t cols,
		std::size_t rowStride,
		std::size_t colStride,
		const LicOptions& opts);
}	 // namespace ImVis::Detail2D
