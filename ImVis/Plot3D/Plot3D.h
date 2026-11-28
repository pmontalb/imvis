#pragma once

#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/FormatSpec.h"
#include "ImVis/Core/Types.h"
#include "ImVis/Cuda/GlCudaBuffer.h"
#include "ImVis/Data/Adapters.h"
#include "ImVis/Plot2D/Custom2D.h"
#include "ImVis/Plot3D/Camera3D.h"
#include "ImVis/Plot3D/Volume3D.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace ImVis
{
	struct Plot3DOptions
	{
		Vec2 size { -1.0f, -1.0f };
		Colormap colormap = Colormap::Parula;
		bool showGrid = true;
		bool showAxisBox = true;
		bool showColorbar = true;
		int msaaSamples = 4;
	};

	struct SurfOptions
	{
		RangeD domainX { -1.0, 1.0 };
		RangeD domainY { -1.0, 1.0 };
		std::optional<RangeD> zRange {};
		bool wireframe = false;
		bool showEdges = false;
		bool floorContours = false;
		int floorContourLevels = 12;
		Color4 edgeColor = Color4::Black(0.25f);
		float alpha = 1.0f;
	};

	struct Quiver3Options
	{
		float lengthScale = 0.2f;
		float lineWidth = 2.0f;
		bool colorByMagnitude = true;
		Color4 fixedColor = Color4::Blue();
	};

	struct Slice3DOptions
	{
		RangeD domainX { -1.0, 1.0 };
		RangeD domainY { -1.0, 1.0 };
		RangeD domainZ { -1.0, 1.0 };
		std::optional<double> sliceX { 0.5 }; // Normalized [0, 1] position along X
		std::optional<double> sliceY { 0.5 }; // Normalized [0, 1] position along Y
		std::optional<double> sliceZ { 0.5 }; // Normalized [0, 1] position along Z
		std::optional<RangeD> valueRange {};
		float alpha = 0.92f;
	};

	struct IsosurfaceOptions
	{
		RangeD domainX { -1.0, 1.0 };
		RangeD domainY { -1.0, 1.0 };
		RangeD domainZ { -1.0, 1.0 };
		bool wireframe = false;
	};

	enum class TransferFunction : std::uint8_t
	{
		Linear,
		Quadratic,
		IsoBand,
		Mip
	};

	struct VolShowOptions
	{
		RangeD domainX { -1.0, 1.0 };
		RangeD domainY { -1.0, 1.0 };
		RangeD domainZ { -1.0, 1.0 };
		std::optional<RangeD> valueRange {};
		TransferFunction transfer = TransferFunction::Linear;
		float opacityScale = 1.8f;
		float minThreshold = 0.08f;
		float isoCenter = 0.55f;
		float isoWidth = 0.12f;
		int numSteps = 128;
	};

	struct Contour3Options
	{
		std::size_t numLevels = 12;
		RangeD domainX { -1.0, 1.0 };
		RangeD domainY { -1.0, 1.0 };
		float lineWidth = 1.8f;
		LinePattern pattern = LinePattern::Solid;
		bool dashedNegative = false; // Matplotlib convention: negative levels dashed, positive solid
	};

	class Axes3D
	{
	public:
		Axes3D() = default;

		Axes3D& Title(std::string_view title) IMVIS_LIFETIMEBOUND;
		Axes3D& Labels(std::string_view xLabel, std::string_view yLabel, std::string_view zLabel) IMVIS_LIFETIMEBOUND;
		Axes3D& XLim(double minVal, double maxVal) noexcept IMVIS_LIFETIMEBOUND;
		Axes3D& YLim(double minVal, double maxVal) noexcept IMVIS_LIFETIMEBOUND;
		Axes3D& ZLim(double minVal, double maxVal) noexcept IMVIS_LIFETIMEBOUND;

		// ---- 3D Surface / Mesh (supports Host std::mdspan, la::Matrix, and Zero-Copy GlCudaMatrix!) ----
		template<Data::Data2D GridT>
		void Surf(const GridT& grid, const SurfOptions& opts = {})
		{
			const auto g = Data::ToGrid2D(grid);
			if (g.Empty())
			{
				return;
			}
			using T = typename decltype(g)::ScalarType;
			if (g.IsGlZeroCopy())
			{
				SubmitSurfGlZeroCopy(g.glBufferId, g.rows, g.cols, g.rowStride, g.colStride, std::is_same_v<T, double>, opts);
			}
#if defined(IMVIS_HAS_CUDA) && IMVIS_HAS_CUDA
			else if (g.IsCudaDevice())
			{
				const std::size_t maxElems = ((g.rows - 1) * g.rowStride) + ((g.cols - 1) * g.colStride) + 1;
				const std::uint32_t glId = CudaDetail::StageDeviceBufferD2D("Surf3D_Tier1", g.data, maxElems * sizeof(T));
				if (glId != 0)
				{
					SubmitSurfGlZeroCopy(glId, g.rows, g.cols, g.rowStride, g.colStride, std::is_same_v<T, double>, opts);
				}
			}
#endif
			else if (g.IsHost())
			{
				std::vector<float> hostFloats(g.rows * g.cols);
				for (std::size_t r = 0; r < g.rows; ++r)
				{
					for (std::size_t c = 0; c < g.cols; ++c)
					{
						hostFloats[(r * g.cols) + c] = static_cast<float>(g.AtHost(r, c));
					}
				}
				SubmitSurfHostFloat(hostFloats, g.rows, g.cols, opts);
			}
		}

		template<Data::Data2D GridT>
		void Mesh(const GridT& grid, SurfOptions opts = {})
		{
			opts.wireframe = true;
			Surf(grid, opts);
		}

		// MATLAB surfc / meshc: 3D surface or mesh with projected GPU contours on the Z_min floor
		template<Data::Data2D GridT>
		void SurfC(const GridT& grid, SurfOptions opts = {})
		{
			opts.floorContours = true;
			Surf(grid, opts);
		}

		template<Data::Data2D GridT>
		void MeshC(const GridT& grid, SurfOptions opts = {})
		{
			opts.wireframe = true;
			opts.floorContours = true;
			Surf(grid, opts);
		}

		// MATLAB trisurf(tri, x, y, z): unstructured 3D triangular mesh surface
		template<Data::Data1D XT, Data::Data1D YT, Data::Data1D ZT>
		void TriSurf(const XT& xData, const YT& yData, const ZT& zData, const std::span<const std::uint32_t> triIndices, const bool wireframe = false)
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const auto zv = Data::ToSeries1D(zData);
			const std::size_t n = std::min({ xv.count, yv.count, zv.count });
			if (n < 3 || triIndices.size() < 3 || !xv.IsHost() || !yv.IsHost() || !zv.IsHost())
			{
				return;
			}
			std::vector<Vec3> verts(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				verts[i] = { static_cast<float>(xv.AtHost(i)), static_cast<float>(yv.AtHost(i)), static_cast<float>(zv.AtHost(i)) };
			}
			SubmitTriSurf(std::move(verts), std::vector<std::uint32_t>(triIndices.begin(), triIndices.end()), wireframe);
		}

		// ---- MATLAB contour3(Z, levels) ----
		template<Data::Data2D GridT>
		void Contour3(const GridT& grid, const Contour3Options& opts = {})
		{
			const auto g = Data::ToGrid2D(grid);
			if (g.Empty() || !g.IsHost())
			{
				return;
			}
			std::vector<double> packed(g.rows * g.cols);
			double minZ = std::numeric_limits<double>::max();
			double maxZ = std::numeric_limits<double>::lowest();
			for (std::size_t r = 0; r < g.rows; ++r)
			{
				for (std::size_t c = 0; c < g.cols; ++c)
				{
					const double v = static_cast<double>(g.AtHost(r, c));
					packed[(r * g.cols) + c] = v;
					minZ = std::min(minZ, v);
					maxZ = std::max(maxZ, v);
				}
			}
			if (!_hasExplicitXLim) { _xLim = opts.domainX; }
			if (!_hasExplicitYLim) { _yLim = opts.domainY; }
			if (!_hasExplicitZLim) { _zLim = { minZ, maxZ }; }

			const auto levels = Detail2D::ExtractContoursHost(
				packed.data(),
				g.rows,
				g.cols,
				g.cols,
				1,
				{ .numLevels = opts.numLevels, .domainX = opts.domainX, .domainY = opts.domainY });

			const double zSpan = (maxZ - minZ) > 1e-12 ? (maxZ - minZ) : 1.0;
			std::vector<Vec3> segVerts;
			std::vector<float> segNormZ;
			std::vector<LinePattern> segPatterns;
			for (const auto& lvl : levels)
			{
				const float zNorm = static_cast<float>(std::clamp((lvl.level - minZ) / zSpan, 0.0, 1.0));
				const float z = static_cast<float>(lvl.level);
				const LinePattern pat = (opts.dashedNegative && lvl.level < 0.0) ? LinePattern::Dashed : opts.pattern;
				for (const auto& seg : lvl.segments)
				{
					segVerts.push_back({ static_cast<float>(seg.x0), static_cast<float>(seg.y0), z });
					segVerts.push_back({ static_cast<float>(seg.x1), static_cast<float>(seg.y1), z });
					segNormZ.push_back(zNorm);
					segNormZ.push_back(zNorm);
					segPatterns.push_back(pat);
				}
			}
			SubmitContour3D(std::move(segVerts), std::move(segNormZ), std::move(segPatterns), opts.lineWidth);
		}

		// ---- MATLAB isosurface(V, iso) for 3D la::Tensor / 3D std::mdspan / Volume3DView ----
		template<Data::Data3D VolT>
		void Isosurface(const VolT& volume, const double isoValue, const IsosurfaceOptions& opts = {})
		{
			const auto vol = Data::ToVolume3D(volume);
			if (vol.Empty() || !vol.IsHost())
			{
				return;
			}
			const std::size_t total = vol.rows * vol.cols * vol.slices;
			std::vector<double> packed(total);
			for (std::size_t s = 0; s < vol.slices; ++s)
			{
				for (std::size_t r = 0; r < vol.rows; ++r)
				{
					for (std::size_t c = 0; c < vol.cols; ++c)
					{
						packed[((s * vol.rows) + r) * vol.cols + c] = static_cast<double>(vol.AtHost(r, c, s));
					}
				}
			}
			auto mesh = Detail3D::ExtractIsosurfaceHost(
				packed.data(),
				vol.rows,
				vol.cols,
				vol.slices,
				vol.cols,
				1,
				vol.rows * vol.cols,
				isoValue,
				opts.domainX,
				opts.domainY,
				opts.domainZ);

			if (!_hasExplicitXLim) { _xLim = opts.domainX; }
			if (!_hasExplicitYLim) { _yLim = opts.domainY; }
			if (!_hasExplicitZLim) { _zLim = opts.domainZ; }
			if (!mesh.indices.empty())
			{
				SubmitTriSurf(std::move(mesh.vertices), std::move(mesh.indices), opts.wireframe);
			}
		}

		// ---- MATLAB slice(V, sx, sy, sz) for 3D Volumes (Host, Zero-Copy GlCudaVolume, and Tier-1 CUDA Tensor) ----
		template<Data::Data3D VolT>
		void Slice3D(const VolT& volume, const Slice3DOptions& opts = {})
		{
			const auto vol = Data::ToVolume3D(volume);
			if (vol.Empty() || vol.rows < 2 || vol.cols < 2 || vol.slices < 2)
			{
				return;
			}
			using T = typename decltype(vol)::ScalarType;
			if (!_hasExplicitXLim) { _xLim = opts.domainX; }
			if (!_hasExplicitYLim) { _yLim = opts.domainY; }
			if (!_hasExplicitZLim) { _zLim = opts.domainZ; }
			if (vol.IsGlZeroCopy())
			{
				const RangeD vRange = opts.valueRange.has_value() ? *opts.valueRange : RangeD { 0.0, 1.0 };
				SubmitSlice3DGpu(vol.glBufferId, vol.rows, vol.cols, vol.slices, vol.strideRow, vol.strideCol, vol.strideSlice, std::is_same_v<T, double>, vRange, opts);
				return;
			}
#if defined(IMVIS_HAS_CUDA) && IMVIS_HAS_CUDA
			if (vol.IsCudaDevice())
			{
				const std::size_t maxElems = ((vol.rows - 1) * vol.strideRow) + ((vol.cols - 1) * vol.strideCol) + ((vol.slices - 1) * vol.strideSlice) + 1;
				const std::uint32_t glId = CudaDetail::StageDeviceBufferD2D("Slice3D_Tier1", vol.data, maxElems * sizeof(T));
				if (glId != 0)
				{
					const RangeD vRange = opts.valueRange.has_value() ? *opts.valueRange : RangeD { 0.0, 1.0 };
					SubmitSlice3DGpu(glId, vol.rows, vol.cols, vol.slices, vol.strideRow, vol.strideCol, vol.strideSlice, std::is_same_v<T, double>, vRange, opts);
				}
				return;
			}
#endif
			if (!vol.IsHost())
			{
				return;
			}
			std::vector<double> packed(vol.rows * vol.cols * vol.slices);
			double minV = std::numeric_limits<double>::max();
			double maxV = std::numeric_limits<double>::lowest();
			for (std::size_t s = 0; s < vol.slices; ++s)
			{
				for (std::size_t r = 0; r < vol.rows; ++r)
				{
					for (std::size_t c = 0; c < vol.cols; ++c)
					{
						const double val = static_cast<double>(vol.AtHost(r, c, s));
						packed[((s * vol.rows) + r) * vol.cols + c] = val;
						minV = std::min(minV, val);
						maxV = std::max(maxV, val);
					}
				}
			}
			const RangeD vRange = opts.valueRange.has_value() ? *opts.valueRange : RangeD { minV, maxV };
			SubmitSlice3D(std::move(packed), vol.rows, vol.cols, vol.slices, vRange, opts);
		}

		// ---- GPU Ray-Marched 3D Volume Rendering (MATLAB volshow) for Host, GlCudaVolume, and CUDA Tensor ----
		template<Data::Data3D VolT>
		void VolShow(const VolT& volume, const VolShowOptions& opts = {})
		{
			const auto vol = Data::ToVolume3D(volume);
			if (vol.Empty() || vol.rows < 2 || vol.cols < 2 || vol.slices < 2)
			{
				return;
			}
			using T = typename decltype(vol)::ScalarType;
			if (!_hasExplicitXLim) { _xLim = opts.domainX; }
			if (!_hasExplicitYLim) { _yLim = opts.domainY; }
			if (!_hasExplicitZLim) { _zLim = opts.domainZ; }
			if (vol.IsGlZeroCopy())
			{
				const RangeD vRange = opts.valueRange.has_value() ? *opts.valueRange : RangeD { 0.0, 1.0 };
				SubmitVolShowGpu(vol.glBufferId, vol.rows, vol.cols, vol.slices, vol.strideRow, vol.strideCol, vol.strideSlice, std::is_same_v<T, double>, vRange, opts);
				return;
			}
#if defined(IMVIS_HAS_CUDA) && IMVIS_HAS_CUDA
			if (vol.IsCudaDevice())
			{
				const std::size_t maxElems = ((vol.rows - 1) * vol.strideRow) + ((vol.cols - 1) * vol.strideCol) + ((vol.slices - 1) * vol.strideSlice) + 1;
				const std::uint32_t glId = CudaDetail::StageDeviceBufferD2D("VolShow_Tier1", vol.data, maxElems * sizeof(T));
				if (glId != 0)
				{
					const RangeD vRange = opts.valueRange.has_value() ? *opts.valueRange : RangeD { 0.0, 1.0 };
					SubmitVolShowGpu(glId, vol.rows, vol.cols, vol.slices, vol.strideRow, vol.strideCol, vol.strideSlice, std::is_same_v<T, double>, vRange, opts);
				}
				return;
			}
#endif
			if (!vol.IsHost())
			{
				return;
			}
			std::vector<float> packed(vol.rows * vol.cols * vol.slices);
			double minV = std::numeric_limits<double>::max();
			double maxV = std::numeric_limits<double>::lowest();
			for (std::size_t s = 0; s < vol.slices; ++s)
			{
				for (std::size_t r = 0; r < vol.rows; ++r)
				{
					for (std::size_t c = 0; c < vol.cols; ++c)
					{
						const double val = static_cast<double>(vol.AtHost(r, c, s));
						packed[((s * vol.rows) + r) * vol.cols + c] = static_cast<float>(val);
						minV = std::min(minV, val);
						maxV = std::max(maxV, val);
					}
				}
			}
			const RangeD vRange = opts.valueRange.has_value() ? *opts.valueRange : RangeD { minV, maxV };
			SubmitVolShowHost(std::move(packed), vol.rows, vol.cols, vol.slices, vRange, opts);
		}

		// ---- 3D Polyline & Scatter ----
		template<Data::Data1D XT, Data::Data1D YT, Data::Data1D ZT>
		void Plot3(const XT& xData, const YT& yData, const ZT& zData, const LineSpec& spec = {})
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const auto zv = Data::ToSeries1D(zData);
			const std::size_t n = std::min({ xv.count, yv.count, zv.count });
			if (n < 2 || !xv.IsHost() || !yv.IsHost() || !zv.IsHost())
			{
				return;
			}
			std::vector<Vec3> pts(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				pts[i] = { static_cast<float>(xv.AtHost(i)), static_cast<float>(yv.AtHost(i)), static_cast<float>(zv.AtHost(i)) };
			}
			SubmitCurve3D(pts, spec);
		}

		template<Data::Data1D XT, Data::Data1D YT, Data::Data1D ZT>
		void Plot3(const XT& xData, const YT& yData, const ZT& zData, const std::string_view fmt, LineSpec spec = {})
		{
			Plot3(xData, yData, zData, ParseFormatSpec(fmt, spec));
		}

		template<Data::Data1D XT, Data::Data1D YT, Data::Data1D ZT>
		void Scatter3(const XT& xData, const YT& yData, const ZT& zData, LineSpec spec = {})
		{
			spec.pattern = LinePattern::None;
			if (spec.marker == MarkerStyle::None)
			{
				spec.marker = MarkerStyle::Circle;
			}
			Plot3(xData, yData, zData, spec);
		}

		// ---- 3D Vector Field (Quiver3) ----
		template<Data::Data1D XT, Data::Data1D YT, Data::Data1D ZT, Data::Data1D UT, Data::Data1D VT, Data::Data1D WT>
		void Quiver3(const XT& x, const YT& y, const ZT& z, const UT& u, const VT& v, const WT& w, const Quiver3Options& opts = {})
		{
			const auto xv = Data::ToSeries1D(x);
			const auto yv = Data::ToSeries1D(y);
			const auto zv = Data::ToSeries1D(z);
			const auto uv = Data::ToSeries1D(u);
			const auto vv = Data::ToSeries1D(v);
			const auto wv = Data::ToSeries1D(w);
			const std::size_t n = std::min({ xv.count, yv.count, zv.count, uv.count, vv.count, wv.count });
			if (n == 0 || !xv.IsHost() || !yv.IsHost() || !zv.IsHost() || !uv.IsHost() || !vv.IsHost() || !wv.IsHost())
			{
				return;
			}
			std::vector<Vec3> origins(n);
			std::vector<Vec3> dirs(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				origins[i] = { static_cast<float>(xv.AtHost(i)), static_cast<float>(yv.AtHost(i)), static_cast<float>(zv.AtHost(i)) };
				dirs[i] = { static_cast<float>(uv.AtHost(i)), static_cast<float>(vv.AtHost(i)), static_cast<float>(wv.AtHost(i)) };
			}
			SubmitQuiver3D(origins, dirs, opts);
		}

	private:
		friend class Plot3DScope;

		struct SurfCmd
		{
			bool isGlZeroCopy = false;
			bool isFp64 = false;
			std::uint32_t glBufferId = 0;
			std::vector<float> hostFloats {};
			std::size_t rows = 0;
			std::size_t cols = 0;
			std::size_t rowStride = 1;
			std::size_t colStride = 1;
			SurfOptions opts {};
		};

		struct CurveCmd
		{
			std::vector<Vec3> points {};
			LineSpec spec {};
			Color4 color {};
		};

		struct QuiverCmd
		{
			std::vector<Vec3> origins {};
			std::vector<Vec3> dirs {};
			Quiver3Options opts {};
		};

		struct TriSurfCmd
		{
			std::vector<Vec3> vertices {};
			std::vector<std::uint32_t> indices {};
			bool wireframe = false;
		};

		struct Contour3Cmd
		{
			std::vector<Vec3> segVerts {};
			std::vector<float> segNormZ {};
			std::vector<LinePattern> segPatterns {};
			float lineWidth = 1.8f;
		};

		struct Slice3DCmd
		{
			std::vector<double> volume {};
			std::size_t rows = 0;
			std::size_t cols = 0;
			std::size_t slices = 0;
			RangeD valueRange { 0.0, 1.0 };
			Slice3DOptions opts {};
		};

		struct Slice3DGpuCmd
		{
			std::uint32_t glBufferId = 0;
			bool isFp64 = false;
			std::size_t rows = 0;
			std::size_t cols = 0;
			std::size_t slices = 0;
			std::size_t strideRow = 1;
			std::size_t strideCol = 1;
			std::size_t strideSlice = 1;
			RangeD valueRange { 0.0, 1.0 };
			Slice3DOptions opts {};
		};

		struct VolShowCmd
		{
			bool isGlZeroCopy = false;
			bool isFp64 = false;
			std::uint32_t glBufferId = 0;
			std::vector<float> hostFloats {};
			std::size_t rows = 0;
			std::size_t cols = 0;
			std::size_t slices = 0;
			std::size_t strideRow = 1;
			std::size_t strideCol = 1;
			std::size_t strideSlice = 1;
			RangeD valueRange { 0.0, 1.0 };
			VolShowOptions opts {};
		};

		std::string _title {};
		std::string _xLabel = "X";
		std::string _yLabel = "Y";
		std::string _zLabel = "Z";
		RangeD _xLim { -1.0, 1.0 };
		RangeD _yLim { -1.0, 1.0 };
		RangeD _zLim { -1.0, 1.0 };
		bool _hasExplicitXLim = false;
		bool _hasExplicitYLim = false;
		bool _hasExplicitZLim = false;
		std::size_t _seriesCounter = 0;

		std::vector<SurfCmd> _surfs {};
		std::vector<CurveCmd> _curves {};
		std::vector<QuiverCmd> _quivers {};
		std::vector<TriSurfCmd> _triSurfs {};
		std::vector<Contour3Cmd> _contours3 {};
		std::vector<Slice3DCmd> _slices3 {};
		std::vector<Slice3DGpuCmd> _slices3Gpu {};
		std::vector<VolShowCmd> _volShows {};

		void SubmitSurfGlZeroCopy(std::uint32_t glBufferId, std::size_t rows, std::size_t cols, std::size_t rowStride, std::size_t colStride, bool isFp64, const SurfOptions& opts);
		void SubmitSurfHostFloat(std::vector<float> hostFloats, std::size_t rows, std::size_t cols, const SurfOptions& opts);
		void SubmitCurve3D(std::vector<Vec3> points, const LineSpec& spec);
		void SubmitQuiver3D(std::vector<Vec3> origins, std::vector<Vec3> dirs, const Quiver3Options& opts);
		void SubmitTriSurf(std::vector<Vec3> vertices, std::vector<std::uint32_t> indices, bool wireframe);
		void SubmitContour3D(std::vector<Vec3> segVerts, std::vector<float> segNormZ, std::vector<LinePattern> segPatterns, float lineWidth);
		void SubmitSlice3D(std::vector<double> volume, std::size_t rows, std::size_t cols, std::size_t slices, RangeD valueRange, const Slice3DOptions& opts);
		void SubmitSlice3DGpu(std::uint32_t glBufferId, std::size_t rows, std::size_t cols, std::size_t slices, std::size_t strideRow, std::size_t strideCol, std::size_t strideSlice, bool isFp64, RangeD valueRange, const Slice3DOptions& opts);
		void SubmitVolShowGpu(std::uint32_t glBufferId, std::size_t rows, std::size_t cols, std::size_t slices, std::size_t strideRow, std::size_t strideCol, std::size_t strideSlice, bool isFp64, RangeD valueRange, const VolShowOptions& opts);
		void SubmitVolShowHost(std::vector<float> hostFloats, std::size_t rows, std::size_t cols, std::size_t slices, RangeD valueRange, const VolShowOptions& opts);
	};

	class [[nodiscard]] Plot3DScope
	{
	public:
		Plot3DScope(std::string_view id, Camera3D& camera IMVIS_LIFETIMEBOUND, const Plot3DOptions& opts = {});
		~Plot3DScope() noexcept;

		Plot3DScope(const Plot3DScope&) = delete;
		Plot3DScope& operator=(const Plot3DScope&) = delete;
		Plot3DScope(Plot3DScope&&) = delete;
		Plot3DScope& operator=(Plot3DScope&&) = delete;

		[[nodiscard]] Axes3D& Axes() noexcept IMVIS_LIFETIMEBOUND { return _axes; }

	private:
		std::string _id {};
		Camera3D& _camera;
		Plot3DOptions _opts {};
		Axes3D _axes {};

		void Render() noexcept;
	};

	template<std::invocable<Axes3D&> FnT>
	void Plot3D(const std::string_view id, Camera3D& camera, const Plot3DOptions& opts, FnT&& body)
	{
		Plot3DScope scope(id, camera, opts);
		std::forward<FnT>(body)(scope.Axes());
	}

	template<std::invocable<Axes3D&> FnT>
	void Plot3D(const std::string_view id, Camera3D& camera, FnT&& body)
	{
		Plot3D(id, camera, Plot3DOptions {}, std::forward<FnT>(body));
	}
}	 // namespace ImVis
