#pragma once

#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/Types.h"

namespace ImVis
{
	struct Theme
	{
		bool darkMode = true;
		Color4 windowBg = Color4::Hex(0x0D1117U);
		Color4 plotBg = Color4::Hex(0x161B22U);
		Color4 plotBorder = Color4::Hex(0x30363DU);
		Color4 gridColor = Color4::Hex(0x8B949EU, 0.25f);
		Color4 axisText = Color4::Hex(0xE6EDF3U);
		Color4 accent = Color4::Hex(0x0072BDU);
		ColorCycle colorCycle = ColorCycle::MatlabLines;
		Colormap defaultColormap = Colormap::Parula;
		float lineWidth = 2.0f;
		float windowRounding = 6.0f;
		float frameRounding = 4.0f;

		[[nodiscard]] static Theme MatlabLight() noexcept;
		[[nodiscard]] static Theme MatlabDark() noexcept;
		[[nodiscard]] static Theme MatplotlibClassic() noexcept;
		[[nodiscard]] static Theme SeabornDarkgrid() noexcept;
	};

	void ApplyTheme(const Theme& theme) noexcept;
	[[nodiscard]] const Theme& ActiveTheme() noexcept;
}	 // namespace ImVis
