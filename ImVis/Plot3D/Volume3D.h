#pragma once

#include "ImVis/Core/Types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ImVis::Detail3D
{
	struct IsosurfaceMesh
	{
		std::vector<Vec3> vertices {};
		std::vector<std::uint32_t> indices {};
	};

	// Watertight 6-tetrahedra-per-cube Marching Tetrahedra 3D iso-surface extraction
	[[nodiscard]] IsosurfaceMesh ExtractIsosurfaceHost(
		const double* values,
		std::size_t rows,
		std::size_t cols,
		std::size_t slices,
		std::size_t strideRow,
		std::size_t strideCol,
		std::size_t strideSlice,
		double isoValue,
		RangeD domainX = { -1.0, 1.0 },
		RangeD domainY = { -1.0, 1.0 },
		RangeD domainZ = { -1.0, 1.0 });
}	 // namespace ImVis::Detail3D
