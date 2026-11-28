#pragma once

#include "ImVis/Core/Types.h"

#include <array>
#include <cstdint>
#include <span>

namespace ImVis
{
	enum class Colormap : std::uint8_t
	{
		Parula,
		Viridis,
		Plasma,
		Inferno,
		Magma,
		Turbo,
		Jet,
		CoolWarm,
		RdBu,
		Gray,
		Hot,
		Hsv
	};

	enum class ColorCycle : std::uint8_t
	{
		MatlabLines,
		MatplotlibTab10
	};

	// Sample a colormap at normalized coordinate t in [0, 1]
	[[nodiscard]] Color4 SampleColormap(Colormap map, float t) noexcept;

	// Build a 256-entry RGBA LUT for uploading to 1D OpenGL textures or ImPlot colormaps
	[[nodiscard]] std::array<Color4, 256> BuildColormapLut(Colormap map) noexcept;

	// Get built-in MATLAB / Matplotlib qualitative color cycles
	[[nodiscard]] std::span<const Color4> GetColorCycle(ColorCycle cycle) noexcept;
	[[nodiscard]] Color4 GetCycleColor(ColorCycle cycle, std::size_t index) noexcept;

	// Register MATLAB/Matplotlib colormaps into the active ImPlot context
	void RegisterImPlotColormaps() noexcept;
	[[nodiscard]] int ToImPlotColormap(Colormap map) noexcept;
}	 // namespace ImVis
