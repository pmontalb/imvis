#pragma once

#include "ImVis/Core/Types.h"

#include <cstdint>
#include <optional>
#include <string_view>

namespace ImVis
{
	enum class LinePattern : std::uint8_t
	{
		Solid,
		Dashed,
		Dotted,
		DashDot,
		None
	};

	enum class MarkerStyle : std::uint8_t
	{
		None,
		Circle,
		Square,
		Diamond,
		Up,
		Down,
		Left,
		Right,
		Cross,
		Plus,
		Asterisk
	};

	struct LineSpec
	{
		std::string_view label {};
		std::optional<Color4> color {};
		LinePattern pattern = LinePattern::Solid;
		MarkerStyle marker = MarkerStyle::None;
		float lineWidth = 2.0f;
		float markerSize = 4.0f;
		float dashLength = 10.0f;
		float gapLength = 6.0f;
		float alpha = 1.0f;
	};

	namespace detail
	{
		[[nodiscard]] constexpr int HexDigit(const char c) noexcept
		{
			if (c >= '0' && c <= '9') { return c - '0'; }
			if (c >= 'a' && c <= 'f') { return 10 + (c - 'a'); }
			if (c >= 'A' && c <= 'F') { return 10 + (c - 'A'); }
			return -1;
		}

		[[nodiscard]] constexpr int HexByte(const char hi, const char lo) noexcept
		{
			const int h = HexDigit(hi);
			const int l = HexDigit(lo);
			if (h < 0 || l < 0) { return -1; }
			return (h << 4) | l;
		}

		inline constexpr std::array<std::uint32_t, 10> kMatplotlibTab10Hex {
			0x1F77B4U, 0xFF7F0EU, 0x2CA02CU, 0xD62728U, 0x9467BDU,
			0x8C564BU, 0xE377C2U, 0x7F7F7FU, 0xBCBD22U, 0x17BECFU
		};
	}	 // namespace detail

	// Compile-time & runtime Matplotlib / CSS / Hex / Cycle color parser
	// Supports: "C0".."C9", "tab:blue".."tab:cyan", "#RRGGBB", "#RRGGBBAA", single-char ("b","r",...), and named colors.
	[[nodiscard]] constexpr std::optional<Color4> ParseColor(const std::string_view name, const float alpha = 1.0f) noexcept
	{
		if (name.empty())
		{
			return std::nullopt;
		}

		// Hex colors: #RRGGBB or #RRGGBBAA
		if (name[0] == '#' && (name.size() == 7 || name.size() == 9))
		{
			const int r = detail::HexByte(name[1], name[2]);
			const int g = detail::HexByte(name[3], name[4]);
			const int b = detail::HexByte(name[5], name[6]);
			if (r < 0 || g < 0 || b < 0) { return std::nullopt; }
			float a = alpha;
			if (name.size() == 9)
			{
				const int ai = detail::HexByte(name[7], name[8]);
				if (ai < 0) { return std::nullopt; }
				a = (static_cast<float>(ai) / 255.0f) * alpha;
			}
			return Color4 { static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f, static_cast<float>(b) / 255.0f, a };
		}

		// Matplotlib cycle indices: C0..C9
		if (name.size() == 2 && (name[0] == 'C' || name[0] == 'c') && name[1] >= '0' && name[1] <= '9')
		{
			const auto idx = static_cast<std::size_t>(name[1] - '0');
			return Color4::Hex(detail::kMatplotlibTab10Hex[idx], alpha);
		}

		// Single-character MATLAB / Matplotlib codes
		if (name.size() == 1)
		{
			switch (name[0])
			{
				case 'b': return Color4::Blue(alpha);
				case 'r': return Color4::Red(alpha);
				case 'g': return Color4::Green(alpha);
				case 'c': return Color4::Cyan(alpha);
				case 'm': return Color4::Magenta(alpha);
				case 'y': return Color4::Yellow(alpha);
				case 'k': return Color4::Black(alpha);
				case 'w': return Color4::White(alpha);
				default: return std::nullopt;
			}
		}

		// Matplotlib tab:* and common CSS/Matplotlib named colors
		if (name == "tab:blue") { return Color4::Hex(0x1F77B4U, alpha); }
		if (name == "tab:orange") { return Color4::Hex(0xFF7F0EU, alpha); }
		if (name == "tab:green") { return Color4::Hex(0x2CA02CU, alpha); }
		if (name == "tab:red") { return Color4::Hex(0xD62728U, alpha); }
		if (name == "tab:purple") { return Color4::Hex(0x9467BDU, alpha); }
		if (name == "tab:brown") { return Color4::Hex(0x8C564BU, alpha); }
		if (name == "tab:pink") { return Color4::Hex(0xE377C2U, alpha); }
		if (name == "tab:gray" || name == "tab:grey") { return Color4::Hex(0x7F7F7FU, alpha); }
		if (name == "tab:olive") { return Color4::Hex(0xBCBD22U, alpha); }
		if (name == "tab:cyan") { return Color4::Hex(0x17BECFU, alpha); }

		if (name == "blue") { return Color4::Blue(alpha); }
		if (name == "red") { return Color4::Red(alpha); }
		if (name == "green") { return Color4::Green(alpha); }
		if (name == "cyan" || name == "aqua") { return Color4::Cyan(alpha); }
		if (name == "magenta") { return Color4::Magenta(alpha); }
		if (name == "yellow") { return Color4::Yellow(alpha); }
		if (name == "black") { return Color4::Black(alpha); }
		if (name == "white") { return Color4::White(alpha); }
		if (name == "orange") { return Color4::Hex(0xFFA500U, alpha); }
		if (name == "purple") { return Color4::Purple(alpha); }
		if (name == "brown") { return Color4::Hex(0xA52A2AU, alpha); }
		if (name == "pink") { return Color4::Hex(0xFFC0CBU, alpha); }
		if (name == "gray" || name == "grey") { return Color4::Hex(0x808080U, alpha); }
		if (name == "olive") { return Color4::Hex(0x808000U, alpha); }
		if (name == "teal") { return Color4::Hex(0x008080U, alpha); }
		if (name == "navy") { return Color4::Hex(0x000080U, alpha); }
		if (name == "gold") { return Color4::Hex(0xFFD700U, alpha); }
		if (name == "crimson") { return Color4::Hex(0xDC143CU, alpha); }
		if (name == "coral") { return Color4::Hex(0xFF7F50U, alpha); }
		if (name == "lime") { return Color4::Hex(0x00FF00U, alpha); }
		if (name == "indigo") { return Color4::Hex(0x4B0082U, alpha); }
		if (name == "silver") { return Color4::Hex(0xC0C0C0U, alpha); }
		if (name == "maroon") { return Color4::Hex(0x800000U, alpha); }
		if (name == "salmon") { return Color4::Hex(0xFA8072U, alpha); }
		if (name == "violet") { return Color4::Hex(0xEE82EEU, alpha); }
		if (name == "turquoise") { return Color4::Hex(0x40E0D0U, alpha); }
		if (name == "skyblue") { return Color4::Hex(0x87CEEBU, alpha); }

		return std::nullopt;
	}

	// Compile-time & runtime MATLAB / Matplotlib format string parser (e.g. "--r", ":bo", "-.k^", "--C1o")
	[[nodiscard]] constexpr LineSpec ParseFormatSpec(const std::string_view fmt, LineSpec base = {}) noexcept
	{
		if (fmt.empty())
		{
			return base;
		}

		bool hasLineToken = false;
		bool hasMarkerToken = false;

		std::size_t i = 0;
		while (i < fmt.size())
		{
			const char c = fmt[i];

			// Two-character Matplotlib cycle color code: C0..C9
			if ((c == 'C' || c == 'c') && (i + 1) < fmt.size() && fmt[i + 1] >= '0' && fmt[i + 1] <= '9')
			{
				const auto idx = static_cast<std::size_t>(fmt[i + 1] - '0');
				base.color = Color4::Hex(detail::kMatplotlibTab10Hex[idx], base.alpha);
				i += 2;
				continue;
			}

			// Two-character line patterns first
			if (c == '-' && (i + 1) < fmt.size())
			{
				const char next = fmt[i + 1];
				if (next == '-')
				{
					base.pattern = LinePattern::Dashed;
					hasLineToken = true;
					i += 2;
					continue;
				}
				if (next == '.')
				{
					base.pattern = LinePattern::DashDot;
					hasLineToken = true;
					i += 2;
					continue;
				}
			}

			switch (c)
			{
				// Single-char line styles
				case '-':
					base.pattern = LinePattern::Solid;
					hasLineToken = true;
					break;
				case ':':
					base.pattern = LinePattern::Dotted;
					hasLineToken = true;
					break;

				// Colors (MATLAB / Matplotlib single-char codes)
				case 'b':
					base.color = Color4::Blue(base.alpha);
					break;
				case 'r':
					base.color = Color4::Red(base.alpha);
					break;
				case 'g':
					base.color = Color4::Green(base.alpha);
					break;
				case 'c':
					base.color = Color4::Cyan(base.alpha);
					break;
				case 'm':
					base.color = Color4::Magenta(base.alpha);
					break;
				case 'y':
					base.color = Color4::Yellow(base.alpha);
					break;
				case 'k':
					base.color = Color4::Black(base.alpha);
					break;
				case 'w':
					base.color = Color4::White(base.alpha);
					break;

				// Markers
				case 'o':
				case '.':
					base.marker = MarkerStyle::Circle;
					hasMarkerToken = true;
					break;
				case 's':
					base.marker = MarkerStyle::Square;
					hasMarkerToken = true;
					break;
				case 'd':
				case 'D':
					base.marker = MarkerStyle::Diamond;
					hasMarkerToken = true;
					break;
				case '^':
					base.marker = MarkerStyle::Up;
					hasMarkerToken = true;
					break;
				case 'v':
					base.marker = MarkerStyle::Down;
					hasMarkerToken = true;
					break;
				case '<':
					base.marker = MarkerStyle::Left;
					hasMarkerToken = true;
					break;
				case '>':
					base.marker = MarkerStyle::Right;
					hasMarkerToken = true;
					break;
				case 'x':
					base.marker = MarkerStyle::Cross;
					hasMarkerToken = true;
					break;
				case '+':
					base.marker = MarkerStyle::Plus;
					hasMarkerToken = true;
					break;
				case '*':
					base.marker = MarkerStyle::Asterisk;
					hasMarkerToken = true;
					break;
				default:
					break;
			}
			++i;
		}

		// In MATLAB/Matplotlib, specifying only a marker (e.g. "ro") suppresses the connecting line.
		if (hasMarkerToken && !hasLineToken)
		{
			base.pattern = LinePattern::None;
		}

		return base;
	}
}	 // namespace ImVis
