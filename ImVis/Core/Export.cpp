#include "ImVis/Core/Export.h"
#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/TexMath.h"
#include "ImVis/Core/Theme.h"
#include "ImVis/Gpu/GlLoader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <limits>
#include <sstream>
#include <vector>

namespace ImVis
{
	namespace
	{
		void AppendBe32(std::vector<std::uint8_t>& out, const std::uint32_t v)
		{
			const std::array<std::uint8_t, 4> bytes {
				static_cast<std::uint8_t>((v >> 24U) & 0xFFU),
				static_cast<std::uint8_t>((v >> 16U) & 0xFFU),
				static_cast<std::uint8_t>((v >> 8U) & 0xFFU),
				static_cast<std::uint8_t>(v & 0xFFU)
			};
			out.insert(out.end(), bytes.begin(), bytes.end());
		}

		[[nodiscard]] std::uint32_t ComputeCrc32(const std::span<const std::uint8_t> data) noexcept
		{
			std::uint32_t crc = 0xFFFFFFFFU;
			for (const std::uint8_t byte : data)
			{
				crc ^= static_cast<std::uint32_t>(byte);
				for (int bit = 0; bit < 8; ++bit)
				{
					const std::uint32_t mask = (crc & 1U) != 0U ? 0xEDB88320U : 0U;
					crc = (crc >> 1U) ^ mask;
				}
			}
			return ~crc;
		}

		[[nodiscard]] std::uint32_t ComputeAdler32(const std::span<const std::uint8_t> data) noexcept
		{
			std::uint32_t a = 1;
			std::uint32_t b = 0;
			constexpr std::uint32_t kMod = 65521U;
			for (const std::uint8_t byte : data)
			{
				a = (a + byte) % kMod;
				b = (b + a) % kMod;
			}
			return (b << 16U) | a;
		}

		void AppendChunk(std::vector<std::uint8_t>& out, const std::array<char, 4>& type, const std::span<const std::uint8_t> payload)
		{
			std::vector<std::uint8_t> block;
			block.reserve(payload.size() + 12U);
			AppendBe32(block, static_cast<std::uint32_t>(payload.size()));
			const std::size_t crcStart = block.size();
			for (const char c : type)
			{
				block.push_back(static_cast<std::uint8_t>(c));
			}
			block.insert(block.end(), payload.begin(), payload.end());
			const std::uint32_t crc = ComputeCrc32(std::span<const std::uint8_t>(block.data() + crcStart, block.size() - crcStart));
			AppendBe32(block, crc);
			out.insert(out.end(), block.begin(), block.end());
		}
	}	 // namespace

	bool WritePngRgba(const std::filesystem::path& path, const int width, const int height, const std::span<const std::uint8_t> rgbaPixels)
	{
		if (width <= 0 || height <= 0)
		{
			return false;
		}
		const auto w = static_cast<std::size_t>(width);
		const auto h = static_cast<std::size_t>(height);
		if (rgbaPixels.size() < w * h * 4U)
		{
			return false;
		}

		// Build raw filtered scanlines (filter type 0 = None per row)
		const std::size_t rowBytes = (w * 4U) + 1U;
		std::vector<std::uint8_t> raw(rowBytes * h);
		for (std::size_t y = 0; y < h; ++y)
		{
			raw[y * rowBytes] = 0U;
			const std::size_t srcOff = y * w * 4U;
			const std::size_t dstOff = (y * rowBytes) + 1U;
			for (std::size_t x = 0; x < w * 4U; ++x)
			{
				raw[dstOff + x] = rgbaPixels[srcOff + x];
			}
		}

		// Wrap raw scanlines in valid RFC 1950 zlib stream using stored (uncompressed) DEFLATE blocks
		std::vector<std::uint8_t> zlibStream;
		zlibStream.reserve(raw.size() + (raw.size() / 65535U) * 5U + 16U);
		zlibStream.push_back(0x78U); // CMF: deflate, 32K window
		zlibStream.push_back(0x01U); // FLG: no dict, check bits valid (0x7801 % 31 == 0)

		std::size_t offset = 0;
		while (offset < raw.size())
		{
			const std::size_t chunkLen = std::min<std::size_t>(65535U, raw.size() - offset);
			const bool isFinal = (offset + chunkLen) >= raw.size();
			zlibStream.push_back(isFinal ? 0x01U : 0x00U);
			const auto len16 = static_cast<std::uint16_t>(chunkLen);
			const auto nlen16 = static_cast<std::uint16_t>(~len16);
			zlibStream.push_back(static_cast<std::uint8_t>(len16 & 0xFFU));
			zlibStream.push_back(static_cast<std::uint8_t>((len16 >> 8U) & 0xFFU));
			zlibStream.push_back(static_cast<std::uint8_t>(nlen16 & 0xFFU));
			zlibStream.push_back(static_cast<std::uint8_t>((nlen16 >> 8U) & 0xFFU));
			zlibStream.insert(zlibStream.end(), raw.begin() + static_cast<std::ptrdiff_t>(offset),
							  raw.begin() + static_cast<std::ptrdiff_t>(offset + chunkLen));
			offset += chunkLen;
		}
		AppendBe32(zlibStream, ComputeAdler32(raw));

		// Assemble PNG file
		std::vector<std::uint8_t> png;
		png.reserve(zlibStream.size() + 64U);
		static constexpr std::array<std::uint8_t, 8> kSig { 0x89U, 'P', 'N', 'G', 0x0DU, 0x0AU, 0x1AU, 0x0AU };
		png.insert(png.end(), kSig.begin(), kSig.end());

		std::vector<std::uint8_t> ihdr;
		ihdr.reserve(13);
		AppendBe32(ihdr, static_cast<std::uint32_t>(w));
		AppendBe32(ihdr, static_cast<std::uint32_t>(h));
		ihdr.push_back(8U); // bit depth
		ihdr.push_back(6U); // color type RGBA
		ihdr.push_back(0U); // compression
		ihdr.push_back(0U); // filter
		ihdr.push_back(0U); // interlace
		AppendChunk(png, { 'I', 'H', 'D', 'R' }, ihdr);
		AppendChunk(png, { 'I', 'D', 'A', 'T' }, zlibStream);
		AppendChunk(png, { 'I', 'E', 'N', 'D' }, {});

		std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
		if (!ofs.is_open())
		{
			return false;
		}
		// Writing raw bytes to std::ofstream requires const char* pointer.
		// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
		ofs.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
		return ofs.good();
	}

	bool SaveFig(const std::filesystem::path& path, const int x, const int y, const int width, const int height)
	{
		if (!Gpu::IsGlLoaded() || Gpu::Gl().ReadPixels == nullptr || width <= 0 || height <= 0)
		{
			return false;
		}
		const auto w = static_cast<std::size_t>(width);
		const auto h = static_cast<std::size_t>(height);
		std::vector<std::uint8_t> bottomUp(w * h * 4U);
		Gpu::Gl().ReadPixels(x, y, width, height, Gpu::GlRgba, Gpu::GlUnsignedByte, bottomUp.data());

		// Flip vertically from OpenGL bottom-left origin to PNG top-left origin
		std::vector<std::uint8_t> topDown(w * h * 4U);
		const std::size_t rowBytes = w * 4U;
		for (std::size_t row = 0; row < h; ++row)
		{
			const std::size_t srcRow = (h - 1U - row) * rowBytes;
			const std::size_t dstRow = row * rowBytes;
			for (std::size_t b = 0; b < rowBytes; ++b)
			{
				topDown[dstRow + b] = bottomUp[srcRow + b];
			}
		}
		return WritePngRgba(path, width, height, topDown);
	}

	bool SaveFig(const std::filesystem::path& path, const int width, const int height)
	{
		return SaveFig(path, 0, 0, width, height);
	}

	namespace
	{
		[[nodiscard]] std::string EscapeXml(const std::string_view text)
		{
			std::string out;
			out.reserve(text.size());
			for (const char c : text)
			{
				switch (c)
				{
					case '&': out.append("&amp;"); break;
					case '<': out.append("&lt;"); break;
					case '>': out.append("&gt;"); break;
					case '"': out.append("&quot;"); break;
					default: out.push_back(c); break;
				}
			}
			return out;
		}

		[[nodiscard]] std::string ToSvgHex(const Color4 c)
		{
			const auto clampU8 = [](const float v) noexcept -> unsigned int
			{
				return static_cast<unsigned int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
			};
			std::array<char, 16> buf {};
			std::snprintf(buf.data(), buf.size(), "#%02X%02X%02X", clampU8(c.r), clampU8(c.g), clampU8(c.b));
			return std::string(buf.data());
		}

		[[nodiscard]] std::string_view ToSvgDashArray(const LinePattern pat) noexcept
		{
			switch (pat)
			{
				case LinePattern::Dashed: return "8,5";
				case LinePattern::Dotted: return "2,4";
				case LinePattern::DashDot: return "8,4,2,4";
				case LinePattern::Solid:
				case LinePattern::None:
				default: return {};
			}
		}
	}	 // namespace

	SvgPlot2D::SvgPlot2D(const int widthPx, const int heightPx) noexcept
		: _width(std::max(120, widthPx))
		, _height(std::max(100, heightPx))
	{
	}

	SvgPlot2D& SvgPlot2D::Title(const std::string_view title)
	{
		_title = FormatTex(title);
		return *this;
	}

	SvgPlot2D& SvgPlot2D::XLabel(const std::string_view label)
	{
		_xLabel = FormatTex(label);
		return *this;
	}

	SvgPlot2D& SvgPlot2D::YLabel(const std::string_view label)
	{
		_yLabel = FormatTex(label);
		return *this;
	}

	SvgPlot2D& SvgPlot2D::XLim(const double minVal, const double maxVal) noexcept
	{
		_xLim = RangeD { minVal, maxVal };
		return *this;
	}

	SvgPlot2D& SvgPlot2D::YLim(const double minVal, const double maxVal) noexcept
	{
		_yLim = RangeD { minVal, maxVal };
		return *this;
	}

	SvgPlot2D& SvgPlot2D::Background(const Color4 bg, const Color4 fg) noexcept
	{
		_bg = bg;
		_fg = fg;
		return *this;
	}

	SvgPlot2D& SvgPlot2D::Plot(const std::span<const double> xs, const std::span<const double> ys, const LineSpec& spec)
	{
		const std::size_t n = std::min(xs.size(), ys.size());
		if (n == 0)
		{
			return *this;
		}
		const Color4 col = spec.color.has_value() ? *spec.color : GetCycleColor(ColorCycle::MatplotlibTab10, _series.size());
		_series.push_back({
			.xs = std::vector<double>(xs.begin(), xs.begin() + static_cast<std::ptrdiff_t>(n)),
			.ys = std::vector<double>(ys.begin(), ys.begin() + static_cast<std::ptrdiff_t>(n)),
			.spec = spec,
			.color = col
		});
		return *this;
	}

	SvgPlot2D& SvgPlot2D::Plot(const std::span<const double> xs, const std::span<const double> ys, const std::string_view fmt, LineSpec spec)
	{
		return Plot(xs, ys, ParseFormatSpec(fmt, spec));
	}

	SvgPlot2D& SvgPlot2D::Scatter(const std::span<const double> xs, const std::span<const double> ys, LineSpec spec)
	{
		spec.pattern = LinePattern::None;
		if (spec.marker == MarkerStyle::None)
		{
			spec.marker = MarkerStyle::Circle;
		}
		return Plot(xs, ys, spec);
	}

	SvgPlot2D& SvgPlot2D::FillBetween(const std::span<const double> xs, const std::span<const double> y1, const std::span<const double> y2, const Color4 color, const float alpha)
	{
		const std::size_t n = std::min({ xs.size(), y1.size(), y2.size() });
		if (n < 2)
		{
			return *this;
		}
		_fills.push_back({
			.xs = std::vector<double>(xs.begin(), xs.begin() + static_cast<std::ptrdiff_t>(n)),
			.y1 = std::vector<double>(y1.begin(), y1.begin() + static_cast<std::ptrdiff_t>(n)),
			.y2 = std::vector<double>(y2.begin(), y2.begin() + static_cast<std::ptrdiff_t>(n)),
			.color = color,
			.alpha = alpha
		});
		return *this;
	}

	std::string SvgPlot2D::ToSvgString() const
	{
		double xMin = std::numeric_limits<double>::max();
		double xMax = std::numeric_limits<double>::lowest();
		double yMin = std::numeric_limits<double>::max();
		double yMax = std::numeric_limits<double>::lowest();
		for (const auto& s : _series)
		{
			for (const double x : s.xs) { xMin = std::min(xMin, x); xMax = std::max(xMax, x); }
			for (const double y : s.ys) { yMin = std::min(yMin, y); yMax = std::max(yMax, y); }
		}
		for (const auto& f : _fills)
		{
			for (const double x : f.xs) { xMin = std::min(xMin, x); xMax = std::max(xMax, x); }
			for (const double y : f.y1) { yMin = std::min(yMin, y); yMax = std::max(yMax, y); }
			for (const double y : f.y2) { yMin = std::min(yMin, y); yMax = std::max(yMax, y); }
		}
		if (xMin >= xMax) { xMin = 0.0; xMax = 1.0; }
		if (yMin >= yMax) { yMin = 0.0; yMax = 1.0; }
		const RangeD xr = _xLim.value_or(RangeD { xMin, xMax });
		const RangeD yr = _yLim.value_or(RangeD { yMin, yMax });
		const double xSpan = std::abs(xr.Span()) > 1e-12 ? xr.Span() : 1.0;
		const double ySpan = std::abs(yr.Span()) > 1e-12 ? yr.Span() : 1.0;

		const double padL = 72.0;
		const double padR = 28.0;
		const double padT = _title.empty() ? 24.0 : 44.0;
		const double padB = 56.0;
		const double plotW = std::max(40.0, static_cast<double>(_width) - padL - padR);
		const double plotH = std::max(40.0, static_cast<double>(_height) - padT - padB);

		const auto mapX = [&](const double x) noexcept -> double
		{
			return padL + (((x - xr.min) / xSpan) * plotW);
		};
		const auto mapY = [&](const double y) noexcept -> double
		{
			return padT + plotH - (((y - yr.min) / ySpan) * plotH);
		};

		const std::string bgHex = ToSvgHex(_bg);
		const std::string fgHex = ToSvgHex(_fg);

		std::ostringstream oss;
		oss << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
		oss << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << _width << "\" height=\"" << _height
			<< "\" viewBox=\"0 0 " << _width << " " << _height << "\">\n";
		oss << "  <defs><clipPath id=\"plotClip\"><rect x=\"" << padL << "\" y=\"" << padT
			<< "\" width=\"" << plotW << "\" height=\"" << plotH << "\"/></clipPath></defs>\n";
		oss << "  <rect width=\"100%\" height=\"100%\" fill=\"" << bgHex << "\"/>\n";

		// Grid & Ticks
		constexpr int kTicks = 5;
		for (int i = 0; i < kTicks; ++i)
		{
			const double frac = static_cast<double>(i) / static_cast<double>(kTicks - 1);
			const double px = padL + (frac * plotW);
			const double py = padT + plotH - (frac * plotH);
			const double xv = xr.min + (frac * xSpan);
			const double yv = yr.min + (frac * ySpan);
			std::array<char, 24> bufX {}, bufY {};
			std::snprintf(bufX.data(), bufX.size(), "%.3g", xv);
			std::snprintf(bufY.data(), bufY.size(), "%.3g", yv);

			oss << "  <line x1=\"" << px << "\" y1=\"" << padT << "\" x2=\"" << px << "\" y2=\"" << (padT + plotH)
				<< "\" stroke=\"" << fgHex << "\" stroke-opacity=\"0.15\" stroke-width=\"1\"/>\n";
			oss << "  <line x1=\"" << padL << "\" y1=\"" << py << "\" x2=\"" << (padL + plotW) << "\" y2=\"" << py
				<< "\" stroke=\"" << fgHex << "\" stroke-opacity=\"0.15\" stroke-width=\"1\"/>\n";
			oss << "  <text x=\"" << px << "\" y=\"" << (padT + plotH + 18.0)
				<< "\" text-anchor=\"middle\" font-family=\"sans-serif\" font-size=\"11\" fill=\"" << fgHex << "\">" << bufX.data() << "</text>\n";
			oss << "  <text x=\"" << (padL - 8.0) << "\" y=\"" << (py + 4.0)
				<< "\" text-anchor=\"end\" font-family=\"sans-serif\" font-size=\"11\" fill=\"" << fgHex << "\">" << bufY.data() << "</text>\n";
		}

		// Clipped data group
		oss << "  <g clip-path=\"url(#plotClip)\">\n";
		for (const auto& f : _fills)
		{
			oss << "    <polygon fill=\"" << ToSvgHex(f.color) << "\" fill-opacity=\"" << f.alpha << "\" stroke=\"none\" points=\"";
			for (std::size_t i = 0; i < f.xs.size(); ++i)
			{
				oss << mapX(f.xs[i]) << "," << mapY(f.y1[i]) << " ";
			}
			for (std::size_t i = f.xs.size(); i > 0; --i)
			{
				oss << mapX(f.xs[i - 1U]) << "," << mapY(f.y2[i - 1U]) << " ";
			}
			oss << "\"/>\n";
		}

		for (const auto& s : _series)
		{
			const std::string hex = ToSvgHex(s.color);
			if (s.spec.pattern != LinePattern::None && s.xs.size() >= 2)
			{
				const std::string_view dash = ToSvgDashArray(s.spec.pattern);
				oss << "    <polyline fill=\"none\" stroke=\"" << hex << "\" stroke-width=\"" << s.spec.lineWidth
					<< "\" stroke-opacity=\"" << (s.color.a * s.spec.alpha) << "\"";
				if (!dash.empty())
				{
					oss << " stroke-dasharray=\"" << dash << "\"";
				}
				oss << " points=\"";
				for (std::size_t i = 0; i < s.xs.size(); ++i)
				{
					oss << mapX(s.xs[i]) << "," << mapY(s.ys[i]) << " ";
				}
				oss << "\"/>\n";
			}
			if (s.spec.marker != MarkerStyle::None)
			{
				const double r = static_cast<double>(s.spec.markerSize) * 0.75;
				for (std::size_t i = 0; i < s.xs.size(); ++i)
				{
					const double cx = mapX(s.xs[i]);
					const double cy = mapY(s.ys[i]);
					if (s.spec.marker == MarkerStyle::Square)
					{
						oss << "    <rect x=\"" << (cx - r) << "\" y=\"" << (cy - r) << "\" width=\"" << (2.0 * r)
							<< "\" height=\"" << (2.0 * r) << "\" fill=\"" << hex << "\"/>\n";
					}
					else
					{
						oss << "    <circle cx=\"" << cx << "\" cy=\"" << cy << "\" r=\"" << r << "\" fill=\"" << hex << "\"/>\n";
					}
				}
			}
		}
		oss << "  </g>\n";

		// Plot frame
		oss << "  <rect x=\"" << padL << "\" y=\"" << padT << "\" width=\"" << plotW << "\" height=\"" << plotH
			<< "\" fill=\"none\" stroke=\"" << fgHex << "\" stroke-width=\"1.2\"/>\n";

		// Title & Axis Labels
		if (!_title.empty())
		{
			oss << "  <text x=\"" << (padL + (plotW * 0.5)) << "\" y=\"26\" text-anchor=\"middle\" font-family=\"sans-serif\" font-size=\"15\" font-weight=\"bold\" fill=\""
				<< fgHex << "\">" << EscapeXml(_title) << "</text>\n";
		}
		if (!_xLabel.empty())
		{
			oss << "  <text x=\"" << (padL + (plotW * 0.5)) << "\" y=\"" << (_height - 14)
				<< "\" text-anchor=\"middle\" font-family=\"sans-serif\" font-size=\"13\" fill=\"" << fgHex << "\">" << EscapeXml(_xLabel) << "</text>\n";
		}
		if (!_yLabel.empty())
		{
			const double cy = padT + (plotH * 0.5);
			oss << "  <text x=\"18\" y=\"" << cy << "\" transform=\"rotate(-90 18 " << cy
				<< ")\" text-anchor=\"middle\" font-family=\"sans-serif\" font-size=\"13\" fill=\"" << fgHex << "\">" << EscapeXml(_yLabel) << "</text>\n";
		}

		// Legend (top-right inside plot)
		std::vector<std::size_t> labeledIdx;
		for (std::size_t i = 0; i < _series.size(); ++i)
		{
			if (!_series[i].spec.label.empty())
			{
				labeledIdx.push_back(i);
			}
		}
		if (!labeledIdx.empty())
		{
			const double legW = 140.0;
			const double legH = 12.0 + (18.0 * static_cast<double>(labeledIdx.size()));
			const double legX = padL + plotW - legW - 10.0;
			const double legY = padT + 10.0;
			oss << "  <rect x=\"" << legX << "\" y=\"" << legY << "\" width=\"" << legW << "\" height=\"" << legH
				<< "\" rx=\"4\" fill=\"" << bgHex << "\" fill-opacity=\"0.88\" stroke=\"" << fgHex << "\" stroke-opacity=\"0.35\"/>\n";
			for (std::size_t k = 0; k < labeledIdx.size(); ++k)
			{
				const auto& s = _series[labeledIdx[k]];
				const double ly = legY + 16.0 + (18.0 * static_cast<double>(k));
				const std::string_view dash = ToSvgDashArray(s.spec.pattern);
				oss << "  <line x1=\"" << (legX + 10.0) << "\" y1=\"" << ly << "\" x2=\"" << (legX + 34.0) << "\" y2=\"" << ly
					<< "\" stroke=\"" << ToSvgHex(s.color) << "\" stroke-width=\"2.2\"";
				if (!dash.empty()) { oss << " stroke-dasharray=\"" << dash << "\""; }
				oss << "/>\n";
				oss << "  <text x=\"" << (legX + 42.0) << "\" y=\"" << (ly + 4.0)
					<< "\" font-family=\"sans-serif\" font-size=\"11\" fill=\"" << fgHex << "\">"
					<< EscapeXml(FormatTex(s.spec.label)) << "</text>\n";
			}
		}

		oss << "</svg>\n";
		return oss.str();
	}

	bool SvgPlot2D::Save(const std::filesystem::path& path) const
	{
		std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
		if (!ofs.is_open())
		{
			return false;
		}
		const std::string svg = ToSvgString();
		ofs.write(svg.data(), static_cast<std::streamsize>(svg.size()));
		return ofs.good();
	}
}	 // namespace ImVis
