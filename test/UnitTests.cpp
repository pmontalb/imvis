#include "ImVis/Core/Colormaps.h"
#include "ImVis/Core/Export.h"
#include "ImVis/Core/FormatSpec.h"
#include "ImVis/Core/TexMath.h"
#include "ImVis/Core/Types.h"
#include "ImVis/Cuda/GlCudaBuffer.h"
#include "ImVis/Data/Adapters.h"
#include "ImVis/Plot2D/Custom2D.h"
#include "ImVis/Plot3D/Camera3D.h"
#include "ImVis/Plot3D/Volume3D.h"

#include "IgnoreWarning.h"
__START_IGNORING_WARNINGS__
#if defined(__clang__)
	__IGNORE_WARNING__("-Weverything")
#elif defined(_MSC_VER)
	__IGNORE_WARNING__(4100)
	__IGNORE_WARNING__(4365)
#else
	__IGNORE_WARNING__("-Wconversion")
	__IGNORE_WARNING__("-Wsign-conversion")
	__IGNORE_WARNING__("-Wswitch-default")
	__IGNORE_WARNING__("-Weffc++")
#endif
#include <gtest/gtest.h>
__STOP_IGNORING_WARNINGS__

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <span>
#include <vector>

TEST(FormatSpecTest, ParsesMatlabStylesConstexpr)
{
	constexpr auto dashedRed = ImVis::ParseFormatSpec("--r");
	EXPECT_EQ(dashedRed.pattern, ImVis::LinePattern::Dashed);
	EXPECT_TRUE(dashedRed.color.has_value());
	EXPECT_EQ(dashedRed.marker, ImVis::MarkerStyle::None);

	constexpr auto dottedBlueCircle = ImVis::ParseFormatSpec(":bo");
	EXPECT_EQ(dottedBlueCircle.pattern, ImVis::LinePattern::Dotted);
	EXPECT_TRUE(dottedBlueCircle.color.has_value());
	EXPECT_EQ(dottedBlueCircle.marker, ImVis::MarkerStyle::Circle);

	constexpr auto dashDotBlackUp = ImVis::ParseFormatSpec("-.k^");
	EXPECT_EQ(dashDotBlackUp.pattern, ImVis::LinePattern::DashDot);
	EXPECT_TRUE(dashDotBlackUp.color.has_value());
	EXPECT_EQ(dashDotBlackUp.marker, ImVis::MarkerStyle::Up);

	constexpr auto markerOnly = ImVis::ParseFormatSpec("ro");
	EXPECT_EQ(markerOnly.pattern, ImVis::LinePattern::None);
	EXPECT_EQ(markerOnly.marker, ImVis::MarkerStyle::Circle);

	constexpr auto mplCycle = ImVis::ParseFormatSpec("--C1o");
	EXPECT_EQ(mplCycle.pattern, ImVis::LinePattern::Dashed);
	EXPECT_EQ(mplCycle.marker, ImVis::MarkerStyle::Circle);
	ASSERT_TRUE(mplCycle.color.has_value());
	EXPECT_NEAR(mplCycle.color->r, 1.0f, 1e-2f);

	constexpr auto hexCol = ImVis::ParseColor("#1f77b4");
	ASSERT_TRUE(hexCol.has_value());
	constexpr auto tabBlue = ImVis::ParseColor("tab:blue");
	ASSERT_TRUE(tabBlue.has_value());
	EXPECT_FLOAT_EQ(hexCol->r, tabBlue->r);
	EXPECT_FLOAT_EQ(hexCol->g, tabBlue->g);
	EXPECT_FLOAT_EQ(hexCol->b, tabBlue->b);

	constexpr auto namedCol = ImVis::ParseColor("crimson");
	EXPECT_TRUE(namedCol.has_value());
}

TEST(ColormapsTest, SampleAndLutBounds)
{
	const auto lut = ImVis::BuildColormapLut(ImVis::Colormap::Parula);
	EXPECT_EQ(lut.size(), 256U);
	EXPECT_FLOAT_EQ(lut[0].a, 1.0f);
	EXPECT_FLOAT_EQ(lut[255].a, 1.0f);

	const auto clampedLow = ImVis::SampleColormap(ImVis::Colormap::Viridis, -5.0f);
	const auto exactZero = ImVis::SampleColormap(ImVis::Colormap::Viridis, 0.0f);
	EXPECT_FLOAT_EQ(clampedLow.r, exactZero.r);
	EXPECT_FLOAT_EQ(clampedLow.g, exactZero.g);
	EXPECT_FLOAT_EQ(clampedLow.b, exactZero.b);

	const auto cycle = ImVis::GetColorCycle(ImVis::ColorCycle::MatlabLines);
	EXPECT_EQ(cycle.size(), 7U);
}

TEST(DataAdaptersTest, StdContainersZeroCopy)
{
	const std::vector<double> vec { 1.0, 2.5, 4.0, 8.0 };
	const auto vView = ImVis::Data::ToSeries1D(vec);
	EXPECT_EQ(vView.count, 4U);
	EXPECT_EQ(vView.strideElements, 1U);
	EXPECT_EQ(vView.data, vec.data());
	EXPECT_DOUBLE_EQ(vView.AtHost(2), 4.0);

	const std::array<float, 3> arr { 3.0f, 6.0f, 9.0f };
	const auto aView = ImVis::Data::ToSeries1D(std::span<const float>(arr));
	EXPECT_EQ(aView.count, 3U);
	EXPECT_FLOAT_EQ(aView.AtHost(1), 6.0f);
}

#if IMVIS_HAS_MDSPAN
TEST(DataAdaptersTest, Cpp23MdSpan2DZeroCopy)
{
	const std::array<double, 6> raw { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0 };
	const std::mdspan<const double, std::dextents<std::size_t, 2>> ms(raw.data(), 2, 3);
	const auto grid = ImVis::Data::ToGrid2D(ms);
	EXPECT_EQ(grid.rows, 2U);
	EXPECT_EQ(grid.cols, 3U);
	EXPECT_EQ(grid.layout, ImVis::Data::Layout2D::RowMajor);
	EXPECT_DOUBLE_EQ(grid.AtHost(1, 2), 6.0);
}
#endif

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
TEST(DataAdaptersTest, LinearAlgebraVectorAndMatrixZeroCopy)
{
	la::Vector<double, la::host::defaultHostDomain> v(5);
	v.LinSpace(0.0, 4.0);
	const auto sv = ImVis::Data::ToSeries1D(v);
	EXPECT_EQ(sv.count, 5U);
	EXPECT_EQ(sv.data, v.Data());
	EXPECT_TRUE(sv.IsHost());
	EXPECT_NEAR(sv.AtHost(2), 2.0, 1e-12);

	la::RowWiseMatrix<double, la::host::defaultHostDomain> m(3, 4);
	for (std::size_t r = 0; r < 3; ++r)
	{
		for (std::size_t c = 0; c < 4; ++c)
		{
			m(r, c) = static_cast<double>((r * 10) + c);
		}
	}

	const auto gm = ImVis::Data::ToGrid2D(m);
	EXPECT_EQ(gm.rows, 3U);
	EXPECT_EQ(gm.cols, 4U);
	EXPECT_EQ(gm.layout, ImVis::Data::Layout2D::RowMajor);
	EXPECT_DOUBLE_EQ(gm.AtHost(2, 3), 23.0);

	// Strided column view from row-major matrix
	const auto colView = m.Col(2);
	const auto sc = ImVis::Data::ToSeries1D(colView);
	EXPECT_EQ(sc.count, 3U);
	EXPECT_GT(sc.strideElements, 1U);
	EXPECT_DOUBLE_EQ(sc.AtHost(1), 12.0);
}
#endif

TEST(MarchingSquaresTest, ExtractsExactCircleContour)
{
	constexpr std::size_t n = 33;
	std::vector<double> field(n * n);
	for (std::size_t r = 0; r < n; ++r)
	{
		const double y = -1.0 + (2.0 * static_cast<double>(r) / static_cast<double>(n - 1));
		for (std::size_t c = 0; c < n; ++c)
		{
			const double x = -1.0 + (2.0 * static_cast<double>(c) / static_cast<double>(n - 1));
			field[(r * n) + c] = (x * x) + (y * y);
		}
	}

	const std::array<double, 1> levels { 0.25 };
	const auto result = ImVis::Detail2D::ExtractContoursHost(
		field.data(),
		n,
		n,
		n,
		1,
		{ .explicitLevels = levels, .domainX = { -1.0, 1.0 }, .domainY = { -1.0, 1.0 } });

	ASSERT_EQ(result.size(), 1U);
	EXPECT_GT(result[0].segments.size(), 20U);

	// Every extracted point on x^2 + y^2 = 0.25 should have radius ~ 0.5
	for (const auto& seg : result[0].segments)
	{
		EXPECT_NEAR(std::hypot(seg.x0, seg.y0), 0.5, 0.05);
		EXPECT_NEAR(std::hypot(seg.x1, seg.y1), 0.5, 0.05);
	}
}

TEST(Camera3DTest, OrbitZoomAndProjection)
{
	ImVis::Camera3D cam = ImVis::Camera3D::MatlabDefault();
	const ImVis::Vec3 eye0 = cam.EyePosition();
	EXPECT_NEAR(eye0.Length(), cam.distance, 1e-4f);

	cam.Orbit(15.0f, 10.0f);
	cam.Zoom(1.0f);
	EXPECT_LT(cam.distance, 3.2f);

	ImVis::Vec2 screen {};
	const bool ok = cam.ProjectToScreen({ 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f }, { 800.0f, 600.0f }, screen);
	EXPECT_TRUE(ok);
	EXPECT_NEAR(screen.x, 400.0f, 1.0f);
	EXPECT_NEAR(screen.y, 300.0f, 1.0f);
}

TEST(BoxPlotStatsTest, ComputesExactQuartilesAndOutliers)
{
	const std::array<double, 9> data { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 30.0 };
	const auto st = ImVis::Detail2D::ComputeBoxPlotStats(data);
	EXPECT_DOUBLE_EQ(st.q1, 3.0);
	EXPECT_DOUBLE_EQ(st.median, 5.0);
	EXPECT_DOUBLE_EQ(st.q3, 7.0);
	EXPECT_DOUBLE_EQ(st.whiskerLow, 1.0);
	EXPECT_DOUBLE_EQ(st.whiskerHigh, 8.0);
	ASSERT_EQ(st.outliers.size(), 1U);
	EXPECT_DOUBLE_EQ(st.outliers[0], 30.0);
}

TEST(IsosurfaceTest, ExtractsExactSphereIsosurface)
{
	constexpr std::size_t n = 15;
	std::vector<double> vol(n * n * n);
	for (std::size_t s = 0; s < n; ++s)
	{
		const double z = -1.0 + (2.0 * static_cast<double>(s) / static_cast<double>(n - 1));
		for (std::size_t r = 0; r < n; ++r)
		{
			const double y = -1.0 + (2.0 * static_cast<double>(r) / static_cast<double>(n - 1));
			for (std::size_t c = 0; c < n; ++c)
			{
				const double x = -1.0 + (2.0 * static_cast<double>(c) / static_cast<double>(n - 1));
				vol[((s * n) + r) * n + c] = (x * x) + (y * y) + (z * z);
			}
		}
	}

	const auto mesh = ImVis::Detail3D::ExtractIsosurfaceHost(vol.data(), n, n, n, n, 1, n * n, 0.25);
	EXPECT_GT(mesh.vertices.size(), 100U);
	EXPECT_EQ(mesh.indices.size(), mesh.vertices.size());
	for (const ImVis::Vec3 v : mesh.vertices)
	{
		EXPECT_NEAR(v.Length(), 0.5f, 0.06f);
	}
}

TEST(HexbinTest, PreservesTotalSampleCount)
{
	const std::array<double, 8> xs { 0.0, 0.01, 0.5, 1.0, 1.01, 0.25, 0.75, 0.5 };
	const std::array<double, 8> ys { 0.0, 0.01, 0.5, 1.0, 1.01, 0.75, 0.25, 0.5 };
	const auto hb = ImVis::Detail2D::ComputeHexbinHost(xs, ys, 8);
	std::size_t total = 0;
	for (const auto& cell : hb.cells)
	{
		total += cell.count;
	}
	EXPECT_EQ(total, xs.size());
	EXPECT_GE(hb.maxCount, 2U);
}

TEST(ExportPngTest, WritesValidPngSignatureAndChunks)
{
	const std::filesystem::path outPath = std::filesystem::temp_directory_path() / "imvis_unit_test_export.png";
	const std::array<std::uint8_t, 16> pixels {
		255, 0, 0, 255,   0, 255, 0, 255,
		0, 0, 255, 255,   255, 255, 255, 255
	};
	ASSERT_TRUE(ImVis::WritePngRgba(outPath, 2, 2, pixels));

	std::ifstream ifs(outPath, std::ios::binary);
	ASSERT_TRUE(ifs.is_open());
	std::array<unsigned char, 8> sig {};
	ifs.read(reinterpret_cast<char*>(sig.data()), 8); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
	EXPECT_EQ(sig[0], 0x89U);
	EXPECT_EQ(sig[1], 'P');
	EXPECT_EQ(sig[2], 'N');
	EXPECT_EQ(sig[3], 'G');
	std::filesystem::remove(outPath);
}

TEST(Volume3DAdapterTest, MemoryLocationAndConceptChecks)
{
	std::array<float, 8> data { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f };
	const ImVis::Data::Volume3DView<float> hostVol {
		.data = data.data(),
		.rows = 2,
		.cols = 2,
		.slices = 2,
		.strideRow = 2,
		.strideCol = 1,
		.strideSlice = 4,
		.location = ImVis::Data::MemoryLocation::Host,
		.glBufferId = 0
	};
	EXPECT_TRUE(hostVol.IsHost());
	EXPECT_FALSE(hostVol.IsCudaDevice());
	EXPECT_FALSE(hostVol.IsGlZeroCopy());
	EXPECT_FLOAT_EQ(hostVol.AtHost(1, 1, 1), 7.0f);

	const ImVis::Data::Volume3DView<float> cudaVol {
		.data = data.data(),
		.rows = 2,
		.cols = 2,
		.slices = 2,
		.strideRow = 2,
		.strideCol = 1,
		.strideSlice = 4,
		.location = ImVis::Data::MemoryLocation::CudaDevice,
		.glBufferId = 0
	};
	EXPECT_TRUE(cudaVol.IsCudaDevice());
	EXPECT_FALSE(cudaVol.IsHost());

#if defined(IMVIS_HAS_CUDA) && IMVIS_HAS_CUDA
	static_assert(ImVis::Data::GlCudaVolumeType<ImVis::GlCudaVolume<float>>);
	static_assert(ImVis::Data::Data3D<ImVis::GlCudaVolume<double>>);
	ImVis::GlCudaVolume<float> emptyVol;
	EXPECT_EQ(emptyVol.GlBufferId(), 0U);
	const auto view = ImVis::Data::ToVolume3D(emptyVol);
	EXPECT_TRUE(view.Empty());
#endif
}

TEST(TexMathTest, ConvertsGreekSymbolsAndScripts)
{
	EXPECT_EQ(ImVis::FormatTex("\\alpha + \\beta = \\pi"), "\xCE\xB1 + \xCE\xB2 = \xCF\x80");
	EXPECT_EQ(ImVis::FormatTex("x^2 + u_{0} \\le \\infty"), "x\xC2\xB2 + u\xE2\x82\x80 \xE2\x89\xA4 \xE2\x88\x9E");
	EXPECT_EQ(ImVis::FormatTex("90\\deg \\pm 1"), "90\xC2\xB0 \xC2\xB1 1");
}

TEST(ExportSvgTest, GeneratesValidSvgDocument)
{
	const std::array<double, 4> xs { 0.0, 1.0, 2.0, 3.0 };
	const std::array<double, 4> ys { 0.0, 1.5, 0.5, 2.0 };
	ImVis::SvgPlot2D svg(640, 400);
	svg.Title("Wave \\alpha^2 < 1").XLabel("x").YLabel("y").Plot(xs, ys, "--C0", { .label = "u(x)" });
	const std::string xml = svg.ToSvgString();
	EXPECT_NE(xml.find("<svg "), std::string::npos);
	EXPECT_NE(xml.find("stroke-dasharray=\"8,5\""), std::string::npos);
	EXPECT_NE(xml.find("&lt; 1"), std::string::npos);
	EXPECT_NE(xml.find("</svg>"), std::string::npos);

	const std::filesystem::path outPath = std::filesystem::temp_directory_path() / "imvis_unit_test_export.svg";
	ASSERT_TRUE(svg.Save(outPath));
	EXPECT_GT(std::filesystem::file_size(outPath), 200U);
	std::filesystem::remove(outPath);
}

TEST(ZeroCopyPolicyTest, StoresAndRestoresGlobalPolicy)
{
	const auto prev = ImVis::GlobalZeroCopyPolicy();
	ImVis::SetZeroCopyPolicy(ImVis::ZeroCopyPolicy::WarnOnD2D);
	EXPECT_EQ(ImVis::GlobalZeroCopyPolicy(), ImVis::ZeroCopyPolicy::WarnOnD2D);
	ImVis::SetZeroCopyPolicy(ImVis::ZeroCopyPolicy::StrictAssert);
	EXPECT_EQ(ImVis::GlobalZeroCopyPolicy(), ImVis::ZeroCopyPolicy::StrictAssert);
	ImVis::SetZeroCopyPolicy(prev);
	EXPECT_EQ(ImVis::GlobalZeroCopyPolicy(), prev);
}

TEST(ExportTest, WritesValidMultiFrameAnimatedGif89a)
{
	constexpr int w = 16;
	constexpr int h = 12;
	const std::filesystem::path outPath = std::filesystem::temp_directory_path() / "imvis_unit_test_export.gif";
	std::filesystem::remove(outPath);

	ImVis::GifRecorder recorder;
	ASSERT_TRUE(recorder.Begin(outPath, w, h, 25, 0));
	EXPECT_TRUE(recorder.IsRecording());

	std::vector<std::uint8_t> rgba(static_cast<std::size_t>(w * h * 4), 0U);
	for (int f = 0; f < 3; ++f)
	{
		for (int y = 0; y < h; ++y)
		{
			for (int x = 0; x < w; ++x)
			{
				const std::size_t idx = static_cast<std::size_t>((y * w + x) * 4);
				rgba[idx] = static_cast<std::uint8_t>((x * 16 + f * 40) & 255);
				rgba[idx + 1U] = static_cast<std::uint8_t>((y * 20 + f * 30) & 255);
				rgba[idx + 2U] = static_cast<std::uint8_t>((f * 80) & 255);
				rgba[idx + 3U] = 255U;
			}
		}
		ASSERT_TRUE(recorder.AddFrameRgba(rgba, w, h));
	}
	EXPECT_EQ(recorder.FrameCount(), 3U);
	ASSERT_TRUE(recorder.End());
	EXPECT_FALSE(recorder.IsRecording());

	std::ifstream ifs(outPath, std::ios::binary);
	ASSERT_TRUE(ifs.is_open());
	const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
	ASSERT_GT(bytes.size(), 800U);
	EXPECT_EQ(bytes[0], 'G');
	EXPECT_EQ(bytes[1], 'I');
	EXPECT_EQ(bytes[2], 'F');
	EXPECT_EQ(bytes[3], '8');
	EXPECT_EQ(bytes[4], '9');
	EXPECT_EQ(bytes[5], 'a');
	EXPECT_EQ(bytes.back(), 0x3BU);

	const std::string asStr(bytes.begin(), bytes.end());
	EXPECT_NE(asStr.find("NETSCAPE2.0"), std::string::npos);

	ifs.close();
	std::filesystem::remove(outPath);
}
