#include "ImVis/Plot2D/Custom2D.h"
#include "ImVis/Core/ThirdParty.h"
#include "IgnoreWarning.h"

__START_IGNORING_WARNINGS__
#if defined(__clang__)
	__IGNORE_WARNING__("-Weverything")
#elif defined(_MSC_VER)
	__IGNORE_WARNING__(4100)
	__IGNORE_WARNING__(4244)
	__IGNORE_WARNING__(4267)
	__IGNORE_WARNING__(4365)
	__IGNORE_WARNING__(4464)
#else
	__IGNORE_WARNING__("-Wconversion")
	__IGNORE_WARNING__("-Wsign-conversion")
	__IGNORE_WARNING__("-Wdouble-promotion")
	__IGNORE_WARNING__("-Wold-style-cast")
	__IGNORE_WARNING__("-Wshadow")
	__IGNORE_WARNING__("-Wfloat-equal")
	__IGNORE_WARNING__("-Wuseless-cast")
	__IGNORE_WARNING__("-Wzero-as-null-pointer-constant")
	__IGNORE_WARNING__("-Weffc++")
	__IGNORE_WARNING__("-Wswitch-default")
	__IGNORE_WARNING__("-Wcast-qual")
#endif
#include <implot_internal.h>
__STOP_IGNORING_WARNINGS__

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <unordered_map>

namespace ImVis::Detail2D
{
	namespace
	{
		[[nodiscard]] inline double At(const double* data, const std::size_t r, const std::size_t c, const std::size_t rs, const std::size_t cs) noexcept
		{
			return data[(r * rs) + (c * cs)];
		}

		[[nodiscard]] inline double LerpT(const double v0, const double v1, const double iso) noexcept
		{
			const double denom = v1 - v0;
			if (std::abs(denom) <= 1e-14)
			{
				return 0.5;
			}
			return std::clamp((iso - v0) / denom, 0.0, 1.0);
		}

		void DrawArrowHead(ImDrawList* dl, const ImVec2 tip, const ImVec2 dir, const float sizePx, const ImU32 col) noexcept
		{
			const ImVec2 perp(-dir.y, dir.x);
			const ImVec2 base(tip.x - (dir.x * sizePx), tip.y - (dir.y * sizePx));
			const float halfW = sizePx * 0.42f;
			const ImVec2 p1(base.x + (perp.x * halfW), base.y + (perp.y * halfW));
			const ImVec2 p2(base.x - (perp.x * halfW), base.y - (perp.y * halfW));
			dl->AddTriangleFilled(tip, p1, p2, col);
		}

		void RegisterDomainBounds(const char* itemId, const RangeD domainX, const RangeD domainY) noexcept
		{
			ImPlotSpec spec {};
			spec.Flags = ImPlotItemFlags_NoLegend;
			if (ImPlot::BeginItem(itemId, spec))
			{
				if (ImPlot::FitThisFrame())
				{
					ImPlot::FitPoint(ImPlotPoint(domainX.min, domainY.min));
					ImPlot::FitPoint(ImPlotPoint(domainX.max, domainY.max));
				}
				ImPlot::EndItem();
			}
		}

		[[nodiscard]] std::pair<double, double> SampleBilinear(
			const double* uVals,
			const double* vVals,
			const std::size_t rows,
			const std::size_t cols,
			const std::size_t rs,
			const std::size_t cs,
			const double uNorm,
			const double vNorm) noexcept
		{
			const double fx = std::clamp(uNorm, 0.0, 1.0) * static_cast<double>(cols - 1);
			const double fy = std::clamp(vNorm, 0.0, 1.0) * static_cast<double>(rows - 1);
			const auto c0 = static_cast<std::size_t>(fx);
			const auto r0 = static_cast<std::size_t>(fy);
			const std::size_t c1 = std::min(c0 + 1, cols - 1);
			const std::size_t r1 = std::min(r0 + 1, rows - 1);
			const double tx = fx - static_cast<double>(c0);
			const double ty = fy - static_cast<double>(r0);

			const auto bilerp = [&](const double* ptr) noexcept -> double
			{
				const double a = At(ptr, r0, c0, rs, cs);
				const double b = At(ptr, r0, c1, rs, cs);
				const double c = At(ptr, r1, c0, rs, cs);
				const double d = At(ptr, r1, c1, rs, cs);
				const double top = a + ((b - a) * tx);
				const double bot = c + ((d - c) * tx);
				return top + ((bot - top) * ty);
			};

			return { bilerp(uVals), bilerp(vVals) };
		}
	}	 // namespace

	std::vector<ContourLevelData> ExtractContoursHost(
		const double* values,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t rowStride,
		const std::size_t colStride,
		const ContourOptions& opts)
	{
		std::vector<ContourLevelData> result;
		if (values == nullptr || rows < 2 || cols < 2)
		{
			return result;
		}

		std::vector<double> levels;
		if (!opts.explicitLevels.empty())
		{
			levels.assign(opts.explicitLevels.begin(), opts.explicitLevels.end());
		}
		else
		{
			double minVal = std::numeric_limits<double>::max();
			double maxVal = std::numeric_limits<double>::lowest();
			for (std::size_t r = 0; r < rows; ++r)
			{
				for (std::size_t c = 0; c < cols; ++c)
				{
					const double v = At(values, r, c, rowStride, colStride);
					minVal = std::min(minVal, v);
					maxVal = std::max(maxVal, v);
				}
			}
			const std::size_t n = std::max<std::size_t>(1, opts.numLevels);
			levels.reserve(n);
			for (std::size_t i = 0; i < n; ++i)
			{
				const double frac = static_cast<double>(i + 1) / static_cast<double>(n + 1);
				levels.push_back(minVal + ((maxVal - minVal) * frac));
			}
		}

		const double dx = opts.domainX.Span() / static_cast<double>(cols - 1);
		const double dy = opts.domainY.Span() / static_cast<double>(rows - 1);

		// Standard Marching Squares lookup table (edge indices: 0=bottom, 1=right, 2=top, 3=left)
		static constexpr std::array<std::array<int, 5>, 16> kTable { {
			{ -1, -1, -1, -1, -1 },
			{ 3, 0, -1, -1, -1 },
			{ 0, 1, -1, -1, -1 },
			{ 3, 1, -1, -1, -1 },
			{ 1, 2, -1, -1, -1 },
			{ 3, 2, 0, 1, -1 },
			{ 0, 2, -1, -1, -1 },
			{ 3, 2, -1, -1, -1 },
			{ 2, 3, -1, -1, -1 },
			{ 0, 2, -1, -1, -1 },
			{ 3, 0, 1, 2, -1 },
			{ 1, 2, -1, -1, -1 },
			{ 1, 3, -1, -1, -1 },
			{ 0, 1, -1, -1, -1 },
			{ 3, 0, -1, -1, -1 },
			{ -1, -1, -1, -1, -1 }
		} };

		result.reserve(levels.size());
		for (const double iso : levels)
		{
			ContourLevelData lvl {};
			lvl.level = iso;

			for (std::size_t r = 0; r + 1 < rows; ++r)
			{
				const double y0 = opts.domainY.min + (static_cast<double>(r) * dy);
				const double y1 = y0 + dy;
				for (std::size_t c = 0; c + 1 < cols; ++c)
				{
					const double x0 = opts.domainX.min + (static_cast<double>(c) * dx);
					const double x1 = x0 + dx;

					const double v0 = At(values, r, c, rowStride, colStride);
					const double v1 = At(values, r, c + 1, rowStride, colStride);
					const double v2 = At(values, r + 1, c + 1, rowStride, colStride);
					const double v3 = At(values, r + 1, c, rowStride, colStride);

					std::uint32_t mask = 0;
					if (v0 >= iso) { mask |= 1U; }
					if (v1 >= iso) { mask |= 2U; }
					if (v2 >= iso) { mask |= 4U; }
					if (v3 >= iso) { mask |= 8U; }

					const auto& edges = kTable[mask];
					if (edges[0] < 0)
					{
						continue;
					}

					const auto edgePoint = [&](const int edge) noexcept -> std::pair<double, double>
					{
						switch (edge)
						{
							case 0:
								return { x0 + (LerpT(v0, v1, iso) * dx), y0 };
							case 1:
								return { x1, y0 + (LerpT(v1, v2, iso) * dy) };
							case 2:
								return { x0 + (LerpT(v3, v2, iso) * dx), y1 };
							case 3:
								return { x0, y0 + (LerpT(v0, v3, iso) * dy) };
							default:
								return { x0, y0 };
						}
					};

					for (std::size_t k = 0; k < 4 && edges[k] >= 0; k += 2)
					{
						const auto [ax, ay] = edgePoint(edges[k]);
						const auto [bx, by] = edgePoint(edges[k + 1]);
						lvl.segments.push_back({ ax, ay, bx, by });
					}
				}
			}

			result.push_back(std::move(lvl));
		}

		return result;
	}

	void DrawStyledPolyline(
		const std::span<const double> xs,
		const std::span<const double> ys,
		const LineSpec& spec,
		const Color4 resolvedColor)
	{
		const std::size_t n = std::min(xs.size(), ys.size());
		if (n < 2 || spec.pattern == LinePattern::None)
		{
			return;
		}

		ImDrawList* dl = ImPlot::GetPlotDrawList();
		if (dl == nullptr)
		{
			return;
		}

		const ImU32 col = resolvedColor.WithAlpha(resolvedColor.a * spec.alpha).ToU32();
		ImPlot::PushPlotClipRect();

		// Pattern intervals (on, off, [on2, off2]) in pixels
		std::array<float, 4> pattern {};
		std::size_t patternLen = 2;
		switch (spec.pattern)
		{
			case LinePattern::Dashed:
				pattern = { spec.dashLength, spec.gapLength, 0.0f, 0.0f };
				patternLen = 2;
				break;
			case LinePattern::Dotted:
				pattern = { std::max(2.0f, spec.lineWidth * 1.1f), std::max(4.0f, spec.gapLength * 0.75f), 0.0f, 0.0f };
				patternLen = 2;
				break;
			case LinePattern::DashDot:
				pattern = { spec.dashLength, spec.gapLength * 0.7f, std::max(2.0f, spec.lineWidth * 1.1f), spec.gapLength * 0.7f };
				patternLen = 4;
				break;
			case LinePattern::Solid:
			case LinePattern::None:
			default:
				pattern = { 1e9f, 0.0f, 0.0f, 0.0f };
				patternLen = 2;
				break;
		}

		std::size_t patIdx = 0;
		float patRemaining = pattern[0];
		ImVec2 p0 = ImPlot::PlotToPixels(xs[0], ys[0]);

		for (std::size_t i = 1; i < n; ++i)
		{
			const ImVec2 p1 = ImPlot::PlotToPixels(xs[i], ys[i]);
			const float dx = p1.x - p0.x;
			const float dy = p1.y - p0.y;
			const float segLen = std::hypot(dx, dy);
			if (segLen <= 1e-4f)
			{
				p0 = p1;
				continue;
			}

			const float ux = dx / segLen;
			const float uy = dy / segLen;
			float cursor = 0.0f;

			while (cursor < segLen)
			{
				const float step = std::min(patRemaining, segLen - cursor);
				if ((patIdx % 2U) == 0U)
				{
					const ImVec2 a(p0.x + (ux * cursor), p0.y + (uy * cursor));
					const ImVec2 b(p0.x + (ux * (cursor + step)), p0.y + (uy * (cursor + step)));
					dl->AddLine(a, b, col, spec.lineWidth);
				}
				cursor += step;
				patRemaining -= step;
				if (patRemaining <= 1e-4f)
				{
					patIdx = (patIdx + 1U) % patternLen;
					patRemaining = pattern[patIdx];
				}
			}

			p0 = p1;
		}

		ImPlot::PopPlotClipRect();
	}

	void DrawContoursImPlot(
		const double* values,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t rowStride,
		const std::size_t colStride,
		const ContourOptions& opts)
	{
		if (values == nullptr || rows < 2 || cols < 2)
		{
			return;
		}

		ImDrawList* dl = ImPlot::GetPlotDrawList();
		if (dl == nullptr)
		{
			return;
		}
		RegisterDomainBounds("##ImVisContour", opts.domainX, opts.domainY);

		double minVal = std::numeric_limits<double>::max();
		double maxVal = std::numeric_limits<double>::lowest();
		for (std::size_t r = 0; r < rows; ++r)
		{
			for (std::size_t c = 0; c < cols; ++c)
			{
				const double v = At(values, r, c, rowStride, colStride);
				minVal = std::min(minVal, v);
				maxVal = std::max(maxVal, v);
			}
		}
		const double span = (maxVal - minVal) > 1e-12 ? (maxVal - minVal) : 1.0;

		ImPlot::PushPlotClipRect();

		// Optional filled band background (fast cell-quantized contourf)
		if (opts.filled)
		{
			const double dx = opts.domainX.Span() / static_cast<double>(cols - 1);
			const double dy = opts.domainY.Span() / static_cast<double>(rows - 1);
			const auto numBands = static_cast<double>(std::max<std::size_t>(2, opts.numLevels));

			for (std::size_t r = 0; r + 1 < rows; ++r)
			{
				const double y0 = opts.domainY.min + (static_cast<double>(r) * dy);
				const double y1 = y0 + dy;
				for (std::size_t c = 0; c + 1 < cols; ++c)
				{
					const double x0 = opts.domainX.min + (static_cast<double>(c) * dx);
					const double x1 = x0 + dx;
					const double avg = 0.25 * (At(values, r, c, rowStride, colStride)
											 + At(values, r, c + 1, rowStride, colStride)
											 + At(values, r + 1, c, rowStride, colStride)
											 + At(values, r + 1, c + 1, rowStride, colStride));
					const double rawT = std::clamp((avg - minVal) / span, 0.0, 1.0);
					const float quantT = static_cast<float>(std::floor(rawT * numBands) / numBands);
					const ImU32 fillCol = SampleColormap(opts.colormap, quantT).ToU32();
					const ImVec2 pMin = ImPlot::PlotToPixels(x0, y1);
					const ImVec2 pMax = ImPlot::PlotToPixels(x1, y0);
					dl->AddRectFilled(pMin, pMax, fillCol);
				}
			}
		}

		// Iso-contour lines (supports Solid, Dashed, Dotted, DashDot, and Matplotlib dashedNegative)
		const auto drawStyledSeg = [&](const ImVec2 p0, const ImVec2 p1, const ImU32 col, const LinePattern pat)
		{
			if (pat == LinePattern::Solid)
			{
				dl->AddLine(p0, p1, col, opts.lineWidth);
				return;
			}
			if (pat == LinePattern::None)
			{
				return;
			}
			const float dx = p1.x - p0.x;
			const float dy = p1.y - p0.y;
			const float segLen = std::hypot(dx, dy);
			if (segLen <= 1e-4f)
			{
				return;
			}
			std::array<float, 4> p {};
			std::size_t pLen = 2;
			if (pat == LinePattern::Dashed)
			{
				p = { 8.0f, 5.0f, 0.0f, 0.0f };
			}
			else if (pat == LinePattern::Dotted)
			{
				p = { 2.2f, 4.0f, 0.0f, 0.0f };
			}
			else
			{
				p = { 8.0f, 4.0f, 2.2f, 4.0f };
				pLen = 4;
			}
			const float ux = dx / segLen;
			const float uy = dy / segLen;
			float cursor = 0.0f;
			std::size_t idx = 0;
			while (cursor < segLen)
			{
				const float step = std::min(p[idx], segLen - cursor);
				if ((idx % 2U) == 0U)
				{
					dl->AddLine(ImVec2(p0.x + (ux * cursor), p0.y + (uy * cursor)), ImVec2(p0.x + (ux * (cursor + step)), p0.y + (uy * (cursor + step))), col, opts.lineWidth);
				}
				cursor += step;
				idx = (idx + 1U) % pLen;
			}
		};

		const auto contours = ExtractContoursHost(values, rows, cols, rowStride, colStride, opts);
		for (const auto& lvl : contours)
		{
			const float t = static_cast<float>(std::clamp((lvl.level - minVal) / span, 0.0, 1.0));
			const Color4 c = opts.color.has_value() ? *opts.color : SampleColormap(opts.colormap, t);
			const ImU32 col = c.ToU32();
			const LinePattern levelPat = (opts.dashedNegative && lvl.level < 0.0) ? LinePattern::Dashed : opts.pattern;

			for (const auto& seg : lvl.segments)
			{
				const ImVec2 p0 = ImPlot::PlotToPixels(seg.x0, seg.y0);
				const ImVec2 p1 = ImPlot::PlotToPixels(seg.x1, seg.y1);
				drawStyledSeg(p0, p1, col, levelPat);
			}

			if (opts.inlineLabels && !lvl.segments.empty())
			{
				const auto& mid = lvl.segments[lvl.segments.size() / 2];
				const ImVec2 p = ImPlot::PlotToPixels(0.5 * (mid.x0 + mid.x1), 0.5 * (mid.y0 + mid.y1));
				std::array<char, 32> buf {};
				std::snprintf(buf.data(), buf.size(), "%.2g", lvl.level);
				dl->AddText(p, col, buf.data());
			}
		}

		ImPlot::PopPlotClipRect();
	}

	void DrawQuiverImPlot(
		const double* uVals,
		const double* vVals,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t rowStride,
		const std::size_t colStride,
		const QuiverOptions& opts)
	{
		if (uVals == nullptr || vVals == nullptr || rows < 2 || cols < 2)
		{
			return;
		}

		ImDrawList* dl = ImPlot::GetPlotDrawList();
		if (dl == nullptr)
		{
			return;
		}
		RegisterDomainBounds("##ImVisQuiver", opts.domainX, opts.domainY);

		const std::size_t step = std::max<std::size_t>(1, opts.stride);
		double maxMag = 1e-12;
		for (std::size_t r = 0; r < rows; r += step)
		{
			for (std::size_t c = 0; c < cols; c += step)
			{
				const double u = At(uVals, r, c, rowStride, colStride);
				const double v = At(vVals, r, c, rowStride, colStride);
				maxMag = std::max(maxMag, std::hypot(u, v));
			}
		}

		const double dx = opts.domainX.Span() / static_cast<double>(cols - 1);
		const double dy = opts.domainY.Span() / static_cast<double>(rows - 1);
		const double cellScale = static_cast<double>(step) * std::min(dx, dy) * 0.85 * static_cast<double>(opts.scale) / maxMag;

		ImPlot::PushPlotClipRect();
		for (std::size_t r = 0; r < rows; r += step)
		{
			const double y = opts.domainY.min + (static_cast<double>(r) * dy);
			for (std::size_t c = 0; c < cols; c += step)
			{
				const double x = opts.domainX.min + (static_cast<double>(c) * dx);
				const double u = At(uVals, r, c, rowStride, colStride);
				const double v = At(vVals, r, c, rowStride, colStride);
				const double mag = std::hypot(u, v);
				if (mag <= 1e-12)
				{
					continue;
				}

				const ImVec2 p0 = ImPlot::PlotToPixels(x, y);
				const ImVec2 p1 = ImPlot::PlotToPixels(x + (u * cellScale), y + (v * cellScale));
				const float pdx = p1.x - p0.x;
				const float pdy = p1.y - p0.y;
				const float pLen = std::hypot(pdx, pdy);
				if (pLen <= 1.0f)
				{
					continue;
				}

				const float t = static_cast<float>(std::clamp(mag / maxMag, 0.0, 1.0));
				const ImU32 col = (opts.colorByMagnitude ? SampleColormap(opts.colormap, t) : opts.fixedColor).ToU32();
				dl->AddLine(p0, p1, col, opts.lineWidth);
				DrawArrowHead(dl, p1, ImVec2(pdx / pLen, pdy / pLen), std::min(opts.headSizePx, pLen * 0.45f), col);
			}
		}
		ImPlot::PopPlotClipRect();
	}

	void DrawStreamplotImPlot(
		const double* uVals,
		const double* vVals,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t rowStride,
		const std::size_t colStride,
		const StreamplotOptions& opts)
	{
		if (uVals == nullptr || vVals == nullptr || rows < 2 || cols < 2)
		{
			return;
		}

		ImDrawList* dl = ImPlot::GetPlotDrawList();
		if (dl == nullptr)
		{
			return;
		}
		RegisterDomainBounds("##ImVisStreamplot", opts.domainX, opts.domainY);

		double maxSpeed = 1e-12;
		for (std::size_t r = 0; r < rows; ++r)
		{
			for (std::size_t c = 0; c < cols; ++c)
			{
				const double u = At(uVals, r, c, rowStride, colStride);
				const double v = At(vVals, r, c, rowStride, colStride);
				maxSpeed = std::max(maxSpeed, std::hypot(u, v));
			}
		}

		const double spanX = opts.domainX.Span();
		const double spanY = opts.domainY.Span();
		const double h = opts.stepSize * std::min(spanX, spanY);

		const auto velAt = [&](const double x, const double y) noexcept -> std::pair<double, double>
		{
			const double uNorm = (x - opts.domainX.min) / spanX;
			const double vNorm = (y - opts.domainY.min) / spanY;
			return SampleBilinear(uVals, vVals, rows, cols, rowStride, colStride, uNorm, vNorm);
		};

		ImPlot::PushPlotClipRect();

		const std::size_t sxCount = std::max<std::size_t>(2, opts.seedGridX);
		const std::size_t syCount = std::max<std::size_t>(2, opts.seedGridY);

		for (std::size_t sy = 0; sy < syCount; ++sy)
		{
			const double seedY = opts.domainY.min + (spanY * (static_cast<double>(sy) + 0.5) / static_cast<double>(syCount));
			for (std::size_t sx = 0; sx < sxCount; ++sx)
			{
				const double seedX = opts.domainX.min + (spanX * (static_cast<double>(sx) + 0.5) / static_cast<double>(sxCount));

				double x = seedX;
				double y = seedY;
				ImVec2 prevPx = ImPlot::PlotToPixels(x, y);

				for (std::size_t step = 0; step < opts.maxSteps; ++step)
				{
					// RK4 step with normalized direction for smooth arc-length stepping
					const auto [u1, v1] = velAt(x, y);
					const double s1 = std::hypot(u1, v1);
					if (s1 <= 1e-9)
					{
						break;
					}
					const double k1x = u1 / s1;
					const double k1y = v1 / s1;

					const auto [u2, v2] = velAt(x + (0.5 * h * k1x), y + (0.5 * h * k1y));
					const double s2 = std::max(1e-9, std::hypot(u2, v2));
					const double k2x = u2 / s2;
					const double k2y = v2 / s2;

					const auto [u3, v3] = velAt(x + (0.5 * h * k2x), y + (0.5 * h * k2y));
					const double s3 = std::max(1e-9, std::hypot(u3, v3));
					const double k3x = u3 / s3;
					const double k3y = v3 / s3;

					const auto [u4, v4] = velAt(x + (h * k3x), y + (h * k3y));
					const double s4 = std::max(1e-9, std::hypot(u4, v4));
					const double k4x = u4 / s4;
					const double k4y = v4 / s4;

					const double nx = x + ((h / 6.0) * (k1x + (2.0 * k2x) + (2.0 * k3x) + k4x));
					const double ny = y + ((h / 6.0) * (k1y + (2.0 * k2y) + (2.0 * k3y) + k4y));

					if (nx < opts.domainX.min || nx > opts.domainX.max || ny < opts.domainY.min || ny > opts.domainY.max)
					{
						break;
					}

					const ImVec2 curPx = ImPlot::PlotToPixels(nx, ny);
					const float t = static_cast<float>(std::clamp(s1 / maxSpeed, 0.0, 1.0));
					const ImU32 col = (opts.colorBySpeed ? SampleColormap(opts.colormap, t) : opts.fixedColor).ToU32();
					dl->AddLine(prevPx, curPx, col, opts.lineWidth);

					if (opts.drawArrows && step == (opts.maxSteps / 3U))
					{
						const float pdx = curPx.x - prevPx.x;
						const float pdy = curPx.y - prevPx.y;
						const float pLen = std::hypot(pdx, pdy);
						if (pLen > 1e-3f)
						{
							DrawArrowHead(dl, curPx, ImVec2(pdx / pLen, pdy / pLen), 6.5f, col);
						}
					}

					x = nx;
					y = ny;
					prevPx = curPx;
				}
			}
		}

		ImPlot::PopPlotClipRect();
	}

	BoxPlotStats ComputeBoxPlotStats(const std::span<const double> samples)
	{
		BoxPlotStats stats {};
		if (samples.empty())
		{
			return stats;
		}
		std::vector<double> sorted(samples.begin(), samples.end());
		std::sort(sorted.begin(), sorted.end());

		const auto quantile = [&](const double q) noexcept -> double
		{
			const double pos = q * static_cast<double>(sorted.size() - 1);
			const auto idx = static_cast<std::size_t>(pos);
			const double frac = pos - static_cast<double>(idx);
			if (idx + 1 < sorted.size())
			{
				return sorted[idx] + ((sorted[idx + 1] - sorted[idx]) * frac);
			}
			return sorted[idx];
		};

		stats.q1 = quantile(0.25);
		stats.median = quantile(0.50);
		stats.q3 = quantile(0.75);
		const double iqr = stats.q3 - stats.q1;
		const double lowFence = stats.q1 - (1.5 * iqr);
		const double highFence = stats.q3 + (1.5 * iqr);

		stats.whiskerLow = stats.q1;
		stats.whiskerHigh = stats.q3;
		for (const double v : sorted)
		{
			if (v < lowFence || v > highFence)
			{
				stats.outliers.push_back(v);
			}
			else
			{
				stats.whiskerLow = std::min(stats.whiskerLow, v);
				stats.whiskerHigh = std::max(stats.whiskerHigh, v);
			}
		}
		return stats;
	}

	void DrawBoxPlotImPlot(const double xCenter, const std::span<const double> samples, const double width, const Color4 color, const float alpha)
	{
		if (samples.empty())
		{
			return;
		}
		ImDrawList* dl = ImPlot::GetPlotDrawList();
		if (dl == nullptr)
		{
			return;
		}
		const BoxPlotStats st = ComputeBoxPlotStats(samples);
		const double halfW = width * 0.5;

		double minY = st.whiskerLow;
		double maxY = st.whiskerHigh;
		for (const double o : st.outliers)
		{
			minY = std::min(minY, o);
			maxY = std::max(maxY, o);
		}
		RegisterDomainBounds("##ImVisBoxPlot", { xCenter - halfW, xCenter + halfW }, { minY, maxY });

		const ImU32 stroke = color.ToU32();
		const ImU32 fill = color.WithAlpha(color.a * alpha).ToU32();

		ImPlot::PushPlotClipRect();
		const ImVec2 boxTL = ImPlot::PlotToPixels(xCenter - halfW, st.q3);
		const ImVec2 boxBR = ImPlot::PlotToPixels(xCenter + halfW, st.q1);
		dl->AddRectFilled(boxTL, boxBR, fill);
		dl->AddRect(boxTL, boxBR, stroke, 0.0f, 0, 1.8f);

		// Median line
		dl->AddLine(ImPlot::PlotToPixels(xCenter - halfW, st.median), ImPlot::PlotToPixels(xCenter + halfW, st.median), stroke, 2.5f);

		// Whiskers + caps
		const double capW = halfW * 0.5;
		dl->AddLine(ImPlot::PlotToPixels(xCenter, st.q3), ImPlot::PlotToPixels(xCenter, st.whiskerHigh), stroke, 1.5f);
		dl->AddLine(ImPlot::PlotToPixels(xCenter - capW, st.whiskerHigh), ImPlot::PlotToPixels(xCenter + capW, st.whiskerHigh), stroke, 1.5f);
		dl->AddLine(ImPlot::PlotToPixels(xCenter, st.q1), ImPlot::PlotToPixels(xCenter, st.whiskerLow), stroke, 1.5f);
		dl->AddLine(ImPlot::PlotToPixels(xCenter - capW, st.whiskerLow), ImPlot::PlotToPixels(xCenter + capW, st.whiskerLow), stroke, 1.5f);

		// Outliers
		for (const double o : st.outliers)
		{
			dl->AddCircle(ImPlot::PlotToPixels(xCenter, o), 3.2f, stroke, 12, 1.4f);
		}
		ImPlot::PopPlotClipRect();
	}

	void DrawViolinPlotImPlot(const double xCenter, const std::span<const double> samples, const double halfWidth, const Color4 color, const float alpha)
	{
		if (samples.size() < 2)
		{
			return;
		}
		ImDrawList* dl = ImPlot::GetPlotDrawList();
		if (dl == nullptr)
		{
			return;
		}

		double minV = samples[0];
		double maxV = samples[0];
		double mean = 0.0;
		for (const double v : samples)
		{
			minV = std::min(minV, v);
			maxV = std::max(maxV, v);
			mean += v;
		}
		mean /= static_cast<double>(samples.size());

		double var = 0.0;
		for (const double v : samples)
		{
			const double d = v - mean;
			var += d * d;
		}
		const double stdDev = std::max(1e-6, std::sqrt(var / static_cast<double>(samples.size())));
		// Silverman's rule of thumb bandwidth
		const double bandwidth = 1.06 * stdDev * std::pow(static_cast<double>(samples.size()), -0.2);

		constexpr std::size_t kBins = 48;
		const double pad = 1.5 * bandwidth;
		const double yMin = minV - pad;
		const double yMax = maxV + pad;
		RegisterDomainBounds("##ImVisViolinPlot", { xCenter - halfWidth, xCenter + halfWidth }, { yMin, yMax });

		std::array<double, kBins> ys {};
		std::array<double, kBins> dens {};
		double maxDens = 1e-12;
		const double invBw = 1.0 / bandwidth;

		for (std::size_t i = 0; i < kBins; ++i)
		{
			const double y = yMin + ((yMax - yMin) * static_cast<double>(i) / static_cast<double>(kBins - 1));
			ys[i] = y;
			double sum = 0.0;
			for (const double s : samples)
			{
				const double u = (y - s) * invBw;
				sum += std::exp(-0.5 * u * u);
			}
			dens[i] = sum;
			maxDens = std::max(maxDens, sum);
		}

		const ImU32 stroke = color.ToU32();
		const ImU32 fill = color.WithAlpha(color.a * alpha).ToU32();

		ImPlot::PushPlotClipRect();
		for (std::size_t i = 0; i + 1 < kBins; ++i)
		{
			const double w0 = halfWidth * (dens[i] / maxDens);
			const double w1 = halfWidth * (dens[i + 1] / maxDens);
			const ImVec2 l0 = ImPlot::PlotToPixels(xCenter - w0, ys[i]);
			const ImVec2 r0 = ImPlot::PlotToPixels(xCenter + w0, ys[i]);
			const ImVec2 r1 = ImPlot::PlotToPixels(xCenter + w1, ys[i + 1]);
			const ImVec2 l1 = ImPlot::PlotToPixels(xCenter - w1, ys[i + 1]);
			dl->AddQuadFilled(l0, r0, r1, l1, fill);
			dl->AddLine(l0, l1, stroke, 1.5f);
			dl->AddLine(r0, r1, stroke, 1.5f);
		}
		ImPlot::PopPlotClipRect();
	}

	void DrawPolarGridImPlot(const double maxRadius, const int radialRings, const int angleStepDeg)
	{
		ImDrawList* dl = ImPlot::GetPlotDrawList();
		if (dl == nullptr || maxRadius <= 0.0)
		{
			return;
		}
		RegisterDomainBounds("##ImVisPolarGrid", { -maxRadius * 1.12, maxRadius * 1.12 }, { -maxRadius * 1.12, maxRadius * 1.12 });

		const ImU32 gridCol = Color4 { 0.6f, 0.65f, 0.72f, 0.35f }.ToU32();
		const ImU32 textCol = Color4 { 0.78f, 0.82f, 0.88f, 0.85f }.ToU32();

		ImPlot::PushPlotClipRect();
		const int rings = std::max(1, radialRings);
		constexpr int kSegs = 72;
		constexpr double kTwoPi = 6.28318530717958647692;
		for (int r = 1; r <= rings; ++r)
		{
			const double rad = maxRadius * static_cast<double>(r) / static_cast<double>(rings);
			ImVec2 prev = ImPlot::PlotToPixels(rad, 0.0);
			for (int s = 1; s <= kSegs; ++s)
			{
				const double ang = (kTwoPi * static_cast<double>(s)) / static_cast<double>(kSegs);
				const ImVec2 cur = ImPlot::PlotToPixels(rad * std::cos(ang), rad * std::sin(ang));
				dl->AddLine(prev, cur, gridCol, 1.0f);
				prev = cur;
			}
		}

		const int step = std::max(15, angleStepDeg);
		const ImVec2 centerPx = ImPlot::PlotToPixels(0.0, 0.0);
		for (int deg = 0; deg < 360; deg += step)
		{
			const double rad = static_cast<double>(deg) * (3.14159265358979323846 / 180.0);
			const double cx = std::cos(rad);
			const double sy = std::sin(rad);
			dl->AddLine(centerPx, ImPlot::PlotToPixels(maxRadius * cx, maxRadius * sy), gridCol, 1.0f);
			const ImVec2 lblPos = ImPlot::PlotToPixels(maxRadius * 1.08 * cx, maxRadius * 1.08 * sy);
			std::array<char, 16> buf {};
			std::snprintf(buf.data(), buf.size(), "%d deg", deg);
			dl->AddText(ImVec2(lblPos.x - 14.0f, lblPos.y - 6.0f), textCol, buf.data());
		}
		ImPlot::PopPlotClipRect();
	}

	HexbinResult ComputeHexbinHost(const std::span<const double> xs, const std::span<const double> ys, const std::size_t gridSize)
	{
		HexbinResult res {};
		const std::size_t n = std::min(xs.size(), ys.size());
		if (n == 0)
		{
			return res;
		}

		double minX = xs[0];
		double maxX = xs[0];
		double minY = ys[0];
		double maxY = ys[0];
		for (std::size_t i = 1; i < n; ++i)
		{
			minX = std::min(minX, xs[i]);
			maxX = std::max(maxX, xs[i]);
			minY = std::min(minY, ys[i]);
			maxY = std::max(maxY, ys[i]);
		}
		const double spanX = (maxX - minX) > 1e-9 ? (maxX - minX) : 1.0;
		const double spanY = (maxY - minY) > 1e-9 ? (maxY - minY) : 1.0;
		res.domainX = { minX, maxX };
		res.domainY = { minY, maxY };

		const double gs = static_cast<double>(std::max<std::size_t>(4, gridSize));
		constexpr double kSqrt3 = 1.7320508075688772935;
		const double rx = spanX / (gs * kSqrt3);
		const double ry = spanY / (gs * 1.5);
		res.hexRadiusX = rx;
		res.hexRadiusY = ry;

		// Pointy-top hex binning in normalized (rx, ry) coordinates
		std::unordered_map<std::int64_t, std::size_t> counts;
		counts.reserve(n / 2 + 16);

		const auto packKey = [](const std::int32_t q, const std::int32_t r) noexcept -> std::int64_t
		{
			return (static_cast<std::int64_t>(q) << 32) | static_cast<std::uint32_t>(r);
		};

		for (std::size_t i = 0; i < n; ++i)
		{
			const double px = (xs[i] - minX) / rx;
			const double py = (ys[i] - minY) / ry;

			// Convert to fractional axial coordinates (q, r)
			const double qf = ((kSqrt3 / 3.0) * px) - ((1.0 / 3.0) * py);
			const double rf = (2.0 / 3.0) * py;
			const double sf = -qf - rf;

			double rq = std::round(qf);
			double rr = std::round(rf);
			const double rs = std::round(sf);

			const double dq = std::abs(rq - qf);
			const double dr = std::abs(rr - rf);
			const double ds = std::abs(rs - sf);

			if (dq > dr && dq > ds)
			{
				rq = -rr - rs;
			}
			else if (dr > ds)
			{
				rr = -rq - rs;
			}

			const auto qInt = static_cast<std::int32_t>(rq);
			const auto rInt = static_cast<std::int32_t>(rr);
			const std::size_t cnt = ++counts[packKey(qInt, rInt)];
			res.maxCount = std::max(res.maxCount, cnt);
		}

		res.cells.reserve(counts.size());
		for (const auto& [key, cnt] : counts)
		{
			const auto q = static_cast<std::int32_t>(key >> 32);
			const auto r = static_cast<std::int32_t>(key & 0xFFFFFFFFLL);
			const double cx = minX + (rx * kSqrt3 * (static_cast<double>(q) + (0.5 * static_cast<double>(r))));
			const double cy = minY + (ry * 1.5 * static_cast<double>(r));
			res.cells.push_back({ cx, cy, cnt });
		}

		return res;
	}

	void DrawHexbinImPlot(const std::span<const double> xs, const std::span<const double> ys, const HexbinOptions& opts)
	{
		const HexbinResult hb = ComputeHexbinHost(xs, ys, opts.gridSize);
		if (hb.cells.empty() || hb.maxCount == 0)
		{
			return;
		}
		ImDrawList* dl = ImPlot::GetPlotDrawList();
		if (dl == nullptr)
		{
			return;
		}

		RegisterDomainBounds("##ImVisHexbin", { hb.domainX.min - hb.hexRadiusX, hb.domainX.max + hb.hexRadiusX }, { hb.domainY.min - hb.hexRadiusY, hb.domainY.max + hb.hexRadiusY });

		constexpr std::array<double, 6> kCos { 0.0, 0.8660254037844386, 0.8660254037844386, 0.0, -0.8660254037844386, -0.8660254037844386 };
		constexpr std::array<double, 6> kSin { 1.0, 0.5, -0.5, -1.0, -0.5, 0.5 };
		const ImU32 edgeCol = opts.edgeColor.ToU32();
		const double invMax = 1.0 / static_cast<double>(hb.maxCount);

		ImPlot::PushPlotClipRect();
		for (const auto& cell : hb.cells)
		{
			std::array<ImVec2, 6> poly {};
			for (std::size_t k = 0; k < 6; ++k)
			{
				poly[k] = ImPlot::PlotToPixels(cell.centerX + (hb.hexRadiusX * kCos[k]), cell.centerY + (hb.hexRadiusY * kSin[k]));
			}
			const float t = static_cast<float>(std::clamp(static_cast<double>(cell.count) * invMax, 0.0, 1.0));
			const ImU32 fillCol = SampleColormap(opts.colormap, t).ToU32();
			dl->AddConvexPolyFilled(poly.data(), 6, fillCol);
			if (opts.showEdges)
			{
				dl->AddPolyline(poly.data(), 6, edgeCol, ImDrawFlags_Closed, 1.0f);
			}
		}
		ImPlot::PopPlotClipRect();
	}
}	 // namespace ImVis::Detail2D
