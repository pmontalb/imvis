#include "ImVis/Plot2D/Plot2D.h"
#include "IgnoreWarning.h"

__START_IGNORING_WARNINGS__
#if defined(__clang__)
	__IGNORE_WARNING__("-Weverything")
#elif defined(_MSC_VER)
	__IGNORE_WARNING__(4100)
	__IGNORE_WARNING__(4244)
	__IGNORE_WARNING__(4267)
#else
	__IGNORE_WARNING__("-Wconversion")
	__IGNORE_WARNING__("-Wsign-conversion")
	__IGNORE_WARNING__("-Wold-style-cast")
	__IGNORE_WARNING__("-Wshadow")
	__IGNORE_WARNING__("-Wdouble-promotion")
	__IGNORE_WARNING__("-Wfloat-equal")
	__IGNORE_WARNING__("-Wuseless-cast")
#endif
#include <implot_internal.h>
__STOP_IGNORING_WARNINGS__

#include <cmath>
#include <string>

namespace ImVis
{
	namespace
	{
		[[nodiscard]] ImPlotScale ToImPlotScale(const AxisScale s) noexcept
		{
			switch (s)
			{
				case AxisScale::Linear:
					return ImPlotScale_Linear;
				case AxisScale::Log10:
					return ImPlotScale_Log10;
				case AxisScale::SymLog:
					return ImPlotScale_SymLog;
				case AxisScale::Time:
					return ImPlotScale_Time;
				default:
					return ImPlotScale_Linear;
			}
		}

		[[nodiscard]] ImPlotLocation ToImPlotLocation(const LegendLocation loc) noexcept
		{
			switch (loc)
			{
				case LegendLocation::NorthWest:
					return ImPlotLocation_NorthWest;
				case LegendLocation::North:
					return ImPlotLocation_North;
				case LegendLocation::NorthEast:
					return ImPlotLocation_NorthEast;
				case LegendLocation::West:
					return ImPlotLocation_West;
				case LegendLocation::Center:
					return ImPlotLocation_Center;
				case LegendLocation::East:
					return ImPlotLocation_East;
				case LegendLocation::SouthWest:
					return ImPlotLocation_SouthWest;
				case LegendLocation::South:
					return ImPlotLocation_South;
				case LegendLocation::SouthEast:
					return ImPlotLocation_SouthEast;
				default:
					return ImPlotLocation_NorthEast;
			}
		}
	}	 // namespace

	Axes2D& Axes2D::XLabel(const std::string_view label)
	{
		ImPlot::SetupAxis(ImAxis_X1, detail::NullTermView(label).CStr());
		return *this;
	}

	Axes2D& Axes2D::YLabel(const std::string_view label)
	{
		ImPlot::SetupAxis(ImAxis_Y1, detail::NullTermView(label).CStr());
		return *this;
	}

	Axes2D& Axes2D::Y2Label(const std::string_view label)
	{
		ImPlot::SetupAxis(ImAxis_Y2, detail::NullTermView(label).CStr(), ImPlotAxisFlags_AuxDefault);
		return *this;
	}

	Axes2D& Axes2D::XScale(const AxisScale scale) noexcept
	{
		ImPlot::SetupAxisScale(ImAxis_X1, ToImPlotScale(scale));
		return *this;
	}

	Axes2D& Axes2D::YScale(const AxisScale scale) noexcept
	{
		ImPlot::SetupAxisScale(ImAxis_Y1, ToImPlotScale(scale));
		return *this;
	}

	Axes2D& Axes2D::Y2Scale(const AxisScale scale) noexcept
	{
		ImPlot::SetupAxisScale(ImAxis_Y2, ToImPlotScale(scale));
		return *this;
	}

	Axes2D& Axes2D::XLim(const double minVal, const double maxVal, const bool always) noexcept
	{
		ImPlot::SetupAxisLimits(ImAxis_X1, minVal, maxVal, always ? ImPlotCond_Always : ImPlotCond_Once);
		return *this;
	}

	Axes2D& Axes2D::YLim(const double minVal, const double maxVal, const bool always) noexcept
	{
		ImPlot::SetupAxisLimits(ImAxis_Y1, minVal, maxVal, always ? ImPlotCond_Always : ImPlotCond_Once);
		return *this;
	}

	Axes2D& Axes2D::Y2Lim(const double minVal, const double maxVal, const bool always) noexcept
	{
		ImPlot::SetupAxisLimits(ImAxis_Y2, minVal, maxVal, always ? ImPlotCond_Always : ImPlotCond_Once);
		return *this;
	}

	Axes2D& Axes2D::LinkX(RangeD& sharedRange) noexcept
	{
		ImPlot::SetupAxisLinks(ImAxis_X1, &sharedRange.min, &sharedRange.max);
		return *this;
	}

	Axes2D& Axes2D::LinkY(RangeD& sharedRange) noexcept
	{
		ImPlot::SetupAxisLinks(ImAxis_Y1, &sharedRange.min, &sharedRange.max);
		return *this;
	}

	Axes2D& Axes2D::LinkY2(RangeD& sharedRange) noexcept
	{
		ImPlot::SetupAxisLinks(ImAxis_Y2, &sharedRange.min, &sharedRange.max);
		return *this;
	}

	Axes2D& Axes2D::UseY1() noexcept
	{
		ImPlot::SetAxes(ImAxis_X1, ImAxis_Y1);
		return *this;
	}

	Axes2D& Axes2D::UseY2() noexcept
	{
		ImPlot::SetAxes(ImAxis_X1, ImAxis_Y2);
		return *this;
	}

	Axes2D& Axes2D::XTicks(const std::span<const double> positions, const std::span<const std::string_view> labels)
	{
		if (positions.empty())
		{
			return *this;
		}
		if (labels.empty())
		{
			ImPlot::SetupAxisTicks(ImAxis_X1, positions.data(), static_cast<int>(positions.size()));
			return *this;
		}
		const std::size_t n = std::min(positions.size(), labels.size());
		std::vector<std::string> owned(n);
		std::vector<const char*> ptrs(n);
		for (std::size_t i = 0; i < n; ++i)
		{
			owned[i].assign(labels[i].data(), labels[i].size());
			ptrs[i] = owned[i].c_str();
		}
		ImPlot::SetupAxisTicks(ImAxis_X1, positions.data(), static_cast<int>(n), ptrs.data());
		return *this;
	}

	Axes2D& Axes2D::YTicks(const std::span<const double> positions, const std::span<const std::string_view> labels)
	{
		if (positions.empty())
		{
			return *this;
		}
		if (labels.empty())
		{
			ImPlot::SetupAxisTicks(ImAxis_Y1, positions.data(), static_cast<int>(positions.size()));
			return *this;
		}
		const std::size_t n = std::min(positions.size(), labels.size());
		std::vector<std::string> owned(n);
		std::vector<const char*> ptrs(n);
		for (std::size_t i = 0; i < n; ++i)
		{
			owned[i].assign(labels[i].data(), labels[i].size());
			ptrs[i] = owned[i].c_str();
		}
		ImPlot::SetupAxisTicks(ImAxis_Y1, positions.data(), static_cast<int>(n), ptrs.data());
		return *this;
	}

	Axes2D& Axes2D::Legend(const LegendLocation loc, const bool outside, const bool horizontal) noexcept
	{
		ImPlotLegendFlags flags = ImPlotLegendFlags_None;
		if (outside) { flags |= ImPlotLegendFlags_Outside; }
		if (horizontal) { flags |= ImPlotLegendFlags_Horizontal; }
		ImPlot::SetupLegend(ToImPlotLocation(loc), flags);
		return *this;
	}

	void Axes2D::AxHLine(const double y, const LineSpec& spec)
	{
		const ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec), ImPlotInfLinesFlags_Horizontal);
		ImPlot::PlotInfLines(ResolveLabel(spec.label).CStr(), &y, 1, imSpec);
	}

	void Axes2D::AxVLine(const double x, const LineSpec& spec)
	{
		const ImPlotSpec imSpec = BuildImPlotSpec(spec, ResolveColor(spec), ImPlotInfLinesFlags_None);
		ImPlot::PlotInfLines(ResolveLabel(spec.label).CStr(), &x, 1, imSpec);
	}

	void Axes2D::PlotText(const std::string_view text, const double x, const double y, const Vec2 pixelOffset)
	{
		ImPlot::PlotText(detail::NullTermView(text).CStr(), x, y, ImVec2(pixelOffset.x, pixelOffset.y));
	}

	void Axes2D::Annotation(const double x, const double y, const Color4 color, const Vec2 pixelOffset, const std::string_view text)
	{
		const detail::NullTermView t(text);
		ImPlot::Annotation(x, y, ImVec4(color.r, color.g, color.b, color.a), ImVec2(pixelOffset.x, pixelOffset.y), true, "%s", t.CStr());
	}

	void Axes2D::Pie(const std::span<const std::string_view> labels, const std::span<const double> values, const double centerX, const double centerY, const double radius)
	{
		const std::size_t n = std::min(labels.size(), values.size());
		if (n == 0)
		{
			return;
		}
		std::vector<std::string> owned(n);
		std::vector<const char*> ptrs(n);
		for (std::size_t i = 0; i < n; ++i)
		{
			owned[i].assign(labels[i].data(), labels[i].size());
			ptrs[i] = owned[i].c_str();
		}
		ImPlotSpec spec {};
		spec.Flags = ImPlotPieChartFlags_Normalize;
		ImPlot::PushColormap(ImPlotColormap_Deep);
		ImPlot::PlotPieChart(ptrs.data(), values.data(), static_cast<int>(n), centerX, centerY, radius, "%.1f", 90.0, spec);
		ImPlot::PopColormap();
	}

	void Axes2D::PolarGrid(const double maxRadius, const int radialRings, const int angleStepDeg)
	{
		Detail2D::DrawPolarGridImPlot(maxRadius, radialRings, angleStepDeg);
	}

	void Axes2D::DrawPolarHistogramImpl(const std::span<const double> angles, const int numBins, const LineSpec& spec)
	{
		constexpr double kTwoPi = 6.28318530717958647692;
		std::vector<std::size_t> counts(static_cast<std::size_t>(numBins), 0U);
		std::size_t maxCount = 0;
		for (const double raw : angles)
		{
			double a = std::fmod(raw, kTwoPi);
			if (a < 0.0) { a += kTwoPi; }
			const auto bin = std::min(static_cast<std::size_t>(a / kTwoPi * static_cast<double>(numBins)), counts.size() - 1U);
			counts[bin] += 1U;
			maxCount = std::max(maxCount, counts[bin]);
		}
		if (maxCount == 0)
		{
			return;
		}
		const Color4 col = ResolveColor(spec);
		const ImU32 fillU32 = col.WithAlpha(spec.alpha > 0.99f ? 0.55f : spec.alpha).ToU32();
		const ImU32 edgeU32 = col.WithAlpha(0.95f).ToU32();
		const double dTheta = kTwoPi / static_cast<double>(numBins);
		const double invMax = 1.0 / static_cast<double>(maxCount);

		const auto lbl = ResolveLabel(spec.label);
		const ImPlotSpec imSpec = BuildImPlotSpec(spec, col);
		if (ImPlot::BeginItem(lbl.CStr(), imSpec))
		{
			if (ImPlot::FitThisFrame())
			{
				ImPlot::FitPoint(ImPlotPoint(-1.05, -1.05));
				ImPlot::FitPoint(ImPlotPoint(1.05, 1.05));
			}
			ImDrawList* dl = ImPlot::GetPlotDrawList();
			ImPlot::PushPlotClipRect();
			const ImVec2 center = ImPlot::PlotToPixels(0.0, 0.0);
			constexpr int kArcSteps = 8;
			std::vector<ImVec2> poly;
			poly.reserve(static_cast<std::size_t>(kArcSteps) + 2U);
			for (std::size_t b = 0; b < counts.size(); ++b)
			{
				if (counts[b] == 0)
				{
					continue;
				}
				const double r = static_cast<double>(counts[b]) * invMax;
				const double th0 = static_cast<double>(b) * dTheta;
				const double th1 = th0 + dTheta;
				poly.clear();
				poly.push_back(center);
				for (int s = 0; s <= kArcSteps; ++s)
				{
					const double th = th0 + ((th1 - th0) * static_cast<double>(s) / static_cast<double>(kArcSteps));
					poly.push_back(ImPlot::PlotToPixels(r * std::cos(th), r * std::sin(th)));
				}
				dl->AddConvexPolyFilled(poly.data(), static_cast<int>(poly.size()), fillU32);
				dl->AddPolyline(poly.data(), static_cast<int>(poly.size()), edgeU32, ImDrawFlags_Closed, spec.lineWidth);
			}
			ImPlot::PopPlotClipRect();
			ImPlot::EndItem();
		}
	}

	void Axes2D::DrawEventPlotImpl(const std::span<const double> events, const double yCenter, const double lineLength, const LineSpec& spec)
	{
		if (events.empty())
		{
			return;
		}
		const Color4 col = ResolveColor(spec);
		const ImU32 colU32 = col.WithAlpha(col.a * spec.alpha).ToU32();
		const double y0 = yCenter - (0.5 * lineLength);
		const double y1 = yCenter + (0.5 * lineLength);
		const auto lbl = ResolveLabel(spec.label);
		const ImPlotSpec imSpec = BuildImPlotSpec(spec, col);
		if (ImPlot::BeginItem(lbl.CStr(), imSpec))
		{
			if (ImPlot::FitThisFrame())
			{
				const auto [mn, mx] = std::minmax_element(events.begin(), events.end());
				ImPlot::FitPoint(ImPlotPoint(*mn, y0));
				ImPlot::FitPoint(ImPlotPoint(*mx, y1));
			}
			ImDrawList* dl = ImPlot::GetPlotDrawList();
			ImPlot::PushPlotClipRect();
			for (const double x : events)
			{
				const ImVec2 p0 = ImPlot::PlotToPixels(x, y0);
				const ImVec2 p1 = ImPlot::PlotToPixels(x, y1);
				dl->AddLine(p0, p1, colU32, spec.lineWidth);
			}
			ImPlot::PopPlotClipRect();
			ImPlot::EndItem();
		}
	}

	bool Axes2D::DragPoint(const int id, double& x, double& y, const Color4 color, const float size)
	{
		return ImPlot::DragPoint(id, &x, &y, ImVec4(color.r, color.g, color.b, color.a), size);
	}

	bool Axes2D::DragLineX(const int id, double& x, const Color4 color, const float thickness)
	{
		return ImPlot::DragLineX(id, &x, ImVec4(color.r, color.g, color.b, color.a), thickness);
	}

	bool Axes2D::DragLineY(const int id, double& y, const Color4 color, const float thickness)
	{
		return ImPlot::DragLineY(id, &y, ImVec4(color.r, color.g, color.b, color.a), thickness);
	}

	bool Axes2D::DragRect(const int id, double& xMin, double& yMin, double& xMax, double& yMax, const Color4 color)
	{
		return ImPlot::DragRect(id, &xMin, &yMin, &xMax, &yMax, ImVec4(color.r, color.g, color.b, color.a));
	}

	void Axes2D::BarGroups(
		const std::span<const std::string_view> seriesLabels,
		const std::span<const double> rowMajorValues,
		const int itemCount,
		const int groupCount,
		const double groupWidth,
		const double shift,
		const bool stacked,
		const bool horizontal)
	{
		if (itemCount <= 0 || groupCount <= 0 || static_cast<int>(seriesLabels.size()) < itemCount || static_cast<int>(rowMajorValues.size()) < itemCount * groupCount)
		{
			return;
		}
		std::vector<std::string> owned(static_cast<std::size_t>(itemCount));
		std::vector<const char*> ptrs(static_cast<std::size_t>(itemCount));
		for (std::size_t i = 0; i < owned.size(); ++i)
		{
			owned[i].assign(seriesLabels[i].data(), seriesLabels[i].size());
			ptrs[i] = owned[i].c_str();
		}
		ImPlotSpec spec {};
		if (stacked) { spec.Flags |= ImPlotBarGroupsFlags_Stacked; }
		if (horizontal) { spec.Flags |= ImPlotBarGroupsFlags_Horizontal; }
		ImPlot::PlotBarGroups(ptrs.data(), rowMajorValues.data(), itemCount, groupCount, groupWidth, shift, spec);
	}

	void Axes2D::TagX(const double x, const Color4 color, const std::string_view label)
	{
		if (label.empty())
		{
			ImPlot::TagX(x, ImVec4(color.r, color.g, color.b, color.a));
		}
		else
		{
			ImPlot::TagX(x, ImVec4(color.r, color.g, color.b, color.a), "%s", detail::NullTermView(label).CStr());
		}
	}

	void Axes2D::TagY(const double y, const Color4 color, const std::string_view label)
	{
		if (label.empty())
		{
			ImPlot::TagY(y, ImVec4(color.r, color.g, color.b, color.a));
		}
		else
		{
			ImPlot::TagY(y, ImVec4(color.r, color.g, color.b, color.a), "%s", detail::NullTermView(label).CStr());
		}
	}

	Color4 Axes2D::ResolveColor(const LineSpec& spec) noexcept
	{
		if (spec.color.has_value())
		{
			++_seriesCounter;
			return *spec.color;
		}
		return GetCycleColor(ActiveTheme().colorCycle, _seriesCounter++);
	}

	detail::NullTermView Axes2D::ResolveLabel(const std::string_view label)
	{
		if (!label.empty())
		{
			return detail::NullTermView(label);
		}
		const std::string fallback = "Series " + std::to_string(_seriesCounter);
		return detail::NullTermView(fallback);
	}

	ImPlotSpec Axes2D::BuildImPlotSpec(const LineSpec& spec, const Color4 col, const ImPlotItemFlags flags) noexcept
	{
		ImPlotSpec imSpec {};
		const ImVec4 c(col.r, col.g, col.b, col.a * spec.alpha);
		imSpec.LineColor = c;
		imSpec.LineWeight = spec.lineWidth;
		imSpec.FillColor = c;
		imSpec.FillAlpha = spec.alpha;
		imSpec.Marker = ToImPlotMarker(spec.marker);
		imSpec.MarkerSize = spec.markerSize;
		imSpec.MarkerLineColor = c;
		imSpec.MarkerFillColor = c;
		imSpec.Flags = flags;
		return imSpec;
	}

	int Axes2D::ToImPlotMarker(const MarkerStyle m) noexcept
	{
		switch (m)
		{
			case MarkerStyle::None:
				return ImPlotMarker_None;
			case MarkerStyle::Circle:
				return ImPlotMarker_Circle;
			case MarkerStyle::Square:
				return ImPlotMarker_Square;
			case MarkerStyle::Diamond:
				return ImPlotMarker_Diamond;
			case MarkerStyle::Up:
				return ImPlotMarker_Up;
			case MarkerStyle::Down:
				return ImPlotMarker_Down;
			case MarkerStyle::Left:
				return ImPlotMarker_Left;
			case MarkerStyle::Right:
				return ImPlotMarker_Right;
			case MarkerStyle::Cross:
				return ImPlotMarker_Cross;
			case MarkerStyle::Plus:
				return ImPlotMarker_Plus;
			case MarkerStyle::Asterisk:
				return ImPlotMarker_Asterisk;
			default:
				return ImPlotMarker_None;
		}
	}

	Plot2DScope::Plot2DScope(const std::string_view title, const Plot2DOptions& opts)
	{
		if (opts.colormap.has_value())
		{
			ImPlot::PushColormap(ToImPlotColormap(*opts.colormap));
			_pushedColormap = true;
		}

		ImPlotFlags flags = ImPlotFlags_None;
		if (opts.equalAspect) { flags |= ImPlotFlags_Equal; }
		if (opts.noLegend) { flags |= ImPlotFlags_NoLegend; }
		if (opts.noTitle) { flags |= ImPlotFlags_NoTitle; }
		if (opts.noMouseText) { flags |= ImPlotFlags_NoMouseText; }

		_open = ImPlot::BeginPlot(detail::NullTermView(title).CStr(), ImVec2(opts.size.x, opts.size.y), flags);
		if (_open)
		{
			if (opts.xScale != AxisScale::Linear)
			{
				ImPlot::SetupAxisScale(ImAxis_X1, ToImPlotScale(opts.xScale));
			}
			if (opts.yScale != AxisScale::Linear)
			{
				ImPlot::SetupAxisScale(ImAxis_Y1, ToImPlotScale(opts.yScale));
			}
		}
	}

	Plot2DScope::~Plot2DScope() noexcept
	{
		if (_open)
		{
			ImPlot::EndPlot();
		}
		if (_pushedColormap)
		{
			ImPlot::PopColormap();
		}
	}

	SubplotsScope::SubplotsScope(const std::string_view title, const int rows, const int cols, const SubplotOptions& opts)
	{
		ImPlotSubplotFlags flags = ImPlotSubplotFlags_None;
		if (opts.linkAllX) { flags |= ImPlotSubplotFlags_LinkAllX; }
		if (opts.linkAllY) { flags |= ImPlotSubplotFlags_LinkAllY; }
		if (opts.shareItems) { flags |= ImPlotSubplotFlags_ShareItems; }
		if (opts.noLegend) { flags |= ImPlotSubplotFlags_NoLegend; }

		float* rowRatiosPtr = (static_cast<int>(opts.rowRatios.size()) >= rows) ? opts.rowRatios.data() : nullptr;
		float* colRatiosPtr = (static_cast<int>(opts.colRatios.size()) >= cols) ? opts.colRatios.data() : nullptr;
		_open = ImPlot::BeginSubplots(detail::NullTermView(title).CStr(), rows, cols, ImVec2(opts.size.x, opts.size.y), flags, rowRatiosPtr, colRatiosPtr);
	}

	SubplotsScope::~SubplotsScope() noexcept
	{
		if (_open)
		{
			ImPlot::EndSubplots();
		}
	}

	void Colorbar(const std::string_view label, const double scaleMin, const double scaleMax, const Colormap cmap, const Vec2 size)
	{
		ImPlot::ColormapScale(detail::NullTermView(label).CStr(), scaleMin, scaleMax, ImVec2(size.x, size.y), "%g", ImPlotColormapScaleFlags_None, ToImPlotColormap(cmap));
	}
}	 // namespace ImVis
