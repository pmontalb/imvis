#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/ThirdParty.h"

#include <algorithm>
#include <cmath>

namespace ImVis
{
	namespace
	{
		struct Stop
		{
			float t;
			Color4 c;
		};

		[[nodiscard]] Color4 SampleStops(const std::span<const Stop> stops, const float rawT) noexcept
		{
			const float t = std::clamp(rawT, 0.0f, 1.0f);
			for (std::size_t i = 0; i + 1 < stops.size(); ++i)
			{
				if (t <= stops[i + 1].t)
				{
					const float span = stops[i + 1].t - stops[i].t;
					const float u = span > 1e-7f ? (t - stops[i].t) / span : 0.0f;
					const Color4& a = stops[i].c;
					const Color4& b = stops[i + 1].c;
					return {
						a.r + ((b.r - a.r) * u),
						a.g + ((b.g - a.g) * u),
						a.b + ((b.b - a.b) * u),
						1.0f
					};
				}
			}
			return stops.back().c;
		}

		inline constexpr std::array<Stop, 9> kParula { {
			{ 0.000f, { 0.2422f, 0.1504f, 0.6603f, 1.0f } },
			{ 0.125f, { 0.2803f, 0.2782f, 0.9221f, 1.0f } },
			{ 0.250f, { 0.1540f, 0.4902f, 0.9507f, 1.0f } },
			{ 0.375f, { 0.0170f, 0.6558f, 0.8802f, 1.0f } },
			{ 0.500f, { 0.1200f, 0.7472f, 0.7200f, 1.0f } },
			{ 0.625f, { 0.4400f, 0.7900f, 0.4800f, 1.0f } },
			{ 0.750f, { 0.8185f, 0.7327f, 0.3498f, 1.0f } },
			{ 0.875f, { 0.9950f, 0.7850f, 0.2000f, 1.0f } },
			{ 1.000f, { 0.9769f, 0.9839f, 0.0805f, 1.0f } }
		} };

		inline constexpr std::array<Stop, 6> kViridis { {
			{ 0.00f, { 0.2670f, 0.0049f, 0.3294f, 1.0f } },
			{ 0.20f, { 0.2539f, 0.2653f, 0.5299f, 1.0f } },
			{ 0.40f, { 0.1636f, 0.4711f, 0.5581f, 1.0f } },
			{ 0.60f, { 0.1347f, 0.6586f, 0.5176f, 1.0f } },
			{ 0.80f, { 0.4775f, 0.8214f, 0.3182f, 1.0f } },
			{ 1.00f, { 0.9932f, 0.9062f, 0.1439f, 1.0f } }
		} };

		inline constexpr std::array<Stop, 6> kPlasma { {
			{ 0.00f, { 0.0504f, 0.0298f, 0.5280f, 1.0f } },
			{ 0.20f, { 0.4176f, 0.0006f, 0.6584f, 1.0f } },
			{ 0.40f, { 0.6928f, 0.1651f, 0.5645f, 1.0f } },
			{ 0.60f, { 0.8814f, 0.3925f, 0.3832f, 1.0f } },
			{ 0.80f, { 0.9883f, 0.6523f, 0.2114f, 1.0f } },
			{ 1.00f, { 0.9400f, 0.9752f, 0.1313f, 1.0f } }
		} };

		inline constexpr std::array<Stop, 6> kInferno { {
			{ 0.00f, { 0.0015f, 0.0005f, 0.0139f, 1.0f } },
			{ 0.20f, { 0.2582f, 0.0386f, 0.4065f, 1.0f } },
			{ 0.40f, { 0.5783f, 0.1480f, 0.4044f, 1.0f } },
			{ 0.60f, { 0.8650f, 0.3168f, 0.2261f, 1.0f } },
			{ 0.80f, { 0.9876f, 0.6453f, 0.0399f, 1.0f } },
			{ 1.00f, { 0.9884f, 0.9984f, 0.6449f, 1.0f } }
		} };

		inline constexpr std::array<Stop, 6> kMagma { {
			{ 0.00f, { 0.0015f, 0.0005f, 0.0139f, 1.0f } },
			{ 0.20f, { 0.2321f, 0.0599f, 0.4377f, 1.0f } },
			{ 0.40f, { 0.5503f, 0.1612f, 0.5057f, 1.0f } },
			{ 0.60f, { 0.8688f, 0.2877f, 0.4093f, 1.0f } },
			{ 0.80f, { 0.9947f, 0.6243f, 0.4274f, 1.0f } },
			{ 1.00f, { 0.9871f, 0.9914f, 0.7495f, 1.0f } }
		} };

		inline constexpr std::array<Stop, 9> kTurbo { {
			{ 0.000f, { 0.1899f, 0.0718f, 0.2322f, 1.0f } },
			{ 0.125f, { 0.2763f, 0.4212f, 0.8912f, 1.0f } },
			{ 0.250f, { 0.1584f, 0.7355f, 0.9230f, 1.0f } },
			{ 0.375f, { 0.1966f, 0.9490f, 0.5947f, 1.0f } },
			{ 0.500f, { 0.6436f, 0.9899f, 0.2336f, 1.0f } },
			{ 0.625f, { 0.9330f, 0.8124f, 0.2267f, 1.0f } },
			{ 0.750f, { 0.9836f, 0.4929f, 0.1285f, 1.0f } },
			{ 0.875f, { 0.8161f, 0.1846f, 0.0181f, 1.0f } },
			{ 1.000f, { 0.4796f, 0.0158f, 0.0106f, 1.0f } }
		} };

		inline constexpr std::array<Stop, 6> kJet { {
			{ 0.00f, { 0.00f, 0.00f, 0.50f, 1.0f } },
			{ 0.20f, { 0.00f, 0.00f, 1.00f, 1.0f } },
			{ 0.40f, { 0.00f, 1.00f, 1.00f, 1.0f } },
			{ 0.65f, { 1.00f, 1.00f, 0.00f, 1.0f } },
			{ 0.88f, { 1.00f, 0.00f, 0.00f, 1.0f } },
			{ 1.00f, { 0.50f, 0.00f, 0.00f, 1.0f } }
		} };

		inline constexpr std::array<Stop, 5> kCoolWarm { {
			{ 0.00f, { 0.230f, 0.299f, 0.754f, 1.0f } },
			{ 0.25f, { 0.553f, 0.690f, 0.996f, 1.0f } },
			{ 0.50f, { 0.865f, 0.865f, 0.865f, 1.0f } },
			{ 0.75f, { 0.958f, 0.604f, 0.483f, 1.0f } },
			{ 1.00f, { 0.706f, 0.016f, 0.150f, 1.0f } }
		} };

		inline constexpr std::array<Stop, 5> kRdBu { {
			{ 0.00f, { 0.404f, 0.000f, 0.122f, 1.0f } },
			{ 0.25f, { 0.839f, 0.376f, 0.302f, 1.0f } },
			{ 0.50f, { 0.969f, 0.969f, 0.969f, 1.0f } },
			{ 0.75f, { 0.263f, 0.576f, 0.765f, 1.0f } },
			{ 1.00f, { 0.020f, 0.188f, 0.380f, 1.0f } }
		} };

		inline constexpr std::array<Stop, 4> kHot { {
			{ 0.00f, { 0.04f, 0.00f, 0.00f, 1.0f } },
			{ 0.37f, { 1.00f, 0.00f, 0.00f, 1.0f } },
			{ 0.75f, { 1.00f, 1.00f, 0.00f, 1.0f } },
			{ 1.00f, { 1.00f, 1.00f, 1.00f, 1.0f } }
		} };

		inline constexpr std::array<Stop, 7> kHsv { {
			{ 0.000f, { 1.0f, 0.0f, 0.0f, 1.0f } },
			{ 0.167f, { 1.0f, 1.0f, 0.0f, 1.0f } },
			{ 0.333f, { 0.0f, 1.0f, 0.0f, 1.0f } },
			{ 0.500f, { 0.0f, 1.0f, 1.0f, 1.0f } },
			{ 0.667f, { 0.0f, 0.0f, 1.0f, 1.0f } },
			{ 0.833f, { 1.0f, 0.0f, 1.0f, 1.0f } },
			{ 1.000f, { 1.0f, 0.0f, 0.0f, 1.0f } }
		} };

		// MATLAB default 'lines' 7-color palette
		inline constexpr std::array<Color4, 7> kMatlabLines { {
			Color4::Hex(0x0072BDU),
			Color4::Hex(0xD95319U),
			Color4::Hex(0xEDB120U),
			Color4::Hex(0x7E2F8EU),
			Color4::Hex(0x77AC30U),
			Color4::Hex(0x4DBEEEU),
			Color4::Hex(0xA2142FU)
		} };

		// Matplotlib default 'tab10' palette
		inline constexpr std::array<Color4, 10> kTab10 { {
			Color4::Hex(0x1F77B4U),
			Color4::Hex(0xFF7F0EU),
			Color4::Hex(0x2CA02CU),
			Color4::Hex(0xD62728U),
			Color4::Hex(0x9467BDU),
			Color4::Hex(0x8C564BU),
			Color4::Hex(0xE377C2U),
			Color4::Hex(0x7F7F7FU),
			Color4::Hex(0xBCBD22U),
			Color4::Hex(0x17BECFU)
		} };

		int g_parulaId = -1;
		int g_turboId = -1;
		int g_coolwarmId = -1;
		int g_rdbuId = -1;
		int g_hsvId = -1;

		int RegisterOne(const char* name, const Colormap map) noexcept
		{
			const auto lut = BuildColormapLut(map);
			std::array<ImVec4, 256> imLut {};
			for (std::size_t i = 0; i < 256; ++i)
			{
				imLut[i] = ImVec4(lut[i].r, lut[i].g, lut[i].b, lut[i].a);
			}
			return ImPlot::AddColormap(name, imLut.data(), 256);
		}
	}	 // namespace

	Color4 SampleColormap(const Colormap map, const float t) noexcept
	{
		switch (map)
		{
			case Colormap::Parula:
				return SampleStops(kParula, t);
			case Colormap::Viridis:
				return SampleStops(kViridis, t);
			case Colormap::Plasma:
				return SampleStops(kPlasma, t);
			case Colormap::Inferno:
				return SampleStops(kInferno, t);
			case Colormap::Magma:
				return SampleStops(kMagma, t);
			case Colormap::Turbo:
				return SampleStops(kTurbo, t);
			case Colormap::Jet:
				return SampleStops(kJet, t);
			case Colormap::CoolWarm:
				return SampleStops(kCoolWarm, t);
			case Colormap::RdBu:
				return SampleStops(kRdBu, t);
			case Colormap::Gray:
			{
				const float v = std::clamp(t, 0.0f, 1.0f);
				return { v, v, v, 1.0f };
			}
			case Colormap::Hot:
				return SampleStops(kHot, t);
			case Colormap::Hsv:
				return SampleStops(kHsv, t);
			default:
				return SampleStops(kParula, t);
		}
	}

	std::array<Color4, 256> BuildColormapLut(const Colormap map) noexcept
	{
		std::array<Color4, 256> lut {};
		for (std::size_t i = 0; i < 256; ++i)
		{
			const float t = static_cast<float>(i) / 255.0f;
			lut[i] = SampleColormap(map, t);
		}
		return lut;
	}

	std::span<const Color4> GetColorCycle(const ColorCycle cycle) noexcept
	{
		switch (cycle)
		{
			case ColorCycle::MatlabLines:
				return kMatlabLines;
			case ColorCycle::MatplotlibTab10:
				return kTab10;
			default:
				return kMatlabLines;
		}
	}

	Color4 GetCycleColor(const ColorCycle cycle, const std::size_t index) noexcept
	{
		const auto span = GetColorCycle(cycle);
		return span[index % span.size()];
	}

	void RegisterImPlotColormaps() noexcept
	{
		g_parulaId = RegisterOne("ImVis_Parula", Colormap::Parula);
		g_turboId = RegisterOne("ImVis_Turbo", Colormap::Turbo);
		g_coolwarmId = RegisterOne("ImVis_CoolWarm", Colormap::CoolWarm);
		g_rdbuId = RegisterOne("ImVis_RdBu", Colormap::RdBu);
		g_hsvId = RegisterOne("ImVis_Hsv", Colormap::Hsv);
	}

	int ToImPlotColormap(const Colormap map) noexcept
	{
		switch (map)
		{
			case Colormap::Parula:
				return g_parulaId >= 0 ? g_parulaId : ImPlotColormap_Viridis;
			case Colormap::Viridis:
				return ImPlotColormap_Viridis;
			case Colormap::Plasma:
				return ImPlotColormap_Plasma;
			case Colormap::Inferno:
				return ImPlotColormap_Hot;
			case Colormap::Magma:
				return ImPlotColormap_Twilight;
			case Colormap::Turbo:
				return g_turboId >= 0 ? g_turboId : ImPlotColormap_Jet;
			case Colormap::Jet:
				return ImPlotColormap_Jet;
			case Colormap::CoolWarm:
				return g_coolwarmId >= 0 ? g_coolwarmId : ImPlotColormap_Cool;
			case Colormap::RdBu:
				return g_rdbuId >= 0 ? g_rdbuId : ImPlotColormap_RdBu;
			case Colormap::Gray:
				return ImPlotColormap_Greys;
			case Colormap::Hot:
				return ImPlotColormap_Hot;
			case Colormap::Hsv:
				return g_hsvId >= 0 ? g_hsvId : ImPlotColormap_Jet;
			default:
				return ImPlotColormap_Viridis;
		}
	}
}	 // namespace ImVis
