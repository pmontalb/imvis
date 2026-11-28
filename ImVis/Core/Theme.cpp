#include "ImVis/Core/Theme.h"
#include "ImVis/Core/ThirdParty.h"

namespace ImVis
{
	namespace
	{
		Theme g_activeTheme = Theme::MatlabDark();

		[[nodiscard]] constexpr ImVec4 ToImVec4(const Color4 c) noexcept
		{
			return { c.r, c.g, c.b, c.a };
		}
	}	 // namespace

	Theme Theme::MatlabLight() noexcept
	{
		Theme t {};
		t.darkMode = false;
		t.windowBg = Color4::Hex(0xF0F0F0U);
		t.plotBg = Color4::White();
		t.plotBorder = Color4::Hex(0x262626U);
		t.gridColor = Color4::Hex(0x262626U, 0.15f);
		t.axisText = Color4::Hex(0x262626U);
		t.accent = Color4::Hex(0x0072BDU);
		t.colorCycle = ColorCycle::MatlabLines;
		t.defaultColormap = Colormap::Parula;
		t.lineWidth = 2.0f;
		t.windowRounding = 4.0f;
		t.frameRounding = 3.0f;
		return t;
	}

	Theme Theme::MatlabDark() noexcept
	{
		Theme t {};
		t.darkMode = true;
		t.windowBg = Color4::Hex(0x12161CU);
		t.plotBg = Color4::Hex(0x181D25U);
		t.plotBorder = Color4::Hex(0x3B4453U);
		t.gridColor = Color4::Hex(0xA0AEC0U, 0.22f);
		t.axisText = Color4::Hex(0xE6EDF3U);
		t.accent = Color4::Hex(0x0072BDU);
		t.colorCycle = ColorCycle::MatlabLines;
		t.defaultColormap = Colormap::Parula;
		t.lineWidth = 2.0f;
		t.windowRounding = 6.0f;
		t.frameRounding = 4.0f;
		return t;
	}

	Theme Theme::MatplotlibClassic() noexcept
	{
		Theme t {};
		t.darkMode = false;
		t.windowBg = Color4::Hex(0xF7F7F7U);
		t.plotBg = Color4::White();
		t.plotBorder = Color4::Black();
		t.gridColor = Color4::Hex(0xB0B0B0U, 0.45f);
		t.axisText = Color4::Black();
		t.accent = Color4::Hex(0x1F77B4U);
		t.colorCycle = ColorCycle::MatplotlibTab10;
		t.defaultColormap = Colormap::Viridis;
		t.lineWidth = 1.8f;
		t.windowRounding = 2.0f;
		t.frameRounding = 2.0f;
		return t;
	}

	Theme Theme::SeabornDarkgrid() noexcept
	{
		Theme t {};
		t.darkMode = false;
		t.windowBg = Color4::Hex(0xFFFFFFU);
		t.plotBg = Color4::Hex(0xEAEAF2U);
		t.plotBorder = Color4::Hex(0xFFFFFFU);
		t.gridColor = Color4::White(0.95f);
		t.axisText = Color4::Hex(0x262626U);
		t.accent = Color4::Hex(0x4C72B0U);
		t.colorCycle = ColorCycle::MatplotlibTab10;
		t.defaultColormap = Colormap::Viridis;
		t.lineWidth = 2.0f;
		t.windowRounding = 4.0f;
		t.frameRounding = 4.0f;
		return t;
	}

	void ApplyTheme(const Theme& theme) noexcept
	{
		g_activeTheme = theme;

		if (ImGui::GetCurrentContext() == nullptr)
		{
			return;
		}

		if (theme.darkMode)
		{
			ImGui::StyleColorsDark();
		}
		else
		{
			ImGui::StyleColorsLight();
		}

		ImGuiStyle& style = ImGui::GetStyle();
		style.WindowRounding = theme.windowRounding;
		style.FrameRounding = theme.frameRounding;
		style.GrabRounding = theme.frameRounding;
		style.TabRounding = theme.frameRounding;
		style.Colors[ImGuiCol_WindowBg] = ToImVec4(theme.windowBg);
		style.Colors[ImGuiCol_Border] = ToImVec4(theme.plotBorder);
		style.Colors[ImGuiCol_Text] = ToImVec4(theme.axisText);

		if (ImPlot::GetCurrentContext() != nullptr)
		{
			if (theme.darkMode)
			{
				ImPlot::StyleColorsDark();
			}
			else
			{
				ImPlot::StyleColorsLight();
			}

			ImPlotStyle& pStyle = ImPlot::GetStyle();
			pStyle.PlotBorderSize = 1.0f;
			pStyle.MinorAlpha = 0.25f;
			pStyle.Colors[ImPlotCol_PlotBg] = ToImVec4(theme.plotBg);
			pStyle.Colors[ImPlotCol_PlotBorder] = ToImVec4(theme.plotBorder);
			pStyle.Colors[ImPlotCol_AxisGrid] = ToImVec4(theme.gridColor);
			pStyle.Colors[ImPlotCol_AxisText] = ToImVec4(theme.axisText);
			pStyle.Colors[ImPlotCol_TitleText] = ToImVec4(theme.axisText);
			pStyle.Colors[ImPlotCol_InlayText] = ToImVec4(theme.axisText);
			pStyle.Colormap = ToImPlotColormap(theme.defaultColormap);
		}
	}

	const Theme& ActiveTheme() noexcept
	{
		return g_activeTheme;
	}
}	 // namespace ImVis
