#include "ImVis/ImVis.h"
#include "WaveStep.h"

#include <cstddef>
#include <string>

int main()
{
	ImVis::App app({ .title = "ImVis — Real-Time Zero-Copy CUDA 2D Wave PDE Solver (fp64)", .width = 1600, .height = 960, .vsync = false });
	if (!app.IsValid())
	{
		return 1;
	}

	constexpr std::size_t kN = 256;

	// Tier-0 True Zero-Copy: OpenGL SSBOs registered with CUDA (0 H2D, 0 D2H, 0 D2D)
	ImVis::GlCudaMatrix<double, ImVis::Data::Layout2D::ColumnMajor> uPrev(kN, kN);
	ImVis::GlCudaMatrix<double, ImVis::Data::Layout2D::ColumnMajor> uCur(kN, kN);
	ImVis::GlCudaMatrix<double, ImVis::Data::Layout2D::ColumnMajor> uNext(kN, kN);

	const auto resetSimulation = [&]()
	{
		auto mPrev = uPrev.MapCuda();
		auto mCur = uCur.MapCuda();
		ImVisExample::InitWaveFieldCuda(mPrev.DeviceData(), mCur.DeviceData(), kN, kN);
	};
	resetSimulation();

	ImVis::Camera3D camera = ImVis::Camera3D::MatlabDefault();
	ImVis::Colormap cmap = ImVis::Colormap::Parula;
	bool paused = false;
	bool wireframe = false;
	int substeps = 4;
	double alpha = 0.22;
	double damping = 0.002;
	std::size_t bufferPhase = 0;

	ImVis::GlCudaMatrix<double, ImVis::Data::Layout2D::ColumnMajor>* ring[3] { &uPrev, &uCur, &uNext };

	app.Run([&](const ImVis::FrameContext& frame)
	{
		if (!paused)
		{
			for (int s = 0; s < substeps; ++s)
			{
				auto* bufPrev = ring[bufferPhase % 3U];
				auto* bufCur = ring[(bufferPhase + 1U) % 3U];
				auto* bufNext = ring[(bufferPhase + 2U) % 3U];

				const auto mapPrev = bufPrev->MapCuda();
				const auto mapCur = bufCur->MapCuda();
				auto mapNext = bufNext->MapCuda();

				// Native zero-copy la::DenseMatrixView<double, la::Provider::cuBlas> available via mapNext.View()!
				ImVisExample::StepWavePdeCuda(mapPrev.DeviceData(), mapCur.DeviceData(), mapNext.DeviceData(), kN, kN, alpha, damping);
				++bufferPhase;
			}
			cudaDeviceSynchronize();
		}

		ImVis::DockSpaceLeftCenter("CUDA PDE Controls", "Real-Time 3D Wave Surface (Zero-Copy fp64 SSBO)", 0.20f);

		ImVis::Window("CUDA PDE Controls", [&]()
		{
			ImVis::Text("FPS: " + std::to_string(static_cast<int>(frame.fps)));
			ImVis::Text("Grid: 256 x 256 fp64 (True Zero-Copy CUDA <-> GL)");
			ImVis::Separator();
			if (ImVis::Button("Reset Wave"))
			{
				resetSimulation();
			}
			ImVis::Checkbox("Paused", paused);
			ImVis::Checkbox("Wireframe", wireframe);
			ImVis::Slider("Substeps / Frame", substeps, 1, 16);
			ImVis::Slider("CFL Alpha", alpha, 0.01, 0.45);
			ImVis::Slider("Damping", damping, 0.0, 0.05);
			ImVis::ColormapPicker("Colormap", cmap);
		});

		ImVis::Window("Real-Time 3D Wave Surface (Zero-Copy fp64 SSBO)", [&]()
		{
			auto* activeBuf = ring[(bufferPhase + 1U) % 3U];
			const ImVis::Vec2 avail = ImVis::GetContentRegionAvail();
			const float halfW = std::max(240.0f, (avail.x - 16.0f) * 0.5f);

			ImVis::Table("CudaSplit", 2, { .rowBg = false, .borders = false }, [&](const ImVis::TableScope& t)
			{
				t.NextRow();
				t.NextColumn();
				ImVis::Plot3D("CudaWave3D", camera, { .size = { halfW - 84.0f, avail.y - 8.0f }, .colormap = cmap, .showColorbar = true }, [&](ImVis::Axes3D& ax)
				{
					ax.Title("3D Surf — Zero-Copy CUDA -> GL (fp64)");
					ax.Labels("x", "y", "u");
					ax.ZLim(-1.0, 1.0);
					ax.Surf(*activeBuf, { .domainX = { -1.0, 1.0 }, .domainY = { -1.0, 1.0 }, .wireframe = wireframe });
				});

				t.NextColumn();
				ImVis::Plot2D("2D Imagesc + GPU Contours (Zero-Copy fp64)", { .size = { halfW, avail.y - 8.0f }, .equalAspect = true, .colormap = cmap }, [&](ImVis::Axes2D& ax)
				{
					ax.XLabel("x").YLabel("y");
					ax.Imagesc(*activeBuf, "CudaWave2D", { -1.0, 1.0 }, { -1.0, 1.0 }, -1.0, 1.0, cmap, true);
				});
			});
		});
	});

	return 0;
}
