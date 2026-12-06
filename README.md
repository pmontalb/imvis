# ImVis

**ImVis** is a modern C++20/23 declarative, pure-RAII visualization library built on **Dear ImGui** (docking), **ImPlot**, and a custom **OpenGL 4.6 Core** 2D/3D scientific plotting engine—designed for MATLAB/Matplotlib parity and **true zero-copy CUDA $\leftrightarrow$ OpenGL interop** for real-time PDE and scientific simulations.

---

## Gallery

| 2D Core Plots (Styled Lines, ErrorBars, Bars, Polar) | 2D GPU Fields (Imagesc, PColor, Contours, LIC, Quiver, Stream) |
| :---: | :---: |
| ![2D Core Plots](docs/images/2d_plots.gif) | ![2D GPU Fields](docs/images/2d_fields.gif) |

| 3D OpenGL 4.6 Engine (SurfC, Mesh, Plot3, Quiver3) | 3D Volumetric (Slice3D, GPU VolShow, Isosurface, Contour3) |
| :---: | :---: |
| ![3D OpenGL 4.6 Engine](docs/images/3d_plots.gif) | ![3D Volumetric](docs/images/3d_volumetric_plots.png) |

| Statistics, Hexbin, Spy, Dual-Axis & Interactive Tools | Extended Parity (Area, ECDF, Rose, EventPlot, Waterfall, Bar3) |
| :---: | :---: |
| ![Stats & Interactive](docs/images/stats_plots.gif) | ![Extended Parity](docs/images/extended_plots.png) |

---

## Key Features

- **Pure-RAII Declarative & Imperative UI (`ImVis/Gui/`)**
  - Both lambda-scoped builders (`ImVis::Window(...)`, `ImVis::TabBar(...)`, `ImVis::Table(...)`, `ImVis::Menu(...)`) and `[[nodiscard]]` RAII scope guards.
  - Zero raw-pointer widget APIs (`std::string`, `std::span`, `std::string_view`, `std::ranges`).
- **MATLAB & Matplotlib 2D Parity (`ImVis/Plot2D/`)**
  - `Plot` (solid, `--`, `:`, `-.` arc-length styled lines + `constexpr` format specs like `"--r"`, `":bo"`, `"-.C1^"`), `Scatter`, `Stem`, `Stairs`, `Bar`, `BarH`, `BarGroups` (grouped/stacked), `ErrorBar` (symmetric, asymmetric, horizontal `ErrorBarH`), `FillBetween`, `Area` (stacked area), `Histogram`, `Histogram2D`, `BoxPlot`, `ViolinPlot` (Silverman KDE), `Ecdf`, `Hexbin`, `Pie`, `Digital`, `EventPlot`, `Spy(la::CsrMatrix)`, `PolarPlot`, `PolarScatter`, `PolarHistogram` (wind rose).
  - GPU-accelerated 2D shaders (with CPU fallback toggles): `Imagesc` (with `fwidth` contours), `PColor` (uniform, non-uniform 1D, curvilinear 2D; `Flat`/`Faceted`/`Interp`), `Contour` / `ContourF` (Marching Squares + inline labels + `dashedNegative`), `Quiver` (GPU-instanced), `Streamplot` (RK4), and real-time **LIC** (`LicField`).
  - Dual Y-axis (`Y2Label`, `UseY1`/`UseY2`), `XScale`/`YScale` (`Linear`, `Log10`, `SymLog`, `Time`), `LinkX`/`LinkY`, `Subplots` with row/col ratios, `Colorbar`, `DragPoint`/`DragLineX`/`DragLineY`/`DragRect`, `TagX`/`TagY`, `Annotation`.
- **OpenGL 4.6 Core 3D Scientific Engine (`ImVis/Plot3D/`)**
  - MSAA FBO viewport with MATLAB orbit/pan/zoom/orthographic `Camera3D`, dynamic back-face grid walls, projected HiDPI 3D axis/tick labels, integrated 3D colorbar, and interactive **3D hover data cursor** `(X, Y, Z)`.
  - `Surf`, `Mesh`, `SurfC`, `MeshC` (SSBO vertex-pulling, `float` + native `double` via `GL_ARB_gpu_shader_fp64`), `TriSurf`, `Plot3`, `Scatter3`, `Quiver3` (with 3D cones), `Contour3` (styled + `dashedNegative`), `Waterfall`, `Bar3`, `Streamline3D` (3D RK4), `Slice3D`, `Isosurface` (Marching Tetrahedra), and GPU ray-marched **`VolShow`** (Linear / Quadratic / IsoBand / MIP transfer functions).
- **Zero-Copy Data Adapters & CUDA $\leftrightarrow$ OpenGL Interop (`ImVis/Data/`, `ImVis/Cuda/`)**
  - Accepts `std::vector`, `std::span`, `std::array`, C++23 2D/3D `std::mdspan`, `LinearAlgebra` (`la::Vector`, `la::DenseMatrix`, `la::Tensor`, `la::CsrMatrix`, views), and CUDA-GL buffers via C++20 concepts (`Data1D`, `Data2D`, `Data3D`).
  - **Tier-0 True Zero-Copy** (`GlCudaVector`, `GlCudaMatrix`, `PingPongGlCudaMatrix`, `GlCudaVolume`, `PingPongGlCudaVolume`): 0 H2D, 0 D2H, 0 D2D—maps OpenGL SSBO VRAM directly into CUDA kernels and `la::VectorView`/`la::DenseMatrixView`.
  - **Tier-1 Pooled Async D2D Fast Path**: existing `cudaMalloc`-backed `la::` GPU objects render directly in `Plot`, `Imagesc`, `PColor`, `Quiver`, `LicField`, `Surf`, `Slice3D`, and `VolShow` with 0 host copies (configurable via `SetZeroCopyPolicy`).
- **Publication Export & Typography (`ImVis/Core/`)**
  - Zero-dependency PNG framebuffer export (`SaveFig`, `WritePngRgba`).
  - Zero-dependency streaming animated **GIF89a** recording (`GifRecorder`, `App::StartRecording` / `App::StopRecording`; `Ctrl+R` / `F9` in `ImVisPlotGallery`).
  - Zero-dependency vector **SVG 1.1** exporter (`SvgPlot2D`).
  - Lightweight TeX-to-Unicode converter (`FormatTex`) for Greek letters, math operators, and super/subscripts.
  - 12 scientific colormaps (`Parula`, `Viridis`, `Plasma`, `Inferno`, `Magma`, `Turbo`, `Jet`, `CoolWarm`, `RdBu`, `Gray`, `Hot`, `Hsv`) and 4 themes (`MatlabDark`, `MatlabLight`, `MatplotlibClassic`, `SeabornDarkgrid`).

---

## Building

ImVis uses standardized CMake presets provided by the `cmake` (`CmakeUtilities`) submodule.

### Prerequisites
- C++20 compiler (GCC 13+, Clang 18+, or MSVC 2022+; C++23 enables `std::mdspan`)
- CMake 3.16+ & Ninja
- OpenGL 4.6 drivers
- Linux X11 windowing headers (optional—automatically falls back to headless library build if absent):
  ```bash
  sudo apt install libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
  ```
- Optional: CUDA Toolkit 12+ for `IMVIS_USE_CUDA=ON`

### Configure, Build & Test

```bash
# Release (GCC)
cmake --preset gcc-release
cmake --build --preset gcc-release
ctest --preset gcc-release --output-on-failure

# Release (Clang with -Weverything -Werror)
cmake --preset clang-release
cmake --build --preset clang-release
ctest --preset clang-release --output-on-failure

# Release with CUDA <-> OpenGL zero-copy interop
cmake --preset gcc-cuda-release -DIMVIS_USE_CUDA=ON -DIMVIS_USE_LINEAR_ALGEBRA=ON
cmake --build --preset gcc-cuda-release
ctest --preset gcc-cuda-release --output-on-failure
```

### Running the Gallery

```bash
./cmake-build-gcc-release/bin/ImVisPlotGallery     # 6-tab interactive MATLAB/Matplotlib gallery
```

---

## Quick Start

### Declarative 2D & 3D Plotting

```cpp
#include <ImVis/ImVis.h>

int main()
{
	ImVis::App app({ .title = "ImVis Demo", .width = 1280, .height = 720 });
	ImVis::Camera3D cam = ImVis::Camera3D::MatlabDefault();

	app.Run([&](const ImVis::FrameContext& frame)
	{
		ImVis::Window("Plots", [&]()
		{
			ImVis::Plot2D("Wave", [&](ImVis::Axes2D& ax)
			{
				ax.XLabel("x").YLabel("u(x)").Legend(ImVis::LegendLocation::NorthEast);
				ax.Plot(xs, ys, "--C0o", { .label = "Solution" });
			});

			ImVis::Plot3D("Surface", cam, { .colormap = ImVis::Colormap::Viridis }, [&](ImVis::Axes3D& ax)
			{
				ax.Title("3D Surface").Labels("X", "Y", "Z");
				ax.SurfC(grid2D, { .domainX = { -3.0, 3.0 }, .domainY = { -3.0, 3.0 } });
			});
		});
	});
}
```

### Zero-Copy CUDA $\leftrightarrow$ OpenGL Interop (Tier-0)

```cpp
ImVis::PingPongGlCudaMatrix<double> field(256, 256);

// Inside your frame loop:
{
	auto uCur = field.Current().MapCuda(stream);
	auto uNxt = field.Next().MapCuda(stream);
	LaunchPdeKernel(uCur.DeviceData(), uNxt.DeviceData(), 256, 256, stream);
	// Or use native LinearAlgebra views directly over the mapped GL SSBO:
	// auto matView = uNxt.View();
}
field.Swap();

// Renders directly from the OpenGL SSBO in native fp64 (0 H2D, 0 D2H, 0 D2D):
ImVis::Plot3D("PDE", cam, [&](ImVis::Axes3D& ax)
{
	ax.Surf(field.Current(), { .zRange = ImVis::RangeD { -1.0, 1.0 } });
});
```

### Vector SVG & Raster PNG Export

```cpp
// Raster PNG of the OpenGL framebuffer
ImVis::SaveFig("figure.png", frame.framebufferWidth, frame.framebufferHeight);

// Publication-ready vector SVG 1.1 with TeX-to-Unicode labels
ImVis::SvgPlot2D svg(800, 500);
svg.Title("Wave u(x) = sin(\\omega x) + \\alpha^2")
   .XLabel("x [m]")
   .YLabel("u_0(x)")
   .Plot(xs, ys, "--C0", { .label = "Analytical" })
   .Save("figure.svg");
```

---

## Consuming ImVis in CMake

Via `add_subdirectory`:
```cmake
add_subdirectory(submodules/imvis)
target_link_libraries(MyApp PRIVATE ImVis::ImVis)
```

Or via `cmake --install` + `find_package`:
```cmake
find_package(ImVis REQUIRED)
target_link_libraries(MyApp PRIVATE ImVis::ImVis)
```
