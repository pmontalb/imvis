#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <type_traits>

#if defined(__has_include)
	#if __has_include(<mdspan>) && (__cplusplus >= 202302L)
		#include <mdspan>
		#if defined(__cpp_lib_mdspan) && (__cpp_lib_mdspan >= 202207L)
			#define IMVIS_HAS_MDSPAN 1
		#endif
	#endif
#endif

#if !defined(IMVIS_HAS_MDSPAN)
	#define IMVIS_HAS_MDSPAN 0
#endif

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
	#include "IgnoreWarning.h"
	__START_IGNORING_WARNINGS__
	#if defined(__clang__)
		__IGNORE_WARNING__("-Weverything")
	#elif defined(_MSC_VER)
		__IGNORE_WARNING__(4100)
		__IGNORE_WARNING__(4244)
		__IGNORE_WARNING__(4267)
		__IGNORE_WARNING__(4464)
	#else
		__IGNORE_WARNING__("-Wconversion")
		__IGNORE_WARNING__("-Wsign-conversion")
		__IGNORE_WARNING__("-Wold-style-cast")
		__IGNORE_WARNING__("-Wshadow")
		__IGNORE_WARNING__("-Wuseless-cast")
		__IGNORE_WARNING__("-Weffc++")
	#endif
	#include <LinearAlgebra.h>
	__STOP_IGNORING_WARNINGS__
#endif

namespace ImVis::Data
{
	enum class MemoryLocation : std::uint8_t
	{
		Host,
		CudaDevice,
		GlBuffer
	};

	enum class Layout2D : std::uint8_t
	{
		RowMajor,
		ColumnMajor
	};

	template<typename T>
	struct Series1DView
	{
		using ScalarType = std::remove_cv_t<T>;

		const ScalarType* data = nullptr;
		std::size_t count = 0;
		std::size_t strideElements = 1;
		MemoryLocation location = MemoryLocation::Host;
		std::uint32_t glBufferId = 0;

		[[nodiscard]] constexpr bool Empty() const noexcept { return count == 0 || (data == nullptr && glBufferId == 0); }
		[[nodiscard]] constexpr bool IsHost() const noexcept { return location == MemoryLocation::Host; }
		[[nodiscard]] constexpr bool IsGlZeroCopy() const noexcept { return location == MemoryLocation::GlBuffer && glBufferId != 0; }
		[[nodiscard]] constexpr bool IsCudaDevice() const noexcept { return location == MemoryLocation::CudaDevice; }

		[[nodiscard]] constexpr ScalarType AtHost(const std::size_t i) const noexcept
		{
			return data[i * strideElements];
		}
	};

	template<typename T>
	struct Grid2DView
	{
		using ScalarType = std::remove_cv_t<T>;

		const ScalarType* data = nullptr;
		std::size_t rows = 0;
		std::size_t cols = 0;
		std::size_t rowStride = 1;
		std::size_t colStride = 1;
		Layout2D layout = Layout2D::RowMajor;
		MemoryLocation location = MemoryLocation::Host;
		std::uint32_t glBufferId = 0;

		[[nodiscard]] constexpr bool Empty() const noexcept { return rows == 0 || cols == 0 || (data == nullptr && glBufferId == 0); }
		[[nodiscard]] constexpr bool IsHost() const noexcept { return location == MemoryLocation::Host; }
		[[nodiscard]] constexpr bool IsGlZeroCopy() const noexcept { return location == MemoryLocation::GlBuffer && glBufferId != 0; }
		[[nodiscard]] constexpr bool IsCudaDevice() const noexcept { return location == MemoryLocation::CudaDevice; }

		[[nodiscard]] constexpr ScalarType AtHost(const std::size_t r, const std::size_t c) const noexcept
		{
			return data[(r * rowStride) + (c * colStride)];
		}
	};

	template<typename T>
	struct Volume3DView
	{
		using ScalarType = std::remove_cv_t<T>;

		const ScalarType* data = nullptr;
		std::size_t rows = 0;
		std::size_t cols = 0;
		std::size_t slices = 0;
		std::size_t strideRow = 1;
		std::size_t strideCol = 1;
		std::size_t strideSlice = 1;
		MemoryLocation location = MemoryLocation::Host;
		std::uint32_t glBufferId = 0;

		[[nodiscard]] constexpr bool Empty() const noexcept { return rows == 0 || cols == 0 || slices == 0 || (data == nullptr && glBufferId == 0); }
		[[nodiscard]] constexpr bool IsHost() const noexcept { return location == MemoryLocation::Host; }
		[[nodiscard]] constexpr bool IsGlZeroCopy() const noexcept { return location == MemoryLocation::GlBuffer && glBufferId != 0; }
		[[nodiscard]] constexpr bool IsCudaDevice() const noexcept { return location == MemoryLocation::CudaDevice; }

		[[nodiscard]] constexpr ScalarType AtHost(const std::size_t r, const std::size_t c, const std::size_t s) const noexcept
		{
			return data[(r * strideRow) + (c * strideCol) + (s * strideSlice)];
		}
	};

	// Tag traits for GlCudaVector / GlCudaMatrix / GlCudaVolume zero-copy buffers
	template<typename T>
	struct IsGlCudaVectorTrait : std::false_type
	{
	};

	template<typename T>
	struct IsGlCudaMatrixTrait : std::false_type
	{
	};

	template<typename T>
	struct IsGlCudaVolumeTrait : std::false_type
	{
	};

	template<typename T>
	concept GlCudaVectorType = IsGlCudaVectorTrait<std::remove_cvref_t<T>>::value;

	template<typename T>
	concept GlCudaMatrixType = IsGlCudaMatrixTrait<std::remove_cvref_t<T>>::value;

	template<typename T>
	concept GlCudaVolumeType = IsGlCudaVolumeTrait<std::remove_cvref_t<T>>::value;

	// Standard contiguous ranges (std::vector, std::array, std::span, etc.)
	template<typename R>
	concept ContiguousNumericRange = std::ranges::contiguous_range<R> && std::ranges::sized_range<R>
								  && std::is_arithmetic_v<std::remove_cv_t<std::ranges::range_value_t<R>>>;

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
	template<typename T>
	concept LaVectorType = la::IsVector<T> && std::is_arithmetic_v<typename std::remove_cvref_t<T>::ScalarType>;

	template<typename T>
	concept LaMatrixType = la::IsMatrix<T> && std::is_arithmetic_v<typename std::remove_cvref_t<T>::ScalarType>;

	template<typename T>
	concept LaTensorType = la::IsTensor<T> && std::is_arithmetic_v<typename std::remove_cvref_t<T>::ScalarType>;
#else
	template<typename T>
	concept LaVectorType = false;

	template<typename T>
	concept LaMatrixType = false;

	template<typename T>
	concept LaTensorType = false;
#endif

#if IMVIS_HAS_MDSPAN
	template<typename T>
	struct IsMdSpan2DTrait : std::false_type
	{
	};

	template<typename ElementT, typename ExtentsT, typename LayoutPolicyT, typename AccessorT>
	struct IsMdSpan2DTrait<std::mdspan<ElementT, ExtentsT, LayoutPolicyT, AccessorT>>
		: std::bool_constant<ExtentsT::rank() == 2 && std::is_arithmetic_v<std::remove_cv_t<ElementT>>>
	{
	};

	template<typename T>
	concept MdSpan2DType = IsMdSpan2DTrait<std::remove_cvref_t<T>>::value;

	template<typename T>
	struct IsMdSpan3DTrait : std::false_type
	{
	};

	template<typename ElementT, typename ExtentsT, typename LayoutPolicyT, typename AccessorT>
	struct IsMdSpan3DTrait<std::mdspan<ElementT, ExtentsT, LayoutPolicyT, AccessorT>>
		: std::bool_constant<ExtentsT::rank() == 3 && std::is_arithmetic_v<std::remove_cv_t<ElementT>>>
	{
	};

	template<typename T>
	concept MdSpan3DType = IsMdSpan3DTrait<std::remove_cvref_t<T>>::value;
#else
	template<typename T>
	concept MdSpan2DType = false;

	template<typename T>
	concept MdSpan3DType = false;
#endif

	template<typename T>
	struct IsVolume3DViewTrait : std::false_type
	{
	};

	template<typename T>
	struct IsVolume3DViewTrait<Volume3DView<T>> : std::true_type
	{
	};

	template<typename T>
	concept Volume3DViewType = IsVolume3DViewTrait<std::remove_cvref_t<T>>::value;

	// Unified concepts for 1D, 2D, and 3D plotting sources
	template<typename T>
	concept Data1D = ContiguousNumericRange<T> || LaVectorType<T> || GlCudaVectorType<T>;

	template<typename T>
	concept Data2D = MdSpan2DType<T> || LaMatrixType<T> || GlCudaMatrixType<T>;

	template<typename T>
	concept Data3D = MdSpan3DType<T> || LaTensorType<T> || Volume3DViewType<T> || GlCudaVolumeType<T>;

	// ---- Zero-Copy 1D Adapters ----

	template<ContiguousNumericRange R>
	[[nodiscard]] constexpr auto ToSeries1D(const R& range) noexcept
	{
		using T = std::remove_cv_t<std::ranges::range_value_t<R>>;
		return Series1DView<T> {
			.data = std::ranges::data(range),
			.count = std::ranges::size(range),
			.strideElements = 1,
			.location = MemoryLocation::Host,
			.glBufferId = 0
		};
	}

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
	template<LaVectorType V>
	[[nodiscard]] constexpr auto ToSeries1D(const V& vec) noexcept
	{
		using CleanV = std::remove_cvref_t<V>;
		using T = typename CleanV::ScalarType;
		constexpr MemoryLocation loc = la::OnHost<CleanV::ProviderValue>() ? MemoryLocation::Host : MemoryLocation::CudaDevice;
		return Series1DView<T> {
			.data = vec.Data(),
			.count = vec.Size(),
			.strideElements = vec.Stride(),
			.location = loc,
			.glBufferId = 0
		};
	}
#endif

	template<GlCudaVectorType V>
	[[nodiscard]] auto ToSeries1D(const V& vec) noexcept
	{
		using T = typename std::remove_cvref_t<V>::ScalarType;
		return Series1DView<T> {
			.data = nullptr,
			.count = vec.Size(),
			.strideElements = 1,
			.location = MemoryLocation::GlBuffer,
			.glBufferId = vec.GlBufferId()
		};
	}

	// ---- Zero-Copy 2D Adapters ----

#if IMVIS_HAS_MDSPAN
	template<MdSpan2DType M>
	[[nodiscard]] constexpr auto ToGrid2D(const M& span) noexcept
	{
		using CleanM = std::remove_cvref_t<M>;
		using T = std::remove_cv_t<typename CleanM::element_type>;
		const std::size_t rows = static_cast<std::size_t>(span.extent(0));
		const std::size_t cols = static_cast<std::size_t>(span.extent(1));
		const std::size_t rowStride = static_cast<std::size_t>(span.mapping().stride(0));
		const std::size_t colStride = static_cast<std::size_t>(span.mapping().stride(1));
		const Layout2D layout = (colStride == 1) ? Layout2D::RowMajor : Layout2D::ColumnMajor;
		return Grid2DView<T> {
			.data = span.data_handle(),
			.rows = rows,
			.cols = cols,
			.rowStride = rowStride,
			.colStride = colStride,
			.layout = layout,
			.location = MemoryLocation::Host,
			.glBufferId = 0
		};
	}
#endif

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
	template<LaMatrixType M>
	[[nodiscard]] constexpr auto ToGrid2D(const M& mat) noexcept
	{
		using CleanM = std::remove_cvref_t<M>;
		using T = typename CleanM::ScalarType;
		constexpr MemoryLocation loc = la::OnHost<CleanM::ProviderValue>() ? MemoryLocation::Host : MemoryLocation::CudaDevice;
		constexpr Layout2D layout = (CleanM::Layout == la::MatrixLayout::RowMajor) ? Layout2D::RowMajor : Layout2D::ColumnMajor;
		return Grid2DView<T> {
			.data = mat.Data(),
			.rows = mat.Rows(),
			.cols = mat.Cols(),
			.rowStride = mat.RowStride(),
			.colStride = mat.ColStride(),
			.layout = layout,
			.location = loc,
			.glBufferId = 0
		};
	}
#endif

	template<GlCudaMatrixType M>
	[[nodiscard]] auto ToGrid2D(const M& mat) noexcept
	{
		using CleanM = std::remove_cvref_t<M>;
		using T = typename CleanM::ScalarType;
		return Grid2DView<T> {
			.data = nullptr,
			.rows = mat.Rows(),
			.cols = mat.Cols(),
			.rowStride = mat.RowStride(),
			.colStride = mat.ColStride(),
			.layout = mat.Layout(),
			.location = MemoryLocation::GlBuffer,
			.glBufferId = mat.GlBufferId()
		};
	}

	// ---- Zero-Copy 3D Volume Adapters ----

	template<Volume3DViewType V>
	[[nodiscard]] constexpr auto ToVolume3D(const V& vol) noexcept
	{
		return vol;
	}

#if IMVIS_HAS_MDSPAN
	template<MdSpan3DType M>
	[[nodiscard]] constexpr auto ToVolume3D(const M& span) noexcept
	{
		using CleanM = std::remove_cvref_t<M>;
		using T = std::remove_cv_t<typename CleanM::element_type>;
		return Volume3DView<T> {
			.data = span.data_handle(),
			.rows = static_cast<std::size_t>(span.extent(0)),
			.cols = static_cast<std::size_t>(span.extent(1)),
			.slices = static_cast<std::size_t>(span.extent(2)),
			.strideRow = static_cast<std::size_t>(span.mapping().stride(0)),
			.strideCol = static_cast<std::size_t>(span.mapping().stride(1)),
			.strideSlice = static_cast<std::size_t>(span.mapping().stride(2)),
			.location = MemoryLocation::Host,
			.glBufferId = 0
		};
	}
#endif

#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
	template<LaTensorType Tns>
	[[nodiscard]] constexpr auto ToVolume3D(const Tns& tensor) noexcept
	{
		using CleanT = std::remove_cvref_t<Tns>;
		using T = typename CleanT::ScalarType;
		constexpr MemoryLocation loc = la::OnHost<CleanT::ProviderValue>() ? MemoryLocation::Host : MemoryLocation::CudaDevice;
		return Volume3DView<T> {
			.data = tensor.Data(),
			.rows = tensor.Rows(),
			.cols = tensor.Cols(),
			.slices = tensor.Slices(),
			.strideRow = tensor.StrideRow(),
			.strideCol = tensor.StrideCol(),
			.strideSlice = tensor.StrideSlice(),
			.location = loc,
			.glBufferId = 0
		};
	}
#endif
	template<GlCudaVolumeType V>
	[[nodiscard]] auto ToVolume3D(const V& vol) noexcept
	{
		using T = typename std::remove_cvref_t<V>::ScalarType;
		return Volume3DView<T> {
			.data = nullptr,
			.rows = vol.Rows(),
			.cols = vol.Cols(),
			.slices = vol.Slices(),
			.strideRow = vol.StrideRow(),
			.strideCol = vol.StrideCol(),
			.strideSlice = vol.StrideSlice(),
			.location = MemoryLocation::GlBuffer,
			.glBufferId = vol.GlBufferId()
		};
	}
}	 // namespace ImVis::Data
