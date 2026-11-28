#include "ImVis/Plot3D/Volume3D.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ImVis::Detail3D
{
	namespace
	{
		[[nodiscard]] inline Vec3 InterpEdge(const Vec3 p0, const Vec3 p1, const double v0, const double v1, const double iso) noexcept
		{
			const double denom = v1 - v0;
			const float t = (std::abs(denom) > 1e-12) ? static_cast<float>(std::clamp((iso - v0) / denom, 0.0, 1.0)) : 0.5f;
			return p0 + ((p1 - p0) * t);
		}

		void PolygonizeTetrahedron(
			const std::array<Vec3, 4>& p,
			const std::array<double, 4>& v,
			const double iso,
			IsosurfaceMesh& mesh)
		{
			std::array<std::size_t, 4> inside {};
			std::array<std::size_t, 4> outside {};
			std::size_t nIn = 0;
			std::size_t nOut = 0;

			for (std::size_t i = 0; i < 4; ++i)
			{
				if (v[i] >= iso)
				{
					inside[nIn++] = i;
				}
				else
				{
					outside[nOut++] = i;
				}
			}

			if (nIn == 0 || nIn == 4)
			{
				return;
			}

			const auto emitTri = [&](const Vec3 a, const Vec3 b, const Vec3 c)
			{
				const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
				mesh.vertices.push_back(a);
				mesh.vertices.push_back(b);
				mesh.vertices.push_back(c);
				mesh.indices.push_back(base);
				mesh.indices.push_back(base + 1U);
				mesh.indices.push_back(base + 2U);
			};

			if (nIn == 1)
			{
				const std::size_t i0 = inside[0];
				const Vec3 a = InterpEdge(p[i0], p[outside[0]], v[i0], v[outside[0]], iso);
				const Vec3 b = InterpEdge(p[i0], p[outside[1]], v[i0], v[outside[1]], iso);
				const Vec3 c = InterpEdge(p[i0], p[outside[2]], v[i0], v[outside[2]], iso);
				emitTri(a, b, c);
			}
			else if (nIn == 3)
			{
				const std::size_t o0 = outside[0];
				const Vec3 a = InterpEdge(p[o0], p[inside[0]], v[o0], v[inside[0]], iso);
				const Vec3 b = InterpEdge(p[o0], p[inside[1]], v[o0], v[inside[1]], iso);
				const Vec3 c = InterpEdge(p[o0], p[inside[2]], v[o0], v[inside[2]], iso);
				emitTri(a, c, b);
			}
			else
			{
				// nIn == 2, nOut == 2 -> quad split into 2 triangles
				const std::size_t i0 = inside[0];
				const std::size_t i1 = inside[1];
				const std::size_t o0 = outside[0];
				const std::size_t o1 = outside[1];

				const Vec3 e00 = InterpEdge(p[i0], p[o0], v[i0], v[o0], iso);
				const Vec3 e01 = InterpEdge(p[i0], p[o1], v[i0], v[o1], iso);
				const Vec3 e10 = InterpEdge(p[i1], p[o0], v[i1], v[o0], iso);
				const Vec3 e11 = InterpEdge(p[i1], p[o1], v[i1], v[o1], iso);

				emitTri(e00, e01, e11);
				emitTri(e00, e11, e10);
			}
		}
	}	 // namespace

	IsosurfaceMesh ExtractIsosurfaceHost(
		const double* values,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t slices,
		const std::size_t strideRow,
		const std::size_t strideCol,
		const std::size_t strideSlice,
		const double isoValue,
		const RangeD domainX,
		const RangeD domainY,
		const RangeD domainZ)
	{
		IsosurfaceMesh mesh {};
		if (values == nullptr || rows < 2 || cols < 2 || slices < 2)
		{
			return mesh;
		}

		const auto at = [&](const std::size_t r, const std::size_t c, const std::size_t s) noexcept -> double
		{
			return values[(r * strideRow) + (c * strideCol) + (s * strideSlice)];
		};

		// Standard Kuhn triangulation of a unit cube into 6 tetrahedra sharing the main diagonal (0 -> 6)
		static constexpr std::array<std::array<std::size_t, 4>, 6> kTets { {
			{ 0, 5, 1, 6 },
			{ 0, 1, 2, 6 },
			{ 0, 2, 3, 6 },
			{ 0, 3, 7, 6 },
			{ 0, 7, 4, 6 },
			{ 0, 4, 5, 6 }
		} };

		const double dx = domainX.Span() / static_cast<double>(cols - 1);
		const double dy = domainY.Span() / static_cast<double>(rows - 1);
		const double dz = domainZ.Span() / static_cast<double>(slices - 1);

		for (std::size_t s = 0; s + 1 < slices; ++s)
		{
			const float z0 = static_cast<float>(domainZ.min + (static_cast<double>(s) * dz));
			const float z1 = static_cast<float>(domainZ.min + (static_cast<double>(s + 1) * dz));
			for (std::size_t r = 0; r + 1 < rows; ++r)
			{
				const float y0 = static_cast<float>(domainY.min + (static_cast<double>(r) * dy));
				const float y1 = static_cast<float>(domainY.min + (static_cast<double>(r + 1) * dy));
				for (std::size_t c = 0; c + 1 < cols; ++c)
				{
					const float x0 = static_cast<float>(domainX.min + (static_cast<double>(c) * dx));
					const float x1 = static_cast<float>(domainX.min + (static_cast<double>(c + 1) * dx));

					const std::array<Vec3, 8> cp { {
						{ x0, y0, z0 },
						{ x1, y0, z0 },
						{ x1, y1, z0 },
						{ x0, y1, z0 },
						{ x0, y0, z1 },
						{ x1, y0, z1 },
						{ x1, y1, z1 },
						{ x0, y1, z1 }
					} };

					const std::array<double, 8> cv {
						at(r, c, s),
						at(r, c + 1, s),
						at(r + 1, c + 1, s),
						at(r + 1, c, s),
						at(r, c, s + 1),
						at(r, c + 1, s + 1),
						at(r + 1, c + 1, s + 1),
						at(r + 1, c, s + 1)
					};

					// Fast reject: skip cubes entirely above or below isoValue
					double cMin = cv[0];
					double cMax = cv[0];
					for (std::size_t k = 1; k < 8; ++k)
					{
						cMin = std::min(cMin, cv[k]);
						cMax = std::max(cMax, cv[k]);
					}
					if (isoValue < cMin || isoValue > cMax)
					{
						continue;
					}

					for (const auto& tet : kTets)
					{
						const std::array<Vec3, 4> tp { cp[tet[0]], cp[tet[1]], cp[tet[2]], cp[tet[3]] };
						const std::array<double, 4> tv { cv[tet[0]], cv[tet[1]], cv[tet[2]], cv[tet[3]] };
						PolygonizeTetrahedron(tp, tv, isoValue, mesh);
					}
				}
			}
		}

		return mesh;
	}
}	 // namespace ImVis::Detail3D
