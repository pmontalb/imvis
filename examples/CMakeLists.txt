create_executable(
	NAME ImVisShowcase
	SOURCES
		Showcase/Main.cpp
	DEPENDENCIES
		PRIVATE ImVis
)

create_executable(
	NAME ImVisPlotGallery
	SOURCES
		PlotGallery/Main.cpp
	DEPENDENCIES
		PRIVATE ImVis
)

if (IMVIS_USE_CUDA)
	create_cuda_static_library(
		NAME ImVisCudaPdeKernels
		SOURCES
			CudaPdeSolver/WaveStep.cu
		PUBLIC_INCLUDE_DIRECTORIES
			"${CMAKE_CURRENT_SOURCE_DIR}/CudaPdeSolver"
	)

	create_executable(
		NAME ImVisCudaPdeSolver
		SOURCES
			CudaPdeSolver/Main.cpp
		DEPENDENCIES
			PRIVATE ImVis ImVisCudaPdeKernels
	)
endif ()
