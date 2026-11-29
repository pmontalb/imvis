#include "ImVis/Core/TexMath.h"

#include <array>
#include <cctype>
#include <utility>

namespace ImVis
{
	namespace
	{
		struct TexEntry
		{
			std::string_view cmd;
			std::string_view utf8;
		};

		inline constexpr std::array<TexEntry, 56> kTexSymbols = { {
			{ "alpha", "\xCE\xB1" },
			{ "beta", "\xCE\xB2" },
			{ "gamma", "\xCE\xB3" },
			{ "delta", "\xCE\xB4" },
			{ "epsilon", "\xCE\xB5" },
			{ "varepsilon", "\xCE\xB5" },
			{ "zeta", "\xCE\xB6" },
			{ "eta", "\xCE\xB7" },
			{ "theta", "\xCE\xB8" },
			{ "iota", "\xCE\xB9" },
			{ "kappa", "\xCE\xBA" },
			{ "lambda", "\xCE\xBB" },
			{ "mu", "\xCE\xBC" },
			{ "nu", "\xCE\xBD" },
			{ "xi", "\xCE\xBE" },
			{ "pi", "\xCF\x80" },
			{ "rho", "\xCF\x81" },
			{ "sigma", "\xCF\x83" },
			{ "tau", "\xCF\x84" },
			{ "upsilon", "\xCF\x85" },
			{ "phi", "\xCF\x86" },
			{ "varphi", "\xCF\x86" },
			{ "chi", "\xCF\x87" },
			{ "psi", "\xCF\x88" },
			{ "omega", "\xCF\x89" },
			{ "Gamma", "\xCE\x93" },
			{ "Delta", "\xCE\x94" },
			{ "Theta", "\xCE\x98" },
			{ "Lambda", "\xCE\x9B" },
			{ "Xi", "\xCE\x9E" },
			{ "Pi", "\xCE\xA0" },
			{ "Sigma", "\xCE\xA3" },
			{ "Phi", "\xCE\xA6" },
			{ "Psi", "\xCE\xA8" },
			{ "Omega", "\xCE\xA9" },
			{ "infty", "\xE2\x88\x9E" },
			{ "pm", "\xC2\xB1" },
			{ "times", "\xC3\x97" },
			{ "cdot", "\xC2\xB7" },
			{ "div", "\xC3\xB7" },
			{ "partial", "\xE2\x88\x82" },
			{ "nabla", "\xE2\x88\x87" },
			{ "int", "\xE2\x88\xAB" },
			{ "sum", "\xE2\x88\x91" },
			{ "prod", "\xE2\x88\x8F" },
			{ "sqrt", "\xE2\x88\x9A" },
			{ "le", "\xE2\x89\xA4" },
			{ "leq", "\xE2\x89\xA4" },
			{ "ge", "\xE2\x89\xA5" },
			{ "geq", "\xE2\x89\xA5" },
			{ "neq", "\xE2\x89\xA0" },
			{ "approx", "\xE2\x89\x88" },
			{ "equiv", "\xE2\x89\xA1" },
			{ "deg", "\xC2\xB0" },
			{ "to", "\xE2\x86\x92" },
			{ "rightarrow", "\xE2\x86\x92" }
		} };

		[[nodiscard]] std::string_view LookupSuperscript(const char ch) noexcept
		{
			switch (ch)
			{
				case '0': return "\xE2\x81\xB0";
				case '1': return "\xC2\xB9";
				case '2': return "\xC2\xB2";
				case '3': return "\xC2\xB3";
				case '4': return "\xE2\x81\xB4";
				case '5': return "\xE2\x81\xB5";
				case '6': return "\xE2\x81\xB6";
				case '7': return "\xE2\x81\xB7";
				case '8': return "\xE2\x81\xB8";
				case '9': return "\xE2\x81\xB9";
				case '+': return "\xE2\x81\xBA";
				case '-': return "\xE2\x81\xBB";
				case '=': return "\xE2\x81\xBC";
				case '(': return "\xE2\x81\xBD";
				case ')': return "\xE2\x81\xBE";
				case 'n': return "\xE2\x81\xBF";
				case 'i': return "\xE2\x81\xB1";
				default: return {};
			}
		}

		[[nodiscard]] std::string_view LookupSubscript(const char ch) noexcept
		{
			switch (ch)
			{
				case '0': return "\xE2\x82\x80";
				case '1': return "\xE2\x82\x81";
				case '2': return "\xE2\x82\x82";
				case '3': return "\xE2\x82\x83";
				case '4': return "\xE2\x82\x84";
				case '5': return "\xE2\x82\x85";
				case '6': return "\xE2\x82\x86";
				case '7': return "\xE2\x82\x87";
				case '8': return "\xE2\x82\x88";
				case '9': return "\xE2\x82\x89";
				case '+': return "\xE2\x82\x8A";
				case '-': return "\xE2\x82\x8B";
				case '=': return "\xE2\x82\x8C";
				case '(': return "\xE2\x82\x8D";
				case ')': return "\xE2\x82\x8E";
				case 'a': return "\xE2\x82\x90";
				case 'e': return "\xE2\x82\x91";
				case 'o': return "\xE2\x82\x92";
				case 'x': return "\xE2\x82\x93";
				case 'i': return "\xE1\xB5\xA2";
				case 'j': return "\xE2\xB1\xBC";
				case 'k': return "\xE2\x82\x96";
				case 'm': return "\xE2\x82\x98";
				case 'n': return "\xE2\x82\x99";
				case 'p': return "\xE2\x82\x9A";
				case 'r': return "\xE1\xB5\xA3";
				case 's': return "\xE2\x82\x9B";
				case 't': return "\xE2\x82\x9C";
				case 'u': return "\xE1\xB5\xA4";
				case 'v': return "\xE1\xB5\xA5";
				default: return {};
			}
		}

		[[nodiscard]] bool IsAsciiAlpha(const char ch) noexcept
		{
			return std::isalpha(static_cast<unsigned char>(ch)) != 0;
		}
	}	 // namespace

	std::string FormatTex(const std::string_view tex)
	{
		std::string out;
		out.reserve(tex.size() + 16U);

		std::size_t i = 0;
		while (i < tex.size())
		{
			const char ch = tex[i];
			if (ch == '\\' && i + 1U < tex.size() && IsAsciiAlpha(tex[i + 1U]))
			{
				const std::size_t start = i + 1U;
				std::size_t end = start;
				while (end < tex.size() && IsAsciiAlpha(tex[end]))
				{
					++end;
				}
				const std::string_view cmd = tex.substr(start, end - start);
				bool matched = false;
				for (const auto& entry : kTexSymbols)
				{
					if (entry.cmd == cmd)
					{
						out.append(entry.utf8);
						matched = true;
						break;
					}
				}
				if (!matched)
				{
					out.push_back('\\');
					out.append(cmd);
				}
				i = end;
				continue;
			}

			if ((ch == '^' || ch == '_') && i + 1U < tex.size())
			{
				const bool isSuper = (ch == '^');
				std::size_t j = i + 1U;
				std::string_view group {};
				if (tex[j] == '{')
				{
					const std::size_t close = tex.find('}', j + 1U);
					if (close != std::string_view::npos)
					{
						group = tex.substr(j + 1U, close - (j + 1U));
						i = close + 1U;
					}
					else
					{
						out.push_back(ch);
						++i;
						continue;
					}
				}
				else
				{
					group = tex.substr(j, 1U);
					i = j + 1U;
				}

				for (const char gc : group)
				{
					const std::string_view mapped = isSuper ? LookupSuperscript(gc) : LookupSubscript(gc);
					if (!mapped.empty())
					{
						out.append(mapped);
					}
					else
					{
						out.push_back(gc);
					}
				}
				continue;
			}

			out.push_back(ch);
			++i;
		}
		return out;
	}
}	 // namespace ImVis
