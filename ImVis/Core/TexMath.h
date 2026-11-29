#pragma once

#include <string>
#include <string_view>

namespace ImVis
{
	// Lightweight MATLAB / Matplotlib TeX-to-Unicode converter for plot titles, axis labels, and SVG export.
	// Supports Greek letters (\alpha..\omega, \Gamma..\Omega), math symbols (\infty, \pm, \partial, \nabla, \le, \ge, \neq, \approx, \deg, ...),
	// and superscripts/subscripts (^2, ^{n+1}, _0, _{i,j}).
	[[nodiscard]] std::string FormatTex(std::string_view tex);
}	 // namespace ImVis
