#include "ImVis/ImVis.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#if !defined(IMVIS_HAS_LINEAR_ALGEBRA) || !IMVIS_HAS_LINEAR_ALGEBRA
namespace
{
	struct Grid2DHost
	{
		std::vector<double> values {};
		std::size_t rows = 0;
		std::size_t cols = 0;

		[[nodiscard]] double& At(const std::size_t r, const std::size_t c) noexcept IMVIS_LIFETIMEBOUND { return values[(r * cols) + c]; }
	};
}	 // namespace
#endif

int main()
{
	ImVis::App app({ .title = "ImVis — Declarative RAII Scientific Plotting Showcase", .width = 1600, .height = 960, .vsync = true });
	if (!app.IsValid())
	{
		return 1;
	}

	// 1D curves
	constexpr std::size_t kSamples = 256;
	std::vector<double> xs(kSamples);
	std::vector<double> ySin(kSamples);
	std::vector<double> yCos(kSamples);
	std::vector<double> yDamped(kSamples);
	std::vector<double> yLower(kSamples);
	std::vector<double> yUpper(kSamples);

	for (std::size_t i = 0; i < kSamples; ++i)
	{
		const double x = static_cast<double>(i) * 12.0 / static_cast<double>(kSamples - 1);
		xs[i] = x;
		ySin[i] = std::sin(x);
		yCos[i] = std::cos(x) * 0.8;
		yDamped[i] = std::exp(-0.18 * x) * std::sin(2.5 * x);
		yLower[i] = ySin[i] - 0.18;
		yUpper[i] = ySin[i] + 0.18;
	}

	// 2D scalar & velocity fields (using la::Matrix when available)
	constexpr std::size_t kGridN = 64;
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
	la::RowWiseMatrix<double, la::host::defaultHostProvider> zField(kGridN, kGridN);
	la::RowWiseMatrix<double, la::host::defaultHostProvider> uField(kGridN, kGridN);
	la::RowWiseMatrix<double, la::host::defaultHostProvider> vField(kGridN, kGridN);
#else
	Grid2DHost zField { std::vector<double>(kGridN * kGridN), kGridN, kGridN };
	Grid2DHost uField { std::vector<double>(kGridN * kGridN), kGridN, kGridN };
	Grid2DHost vField { std::vector<double>(kGridN * kGridN), kGridN, kGridN };
#endif

	const auto updateFields = [&](const double phase)
	{
		for (std::size_t r = 0; r < kGridN; ++r)
		{
			const double y = -3.0 + (6.0 * static_cast<double>(r) / static_cast<double>(kGridN - 1));
			for (std::size_t c = 0; c < kGridN; ++c)
			{
				const double x = -3.0 + (6.0 * static_cast<double>(c) / static_cast<double>(kGridN - 1));
				const double rad = std::hypot(x, y);
				const double z = (std::sin((rad * 2.2) - phase) / (1.0 + (0.35 * rad * rad))) + (0.25 * std::cos(x) * std::sin(y));
				const double u = -y * std::exp(-0.15 * rad * rad) + (0.2 * std::sin(y + phase));
				const double v = x * std::exp(-0.15 * rad * rad) + (0.2 * std::cos(x + phase));
#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
				zField(r, c) = z;
				uField(r, c) = u;
				vField(r, c) = v;
#else
				zField.At(r, c) = z;
				uField.At(r, c) = u;
				vField.At(r, c) = v;
#endif
			}
		}
	};

	updateFields(0.0);

	// 3D helix curve
	std::vector<double> hx(200), hy(200), hz(200);
	for (std::size_t i = 0; i < 200; ++i)
	{
		const double t = static_cast<double>(i) * 0.1;
		hx[i] = 1.6 * std::cos(t);
		hy[i] = 1.6 * std::sin(t);
		hz[i] = -0.8 + (0.008 * static_cast<double>(i));
	}

	ImVis::Camera3D camera = ImVis::Camera3D::MatlabDefault();
	ImVis::Colormap cmap = ImVis::Colormap::Parula;
	std::size_t themeIdx = 0;
	bool animate = true;
	bool showWireframe = false;
	bool showEdges = false;
	double animSpeed = 1.5;
	std::string notes = "Drag left mouse to orbit 3D plot, scroll to zoom.";

	app.Run([&](const ImVis::FrameContext& frame)
	{
		if (animate)
		{
			updateFields(frame.elapsedSeconds * animSpeed);
		}

		ImVis::MainMenuBar([&]()
		{
			ImVis::Menu("File", [&]()
			{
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

		ImVis::DockSpaceOverViewport();

		ImVis::Window("Controls", [&]()
		{
			ImVis::Text("FPS: " + std::to_string(static_cast<int>(frame.fps)));
			ImVis::Separator();
			ImVis::Checkbox("Animate Wave", animate);
			ImVis::Slider("Speed", animSpeed, 0.1, 5.0);
			ImVis::Checkbox("3D Wireframe (Mesh)", showWireframe);
			ImVis::Checkbox("3D Surface Edges", showEdges);
			ImVis::Checkbox("3D Orthographic", camera.orthographic);
			ImVis::ColormapPicker("Colormap", cmap);
			if (ImVis::Button("Reset 3D View"))
			{
				camera.Reset();
			}
			ImVis::SeparatorText("Notes");
			ImVis::InputText("Note", notes);
		});

		ImVis::Window("2D MATLAB / Matplotlib Suite", [&]()
		{
			ImVis::Subplots("##Grid2D", 2, 2, {}, [&](ImVis::SubplotGrid& fig)
			{
				fig.Axes("Line Styles (-, --, :, -.)", [&](ImVis::Axes2D& ax)
				{
					ax.XLabel("x").YLabel("f(x)").Legend(ImVis::LegendLocation::NorthEast);
					ax.Plot(xs, ySin, "-b", { .label = "sin(x) solid" });
					ax.Plot(xs, yCos, "--r", { .label = "cos(x) dashed" });
					ax.Plot(xs, yDamped, "-.g", { .label = "damped dash-dot" });
					ax.FillBetween(xs, yLower, yUpper, { .label = "Confidence", .alpha = 0.2f });
					ax.AxHLine(0.0, { .label = "Zero" });
				});

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
				fig.Axes("ContourF + Inline Contour", { .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
				{
					ax.ContourF(zField, { .numLevels = 12, .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .colormap = cmap });
					ax.Contour(zField, { .numLevels = 12, .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .color = ImVis::Color4::Black(0.65f), .inlineLabels = true });
				});

				fig.Axes("Velocity Field (Quiver)", { .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
				{
					ax.Quiver(uField, vField, { .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .stride = 4, .colormap = cmap });
				});

				fig.Axes("Velocity Streamplot (RK4)", { .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
				{
					ax.Streamplot(uField, vField, { .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .seedGridX = 12, .seedGridY = 12, .colormap = cmap });
				});
#endif
			});
		});

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
		ImVis::Window("3D OpenGL 4.6 Surface & Curve", [&]()
		{
			ImVis::Plot3D("WaveSurf3D", camera, { .colormap = cmap, .showColorbar = true }, [&](ImVis::Axes3D& ax)
			{
				ax.Title("Real-Time 3D Wave Surface + Helix");
				ax.Labels("X", "Y", "u(x,y)");
				ax.ZLim(-1.5, 1.5);
				ax.Surf(zField, { .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 }, .wireframe = showWireframe, .showEdges = showEdges });
				ax.Plot3(hx, hy, hz, "-w", { .lineWidth = 2.5f });
			});
		});
#endif
	});

	return 0;
}
