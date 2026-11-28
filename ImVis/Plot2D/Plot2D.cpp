#include "ImVis/Plot2D/Plot2D.h"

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

		_open = ImPlot::BeginSubplots(detail::NullTermView(title).CStr(), rows, cols, ImVec2(opts.size.x, opts.size.y), flags);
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
