#pragma once

#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/FormatSpec.h"
#include "ImVis/Core/Theme.h"
#include "ImVis/Core/ThirdParty.h"
#include "ImVis/Core/Types.h"
#include "ImVis/Cuda/GlCudaBuffer.h"
#include "ImVis/Data/Adapters.h"
#include "ImVis/Gui/Scopes.h"
#include "ImVis/Plot2D/Custom2D.h"
#include "ImVis/Plot2D/Gpu2D.h"

#include <algorithm>
#include <concepts>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace ImVis
{
	enum class AxisScale : std::uint8_t
	{
		Linear,
		Log10,
		SymLog,
		Time
	};

	enum class LegendLocation : std::uint8_t
	{
		NorthWest,
		North,
		NorthEast,
		West,
		Center,
		East,
		SouthWest,
		South,
		SouthEast
	};

	struct Plot2DOptions
	{
		Vec2 size { -1.0f, -1.0f };
		bool equalAspect = false;
		bool noLegend = false;
		bool noTitle = false;
		bool noMouseText = false;
		AxisScale xScale = AxisScale::Linear;
		AxisScale yScale = AxisScale::Linear;
		std::optional<Colormap> colormap {};
	};

	struct SubplotOptions
	{
		Vec2 size { -1.0f, -1.0f };
		bool linkAllX = false;
		bool linkAllY = false;
		bool shareItems = false;
		bool noLegend = false;
		std::span<float> rowRatios {};
		std::span<float> colRatios {};
	};

	using ContourOptions = Detail2D::ContourOptions;
	using QuiverOptions = Detail2D::QuiverOptions;
	using StreamplotOptions = Detail2D::StreamplotOptions;
	using GpuImagescOptions = Detail2D::GpuImagescOptions;
	using LicOptions = Detail2D::LicOptions;
	using ShadingMode = Detail2D::ShadingMode;
	using PColorOptions = Detail2D::PColorOptions;
	using HexbinOptions = Detail2D::HexbinOptions;

	class Axes2D
	{
	public:
		Axes2D() noexcept = default;

		Axes2D& XLabel(std::string_view label) IMVIS_LIFETIMEBOUND;
		Axes2D& YLabel(std::string_view label) IMVIS_LIFETIMEBOUND;
		Axes2D& Y2Label(std::string_view label) IMVIS_LIFETIMEBOUND;
		Axes2D& XScale(AxisScale scale) noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& YScale(AxisScale scale) noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& Y2Scale(AxisScale scale) noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& XLim(double minVal, double maxVal, bool always = false) noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& YLim(double minVal, double maxVal, bool always = false) noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& Y2Lim(double minVal, double maxVal, bool always = false) noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& LinkX(RangeD& sharedRange) noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& LinkY(RangeD& sharedRange) noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& LinkY2(RangeD& sharedRange) noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& UseY1() noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& UseY2() noexcept IMVIS_LIFETIMEBOUND;
		Axes2D& XTicks(std::span<const double> positions, std::span<const std::string_view> labels = {}) IMVIS_LIFETIMEBOUND;
		Axes2D& YTicks(std::span<const double> positions, std::span<const std::string_view> labels = {}) IMVIS_LIFETIMEBOUND;
		Axes2D& Legend(LegendLocation loc, bool outside = false, bool horizontal = false) noexcept IMVIS_LIFETIMEBOUND;

		// ---- 1D Line Plot (Solid via ImPlot, Dashed/Dotted/DashDot via Arc-Length, Zero-Copy GPU for GlCudaVector) ----
		template<Data::Data1D XRangeT, Data::Data1D YRangeT>
		void Plot(const XRangeT& xData, const YRangeT& yData, const LineSpec& spec = {}, const RangeD gpuDomainX = { 0.0, 1.0 }, const RangeD gpuDomainY = { -1.0, 1.0 })
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			if (xv.Empty() || yv.Empty())
			{
				return;
			}
			if (xv.IsGlZeroCopy() && yv.IsGlZeroCopy())
			{
				using T = typename decltype(xv)::ScalarType;
				const Color4 col = ResolveColor(spec);
				const std::string_view id = spec.label.empty() ? "GpuLine1D" : spec.label;
				Detail2D::RenderLine1DGpu(
					id,
					xv.glBufferId,
					yv.glBufferId,
					std::is_same_v<T, double>,
					std::min(xv.count, yv.count),
					{ .domainX = gpuDomainX, .domainY = gpuDomainY, .color = col.WithAlpha(col.a * spec.alpha), .lineWidth = spec.lineWidth });
				return;
			}
#if defined(IMVIS_HAS_CUDA) && IMVIS_HAS_CUDA
			if ((xv.IsGlZeroCopy() || xv.IsCudaDevice()) && (yv.IsGlZeroCopy() || yv.IsCudaDevice()))
			{
				using TX = typename decltype(xv)::ScalarType;
				using TY = typename decltype(yv)::ScalarType;
				if constexpr (std::is_same_v<TX, TY> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
				{
					const Color4 col = ResolveColor(spec);
					const std::string_view id = spec.label.empty() ? "GpuLine1D_Tier1" : spec.label;
					const std::uint32_t glX = xv.IsGlZeroCopy()
						? xv.glBufferId
						: CudaDetail::StageDeviceBufferD2D(std::string(id) + "_X", xv.data, xv.count * sizeof(TX));
					const std::uint32_t glY = yv.IsGlZeroCopy()
						? yv.glBufferId
						: CudaDetail::StageDeviceBufferD2D(std::string(id) + "_Y", yv.data, yv.count * sizeof(TY));
					if (glX != 0 && glY != 0)
					{
						Detail2D::RenderLine1DGpu(
							id,
							glX,
							glY,
							std::is_same_v<TX, double>,
							std::min(xv.count, yv.count),
							{ .domainX = gpuDomainX, .domainY = gpuDomainY, .color = col.WithAlpha(col.a * spec.alpha), .lineWidth = spec.lineWidth });
					}
				}
				return;
			}
#endif
			if (!xv.IsHost() || !yv.IsHost())
			{
				return;
			}
			PlotHostSeries(xv, yv, spec);
		}

		template<Data::Data1D XRangeT, Data::Data1D YRangeT>
		void Plot(const XRangeT& xData, const YRangeT& yData, const std::string_view fmt, LineSpec spec = {})
		{
			Plot(xData, yData, ParseFormatSpec(fmt, spec));
		}

		// Single-argument Plot(y) with implicit x = 0, 1, ..., N-1
		template<Data::Data1D YRangeT>
		void Plot(const YRangeT& yData, const LineSpec& spec = {})
		{
			const auto yv = Data::ToSeries1D(yData);
			if (yv.Empty() || !yv.IsHost())
			{
				return;
			}
			std::vector<double> xs(yv.count);
			for (std::size_t i = 0; i < yv.count; ++i)
			{
				xs[i] = static_cast<double>(i);
			}
			Plot(xs, yData, spec);
		}

		template<Data::Data1D YRangeT>
		void Plot(const YRangeT& yData, const std::string_view fmt, LineSpec spec = {})
		{
			Plot(yData, ParseFormatSpec(fmt, spec));
		}

		// ---- Scatter, Stem, Stairs, Bar, FillBetween, ErrorBar, Histogram ----
		template<Data::Data1D XRangeT, Data::Data1D YRangeT>
		void Scatter(const XRangeT& xData, const YRangeT& yData, LineSpec spec = {})
		{
			if (spec.marker == MarkerStyle::None)
			{
				spec.marker = MarkerStyle::Circle;
			}
			spec.pattern = LinePattern::None;
			Plot(xData, yData, spec);
		}

		template<Data::Data1D XRangeT, Data::Data1D YRangeT>
		void Stem(const XRangeT& xData, const YRangeT& yData, const LineSpec& spec = {})
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const std::size_t n = std::min(xv.count, yv.count);
			if (n == 0 || !xv.IsHost() || !yv.IsHost())
			{
				return;
			}
			using TX = typename decltype(xv)::ScalarType;
			using TY = typename decltype(yv)::ScalarType;
			ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec));
			const auto lbl = ResolveLabel(spec.label);
			if constexpr (std::is_same_v<TX, TY> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == yv.strideElements)
				{
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					ImPlot::PlotStems(lbl.CStr(), xv.data, yv.data, static_cast<int>(n), 0.0, imSpec);
					return;
				}
			}
			const auto [xd, yd] = CopyToDoublePair(xv, yv);
			ImPlot::PlotStems(lbl.CStr(), xd.data(), yd.data(), static_cast<int>(xd.size()), 0.0, imSpec);
		}

		template<Data::Data1D XRangeT, Data::Data1D YRangeT>
		void Stairs(const XRangeT& xData, const YRangeT& yData, const LineSpec& spec = {})
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const std::size_t n = std::min(xv.count, yv.count);
			if (n == 0 || !xv.IsHost() || !yv.IsHost())
			{
				return;
			}
			using TX = typename decltype(xv)::ScalarType;
			using TY = typename decltype(yv)::ScalarType;
			ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec));
			const auto lbl = ResolveLabel(spec.label);
			if constexpr (std::is_same_v<TX, TY> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == yv.strideElements)
				{
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					ImPlot::PlotStairs(lbl.CStr(), xv.data, yv.data, static_cast<int>(n), imSpec);
					return;
				}
			}
			const auto [xd, yd] = CopyToDoublePair(xv, yv);
			ImPlot::PlotStairs(lbl.CStr(), xd.data(), yd.data(), static_cast<int>(xd.size()), imSpec);
		}

		template<Data::Data1D XRangeT, Data::Data1D YRangeT>
		void Bar(const XRangeT& xData, const YRangeT& yData, const double barWidth = 0.67, const LineSpec& spec = {})
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const std::size_t n = std::min(xv.count, yv.count);
			if (n == 0 || !xv.IsHost() || !yv.IsHost())
			{
				return;
			}
			using TX = typename decltype(xv)::ScalarType;
			using TY = typename decltype(yv)::ScalarType;
			ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec));
			const auto lbl = ResolveLabel(spec.label);
			if constexpr (std::is_same_v<TX, TY> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == yv.strideElements)
				{
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					ImPlot::PlotBars(lbl.CStr(), xv.data, yv.data, static_cast<int>(n), barWidth, imSpec);
					return;
				}
			}
			const auto [xd, yd] = CopyToDoublePair(xv, yv);
			ImPlot::PlotBars(lbl.CStr(), xd.data(), yd.data(), static_cast<int>(xd.size()), barWidth, imSpec);
		}

		template<Data::Data1D XRangeT, Data::Data1D Y1RangeT, Data::Data1D Y2RangeT>
		void FillBetween(const XRangeT& xData, const Y1RangeT& y1Data, const Y2RangeT& y2Data, const LineSpec& spec = {})
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto y1v = Data::ToSeries1D(y1Data);
			const auto y2v = Data::ToSeries1D(y2Data);
			const std::size_t n = std::min({ xv.count, y1v.count, y2v.count });
			if (n == 0 || !xv.IsHost() || !y1v.IsHost() || !y2v.IsHost())
			{
				return;
			}
			using TX = typename decltype(xv)::ScalarType;
			using T1 = typename decltype(y1v)::ScalarType;
			using T2 = typename decltype(y2v)::ScalarType;
			ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec));
			const auto lbl = ResolveLabel(spec.label);
			if constexpr (std::is_same_v<TX, T1> && std::is_same_v<TX, T2> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == y1v.strideElements && xv.strideElements == y2v.strideElements)
				{
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					ImPlot::PlotShaded(lbl.CStr(), xv.data, y1v.data, y2v.data, static_cast<int>(n), imSpec);
					return;
				}
			}
			std::vector<double> xd(n), y1d(n), y2d(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				xd[i] = static_cast<double>(xv.AtHost(i));
				y1d[i] = static_cast<double>(y1v.AtHost(i));
				y2d[i] = static_cast<double>(y2v.AtHost(i));
			}
			ImPlot::PlotShaded(lbl.CStr(), xd.data(), y1d.data(), y2d.data(), static_cast<int>(n), imSpec);
		}

		template<Data::Data1D XRangeT, Data::Data1D YRangeT, Data::Data1D ErrRangeT>
		void ErrorBar(const XRangeT& xData, const YRangeT& yData, const ErrRangeT& errData, const LineSpec& spec = {})
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const auto ev = Data::ToSeries1D(errData);
			const std::size_t n = std::min({ xv.count, yv.count, ev.count });
			if (n == 0 || !xv.IsHost() || !yv.IsHost() || !ev.IsHost())
			{
				return;
			}
			using TX = typename decltype(xv)::ScalarType;
			using TY = typename decltype(yv)::ScalarType;
			using TE = typename decltype(ev)::ScalarType;
			ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec));
			const auto lbl = ResolveLabel(spec.label);
			if constexpr (std::is_same_v<TX, TY> && std::is_same_v<TX, TE> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == yv.strideElements && xv.strideElements == ev.strideElements)
				{
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					ImPlot::PlotErrorBars(lbl.CStr(), xv.data, yv.data, ev.data, static_cast<int>(n), imSpec);
					return;
				}
			}
			std::vector<double> xd(n), yd(n), ed(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				xd[i] = static_cast<double>(xv.AtHost(i));
				yd[i] = static_cast<double>(yv.AtHost(i));
				ed[i] = static_cast<double>(ev.AtHost(i));
			}
			ImPlot::PlotErrorBars(lbl.CStr(), xd.data(), yd.data(), ed.data(), static_cast<int>(n), imSpec);
		}

		template<Data::Data1D RangeT>
		void Histogram(const RangeT& values, const int bins = ImPlotBin_Sturges, const LineSpec& spec = {})
		{
			const auto v = Data::ToSeries1D(values);
			if (v.Empty() || !v.IsHost())
			{
				return;
			}
			using T = typename decltype(v)::ScalarType;
			ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec));
			const auto lbl = ResolveLabel(spec.label);
			if constexpr (std::is_same_v<T, float> || std::is_same_v<T, double>)
			{
				imSpec.Stride = static_cast<int>(v.strideElements * sizeof(T));
				ImPlot::PlotHistogram(lbl.CStr(), v.data, static_cast<int>(v.count), bins, 1.0, ImPlotRange(), imSpec);
				return;
			}
			std::vector<double> vd(v.count);
			for (std::size_t i = 0; i < v.count; ++i)
			{
				vd[i] = static_cast<double>(v.AtHost(i));
			}
			ImPlot::PlotHistogram(lbl.CStr(), vd.data(), static_cast<int>(vd.size()), bins, 1.0, ImPlotRange(), imSpec);
		}

		// ---- Horizontal Bars (BarH), 2D Histogram, Digital Signal, Pie, BoxPlot, ViolinPlot ----
		template<Data::Data1D XRangeT, Data::Data1D YRangeT>
		void BarH(const XRangeT& values, const YRangeT& yCoords, const double barHeight = 0.67, const LineSpec& spec = {})
		{
			const auto xv = Data::ToSeries1D(values);
			const auto yv = Data::ToSeries1D(yCoords);
			const std::size_t n = std::min(xv.count, yv.count);
			if (n == 0 || !xv.IsHost() || !yv.IsHost())
			{
				return;
			}
			using TX = typename decltype(xv)::ScalarType;
			using TY = typename decltype(yv)::ScalarType;
			ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec), ImPlotBarsFlags_Horizontal);
			const auto lbl = ResolveLabel(spec.label);
			if constexpr (std::is_same_v<TX, TY> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == yv.strideElements)
				{
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					ImPlot::PlotBars(lbl.CStr(), xv.data, yv.data, static_cast<int>(n), barHeight, imSpec);
					return;
				}
			}
			const auto [xd, yd] = CopyToDoublePair(xv, yv);
			ImPlot::PlotBars(lbl.CStr(), xd.data(), yd.data(), static_cast<int>(xd.size()), barHeight, imSpec);
		}

		template<Data::Data1D XRangeT, Data::Data1D YRangeT>
		void Histogram2D(const XRangeT& xData, const YRangeT& yData, const int xBins = 24, const int yBins = 24, const std::string_view label = "Hist2D")
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const std::size_t n = std::min(xv.count, yv.count);
			if (n == 0 || !xv.IsHost() || !yv.IsHost())
			{
				return;
			}
			double minX = static_cast<double>(xv.AtHost(0));
			double maxX = minX;
			double minY = static_cast<double>(yv.AtHost(0));
			double maxY = minY;
			for (std::size_t i = 1; i < n; ++i)
			{
				const double x = static_cast<double>(xv.AtHost(i));
				const double y = static_cast<double>(yv.AtHost(i));
				minX = std::min(minX, x);
				maxX = std::max(maxX, x);
				minY = std::min(minY, y);
				maxY = std::max(maxY, y);
			}
			const ImPlotRect range(minX, maxX, minY, maxY);
			using TX = typename decltype(xv)::ScalarType;
			using TY = typename decltype(yv)::ScalarType;
			if constexpr (std::is_same_v<TX, TY> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == yv.strideElements)
				{
					ImPlotSpec imSpec {};
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					ImPlot::PlotHistogram2D(detail::NullTermView(label).CStr(), xv.data, yv.data, static_cast<int>(n), xBins, yBins, range, imSpec);
					return;
				}
			}
			const auto [xd, yd] = CopyToDoublePair(xv, yv);
			ImPlot::PlotHistogram2D(detail::NullTermView(label).CStr(), xd.data(), yd.data(), static_cast<int>(xd.size()), xBins, yBins, range);
		}

		template<Data::Data1D XRangeT, Data::Data1D YRangeT>
		void Digital(const XRangeT& xData, const YRangeT& yData, const LineSpec& spec = {})
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const std::size_t n = std::min(xv.count, yv.count);
			if (n == 0 || !xv.IsHost() || !yv.IsHost())
			{
				return;
			}
			using TX = typename decltype(xv)::ScalarType;
			using TY = typename decltype(yv)::ScalarType;
			ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec), ImPlotStairsFlags_Shaded);
			imSpec.FillAlpha = 0.28f;
			const auto lbl = ResolveLabel(spec.label);
			if constexpr (std::is_same_v<TX, TY> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == yv.strideElements)
				{
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					ImPlot::PlotStairs(lbl.CStr(), xv.data, yv.data, static_cast<int>(n), imSpec);
					return;
				}
			}
			const auto [xd, yd] = CopyToDoublePair(xv, yv);
			ImPlot::PlotStairs(lbl.CStr(), xd.data(), yd.data(), static_cast<int>(xd.size()), imSpec);
		}

		template<Data::Data1D RangeT>
		void BoxPlot(const double xCenter, const RangeT& samples, const double width = 0.5, const LineSpec& spec = {})
		{
			const auto v = Data::ToSeries1D(samples);
			if (v.Empty() || !v.IsHost())
			{
				return;
			}
			using T = typename decltype(v)::ScalarType;
			const Color4 col = ResolveColor(spec);
			const float fillAlpha = spec.alpha > 0.99f ? 0.32f : spec.alpha;
			if constexpr (std::is_same_v<T, double>)
			{
				if (v.strideElements == 1U)
				{
					Detail2D::DrawBoxPlotImPlot(xCenter, std::span<const double>(v.data, v.count), width, col, fillAlpha);
					return;
				}
			}
			std::vector<double> vd(v.count);
			for (std::size_t i = 0; i < v.count; ++i)
			{
				vd[i] = static_cast<double>(v.AtHost(i));
			}
			Detail2D::DrawBoxPlotImPlot(xCenter, vd, width, col, fillAlpha);
		}

		template<Data::Data1D RangeT>
		void ViolinPlot(const double xCenter, const RangeT& samples, const double halfWidth = 0.35, const LineSpec& spec = {})
		{
			const auto v = Data::ToSeries1D(samples);
			if (v.Empty() || !v.IsHost())
			{
				return;
			}
			using T = typename decltype(v)::ScalarType;
			const Color4 col = ResolveColor(spec);
			const float fillAlpha = spec.alpha > 0.99f ? 0.35f : spec.alpha;
			if constexpr (std::is_same_v<T, double>)
			{
				if (v.strideElements == 1U)
				{
					Detail2D::DrawViolinPlotImPlot(xCenter, std::span<const double>(v.data, v.count), halfWidth, col, fillAlpha);
					return;
				}
			}
			std::vector<double> vd(v.count);
			for (std::size_t i = 0; i < v.count; ++i)
			{
				vd[i] = static_cast<double>(v.AtHost(i));
			}
			Detail2D::DrawViolinPlotImPlot(xCenter, vd, halfWidth, col, fillAlpha);
		}

		void Pie(std::span<const std::string_view> labels, std::span<const double> values, double centerX = 0.5, double centerY = 0.5, double radius = 0.4);
		void PolarGrid(double maxRadius, int radialRings = 4, int angleStepDeg = 30);

		// ---- Sparse Matrix Sparsity Pattern (MATLAB spy(A)) ----
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
		template<typename SparseMatT>
			requires (la::IsCsrMatrix<SparseMatT> && la::IsHostObject<SparseMatT>)
		void Spy(const SparseMatT& mat, const LineSpec& spec = {})
		{
			const std::size_t rows = mat.Rows();
			const std::size_t nnz = mat.NonZeroes();
			if (rows == 0 || nnz == 0)
			{
				return;
			}
			std::vector<double> xs;
			std::vector<double> ys;
			xs.reserve(nnz);
			ys.reserve(nnz);
			const auto* rowPtr = mat.OuterPointersData();
			const auto* colIdx = mat.InnerIndicesData();
			for (std::size_t r = 0; r < rows; ++r)
			{
				for (int k = rowPtr[r]; k < rowPtr[r + 1]; ++k)
				{
					xs.push_back(static_cast<double>(colIdx[k]));
					ys.push_back(static_cast<double>(rows - 1 - r));
				}
			}
			LineSpec s = spec;
			if (s.marker == MarkerStyle::None) { s.marker = MarkerStyle::Square; }
			if (s.label.empty()) { s.label = "nnz"; }
			Scatter(xs, ys, s);
		}
#endif

		template<Data::Data1D XRangeT, Data::Data1D YRangeT, Data::Data1D ErrLowT, Data::Data1D ErrHighT>
		void ErrorBar(const XRangeT& xData, const YRangeT& yData, const ErrLowT& errLow, const ErrHighT& errHigh, const LineSpec& spec = {})
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const auto lv = Data::ToSeries1D(errLow);
			const auto hv = Data::ToSeries1D(errHigh);
			const std::size_t n = std::min({ xv.count, yv.count, lv.count, hv.count });
			if (n == 0 || !xv.IsHost() || !yv.IsHost() || !lv.IsHost() || !hv.IsHost())
			{
				return;
			}
			using TX = typename decltype(xv)::ScalarType;
			using TY = typename decltype(yv)::ScalarType;
			using TL = typename decltype(lv)::ScalarType;
			using TH = typename decltype(hv)::ScalarType;
			ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec));
			const auto lbl = ResolveLabel(spec.label);
			if constexpr (std::is_same_v<TX, TY> && std::is_same_v<TX, TL> && std::is_same_v<TX, TH> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == yv.strideElements && xv.strideElements == lv.strideElements && xv.strideElements == hv.strideElements)
				{
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					ImPlot::PlotErrorBars(lbl.CStr(), xv.data, yv.data, lv.data, hv.data, static_cast<int>(n), imSpec);
					return;
				}
			}
			std::vector<double> xd(n), yd(n), ld(n), hd(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				xd[i] = static_cast<double>(xv.AtHost(i));
				yd[i] = static_cast<double>(yv.AtHost(i));
				ld[i] = static_cast<double>(lv.AtHost(i));
				hd[i] = static_cast<double>(hv.AtHost(i));
			}
			ImPlot::PlotErrorBars(lbl.CStr(), xd.data(), yd.data(), ld.data(), hd.data(), static_cast<int>(n), imSpec);
		}

		template<Data::Data1D XRangeT, Data::Data1D YRangeT, Data::Data1D ErrRangeT>
		void ErrorBarH(const XRangeT& xData, const YRangeT& yData, const ErrRangeT& xErr, const LineSpec& spec = {})
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const auto ev = Data::ToSeries1D(xErr);
			const std::size_t n = std::min({ xv.count, yv.count, ev.count });
			if (n == 0 || !xv.IsHost() || !yv.IsHost() || !ev.IsHost())
			{
				return;
			}
			using TX = typename decltype(xv)::ScalarType;
			using TY = typename decltype(yv)::ScalarType;
			using TE = typename decltype(ev)::ScalarType;
			ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec), ImPlotErrorBarsFlags_Horizontal);
			const auto lbl = ResolveLabel(spec.label);
			if constexpr (std::is_same_v<TX, TY> && std::is_same_v<TX, TE> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == yv.strideElements && xv.strideElements == ev.strideElements)
				{
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					ImPlot::PlotErrorBars(lbl.CStr(), xv.data, yv.data, ev.data, static_cast<int>(n), imSpec);
					return;
				}
			}
			std::vector<double> xd(n), yd(n), ed(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				xd[i] = static_cast<double>(xv.AtHost(i));
				yd[i] = static_cast<double>(yv.AtHost(i));
				ed[i] = static_cast<double>(ev.AtHost(i));
			}
			ImPlot::PlotErrorBars(lbl.CStr(), xd.data(), yd.data(), ed.data(), static_cast<int>(n), imSpec);
		}

		// ---- Grouped / Stacked Bar Charts (MATLAB bar(Y, 'grouped'/'stacked')) ----
		void BarGroups(std::span<const std::string_view> seriesLabels, std::span<const double> rowMajorValues, int itemCount, int groupCount, double groupWidth = 0.67, double shift = 0.0, bool stacked = false, bool horizontal = false);

		// ---- Hexbin (Hexagonal 2D Binning) ----
		template<Data::Data1D XRangeT, Data::Data1D YRangeT>
		void Hexbin(const XRangeT& xData, const YRangeT& yData, const HexbinOptions& opts = {})
		{
			const auto xv = Data::ToSeries1D(xData);
			const auto yv = Data::ToSeries1D(yData);
			const std::size_t n = std::min(xv.count, yv.count);
			if (n == 0 || !xv.IsHost() || !yv.IsHost())
			{
				return;
			}
			using TX = typename decltype(xv)::ScalarType;
			using TY = typename decltype(yv)::ScalarType;
			if constexpr (std::is_same_v<TX, double> && std::is_same_v<TY, double>)
			{
				if (xv.strideElements == 1U && yv.strideElements == 1U)
				{
					Detail2D::DrawHexbinImPlot(std::span<const double>(xv.data, n), std::span<const double>(yv.data, n), opts);
					return;
				}
			}
			const auto [xd, yd] = CopyToDoublePair(xv, yv);
			Detail2D::DrawHexbinImPlot(xd, yd, opts);
		}

		// ---- Interactive ImPlot Drag Tools & Axis Tags ----
		bool DragPoint(int id, double& x, double& y, Color4 color = Color4::Yellow(), float size = 5.0f);
		bool DragLineX(int id, double& x, Color4 color = Color4::Yellow(), float thickness = 1.5f);
		bool DragLineY(int id, double& y, Color4 color = Color4::Yellow(), float thickness = 1.5f);
		bool DragRect(int id, double& xMin, double& yMin, double& xMax, double& yMax, Color4 color = Color4::Cyan());
		void TagX(double x, Color4 color, std::string_view label = {});
		void TagY(double y, Color4 color, std::string_view label = {});

		// ---- Infinite Reference Lines (Matplotlib axhline / axvline) ----
		void AxHLine(double y, const LineSpec& spec = {});
		void AxVLine(double x, const LineSpec& spec = {});

		// ---- 2D Scalar Fields: GPU-Accelerated or CPU Imagesc / Heatmap ----
		template<Data::Data2D GridT>
		void Imagesc(
			const GridT& grid,
			const std::string_view label = "Imagesc",
			const RangeD domainX = { 0.0, 1.0 },
			const RangeD domainY = { 0.0, 1.0 },
			const double scaleMin = 0.0,
			const double scaleMax = 1.0,
			const Colormap cmap = Colormap::Parula,
			const bool overlayContours = false,
			const RenderBackend backend = RenderBackend::Auto,
			const float contourWidth = 1.0f)
		{
			const auto g = Data::ToGrid2D(grid);
			if (g.Empty())
			{
				return;
			}
			using T = typename decltype(g)::ScalarType;
			if (backend == RenderBackend::Cpu && g.IsHost())
			{
				const auto packed = PackRowMajorDouble(g);
				ImPlot::PlotHeatmap(
					detail::NullTermView(label).CStr(),
					packed.data(),
					static_cast<int>(g.rows),
					static_cast<int>(g.cols),
					scaleMin,
					scaleMax,
					nullptr,
					ImPlotPoint(domainX.min, domainY.min),
					ImPlotPoint(domainX.max, domainY.max));
				return;
			}
			const GpuImagescOptions gOpts {
				.domainX = domainX,
				.domainY = domainY,
				.scaleMin = scaleMin,
				.scaleMax = scaleMax,
				.colormap = cmap,
				.overlayContours = overlayContours,
				.contourWidth = contourWidth
			};
			if (g.IsGlZeroCopy())
			{
				Detail2D::RenderImagescGpu(label, true, g.glBufferId, nullptr, std::is_same_v<T, double>, g.rows, g.cols, g.rowStride, g.colStride, gOpts);
			}
#if defined(IMVIS_HAS_CUDA) && IMVIS_HAS_CUDA
			else if (g.IsCudaDevice())
			{
				const std::size_t maxElems = ((g.rows - 1) * g.rowStride) + ((g.cols - 1) * g.colStride) + 1;
				const std::uint32_t glId = CudaDetail::StageDeviceBufferD2D(label, g.data, maxElems * sizeof(T));
				if (glId != 0)
				{
					Detail2D::RenderImagescGpu(label, true, glId, nullptr, std::is_same_v<T, double>, g.rows, g.cols, g.rowStride, g.colStride, gOpts);
				}
			}
#endif
			else if (g.IsHost())
			{
				if constexpr (std::is_same_v<T, float> || std::is_same_v<T, double>)
				{
					Detail2D::RenderImagescGpu(label, false, 0, g.data, std::is_same_v<T, double>, g.rows, g.cols, g.rowStride, g.colStride, gOpts);
				}
				else
				{
					const auto packed = PackRowMajorDouble(g);
					Detail2D::RenderImagescGpu(label, false, 0, packed.data(), true, g.rows, g.cols, g.cols, 1, gOpts);
				}
			}
		}

		// ---- MATLAB pcolor(C), pcolor(xVec, yVec, C), and curvilinear pcolor(XMat, YMat, C) ----
		template<Data::Data2D GridCT>
		void PColor(const GridCT& cField, const PColorOptions& opts = {}, const std::string_view id = "PColor")
		{
			const auto cg = Data::ToGrid2D(cField);
			if (cg.Empty())
			{
				return;
			}
			if (cg.IsGlZeroCopy() || cg.IsCudaDevice())
			{
				Imagesc(cField, id, opts.domainX, opts.domainY, opts.scaleMin, opts.scaleMax, opts.colormap, opts.overlayContours, RenderBackend::GpuShader);
				return;
			}
			if (!cg.IsHost())
			{
				return;
			}
			const std::size_t rows = cg.rows;
			const std::size_t cols = cg.cols;
			std::vector<double> xs(rows * cols);
			std::vector<double> ys(rows * cols);
			const auto cs = PackRowMajorDouble(cg);
			for (std::size_t r = 0; r < rows; ++r)
			{
				const double y = opts.domainY.min + (opts.domainY.Span() * static_cast<double>(r) / static_cast<double>(rows - 1));
				for (std::size_t c = 0; c < cols; ++c)
				{
					const double x = opts.domainX.min + (opts.domainX.Span() * static_cast<double>(c) / static_cast<double>(cols - 1));
					xs[(r * cols) + c] = x;
					ys[(r * cols) + c] = y;
				}
			}
			if (opts.backend == RenderBackend::Cpu)
			{
				Detail2D::RenderPColorCurvilinearCpu(xs.data(), ys.data(), cs.data(), rows, cols, opts);
			}
			else
			{
				Detail2D::RenderPColorCurvilinearGpu(id, xs.data(), ys.data(), cs.data(), rows, cols, opts);
			}
		}

		template<Data::Data1D XVecT, Data::Data1D YVecT, Data::Data2D GridCT>
		void PColor(const XVecT& xVec, const YVecT& yVec, const GridCT& cField, const PColorOptions& opts = {}, const std::string_view id = "PColorRect")
		{
			const auto xv = Data::ToSeries1D(xVec);
			const auto yv = Data::ToSeries1D(yVec);
			const auto cg = Data::ToGrid2D(cField);
			if (xv.Empty() || yv.Empty() || cg.Empty() || !xv.IsHost() || !yv.IsHost() || !cg.IsHost())
			{
				return;
			}
			if (yv.count != cg.rows || xv.count != cg.cols)
			{
				return;
			}
			const std::size_t rows = cg.rows;
			const std::size_t cols = cg.cols;
			std::vector<double> xs(rows * cols);
			std::vector<double> ys(rows * cols);
			const auto cs = PackRowMajorDouble(cg);
			for (std::size_t r = 0; r < rows; ++r)
			{
				const double y = static_cast<double>(yv.AtHost(r));
				for (std::size_t c = 0; c < cols; ++c)
				{
					xs[(r * cols) + c] = static_cast<double>(xv.AtHost(c));
					ys[(r * cols) + c] = y;
				}
			}
			if (opts.backend == RenderBackend::Cpu)
			{
				Detail2D::RenderPColorCurvilinearCpu(xs.data(), ys.data(), cs.data(), rows, cols, opts);
			}
			else
			{
				Detail2D::RenderPColorCurvilinearGpu(id, xs.data(), ys.data(), cs.data(), rows, cols, opts);
			}
		}

		template<Data::Data2D GridXT, Data::Data2D GridYT, Data::Data2D GridCT>
		void PColor(const GridXT& xMat, const GridYT& yMat, const GridCT& cField, const PColorOptions& opts = {}, const std::string_view id = "PColorCurv")
		{
			const auto xg = Data::ToGrid2D(xMat);
			const auto yg = Data::ToGrid2D(yMat);
			const auto cg = Data::ToGrid2D(cField);
			if (xg.Empty() || yg.Empty() || cg.Empty() || !xg.IsHost() || !yg.IsHost() || !cg.IsHost())
			{
				return;
			}
			if (xg.rows != cg.rows || xg.cols != cg.cols || yg.rows != cg.rows || yg.cols != cg.cols)
			{
				return;
			}
			const auto xs = PackRowMajorDouble(xg);
			const auto ys = PackRowMajorDouble(yg);
			const auto cs = PackRowMajorDouble(cg);
			if (opts.backend == RenderBackend::Cpu)
			{
				Detail2D::RenderPColorCurvilinearCpu(xs.data(), ys.data(), cs.data(), cg.rows, cg.cols, opts);
			}
			else
			{
				Detail2D::RenderPColorCurvilinearGpu(id, xs.data(), ys.data(), cs.data(), cg.rows, cg.cols, opts);
			}
		}

		// ---- Real-Time GPU or CPU Line Integral Convolution (LIC) Velocity Field ----
		template<Data::Data2D GridUT, Data::Data2D GridVT>
		void LicField(const GridUT& uField, const GridVT& vField, const LicOptions& opts = {}, const std::string_view id = "LicField")
		{
			const auto ug = Data::ToGrid2D(uField);
			const auto vg = Data::ToGrid2D(vField);
			if (ug.Empty() || vg.Empty() || ug.rows != vg.rows || ug.cols != vg.cols)
			{
				return;
			}
			using T = typename decltype(ug)::ScalarType;
			if (opts.backend == RenderBackend::Cpu && ug.IsHost() && vg.IsHost())
			{
				if constexpr (std::is_same_v<T, double> && std::is_same_v<T, typename decltype(vg)::ScalarType>)
				{
					if (ug.rowStride == vg.rowStride && ug.colStride == vg.colStride)
					{
						Detail2D::RenderLicCpu(id, ug.data, vg.data, ug.rows, ug.cols, ug.rowStride, ug.colStride, opts);
						return;
					}
				}
				const auto up = PackRowMajorDouble(ug);
				const auto vp = PackRowMajorDouble(vg);
				Detail2D::RenderLicCpu(id, up.data(), vp.data(), ug.rows, ug.cols, ug.cols, 1, opts);
				return;
			}
			if (ug.IsGlZeroCopy() && vg.IsGlZeroCopy())
			{
				Detail2D::RenderLicGpu(id, true, ug.glBufferId, vg.glBufferId, nullptr, nullptr, std::is_same_v<T, double>, ug.rows, ug.cols, ug.rowStride, ug.colStride, opts);
			}
#if defined(IMVIS_HAS_CUDA) && IMVIS_HAS_CUDA
			else if ((ug.IsGlZeroCopy() || ug.IsCudaDevice()) && (vg.IsGlZeroCopy() || vg.IsCudaDevice()))
			{
				if constexpr (std::is_same_v<T, typename decltype(vg)::ScalarType> && (std::is_same_v<T, float> || std::is_same_v<T, double>))
				{
					const std::size_t maxElemsU = ((ug.rows - 1) * ug.rowStride) + ((ug.cols - 1) * ug.colStride) + 1;
					const std::size_t maxElemsV = ((vg.rows - 1) * vg.rowStride) + ((vg.cols - 1) * vg.colStride) + 1;
					const std::uint32_t glU = ug.IsGlZeroCopy() ? ug.glBufferId : CudaDetail::StageDeviceBufferD2D(std::string(id) + "_U", ug.data, maxElemsU * sizeof(T));
					const std::uint32_t glV = vg.IsGlZeroCopy() ? vg.glBufferId : CudaDetail::StageDeviceBufferD2D(std::string(id) + "_V", vg.data, maxElemsV * sizeof(T));
					if (glU != 0 && glV != 0)
					{
						Detail2D::RenderLicGpu(id, true, glU, glV, nullptr, nullptr, std::is_same_v<T, double>, ug.rows, ug.cols, ug.rowStride, ug.colStride, opts);
					}
				}
			}
#endif
			else if (ug.IsHost() && vg.IsHost())
			{
				if constexpr ((std::is_same_v<T, float> || std::is_same_v<T, double>) && std::is_same_v<T, typename decltype(vg)::ScalarType>)
				{
					Detail2D::RenderLicGpu(id, false, 0, 0, ug.data, vg.data, std::is_same_v<T, double>, ug.rows, ug.cols, ug.rowStride, ug.colStride, opts);
				}
				else
				{
					const auto up = PackRowMajorDouble(ug);
					const auto vp = PackRowMajorDouble(vg);
					Detail2D::RenderLicGpu(id, false, 0, 0, up.data(), vp.data(), true, ug.rows, ug.cols, ug.cols, 1, opts);
				}
			}
		}

		template<Data::Data2D GridT>
		void Contour(const GridT& grid, ContourOptions opts = {})
		{
			const auto g = Data::ToGrid2D(grid);
			if (g.Empty() || !g.IsHost())
			{
				return;
			}
			opts.filled = false;
			using T = typename decltype(g)::ScalarType;
			if constexpr (std::is_same_v<T, double>)
			{
				Detail2D::DrawContoursImPlot(g.data, g.rows, g.cols, g.rowStride, g.colStride, opts);
				return;
			}
			const auto packed = PackRowMajorDouble(g);
			Detail2D::DrawContoursImPlot(packed.data(), g.rows, g.cols, g.cols, 1, opts);
		}

		template<Data::Data2D GridT>
		void ContourF(const GridT& grid, ContourOptions opts = {})
		{
			const auto g = Data::ToGrid2D(grid);
			if (g.Empty() || !g.IsHost())
			{
				return;
			}
			opts.filled = true;
			using T = typename decltype(g)::ScalarType;
			if constexpr (std::is_same_v<T, double>)
			{
				Detail2D::DrawContoursImPlot(g.data, g.rows, g.cols, g.rowStride, g.colStride, opts);
				return;
			}
			const auto packed = PackRowMajorDouble(g);
			Detail2D::DrawContoursImPlot(packed.data(), g.rows, g.cols, g.cols, 1, opts);
		}

		// ---- 2D Vector / Velocity Fields: Quiver (GPU-instanced or CPU) & Streamplot ----
		template<Data::Data2D GridUT, Data::Data2D GridVT>
		void Quiver(const GridUT& uField, const GridVT& vField, const QuiverOptions& opts = {}, const std::string_view id = "Quiver", const RenderBackend backend = RenderBackend::Auto)
		{
			const auto ug = Data::ToGrid2D(uField);
			const auto vg = Data::ToGrid2D(vField);
			if (ug.Empty() || vg.Empty() || ug.rows != vg.rows || ug.cols != vg.cols)
			{
				return;
			}
			using T = typename decltype(ug)::ScalarType;
			if (ug.IsGlZeroCopy() && vg.IsGlZeroCopy())
			{
				const Detail2D::GpuQuiverOptions gOpts {
					.domainX = opts.domainX,
					.domainY = opts.domainY,
					.stride = opts.stride,
					.scale = opts.scale,
					.lineWidth = opts.lineWidth,
					.maxMagnitude = 1.0f,
					.colorByMagnitude = opts.colorByMagnitude,
					.fixedColor = opts.fixedColor,
					.colormap = opts.colormap
				};
				Detail2D::RenderQuiverGpu(id, true, ug.glBufferId, vg.glBufferId, nullptr, nullptr, std::is_same_v<T, double>, ug.rows, ug.cols, ug.rowStride, ug.colStride, gOpts);
				return;
			}
#if defined(IMVIS_HAS_CUDA) && IMVIS_HAS_CUDA
			if ((ug.IsGlZeroCopy() || ug.IsCudaDevice()) && (vg.IsGlZeroCopy() || vg.IsCudaDevice()))
			{
				if constexpr (std::is_same_v<T, typename decltype(vg)::ScalarType> && (std::is_same_v<T, float> || std::is_same_v<T, double>))
				{
					const std::size_t maxElemsU = ((ug.rows - 1) * ug.rowStride) + ((ug.cols - 1) * ug.colStride) + 1;
					const std::size_t maxElemsV = ((vg.rows - 1) * vg.rowStride) + ((vg.cols - 1) * vg.colStride) + 1;
					const std::uint32_t glU = ug.IsGlZeroCopy() ? ug.glBufferId : CudaDetail::StageDeviceBufferD2D(std::string(id) + "_U", ug.data, maxElemsU * sizeof(T));
					const std::uint32_t glV = vg.IsGlZeroCopy() ? vg.glBufferId : CudaDetail::StageDeviceBufferD2D(std::string(id) + "_V", vg.data, maxElemsV * sizeof(T));
					if (glU != 0 && glV != 0)
					{
						const Detail2D::GpuQuiverOptions gOpts {
							.domainX = opts.domainX,
							.domainY = opts.domainY,
							.stride = opts.stride,
							.scale = opts.scale,
							.lineWidth = opts.lineWidth,
							.maxMagnitude = 1.6f,
							.colorByMagnitude = opts.colorByMagnitude,
							.fixedColor = opts.fixedColor,
							.colormap = opts.colormap
						};
						Detail2D::RenderQuiverGpu(id, true, glU, glV, nullptr, nullptr, std::is_same_v<T, double>, ug.rows, ug.cols, ug.rowStride, ug.colStride, gOpts);
					}
				}
				return;
			}
#endif
			if (!ug.IsHost() || !vg.IsHost())
			{
				return;
			}
			if (backend == RenderBackend::GpuShader)
			{
				const Detail2D::GpuQuiverOptions gOpts {
					.domainX = opts.domainX,
					.domainY = opts.domainY,
					.stride = opts.stride,
					.scale = opts.scale,
					.lineWidth = opts.lineWidth,
					.maxMagnitude = 1.6f,
					.colorByMagnitude = opts.colorByMagnitude,
					.fixedColor = opts.fixedColor,
					.colormap = opts.colormap
				};
				if constexpr ((std::is_same_v<T, float> || std::is_same_v<T, double>) && std::is_same_v<T, typename decltype(vg)::ScalarType>)
				{
					Detail2D::RenderQuiverGpu(id, false, 0, 0, ug.data, vg.data, std::is_same_v<T, double>, ug.rows, ug.cols, ug.rowStride, ug.colStride, gOpts);
				}
				else
				{
					const auto up = PackRowMajorDouble(ug);
					const auto vp = PackRowMajorDouble(vg);
					Detail2D::RenderQuiverGpu(id, false, 0, 0, up.data(), vp.data(), true, ug.rows, ug.cols, ug.cols, 1, gOpts);
				}
				return;
			}
			if constexpr (std::is_same_v<T, double> && std::is_same_v<T, typename decltype(vg)::ScalarType>)
			{
				if (ug.rowStride == vg.rowStride && ug.colStride == vg.colStride)
				{
					Detail2D::DrawQuiverImPlot(ug.data, vg.data, ug.rows, ug.cols, ug.rowStride, ug.colStride, opts);
					return;
				}
			}
			const auto up = PackRowMajorDouble(ug);
			const auto vp = PackRowMajorDouble(vg);
			Detail2D::DrawQuiverImPlot(up.data(), vp.data(), ug.rows, ug.cols, ug.cols, 1, opts);
		}

		template<Data::Data2D GridUT, Data::Data2D GridVT>
		void Streamplot(const GridUT& uField, const GridVT& vField, const StreamplotOptions& opts = {})
		{
			const auto ug = Data::ToGrid2D(uField);
			const auto vg = Data::ToGrid2D(vField);
			if (ug.Empty() || vg.Empty() || ug.rows != vg.rows || ug.cols != vg.cols || !ug.IsHost() || !vg.IsHost())
			{
				return;
			}
			using TU = typename decltype(ug)::ScalarType;
			using TV = typename decltype(vg)::ScalarType;
			if constexpr (std::is_same_v<TU, double> && std::is_same_v<TV, double>)
			{
				if (ug.rowStride == vg.rowStride && ug.colStride == vg.colStride)
				{
					Detail2D::DrawStreamplotImPlot(ug.data, vg.data, ug.rows, ug.cols, ug.rowStride, ug.colStride, opts);
					return;
				}
			}
			const auto up = PackRowMajorDouble(ug);
			const auto vp = PackRowMajorDouble(vg);
			Detail2D::DrawStreamplotImPlot(up.data(), vp.data(), ug.rows, ug.cols, ug.cols, 1, opts);
		}

		// ---- Polar Plots (Line, Scatter, Rose Histogram) ----
		template<Data::Data1D ThetaT, Data::Data1D RadiusT>
		void PolarPlot(const ThetaT& theta, const RadiusT& radius, const LineSpec& spec = {})
		{
			const auto tv = Data::ToSeries1D(theta);
			const auto rv = Data::ToSeries1D(radius);
			const std::size_t n = std::min(tv.count, rv.count);
			if (n == 0 || !tv.IsHost() || !rv.IsHost())
			{
				return;
			}
			std::vector<double> xs(n), ys(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				const double th = static_cast<double>(tv.AtHost(i));
				const double r = static_cast<double>(rv.AtHost(i));
				xs[i] = r * std::cos(th);
				ys[i] = r * std::sin(th);
			}
			Plot(xs, ys, spec);
		}

		template<Data::Data1D ThetaT, Data::Data1D RadiusT>
		void PolarScatter(const ThetaT& theta, const RadiusT& radius, LineSpec spec = {})
		{
			spec.pattern = LinePattern::None;
			if (spec.marker == MarkerStyle::None)
			{
				spec.marker = MarkerStyle::Circle;
			}
			PolarPlot(theta, radius, spec);
		}

		template<Data::Data1D ThetaT>
		void PolarHistogram(const ThetaT& theta, const int numBins = 18, const LineSpec& spec = {})
		{
			const auto tv = Data::ToSeries1D(theta);
			if (tv.Empty() || !tv.IsHost() || numBins < 3)
			{
				return;
			}
			using T = typename decltype(tv)::ScalarType;
			if constexpr (std::is_same_v<T, double>)
			{
				if (tv.strideElements == 1U)
				{
					DrawPolarHistogramImpl(std::span<const double>(tv.data, tv.count), numBins, spec);
					return;
				}
			}
			std::vector<double> angles(tv.count);
			for (std::size_t i = 0; i < tv.count; ++i)
			{
				angles[i] = static_cast<double>(tv.AtHost(i));
			}
			DrawPolarHistogramImpl(angles, numBins, spec);
		}

		// ---- Stacked Area (MATLAB area / Matplotlib stackplot) ----
		template<Data::Data1D XRangeT>
		void Area(const XRangeT& xData, std::span<const std::span<const double>> ySeries, std::span<const std::string_view> labels = {}, const float alpha = 0.55f)
		{
			const auto xv = Data::ToSeries1D(xData);
			if (xv.Empty() || !xv.IsHost() || ySeries.empty())
			{
				return;
			}
			std::size_t n = xv.count;
			for (const auto s : ySeries)
			{
				n = std::min(n, s.size());
			}
			if (n < 2)
			{
				return;
			}
			std::vector<double> xd(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				xd[i] = static_cast<double>(xv.AtHost(i));
			}
			std::vector<double> prev(n, 0.0);
			std::vector<double> next(n, 0.0);
			for (std::size_t k = 0; k < ySeries.size(); ++k)
			{
				for (std::size_t i = 0; i < n; ++i)
				{
					next[i] = prev[i] + ySeries[k][i];
				}
				LineSpec spec {};
				spec.alpha = alpha;
				if (k < labels.size())
				{
					spec.label = labels[k];
				}
				const Color4 col = ResolveColor(spec);
				const auto lbl = ResolveLabel(spec.label);
				ImPlotSpec imSpec = BuildImPlotSpec(spec, col);
				imSpec.FillAlpha = alpha;
				ImPlot::PlotShaded(lbl.CStr(), xd.data(), prev.data(), next.data(), static_cast<int>(n), imSpec);
				imSpec.LineColor = ImVec4(col.r, col.g, col.b, 0.95f);
				ImPlot::PlotLine(lbl.CStr(), xd.data(), next.data(), static_cast<int>(n), imSpec);
				prev = next;
			}
		}

		// ---- Empirical Cumulative Distribution Function (MATLAB ecdf / Matplotlib ecdf) ----
		template<Data::Data1D RangeT>
		void Ecdf(const RangeT& samples, const LineSpec& spec = {})
		{
			const auto v = Data::ToSeries1D(samples);
			if (v.Empty() || !v.IsHost())
			{
				return;
			}
			std::vector<double> sorted(v.count);
			for (std::size_t i = 0; i < v.count; ++i)
			{
				sorted[i] = static_cast<double>(v.AtHost(i));
			}
			std::sort(sorted.begin(), sorted.end());
			std::vector<double> cdf(v.count);
			const double invN = 1.0 / static_cast<double>(v.count);
			for (std::size_t i = 0; i < v.count; ++i)
			{
				cdf[i] = static_cast<double>(i + 1U) * invN;
			}
			Stairs(sorted, cdf, spec);
		}

		// ---- EventPlot / Spike Raster (Matplotlib eventplot) ----
		template<Data::Data1D RangeT>
		void EventPlot(const RangeT& events, const double yCenter = 0.0, const double lineLength = 0.8, const LineSpec& spec = {})
		{
			const auto v = Data::ToSeries1D(events);
			if (v.Empty() || !v.IsHost())
			{
				return;
			}
			using T = typename decltype(v)::ScalarType;
			if constexpr (std::is_same_v<T, double>)
			{
				if (v.strideElements == 1U)
				{
					DrawEventPlotImpl(std::span<const double>(v.data, v.count), yCenter, lineLength, spec);
					return;
				}
			}
			std::vector<double> xs(v.count);
			for (std::size_t i = 0; i < v.count; ++i)
			{
				xs[i] = static_cast<double>(v.AtHost(i));
			}
			DrawEventPlotImpl(xs, yCenter, lineLength, spec);
		}

		// ---- Text & Annotations ----
		void PlotText(std::string_view text, double x, double y, Vec2 pixelOffset = { 0.0f, 0.0f });
		void Annotation(double x, double y, Color4 color, Vec2 pixelOffset, std::string_view text);

	private:
		std::size_t _seriesCounter = 0;

		[[nodiscard]] Color4 ResolveColor(const LineSpec& spec) noexcept;
		[[nodiscard]] detail::NullTermView ResolveLabel(std::string_view label);
		[[nodiscard]] static ImPlotSpec BuildImPlotSpec(const LineSpec& spec, Color4 col, ImPlotItemFlags flags = ImPlotItemFlags_None) noexcept;
		static int ToImPlotMarker(MarkerStyle m) noexcept;
		void DrawPolarHistogramImpl(std::span<const double> angles, int numBins, const LineSpec& spec);
		void DrawEventPlotImpl(std::span<const double> events, double yCenter, double lineLength, const LineSpec& spec);

		template<typename TX, typename TY>
		[[nodiscard]] static std::pair<std::vector<double>, std::vector<double>> CopyToDoublePair(const Data::Series1DView<TX>& xv, const Data::Series1DView<TY>& yv)
		{
			const std::size_t n = std::min(xv.count, yv.count);
			std::vector<double> xd(n);
			std::vector<double> yd(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				xd[i] = static_cast<double>(xv.AtHost(i));
				yd[i] = static_cast<double>(yv.AtHost(i));
			}
			return { std::move(xd), std::move(yd) };
		}

		template<typename T>
		[[nodiscard]] static std::vector<double> PackRowMajorDouble(const Data::Grid2DView<T>& g)
		{
			std::vector<double> packed(g.rows * g.cols);
			for (std::size_t r = 0; r < g.rows; ++r)
			{
				for (std::size_t c = 0; c < g.cols; ++c)
				{
					packed[(r * g.cols) + c] = static_cast<double>(g.AtHost(r, c));
				}
			}
			return packed;
		}

		template<typename TX, typename TY>
		void PlotHostSeries(const Data::Series1DView<TX>& xv, const Data::Series1DView<TY>& yv, const LineSpec& spec)
		{
			const std::size_t n = std::min(xv.count, yv.count);
			const Color4 col = ResolveColor(spec);
			const auto lbl = ResolveLabel(spec.label);

			// Zero-copy fast path for matching float/double host buffers (supports arbitrary equal strides via ImPlotSpec::Stride)
			if constexpr (std::is_same_v<TX, TY> && (std::is_same_v<TX, float> || std::is_same_v<TX, double>))
			{
				if (xv.strideElements == yv.strideElements)
				{
					ImPlotSpec imSpec = BuildImPlotSpec(spec, col);
					imSpec.Stride = static_cast<int>(xv.strideElements * sizeof(TX));
					if (spec.pattern == LinePattern::Solid)
					{
						ImPlot::PlotLine(lbl.CStr(), xv.data, yv.data, static_cast<int>(n), imSpec);
						return;
					}
					if (spec.pattern == LinePattern::None)
					{
						ImPlot::PlotScatter(lbl.CStr(), xv.data, yv.data, static_cast<int>(n), imSpec);
						return;
					}
					if constexpr (std::is_same_v<TX, double>)
					{
						if (xv.strideElements == 1U)
						{
							imSpec.LineColor = ImVec4(col.r, col.g, col.b, 0.0f);
							ImPlot::PlotLine(lbl.CStr(), xv.data, yv.data, static_cast<int>(n), imSpec);
							Detail2D::DrawStyledPolyline(std::span<const double>(xv.data, n), std::span<const double>(yv.data, n), spec, col);
							return;
						}
					}
				}
			}

			const auto [xd, yd] = CopyToDoublePair(xv, yv);

			if (spec.pattern == LinePattern::Solid)
			{
				const ImPlotSpec imSpec = BuildImPlotSpec(spec, col);
				ImPlot::PlotLine(lbl.CStr(), xd.data(), yd.data(), static_cast<int>(xd.size()), imSpec);
			}
			else if (spec.pattern == LinePattern::None)
			{
				const ImPlotSpec imSpec = BuildImPlotSpec(spec, col);
				ImPlot::PlotScatter(lbl.CStr(), xd.data(), yd.data(), static_cast<int>(xd.size()), imSpec);
			}
			else
			{
				// Register legend entry with transparent line, then draw crisp styled polyline
				ImPlotSpec imSpec = BuildImPlotSpec(spec, col);
				imSpec.LineColor = ImVec4(col.r, col.g, col.b, 0.0f);
				ImPlot::PlotLine(lbl.CStr(), xd.data(), yd.data(), static_cast<int>(xd.size()), imSpec);
				Detail2D::DrawStyledPolyline(xd, yd, spec, col);
			}
		}
	};

	// ---- Imperative RAII Scopes & Declarative Builders for ImPlot ----

	class [[nodiscard]] Plot2DScope
	{
	public:
		Plot2DScope(std::string_view title, const Plot2DOptions& opts = {});
		~Plot2DScope() noexcept;

		Plot2DScope(const Plot2DScope&) = delete;
		Plot2DScope& operator=(const Plot2DScope&) = delete;
		Plot2DScope(Plot2DScope&&) = delete;
		Plot2DScope& operator=(Plot2DScope&&) = delete;

		[[nodiscard]] explicit operator bool() const noexcept { return _open; }
		[[nodiscard]] Axes2D& Axes() noexcept IMVIS_LIFETIMEBOUND { return _axes; }

	private:
		bool _open = false;
		bool _pushedColormap = false;
		Axes2D _axes {};
	};

	template<std::invocable<Axes2D&> FnT>
	void Plot2D(const std::string_view title, const Plot2DOptions& opts, FnT&& body)
	{
		if (auto scope = Plot2DScope(title, opts))
		{
			std::forward<FnT>(body)(scope.Axes());
		}
	}

	template<std::invocable<Axes2D&> FnT>
	void Plot2D(const std::string_view title, FnT&& body)
	{
		Plot2D(title, Plot2DOptions {}, std::forward<FnT>(body));
	}

	class SubplotGrid
	{
	public:
		template<std::invocable<Axes2D&> FnT>
		void Axes(const std::string_view title, const Plot2DOptions& opts, FnT&& body) const
		{
			Plot2D(title, opts, std::forward<FnT>(body));
		}

		template<std::invocable<Axes2D&> FnT>
		void Axes(const std::string_view title, FnT&& body) const
		{
			Plot2D(title, Plot2DOptions {}, std::forward<FnT>(body));
		}
	};

	class [[nodiscard]] SubplotsScope
	{
	public:
		SubplotsScope(std::string_view title, int rows, int cols, const SubplotOptions& opts = {});
		~SubplotsScope() noexcept;

		SubplotsScope(const SubplotsScope&) = delete;
		SubplotsScope& operator=(const SubplotsScope&) = delete;
		SubplotsScope(SubplotsScope&&) = delete;
		SubplotsScope& operator=(SubplotsScope&&) = delete;

		[[nodiscard]] explicit operator bool() const noexcept { return _open; }
		[[nodiscard]] SubplotGrid& Grid() noexcept IMVIS_LIFETIMEBOUND { return _grid; }

	private:
		bool _open = false;
		SubplotGrid _grid {};
	};

	template<std::invocable<SubplotGrid&> FnT>
	void Subplots(const std::string_view title, const int rows, const int cols, const SubplotOptions& opts, FnT&& body)
	{
		if (auto scope = SubplotsScope(title, rows, cols, opts))
		{
			std::forward<FnT>(body)(scope.Grid());
		}
	}

	template<std::invocable<SubplotGrid&> FnT>
	void Subplots(const std::string_view title, const int rows, const int cols, FnT&& body)
	{
		Subplots(title, rows, cols, SubplotOptions {}, std::forward<FnT>(body));
	}

	void Colorbar(std::string_view label, double scaleMin, double scaleMax, Colormap cmap = Colormap::Parula, Vec2 size = { 70.0f, -1.0f });
}	 // namespace ImVis
