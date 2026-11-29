find_package(OpenGL REQUIRED)

# Third-party Dear ImGui + ImPlot compiled without strict project warnings
set(_imgui_dir "${PROJECT_SOURCE_DIR}/submodules/imgui")
set(_implot_dir "${PROJECT_SOURCE_DIR}/submodules/implot")

set(_third_party_sources
	"${_imgui_dir}/imgui.cpp"
	"${_imgui_dir}/imgui_demo.cpp"
	"${_imgui_dir}/imgui_draw.cpp"
	"${_imgui_dir}/imgui_tables.cpp"
	"${_imgui_dir}/imgui_widgets.cpp"
	"${_imgui_dir}/backends/imgui_impl_opengl3.cpp"
	"${_implot_dir}/implot.cpp"
	"${_implot_dir}/implot_items.cpp"
	"${_implot_dir}/implot_demo.cpp"
)

set(_third_party_deps PUBLIC OpenGL::GL)
if (_imvis_has_glfw)
	list(APPEND _third_party_sources "${_imgui_dir}/backends/imgui_impl_glfw.cpp")
	list(APPEND _third_party_deps PUBLIC glfw)
endif ()

create_static_library(
	NAME ImVisThirdParty
	DO_NOT_USE_WARNINGS
	SOURCES ${_third_party_sources}
	PUBLIC_SYSTEM_INCLUDE_DIRECTORIES
		"${_imgui_dir}"
		"${_imgui_dir}/backends"
		"${_implot_dir}"
	DEPENDENCIES ${_third_party_deps}
)

set(_imvis_sources
	Core/App.cpp
	Core/Colormaps.cpp
	Core/Export.cpp
	Core/TexMath.cpp
	Core/Theme.cpp
	Gpu/GlLoader.cpp
	Gpu/GlObjects.cpp
	Gui/Widgets.cpp
	Plot2D/Plot2D.cpp
	Plot2D/Custom2D.cpp
	Plot2D/Gpu2D.cpp
	Plot3D/Camera3D.cpp
	Plot3D/Plot3D.cpp
	Plot3D/Volume3D.cpp
)

set(_imvis_public_defs "")
set(_imvis_deps PUBLIC ImVisThirdParty)

if (_imvis_has_glfw)
	list(APPEND _imvis_public_defs IMVIS_HAS_GLFW=1)
else ()
	list(APPEND _imvis_public_defs IMVIS_HAS_GLFW=0)
endif ()

if (_imvis_has_la)
	list(APPEND _imvis_public_defs IMVIS_HAS_LINEAR_ALGEBRA=1)
	list(APPEND _imvis_deps PUBLIC LinearAlgebra)
endif ()

if (IMVIS_USE_CUDA)
	find_package(CUDAToolkit REQUIRED)
	list(APPEND _imvis_public_defs IMVIS_HAS_CUDA=1)
	list(APPEND _imvis_deps PUBLIC CUDA::cudart)
endif ()

create_static_library(
	NAME ImVis
	SOURCES ${_imvis_sources}
	PUBLIC_INCLUDE_DIRECTORIES
		$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}>
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
		$<INSTALL_INTERFACE:include>
	PUBLIC_COMPILE_DEFINITIONS
		${_imvis_public_defs}
	DEPENDENCIES
		${_imvis_deps}
)

add_library(ImVis::ImVis ALIAS ImVis)

if (IMVIS_INSTALL)
	include(GNUInstallDirs)
	include(CMakePackageConfigHelpers)

	install(TARGETS ImVis ImVisThirdParty
		EXPORT ImVisTargets
		ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
		LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
		RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
	)

	install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/"
		DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ImVis"
		FILES_MATCHING PATTERN "*.h"
	)

	install(EXPORT ImVisTargets
		FILE ImVisTargets.cmake
		NAMESPACE ImVis::
		DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ImVis"
	)

	configure_package_config_file(
		"${CMAKE_CURRENT_SOURCE_DIR}/ImVisConfig.cmake.in"
		"${CMAKE_CURRENT_BINARY_DIR}/ImVisConfig.cmake"
		INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ImVis"
	)

	write_basic_package_version_file(
		"${CMAKE_CURRENT_BINARY_DIR}/ImVisConfigVersion.cmake"
		VERSION ${PROJECT_VERSION}
		COMPATIBILITY SameMajorVersion
	)

	install(FILES
		"${CMAKE_CURRENT_BINARY_DIR}/ImVisConfig.cmake"
		"${CMAKE_CURRENT_BINARY_DIR}/ImVisConfigVersion.cmake"
		DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ImVis"
	)
endif ()
