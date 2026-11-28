#pragma once

#include <cstdint>
#include <filesystem>
#include <span>

namespace ImVis
{
	// Zero-dependency RGBA8 PNG writer (top-down row order, 4 bytes per pixel)
	[[nodiscard]] bool WritePngRgba(const std::filesystem::path& path, int width, int height, std::span<const std::uint8_t> rgbaPixels);

	// Captures the currently bound OpenGL framebuffer (or sub-rectangle) and saves it as a PNG file
	[[nodiscard]] bool SaveFig(const std::filesystem::path& path, int x, int y, int width, int height);
	[[nodiscard]] bool SaveFig(const std::filesystem::path& path, int width, int height);
}	 // namespace ImVis
