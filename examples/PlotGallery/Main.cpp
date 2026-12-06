#include "ImVis/ImVis.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <random>
#include <string>
#include <vector>

namespace
{
	constexpr double kPi = 3.14159265358979323846;

	[[nodiscard]] double MatlabPeaks(const double x, const double y) noexcept
	{
		const double t1 = 3.0 * (1.0 - x) * (1.0 - x) * std::exp(-(x * x) - ((y + 1.0) * (y + 1.0)));
		const double t2 = -10.0 * ((x / 5.0) - (x * x * x) - (y * y * y * y * y)) * std::exp(-(x * x) - (y * y));
		const double t3 = -(1.0 / 3.0) * std::exp(-((x + 1.0) * (x + 1.0)) - (y * y));
		return t1 + t2 + t3;
	}
}	 // namespace

int main()
{
	ImVis::App app({ .title = "ImVis — Complete 2D & 3D Plot Gallery", .width = 1680, .height = 1000, .vsync = true });
	if (!app.IsValid())
	{
		return 1;
	}

	// ---- 1. 1D Line / Discrete / Statistical Data ----
	constexpr std::size_t kLineN = 200;
	std::vector<double> xLine(kLineN), ySolid(kLineN), yDashed(kLineN), yDotted(kLineN), yDashDot(kLineN);
	std::vector<double> yCiLow(kLineN), yCiHigh(kLineN);

	constexpr std::size_t kDiscN = 20;
	std::vector<double> xDisc(kDiscN), yStem(kDiscN), yStairs(kDiscN), yErr(kDiscN), yScatter(kDiscN);

	constexpr std::size_t kBarN = 8;
	std::array<double, kBarN> xBar { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0 };
	std::array<double, kBarN> yBarA { 4.2, 6.8, 5.1, 8.4, 7.2, 9.5, 6.3, 7.9 };

	std::mt19937 rng(42);
	std::normal_distribution<double> normalDist(0.0, 1.0);
	std::normal_distribution<double> shiftedDist(1.4, 0.7);
	std::normal_distribution<double> wideDist(-0.8, 1.35);
	std::vector<double> histSamples(2000);
	std::vector<double> hist2dX(1500), hist2dY(1500);
	std::vector<double> boxA(250), boxB(250), boxC(250);
	for (double& s : histSamples)
	{
		s = normalDist(rng);
	}
	for (std::size_t i = 0; i < 1500; ++i)
	{
		const double gx = normalDist(rng);
		hist2dX[i] = gx;
		hist2dY[i] = (0.65 * gx) + (0.75 * normalDist(rng));
	}
	for (std::size_t i = 0; i < 250; ++i)
	{
		boxA[i] = normalDist(rng);
		boxB[i] = shiftedDist(rng);
		boxC[i] = wideDist(rng);
	}
	boxA.push_back(4.1);
	boxB.push_back(-2.2);

	// Interactive drag tool state
	double dragX = 2.0 * kPi;
	double dragPtX = 3.0;
	double dragPtY = 0.5;
	double rectMinX = 1.0;
	double rectMinY = -0.6;
	double rectMaxX = 4.5;
	double rectMaxY = 0.6;

	// Grouped / Stacked bar chart data (3 series x 4 groups)
	const std::array<std::string_view, 3> barSeriesLabels { "CPU", "GPU", "ZeroCopy" };
	const std::array<double, 12> barGroupVals {
		4.0, 5.2, 6.1, 7.0,
		6.8, 8.1, 7.4, 9.2,
		9.5, 11.2, 10.8, 12.6
	};
	const std::array<double, 4> barGroupTicks { 0.0, 1.0, 2.0, 3.0 };
	const std::array<std::string_view, 4> barGroupNames { "64^2", "128^2", "256^2", "512^2" };
	const std::array<double, 5> piTickPos { 0.0, kPi, 2.0 * kPi, 3.0 * kPi, 4.0 * kPi };
	const std::array<std::string_view, 5> piTickLbl { "0", "pi", "2pi", "3pi", "4pi" };
	const std::array<double, 3> boxTickPos { 1.0, 2.0, 3.0 };
	const std::array<std::string_view, 3> boxTickLbl { "Normal", "Shifted", "Wide" };
	bool stackedBars = false;

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
	// Build a 2D 5-point Poisson Laplacian CSR sparse matrix (6x6 grid -> 36x36 matrix) for Spy(A)
	constexpr std::size_t kLapN = 6;
	constexpr std::size_t kLapDim = kLapN * kLapN;
	using CsrMatT = la::SparseMatrix<double, la::host::defaultHostDomain, la::SparseFormat::CSR>;
	std::vector<CsrMatT::SparseKeyValueTriple> lapTriples;
	for (std::size_t r = 0; r < kLapN; ++r)
	{
		for (std::size_t c = 0; c < kLapN; ++c)
		{
			const std::size_t row = (r * kLapN) + c;
			lapTriples.push_back({ row, row, 4.0 });
			if (r > 0) { lapTriples.push_back({ row, row - kLapN, -1.0 }); }
			if (r + 1 < kLapN) { lapTriples.push_back({ row, row + kLapN, -1.0 }); }
			if (c > 0) { lapTriples.push_back({ row, row - 1U, -1.0 }); }
			if (c + 1 < kLapN) { lapTriples.push_back({ row, row + 1U, -1.0 }); }
		}
	}
	const CsrMatT laplacianCsr(lapTriples, kLapDim, kLapDim);
#endif

	// Digital signal data
	std::vector<double> digT(32), digS(32);
	for (std::size_t i = 0; i < 32; ++i)
	{
		digT[i] = static_cast<double>(i) * 0.25;
		digS[i] = ((i / 2U) % 2U == 0U) ? 1.0 : 0.0;
	}

	// Pie chart data
	const std::array<std::string_view, 5> pieLabels { "CUDA", "OpenGL", "BLAS", "I/O", "GUI" };
	const std::array<double, 5> pieValues { 38.0, 24.0, 18.0, 11.0, 9.0 };

	// Polar curves
	constexpr std::size_t kPolarN = 360;
	std::vector<double> theta(kPolarN), rRose(kPolarN), rCardioid(kPolarN);
	for (std::size_t i = 0; i < kPolarN; ++i)
	{
		const double th = (2.0 * kPi * static_cast<double>(i)) / static_cast<double>(kPolarN - 1);
		theta[i] = th;
		rRose[i] = std::abs(std::cos(3.0 * th));
		rCardioid[i] = 0.5 * (1.0 + std::cos(th));
	}

	// ---- 2. 2D Scalar & Velocity Fields (using la::RowWiseMatrix) ----
	constexpr std::size_t kGridN = 64;
	constexpr std::size_t kPColorR = 24;
	constexpr std::size_t kPColorT = 40;
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
	la::RowWiseMatrix<double, la::host::defaultHostDomain> peaksMat(kGridN, kGridN);
	la::RowWiseMatrix<double, la::host::defaultHostDomain> waveMat(kGridN, kGridN);
	la::RowWiseMatrix<double, la::host::defaultHostDomain> uField(kGridN, kGridN);
	la::RowWiseMatrix<double, la::host::defaultHostDomain> vField(kGridN, kGridN);
	// Curvilinear annular polar mesh for MATLAB-style pcolor(X, Y, C)
	la::RowWiseMatrix<double, la::host::defaultHostDomain> pcolorX(kPColorR, kPColorT);
	la::RowWiseMatrix<double, la::host::defaultHostDomain> pcolorY(kPColorR, kPColorT);
	la::RowWiseMatrix<double, la::host::defaultHostDomain> pcolorC(kPColorR, kPColorT);
	// Non-uniform Chebyshev-stretched rectangular mesh for pcolor(xVec, yVec, C)
	constexpr std::size_t kRectN = 32;
	std::vector<double> rectX(kRectN);
	std::vector<double> rectY(kRectN);
	la::RowWiseMatrix<double, la::host::defaultHostDomain> rectC(kRectN, kRectN);
	for (std::size_t i = 0; i < kRectN; ++i)
	{
		const double cheb = -3.0 * std::cos((kPi * static_cast<double>(i)) / static_cast<double>(kRectN - 1));
		rectX[i] = cheb;
		rectY[i] = cheb;
	}
#endif

	// ---- 3. 3D Lorenz Attractor (Plot3 + Scatter3) ----
	constexpr std::size_t kLorenzN = 1500;
	std::vector<double> lx(kLorenzN), ly(kLorenzN), lz(kLorenzN);
	std::vector<double> sx, sy, sz;
	{
		double x = 0.1;
		double y = 0.0;
		double z = 0.0;
		constexpr double dt = 0.006;
		for (std::size_t i = 0; i < kLorenzN; ++i)
		{
			lx[i] = x;
			ly[i] = y;
			lz[i] = z;
			if ((i % 25U) == 0U)
			{
				sx.push_back(x);
				sy.push_back(y);
				sz.push_back(z);
			}
			const double dx = 10.0 * (y - x);
			const double dy = (x * (28.0 - z)) - y;
			const double dz = (x * y) - ((8.0 / 3.0) * z);
			x += dt * dx;
			y += dt * dy;
			z += dt * dz;
		}
	}

	// ---- 4. 3D Vector Field (Quiver3) ----
	std::vector<double> qx, qy, qz, qu, qv, qw;
	for (int iz = -2; iz <= 2; ++iz)
	{
		for (int iy = -2; iy <= 2; ++iy)
		{
			for (int ix = -2; ix <= 2; ++ix)
			{
				const double x = static_cast<double>(ix) * 0.45;
				const double y = static_cast<double>(iy) * 0.45;
				const double z = static_cast<double>(iz) * 0.45;
				qx.push_back(x);
				qy.push_back(y);
				qz.push_back(z);
				qu.push_back(-y);
				qv.push_back(x);
				qw.push_back(0.35 * std::cos(x * y));
			}
		}
	}

	const auto updateAnimatedData = [&](const double phase)
	{
		for (std::size_t i = 0; i < kLineN; ++i)
		{
			const double x = (static_cast<double>(i) * 4.0 * kPi) / static_cast<double>(kLineN - 1);
			xLine[i] = x;
			ySolid[i] = std::sin(x - phase);
			yDashed[i] = 0.85 * std::cos(x - (0.7 * phase));
			yDotted[i] = 0.65 * std::sin((2.0 * x) + phase);
			yDashDot[i] = std::exp(-0.15 * x) * std::cos((1.8 * x) - phase);
			yCiLow[i] = ySolid[i] - 0.22;
			yCiHigh[i] = ySolid[i] + 0.22;
		}

		for (std::size_t i = 0; i < kDiscN; ++i)
		{
			const double x = static_cast<double>(i) * 0.5;
			xDisc[i] = x;
			yStem[i] = std::exp(-0.2 * x) * std::cos((1.4 * x) - phase);
			yStairs[i] = 0.5 * std::sin((0.8 * x) + (0.5 * phase));
			yScatter[i] = std::sin((0.7 * x) - phase);
			yErr[i] = 0.12 + (0.06 * std::abs(std::cos(x)));
		}

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
		for (std::size_t r = 0; r < kGridN; ++r)
		{
			const double y = -3.0 + (6.0 * static_cast<double>(r) / static_cast<double>(kGridN - 1));
			for (std::size_t c = 0; c < kGridN; ++c)
			{
				const double x = -3.0 + (6.0 * static_cast<double>(c) / static_cast<double>(kGridN - 1));
				peaksMat(r, c) = MatlabPeaks(x, y);
				const double rad = std::hypot(x, y);
				waveMat(r, c) = (std::sin((rad * 2.4) - phase) / (1.0 + (0.3 * rad * rad))) + (0.2 * std::cos(x + phase));
				uField(r, c) = (-y * std::exp(-0.14 * rad * rad)) + (0.25 * std::sin(y + phase));
				vField(r, c) = (x * std::exp(-0.14 * rad * rad)) + (0.25 * std::cos(x + phase));
			}
		}

		for (std::size_t ir = 0; ir < kPColorR; ++ir)
		{
			const double rad = 0.6 + (2.0 * static_cast<double>(ir) / static_cast<double>(kPColorR - 1));
			for (std::size_t it = 0; it < kPColorT; ++it)
			{
				const double ang = (2.0 * kPi * static_cast<double>(it)) / static_cast<double>(kPColorT - 1);
				const double x = rad * std::cos(ang);
				const double y = rad * std::sin(ang);
				pcolorX(ir, it) = x;
				pcolorY(ir, it) = y;
				pcolorC(ir, it) = std::sin((2.5 * rad) - phase) * std::cos(3.0 * ang);
			}
		}

		for (std::size_t r = 0; r < kRectN; ++r)
		{
			for (std::size_t c = 0; c < kRectN; ++c)
			{
				const double rad = std::hypot(rectX[c], rectY[r]);
				rectC(r, c) = std::sin((2.2 * rad) - phase) / (1.0 + (0.25 * rad * rad));
			}
		}
#endif
	};

	updateAnimatedData(0.0);

	// ---- 5. 3D Scalar Volume (for Slice3D & Isosurface) ----
	constexpr std::size_t kVolN = 28;
	std::vector<double> volData(kVolN * kVolN * kVolN);
	const ImVis::Data::Volume3DView<double> volume3D {
		.data = volData.data(),
		.rows = kVolN,
		.cols = kVolN,
		.slices = kVolN,
		.strideRow = kVolN,
		.strideCol = 1,
		.strideSlice = kVolN * kVolN,
		.location = ImVis::Data::MemoryLocation::Host,
		.glBufferId = 0
	};
	for (std::size_t s = 0; s < kVolN; ++s)
	{
		const double z = -1.5 + (3.0 * static_cast<double>(s) / static_cast<double>(kVolN - 1));
		for (std::size_t r = 0; r < kVolN; ++r)
		{
			const double y = -1.5 + (3.0 * static_cast<double>(r) / static_cast<double>(kVolN - 1));
			for (std::size_t c = 0; c < kVolN; ++c)
			{
				const double x = -1.5 + (3.0 * static_cast<double>(c) / static_cast<double>(kVolN - 1));
				const double d1 = std::exp(-((x - 0.5) * (x - 0.5) + (y * y) + (z * z)) * 1.8);
				const double d2 = std::exp(-((x + 0.5) * (x + 0.5) + ((y - 0.35) * (y - 0.35)) + ((z + 0.25) * (z + 0.25))) * 1.8);
				const double d3 = std::exp(-((x * x) + ((y + 0.5) * (y + 0.5)) + ((z - 0.45) * (z - 0.45))) * 2.0);
				volData[((s * kVolN) + r) * kVolN + c] = d1 + d2 + d3;
			}
		}
	}

	// State
	ImVis::Camera3D camSurf = ImVis::Camera3D::MatlabDefault();
	ImVis::Camera3D camMesh = ImVis::Camera3D::View(-45.0f, 35.0f, 3.3f);
	ImVis::Camera3D camCurve = ImVis::Camera3D::View(-30.0f, 22.0f, 3.4f);
	ImVis::Camera3D camQuiver = ImVis::Camera3D::View(-40.0f, 28.0f, 3.2f);
	ImVis::Camera3D camSlice = ImVis::Camera3D::View(-35.0f, 28.0f, 3.3f);
	ImVis::Camera3D camVolShow = ImVis::Camera3D::View(-38.0f, 26.0f, 3.2f);
	ImVis::Camera3D camIso = ImVis::Camera3D::View(-40.0f, 24.0f, 3.1f);
	ImVis::Camera3D camContour3 = ImVis::Camera3D::View(-37.5f, 32.0f, 3.3f);
	ImVis::Camera3D camWaterfall = ImVis::Camera3D::View(-35.0f, 26.0f, 3.3f);
	ImVis::Camera3D camBar3 = ImVis::Camera3D::View(-42.0f, 28.0f, 3.3f);

	// Data for Tab 6 (Area, ECDF, PolarHistogram, EventPlot, Bar3)
	std::vector<double> areaX(40), areaA(40), areaB(40), areaC(40);
	for (std::size_t i = 0; i < 40; ++i)
	{
		areaX[i] = static_cast<double>(i) * 0.25;
		areaA[i] = 1.2 + (0.6 * std::sin(areaX[i] * 0.6));
		areaB[i] = 0.9 + (0.4 * std::cos(areaX[i] * 0.9));
		areaC[i] = 0.7 + (0.3 * std::sin(areaX[i] * 1.3 + 1.0));
	}
	std::vector<double> roseAngles;
	roseAngles.reserve(600);
	for (int i = 0; i < 600; ++i)
	{
		const double u = static_cast<double>(i) / 600.0;
		roseAngles.push_back((u * 2.0 * kPi) + (0.45 * std::sin(4.0 * kPi * u)));
	}
	std::vector<double> eventsCh1, eventsCh2, eventsCh3;
	for (int i = 0; i < 36; ++i)
	{
		const double t = static_cast<double>(i) * 0.28 + (0.09 * std::sin(static_cast<double>(i) * 2.3));
		if (i % 2 == 0) { eventsCh1.push_back(t); }
		if (i % 3 != 0) { eventsCh2.push_back(t + 0.12); }
		if (i % 4 == 1 || i % 5 == 0) { eventsCh3.push_back(t + 0.05); }
	}
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
	la::RowWiseMatrix<double, la::host::defaultHostDomain> bar3Mat(5, 6);
	for (std::size_t r = 0; r < 5; ++r)
	{
		for (std::size_t c = 0; c < 6; ++c)
		{
			bar3Mat(r, c) = 1.0 + (2.5 * std::sin(0.55 * static_cast<double>(r + 1)) * std::cos(0.45 * static_cast<double>(c + 1))) + (0.35 * static_cast<double>(r + c));
		}
	}
#endif

	double sliceXPos = 0.50;
	double sliceYPos = 0.50;
	double sliceZPos = 0.50;
	double isoThreshold = 0.62;
	std::size_t volTransferIdx = 0; // 0=Linear, 1=Quadratic, 2=IsoBand, 3=MIP
	float volOpacity = 2.0f;
	float volMinThresh = 0.12f;

	ImVis::Colormap cmap = ImVis::Colormap::Parula;
	std::size_t themeIdx = 0;
	std::size_t shadingIdx = 1; // 0=Flat, 1=Faceted, 2=Interp
	std::size_t contourPatIdx = 0; // 0=Solid, 1=Dashed, 2=Dotted, 3=DashDot
	bool animate = true;
	bool useGpu2DShaders = true;
	bool showContours = true;
	bool dashedNegContours = true;
	bool pcolorUseRect = false;
	bool showSurfEdges = false;
	bool ortho3D = false;
	double speed = 1.2;
	double animPhase = 0.0;

	int gifFps = 25;
	std::string exportStatus {};

	app.Run([&](const ImVis::FrameContext& frame)
	{
		const auto exportPng = [&]()
		{
			const bool ok = ImVis::SaveFig("imvis_gallery.png", frame.framebufferWidth, frame.framebufferHeight);
			exportStatus = ok ? "Saved imvis_gallery.png" : "Export failed";
		};
		const auto toggleGifRecording = [&]()
		{
			if (app.IsRecording())
			{
				const std::size_t frames = app.RecordedFrameCount();
				app.StopRecording();
				exportStatus = "Saved imvis_gallery.gif (" + std::to_string(frames) + " frames)";
			}
			else
			{
				app.StartRecording("imvis_gallery.gif", gifFps);
				exportStatus = "Recording imvis_gallery.gif...";
			}
		};

		if (ImVis::IsShortcutPressed(ImGuiKey_S))
		{
			exportPng();
		}
		if (ImVis::IsShortcutPressed(ImGuiKey_R) || ImVis::IsKeyPressed(ImGuiKey_F9))
		{
			toggleGifRecording();
		}
		if (animate)
		{
			animPhase += frame.deltaSeconds * speed;
			updateAnimatedData(animPhase);
		}

		camSurf.orthographic = ortho3D;
		camMesh.orthographic = ortho3D;
		camCurve.orthographic = ortho3D;
		camQuiver.orthographic = ortho3D;
		camSlice.orthographic = ortho3D;
		camVolShow.orthographic = ortho3D;
		camIso.orthographic = ortho3D;
		camContour3.orthographic = ortho3D;

		ImVis::MainMenuBar([&]()
		{
			ImVis::Menu("File", [&]()
			{
				if (ImVis::MenuItem("Export PNG (imvis_gallery.png)", "Ctrl+S"))
				{
					exportPng();
				}
				if (ImVis::MenuItem("Export Vector SVG (imvis_plot.svg)"))
				{
					ImVis::SvgPlot2D svg(860, 520);
					svg.Title("Wave Solution u(x, t) = sin(x - \\omega t) + \\alpha^2")
						.XLabel("x [m]")
						.YLabel("u_0(x)")
						.Plot(xLine, ySolid, "-C0", { .label = "sin(x)" })
						.Plot(xLine, yDashed, "--C1", { .label = "cos(x)" });
					const bool ok = svg.Save("imvis_plot.svg");
					exportStatus = ok ? "Saved imvis_plot.svg" : "SVG export failed";
				}
				if (ImVis::MenuItem(app.IsRecording() ? "Stop GIF Recording" : "Record GIF (imvis_gallery.gif)", "Ctrl+R / F9"))
				{
					toggleGifRecording();
				}
				ImVis::Separator();
				if (ImVis::MenuItem("Quit", "Alt+F4"))
				{
					app.RequestClose();
				}
			});
			ImVis::Menu("Theme", [&]()
			{
				if (ImVis::MenuItem("MATLAB Dark", {}, themeIdx == 0))
				{
					themeIdx = 0;
					app.SetTheme(ImVis::Theme::MatlabDark());
				}
				if (ImVis::MenuItem("MATLAB Light", {}, themeIdx == 1))
				{
					themeIdx = 1;
					app.SetTheme(ImVis::Theme::MatlabLight());
				}
				if (ImVis::MenuItem("Matplotlib Classic", {}, themeIdx == 2))
				{
					themeIdx = 2;
					app.SetTheme(ImVis::Theme::MatplotlibClassic());
				}
				if (ImVis::MenuItem("Seaborn Darkgrid", {}, themeIdx == 3))
				{
					themeIdx = 3;
					app.SetTheme(ImVis::Theme::SeabornDarkgrid());
				}
			});
		});

		ImVis::DockSpaceLeftCenter("Gallery Controls", "ImVis Complete Plot Gallery", 0.18f);

		// ---- Controls Sidebar ----
		ImVis::Window("Gallery Controls", [&]()
		{
			ImVis::Text("FPS: " + std::to_string(static_cast<int>(frame.fps)));
			if (!exportStatus.empty())
			{
				ImVis::TextColored(ImVis::Color4::Green(), exportStatus);
			}
			ImVis::Separator();
			ImVis::Checkbox("Animate", animate);
			ImVis::Slider("Speed", speed, 0.1, 4.0);
			ImVis::ColormapPicker("Colormap", cmap);

			ImVis::SeparatorText("2D Field Options");
			ImVis::Checkbox("Use GPU Shaders (vs CPU)", useGpu2DShaders);
			ImVis::TextDisabled(useGpu2DShaders ? "Active: OpenGL 4.6 Shaders" : "Active: CPU Processing");
			ImVis::Checkbox("Show Contours", showContours);
			ImVis::Checkbox("Dashed Negative Contours", dashedNegContours);
			ImVis::Combo("Contour Pattern", contourPatIdx, std::array<std::string_view, 4> { "Solid (-)", "Dashed (--)", "Dotted (:)", "Dash-Dot (-.)" });
			ImVis::Checkbox("Stacked BarGroups", stackedBars);
			ImVis::Checkbox("PColor: Rectangle (vs Annulus)", pcolorUseRect);
			ImVis::Combo("PColor Shading", shadingIdx, std::array<std::string_view, 3> { "Flat", "Faceted (Grid)", "Interp (Smooth)" });

			ImVis::SeparatorText("3D Volume Controls");
			ImVis::Slider("Slice X", sliceXPos, 0.0, 1.0);
			ImVis::Slider("Slice Y", sliceYPos, 0.0, 1.0);
			ImVis::Slider("Slice Z", sliceZPos, 0.0, 1.0);
			ImVis::Slider("Iso Value", isoThreshold, 0.15, 1.15);
			ImVis::Combo("VolShow Transfer", volTransferIdx, std::array<std::string_view, 4> { "Linear", "Quadratic", "IsoBand", "MIP (Max Intensity)" });
			ImVis::Slider("VolShow Opacity", volOpacity, 0.2f, 5.0f);
			ImVis::Slider("VolShow Threshold", volMinThresh, 0.0f, 0.8f);

			ImVis::SeparatorText("3D Camera");
			ImVis::Checkbox("Surface Edges", showSurfEdges);
			ImVis::Checkbox("Orthographic 3D", ortho3D);
			if (ImVis::Button("Reset All 3D Cameras"))
			{
				camSurf = ImVis::Camera3D::MatlabDefault();
				camMesh = ImVis::Camera3D::View(-45.0f, 35.0f, 3.3f);
				camCurve = ImVis::Camera3D::View(-30.0f, 22.0f, 3.4f);
				camQuiver = ImVis::Camera3D::View(-40.0f, 28.0f, 3.2f);
			}
			ImVis::SameLine();
			if (ImVis::Button("Top XY"))
			{
				camSurf = ImVis::Camera3D::View(0.0f, 89.0f, 3.2f);
			}

			ImVis::SeparatorText("Capture / Export");
			ImVis::Slider("GIF FPS", gifFps, 1, 60);
			if (ImVis::Button(app.IsRecording() ? "Stop GIF Recording (Ctrl+R)" : "Record GIF (Ctrl+R)"))
			{
				toggleGifRecording();
			}
			if (app.IsRecording())
			{
				ImVis::TextColored(ImVis::Color4::Red(), "REC: " + std::to_string(app.RecordedFrameCount()) + " frames");
			}
		});

		// ---- Main Tabbed Plot Gallery ----
		ImVis::Window("ImVis Complete Plot Gallery", [&]()
		{
			ImVis::TabBar("GalleryTabs", [&]()
			{
				// TAB 1: 1D / Discrete / Statistical / Polar (2x3)
				ImVis::TabItem("2D Lines, Discrete & Stats", [&]()
				{
					ImVis::Subplots("##Sub2D_1D", 2, 3, {}, [&](ImVis::SubplotGrid& fig)
					{
						fig.Axes("Line Styles (-, --, :, -.) + FillBetween", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("x").YLabel("y").XTicks(piTickPos, piTickLbl).Legend(ImVis::LegendLocation::NorthEast);
							ax.FillBetween(xLine, yCiLow, yCiHigh, { .label = "95% Band", .alpha = 0.18f });
							ax.Plot(xLine, ySolid, "-b", { .label = "Solid (-)" });
							ax.Plot(xLine, yDashed, "--r", { .label = "Dashed (--)" });
							ax.Plot(xLine, yDotted, ":g", { .label = "Dotted (:)" });
							ax.Plot(xLine, yDashDot, "-.m", { .label = "Dash-Dot (-.)" });
							ax.AxHLine(0.0, { .label = "y = 0" });
							ax.AxVLine(2.0 * kPi, { .label = "x = 2pi" });
						});

						fig.Axes("Scatter + Asymmetric & Horizontal ErrorBar", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("Sample").YLabel("Measurement").Legend(ImVis::LegendLocation::NorthEast);
							std::vector<double> errLow(yErr.size()), errHigh(yErr.size()), xErr(yErr.size(), 0.15);
							for (std::size_t i = 0; i < yErr.size(); ++i)
							{
								errLow[i] = yErr[i] * 0.7;
								errHigh[i] = yErr[i] * 1.4;
							}
							ax.ErrorBar(xDisc, yScatter, errLow, errHigh, { .label = "Asym Y-Err" });
							ax.ErrorBarH(xDisc, yScatter, xErr, { .label = "X-Err" });
							ax.Scatter(xDisc, yScatter, { .label = "Data", .marker = ImVis::MarkerStyle::Circle, .markerSize = 5.5f });
							ax.Annotation(xDisc[5], yScatter[5], ImVis::Color4::Yellow(), { 12.0f, -18.0f }, "Peak");
						});

						fig.Axes("Stem & Stairs", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("k").YLabel("Amplitude").Legend(ImVis::LegendLocation::NorthEast);
							ax.Stem(xDisc, yStem, { .label = "Stem" });
							ax.Stairs(xDisc, yStairs, { .label = "Stairs" });
						});

						fig.Axes("BarGroups (Grouped / Stacked)", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("Grid Size").YLabel("Perf").XTicks(barGroupTicks, barGroupNames).Legend(ImVis::LegendLocation::NorthWest);
							ax.BarGroups(barSeriesLabels, barGroupVals, 3, 4, 0.67, 0.0, stackedBars, false);
						});

						fig.Axes("Histogram (N=2000 Normal)", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("Value").YLabel("Count");
							ax.Histogram(histSamples, 30, { .label = "N(0,1)" });
						});

						fig.Axes("PolarPlot (True Polar Grid)", { .equalAspect = true }, [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("Re").YLabel("Im").Legend(ImVis::LegendLocation::NorthEast);
							ax.PolarGrid(1.0, 4, 30);
							ax.PolarPlot(theta, rRose, { .label = "|cos(3t)|" });
							ax.PolarPlot(theta, rCardioid, { .label = "Cardioid", .pattern = ImVis::LinePattern::Dashed });
						});
					});
				});

				// TAB 2: 2D Scalar & Velocity Fields (2x3 + MATLAB Colorbar)
				ImVis::TabItem("2D Fields (Imagesc, PColor, LIC, Quiver, Stream)", [&]()
				{
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
					const ImVis::RenderBackend backend2D = useGpu2DShaders ? ImVis::RenderBackend::GpuShader : ImVis::RenderBackend::Cpu;
					const ImVis::ShadingMode pcolorShading = static_cast<ImVis::ShadingMode>(shadingIdx);
					const ImVis::Vec2 avail = ImVis::GetContentRegionAvail();
					const float gridW = std::max(300.0f, avail.x - 82.0f);

					ImVis::Subplots("##Sub2D_Fields", 2, 3, { .size = { gridW, avail.y } }, [&](ImVis::SubplotGrid& fig)
					{
						fig.Axes(useGpu2DShaders ? "Imagesc (GPU Shader)##ImagescPlot" : "Imagesc (CPU)##ImagescPlot", { .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("x").YLabel("y");
							ax.Imagesc(peaksMat, "PeaksGpu", { -3.0, 3.0 }, { -3.0, 3.0 }, -6.5, 8.2, cmap, showContours, backend2D);
						});

						const char* pcolorTitle = pcolorUseRect
							? (useGpu2DShaders ? "PColor Chebyshev Rect (GPU)##PColorPlot" : "PColor Chebyshev Rect (CPU)##PColorPlot")
							: (useGpu2DShaders ? "PColor Curvilinear Annulus (GPU)##PColorPlot" : "PColor Curvilinear Annulus (CPU)##PColorPlot");
						fig.Axes(pcolorTitle, { .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("x").YLabel("y");
							const ImVis::PColorOptions pcOpts { .scaleMin = -1.0, .scaleMax = 1.0, .colormap = cmap, .shading = pcolorShading, .overlayContours = showContours, .backend = backend2D };
							if (pcolorUseRect)
							{
								ax.PColor(rectX, rectY, rectC, pcOpts, "PColorRect");
							}
							else
							{
								ax.PColor(pcolorX, pcolorY, pcolorC, pcOpts, "PColorAnnulus");
							}
						});

						fig.Axes("ContourF + Inline Labels##ContourPlot", { .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("x").YLabel("y");
							ax.ContourF(waveMat, { .numLevels = 12, .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .colormap = cmap });
							if (showContours)
							{
								const auto cPat = static_cast<ImVis::LinePattern>(contourPatIdx);
								ax.Contour(waveMat, { .numLevels = 12, .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .color = ImVis::Color4::Black(0.75f), .pattern = cPat, .dashedNegative = dashedNegContours, .inlineLabels = true });
							}
						});

						fig.Axes(useGpu2DShaders ? "LIC Velocity Field (GPU)##LicPlot" : "LIC Velocity Field (CPU)##LicPlot", { .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("x").YLabel("y");
							ax.LicField(uField, vField, { .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .colormap = cmap, .maxSpeed = 1.6f, .backend = backend2D }, "LicGallery");
						});

						fig.Axes(useGpu2DShaders ? "Quiver (GPU Instanced)##QuiverPlot" : "Quiver (CPU DrawList)##QuiverPlot", { .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("x").YLabel("y");
							ax.Quiver(uField, vField, { .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .stride = 4, .scale = 1.15f, .colormap = cmap }, "QuiverGallery", backend2D);
						});

						fig.Axes("Streamplot (RK4 Streamlines)##StreamPlot", { .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("x").YLabel("y");
							ax.Streamplot(uField, vField, { .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .seedGridX = 12, .seedGridY = 12, .colormap = cmap });
						});
					});
					ImVis::SameLine();
					ImVis::Colorbar("Scale", -1.0, 1.0, cmap, { 72.0f, avail.y });
#else
					ImVis::Text("Enable IMVIS_USE_LINEAR_ALGEBRA=ON or C++23 std::mdspan to display 2D matrix fields.");
#endif
				});

				// TAB 3: 3D OpenGL 4.6 Gallery (2x2 Grid)
				ImVis::TabItem("3D Gallery (Surf, Mesh, Plot3, Quiver3)", [&]()
				{
					const ImVis::Vec2 avail = ImVis::GetContentRegionAvail();
					const float halfW = std::max(240.0f, (avail.x - 16.0f) * 0.5f);
					const float halfH = std::max(220.0f, (avail.y - 16.0f) * 0.5f);

					ImVis::Table("Grid3D", 2, { .rowBg = false, .borders = false }, [&](const ImVis::TableScope& t)
					{
						t.NextRow();
						t.NextColumn();
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
						ImVis::Plot3D("GallerySurf", camSurf, { .size = { halfW - 84.0f, halfH }, .colormap = cmap, .showColorbar = true }, [&](ImVis::Axes3D& ax)
						{
							ax.Title(showContours ? "SurfC — MATLAB Peaks + Floor Contours" : "Surf — MATLAB Peaks");
							ax.Labels("X", "Y", "Z");
							ax.Surf(peaksMat, { .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .wireframe = false, .showEdges = showSurfEdges, .floorContours = showContours });
						});
#endif
						t.NextColumn();
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
						ImVis::Plot3D("GalleryMesh", camMesh, { .size = { halfW - 84.0f, halfH }, .colormap = cmap, .showColorbar = true }, [&](ImVis::Axes3D& ax)
						{
							ax.Title("Mesh — Animated 3D Wave");
							ax.Labels("X", "Y", "u(x,y)");
							ax.ZLim(-1.4, 1.4);
							ax.Mesh(waveMat, { .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 } });
						});
#endif

						t.NextRow();
						t.NextColumn();
						ImVis::Plot3D("GalleryPlot3", camCurve, { .size = { halfW, halfH }, .colormap = cmap, .showColorbar = false }, [&](ImVis::Axes3D& ax)
						{
							ax.Title("Plot3 + Scatter3 — Lorenz Attractor");
							ax.Labels("X", "Y", "Z");
							ax.XLim(-22.0, 22.0).YLim(-28.0, 28.0).ZLim(0.0, 52.0);
							ax.Plot3(lx, ly, lz, "-c", { .lineWidth = 1.6f });
							ax.Scatter3(sx, sy, sz, { .color = ImVis::Color4::Yellow(), .marker = ImVis::MarkerStyle::Circle, .markerSize = 4.5f });
						});

						t.NextColumn();
						ImVis::Plot3D("GalleryQuiver3", camQuiver, { .size = { halfW, halfH }, .colormap = cmap, .showColorbar = false }, [&](ImVis::Axes3D& ax)
						{
							ax.Title("Quiver3 — 3D Vortex Cones");
							ax.Labels("X", "Y", "Z");
							ax.XLim(-1.1, 1.1).YLim(-1.1, 1.1).ZLim(-1.1, 1.1);
							ax.Quiver3(qx, qy, qz, qu, qv, qw, { .lengthScale = 0.28f, .lineWidth = 2.0f, .colorByMagnitude = true });
						});
					});
				});

				// TAB 4: Stats, Dual-Axis, Interactive Drag Tools, Hexbin, Spy, Pie, Digital
				ImVis::TabItem("Stats, Hexbin, Spy & Interactive", [&]()
				{
					ImVis::Subplots("##Sub2D_Stats", 2, 4, {}, [&](ImVis::SubplotGrid& fig)
					{
						fig.Axes("BoxPlot & ViolinPlot (KDE)", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("Group").YLabel("Distribution").XTicks(boxTickPos, boxTickLbl);
							ax.ViolinPlot(1.0, boxA, 0.34, { .color = ImVis::Color4::Blue() });
							ax.BoxPlot(1.0, boxA, 0.22, { .color = ImVis::Color4::Blue() });
							ax.ViolinPlot(2.0, boxB, 0.34, { .color = ImVis::Color4::Red() });
							ax.BoxPlot(2.0, boxB, 0.22, { .color = ImVis::Color4::Red() });
							ax.ViolinPlot(3.0, boxC, 0.34, { .color = ImVis::Color4::Green() });
							ax.BoxPlot(3.0, boxC, 0.22, { .color = ImVis::Color4::Green() });
						});

						fig.Axes("Hexbin (Hexagonal 2D Binning)", { .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("X").YLabel("Y");
							ax.Hexbin(hist2dX, hist2dY, { .gridSize = 18, .colormap = cmap });
						});

						fig.Axes("Histogram2D (Bivariate Normal)", { .colormap = cmap }, [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("X").YLabel("Y");
							ax.Histogram2D(hist2dX, hist2dY, 28, 28, "Density");
						});

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
						fig.Axes("Spy(la::CsrMatrix) — 2D Laplacian", { .equalAspect = true }, [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("Col").YLabel("Row");
							ax.Spy(laplacianCsr, { .label = "nnz", .color = ImVis::Color4::Cyan(), .markerSize = 3.5f });
						});
#endif

						fig.Axes("Dual Y-Axis + DragLine/Point/Rect", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("x").YLabel("sin(x)").Y2Label("10 * cos(x)").Legend(ImVis::LegendLocation::NorthEast);
							ax.UseY1();
							ax.Plot(xLine, ySolid, "-b", { .label = "Left Y1" });
							ax.DragLineX(0, dragX, ImVis::Color4::Yellow(), 1.8f);
							ax.TagX(dragX, ImVis::Color4::Yellow(), "Cursor");
							ax.DragPoint(1, dragPtX, dragPtY, ImVis::Color4::Cyan(), 5.5f);
							ax.DragRect(2, rectMinX, rectMinY, rectMaxX, rectMaxY, ImVis::Color4::Green());

							ax.UseY2();
							std::vector<double> y2(xLine.size());
							for (std::size_t i = 0; i < xLine.size(); ++i) { y2[i] = yDashed[i] * 10.0; }
							ax.Plot(xLine, y2, "--r", { .label = "Right Y2" });
						});

						fig.Axes("BarH (Horizontal Bars)", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("Throughput").YLabel("Benchmark");
							ax.BarH(yBarA, xBar, 0.55, { .label = "GPU" });
						});

						fig.Axes("Pie Chart (Frame Time Breakdown)", { .equalAspect = true, .noMouseText = true }, [&](ImVis::Axes2D& ax)
						{
							ax.XLim(0.0, 1.0).YLim(0.0, 1.0);
							ax.Pie(pieLabels, pieValues, 0.5, 0.5, 0.40);
						});

						fig.Axes("Digital Signals (Logic Channels)", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("t [ms]").YLabel("Channel").XLim(0.0, 8.0).YLim(-0.2, 2.6);
							ax.Digital(digT, digS, { .label = "CLK" });
							std::vector<double> digData(digT.size());
							for (std::size_t i = 0; i < digT.size(); ++i)
							{
								digData[i] = 1.3 + (((i / 3U) % 2U == 1U) ? 1.0 : 0.0);
							}
							ax.Digital(digT, digData, { .label = "DATA" });
						});
					});
				});

				// TAB 5: 3D Volumetric (Slice3D, VolShow Ray-Marching, Isosurface, Contour3)
				ImVis::TabItem("3D Volumetric & Contour3", [&]()
				{
					const ImVis::Vec2 avail = ImVis::GetContentRegionAvail();
					const float halfW = std::max(240.0f, (avail.x - 16.0f) * 0.5f);
					const float halfH = std::max(220.0f, (avail.y - 16.0f) * 0.5f);

					ImVis::Table("GridVol3D", 2, { .rowBg = false, .borders = false }, [&](const ImVis::TableScope& t)
					{
						t.NextRow();
						t.NextColumn();
						ImVis::Plot3D("VolSlice3D", camSlice, { .size = { halfW - 78.0f, halfH }, .colormap = cmap, .showColorbar = true }, [&](ImVis::Axes3D& ax)
						{
							ax.Title("Slice3D — Orthogonal Volume Slices");
							ax.Labels("X", "Y", "Z");
							ax.Slice3D(volume3D, { .domainX = { -1.5, 1.5 }, .domainY = { -1.5, 1.5 }, .domainZ = { -1.5, 1.5 }, .sliceX = sliceXPos, .sliceY = sliceYPos, .sliceZ = sliceZPos });
						});

						t.NextColumn();
						ImVis::Plot3D("VolRayMarch", camVolShow, { .size = { halfW - 78.0f, halfH }, .colormap = cmap, .showColorbar = true }, [&](ImVis::Axes3D& ax)
						{
							ax.Title("VolShow — GPU Ray-Marched 3D Volume");
							ax.Labels("X", "Y", "Z");
							ax.VolShow(volume3D, {
								.domainX = { -1.5, 1.5 },
								.domainY = { -1.5, 1.5 },
								.domainZ = { -1.5, 1.5 },
								.transfer = static_cast<ImVis::TransferFunction>(volTransferIdx),
								.opacityScale = volOpacity,
								.minThreshold = volMinThresh,
								.isoCenter = static_cast<float>(std::clamp(isoThreshold / 1.5, 0.05, 0.95)),
								.isoWidth = 0.10f,
								.numSteps = 128
							});
						});

						t.NextRow();
						t.NextColumn();
						ImVis::Plot3D("VolIsosurface", camIso, { .size = { halfW, halfH }, .colormap = cmap, .showColorbar = false }, [&](ImVis::Axes3D& ax)
						{
							ax.Title("Isosurface — 3D Marching Tetrahedra");
							ax.Labels("X", "Y", "Z");
							ax.Isosurface(volume3D, isoThreshold, { .domainX = { -1.5, 1.5 }, .domainY = { -1.5, 1.5 }, .domainZ = { -1.5, 1.5 }, .wireframe = showSurfEdges });
						});

						t.NextColumn();
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
						ImVis::Plot3D("VolContour3", camContour3, { .size = { halfW, halfH }, .colormap = cmap, .showColorbar = false }, [&](ImVis::Axes3D& ax)
						{
							ax.Title("Contour3 (Styled) + Dashed Plot3");
							ax.Labels("X", "Y", "Z");
							const auto cPat = static_cast<ImVis::LinePattern>(contourPatIdx);
							ax.Contour3(peaksMat, { .numLevels = 14, .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .lineWidth = 2.0f, .pattern = cPat, .dashedNegative = dashedNegContours });
							std::vector<double> cx(80), cy(80), cz(80);
							for (std::size_t i = 0; i < 80; ++i)
							{
								const double a = (2.0 * kPi * static_cast<double>(i)) / 79.0;
								cx[i] = 2.2 * std::cos(a);
								cy[i] = 2.2 * std::sin(a);
								cz[i] = 2.0 + (2.5 * std::sin(2.0 * a));
							}
							ax.Plot3(cx, cy, cz, "--w", { .lineWidth = 2.2f });
						});
#endif
					});
				});

				// TAB 6: Extended 2D & 3D Parity (Area, ECDF, PolarHistogram, EventPlot, Waterfall, Bar3)
				ImVis::TabItem("Extended (Area, ECDF, Rose, Waterfall, Bar3)", [&]()
				{
					const ImVis::Vec2 avail = ImVis::GetContentRegionAvail();
					const float topH = std::max(220.0f, (avail.y - 16.0f) * 0.48f);
					const float botH = std::max(220.0f, avail.y - topH - 16.0f);
					const float halfW = std::max(240.0f, (avail.x - 16.0f) * 0.5f);

					ImVis::Subplots("##Sub2D_Ext", 1, 4, { .size = { avail.x, topH } }, [&](ImVis::SubplotGrid& fig)
					{
						fig.Axes("Stacked Area (stackplot)", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("t").YLabel("Energy").Legend(ImVis::LegendLocation::NorthWest);
							const std::array<std::span<const double>, 3> series { areaA, areaB, areaC };
							const std::array<std::string_view, 3> lbls { "Kinetic", "Potential", "Thermal" };
							ax.Area(areaX, series, lbls, 0.55f);
						});

						fig.Axes("ECDF (Empirical CDF)", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("Sample").YLabel("F(x)").YLim(0.0, 1.05).Legend(ImVis::LegendLocation::SouthEast);
							ax.Ecdf(boxA, { .label = "Group A" });
							ax.Ecdf(boxB, { .label = "Group B" });
						});

						fig.Axes("PolarHistogram (Wind Rose)", { .equalAspect = true }, [&](ImVis::Axes2D& ax)
						{
							ax.PolarGrid(1.0, 4, 30);
							ax.PolarHistogram(roseAngles, 18, { .label = "Directions", .color = ImVis::Color4::Cyan() });
						});

						fig.Axes("EventPlot (Spike Raster)", [&](ImVis::Axes2D& ax)
						{
							ax.XLabel("Time [s]").YLabel("Channel").YLim(0.2, 3.8).Legend(ImVis::LegendLocation::NorthEast);
							ax.EventPlot(eventsCh1, 1.0, 0.65, { .label = "Ch 1", .lineWidth = 2.0f });
							ax.EventPlot(eventsCh2, 2.0, 0.65, { .label = "Ch 2", .lineWidth = 2.0f });
							ax.EventPlot(eventsCh3, 3.0, 0.65, { .label = "Ch 3", .lineWidth = 2.0f });
						});
					});

					ImVis::Table("GridExt3D", 2, { .rowBg = false, .borders = false }, [&](const ImVis::TableScope& t)
					{
						t.NextRow();
						t.NextColumn();
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
						ImVis::Plot3D("ExtWaterfall", camWaterfall, { .size = { halfW - 78.0f, botH }, .colormap = cmap, .showColorbar = true }, [&](ImVis::Axes3D& ax)
						{
							ax.Title("Waterfall — 3D Curtain Slices (Hover for Data Cursor)");
							ax.Labels("X", "Y", "Z");
							ax.Waterfall(peaksMat, { .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .rowStride = 3 });
						});
#endif
						t.NextColumn();
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
						ImVis::Plot3D("ExtBar3", camBar3, { .size = { halfW - 78.0f, botH }, .colormap = cmap, .showColorbar = true }, [&](ImVis::Axes3D& ax)
						{
							ax.Title("Bar3 — 3D Shaded Matrix Bars");
							ax.Labels("Col", "Row", "Value");
							ax.Bar3(bar3Mat, { .barWidth = 0.72f, .colorByHeight = true });
						});
#endif
					});
				});
			});
		});
	});

	return 0;
}
