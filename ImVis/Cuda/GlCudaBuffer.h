#pragma once

#include "ImVis/Data/Adapters.h"
#include "ImVis/Gpu/GlLoader.h"
#include "ImVis/Gpu/GlObjects.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#if defined(IMVIS_HAS_CUDA) && IMVIS_HAS_CUDA
	#include "IgnoreWarning.h"
	__START_IGNORING_WARNINGS__
	#if defined(__clang__)
		__IGNORE_WARNING__("-Weverything")
	#elif defined(_MSC_VER)
		__IGNORE_WARNING__(4100)
		__IGNORE_WARNING__(4244)
	#else
		__IGNORE_WARNING__("-Wconversion")
		__IGNORE_WARNING__("-Wold-style-cast")
	#endif
	#include <cuda_gl_interop.h>
	#include <cuda_runtime.h>
	__STOP_IGNORING_WARNINGS__
#endif

namespace ImVis
{
	enum class ZeroCopyPolicy : std::uint8_t
	{
		AllowD2DFallback,
		WarnOnD2D,
		StrictAssert
	};

	inline ZeroCopyPolicy& GlobalZeroCopyPolicy() noexcept
	{
		static ZeroCopyPolicy policy = ZeroCopyPolicy::AllowD2DFallback;
		return policy;
	}

	inline void SetZeroCopyPolicy(const ZeroCopyPolicy policy) noexcept
	{
		GlobalZeroCopyPolicy() = policy;
	}

	// =========================================================================
	// True Zero-Copy CUDA <-> OpenGL Buffers (Tier 0: 0 H2D, 0 D2H, 0 D2D)
	//
	// Owns an OpenGL GL_SHADER_STORAGE_BUFFER registered with CUDA via
	// cudaGraphicsGLRegisterBuffer. Calling MapCuda(stream) returns an RAII
	// guard exposing a native la::VectorView<T, la::MemoryDomain::Device> or
	// la::DenseMatrixView<T, la::MemoryDomain::Device, Layout> pointing directly
	// into the OpenGL buffer's VRAM!
	// =========================================================================

#if defined(IMVIS_HAS_CUDA) && IMVIS_HAS_CUDA

	template<typename T>
	class [[nodiscard]] ScopedCudaVectorMap
	{
	public:
		ScopedCudaVectorMap(cudaGraphicsResource_t resource, const std::size_t size, const cudaStream_t stream = nullptr) noexcept
			: _resource(resource)
			, _size(size)
			, _stream(stream)
		{
			if (_resource != nullptr)
			{
				cudaGraphicsMapResources(1, &_resource, _stream);
				void* devPtr = nullptr;
				std::size_t bytes = 0;
				cudaGraphicsResourceGetMappedPointer(&devPtr, &bytes, _resource);
				_devicePtr = static_cast<T*>(devPtr);
			}
		}

		~ScopedCudaVectorMap() noexcept
		{
			if (_resource != nullptr)
			{
				cudaGraphicsUnmapResources(1, &_resource, _stream);
			}
		}

		ScopedCudaVectorMap(const ScopedCudaVectorMap&) = delete;
		ScopedCudaVectorMap& operator=(const ScopedCudaVectorMap&) = delete;
		ScopedCudaVectorMap(ScopedCudaVectorMap&&) = delete;
		ScopedCudaVectorMap& operator=(ScopedCudaVectorMap&&) = delete;

		[[nodiscard]] T* DeviceData() noexcept { return _devicePtr; }
		[[nodiscard]] const T* DeviceData() const noexcept { return _devicePtr; }
		[[nodiscard]] std::size_t Size() const noexcept { return _size; }

	#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
		[[nodiscard]] la::VectorView<T, la::MemoryDomain::Device, la::Dynamic, 1> View() noexcept
		{
			return la::VectorView<T, la::MemoryDomain::Device, la::Dynamic, 1>(_devicePtr, _size);
		}

		[[nodiscard]] la::VectorView<const T, la::MemoryDomain::Device, la::Dynamic, 1> ConstView() const noexcept
		{
			return la::VectorView<const T, la::MemoryDomain::Device, la::Dynamic, 1>(_devicePtr, _size);
		}
	#endif

	private:
		cudaGraphicsResource_t _resource = nullptr;
		T* _devicePtr = nullptr;
		std::size_t _size = 0;
		cudaStream_t _stream = nullptr;
	};

	template<typename T, Data::Layout2D LayoutT = Data::Layout2D::ColumnMajor>
	class [[nodiscard]] ScopedCudaMatrixMap
	{
	public:
		ScopedCudaMatrixMap(cudaGraphicsResource_t resource, const std::size_t rows, const std::size_t cols, const cudaStream_t stream = nullptr) noexcept
			: _resource(resource)
			, _rows(rows)
			, _cols(cols)
			, _stream(stream)
		{
			if (_resource != nullptr)
			{
				cudaGraphicsMapResources(1, &_resource, _stream);
				void* devPtr = nullptr;
				std::size_t bytes = 0;
				cudaGraphicsResourceGetMappedPointer(&devPtr, &bytes, _resource);
				_devicePtr = static_cast<T*>(devPtr);
			}
		}

		~ScopedCudaMatrixMap() noexcept
		{
			if (_resource != nullptr)
			{
				cudaGraphicsUnmapResources(1, &_resource, _stream);
			}
		}

		ScopedCudaMatrixMap(const ScopedCudaMatrixMap&) = delete;
		ScopedCudaMatrixMap& operator=(const ScopedCudaMatrixMap&) = delete;
		ScopedCudaMatrixMap(ScopedCudaMatrixMap&&) = delete;
		ScopedCudaMatrixMap& operator=(ScopedCudaMatrixMap&&) = delete;

		[[nodiscard]] T* DeviceData() noexcept { return _devicePtr; }
		[[nodiscard]] const T* DeviceData() const noexcept { return _devicePtr; }
		[[nodiscard]] std::size_t Rows() const noexcept { return _rows; }
		[[nodiscard]] std::size_t Cols() const noexcept { return _cols; }

	#if defined(IMVIS_HAS_LINEAR_ALGEBRA) && IMVIS_HAS_LINEAR_ALGEBRA
		static constexpr la::MatrixLayout LaLayout = (LayoutT == Data::Layout2D::ColumnMajor) ? la::MatrixLayout::ColumnMajor : la::MatrixLayout::RowMajor;

		[[nodiscard]] auto View() noexcept
		{
			return la::DenseMatrixView<T, la::MemoryDomain::Device, LaLayout, la::Dynamic, la::Dynamic,
									   LaLayout == la::MatrixLayout::ColumnMajor ? std::size_t { 1 } : la::Dynamic,
									   LaLayout == la::MatrixLayout::RowMajor ? std::size_t { 1 } : la::Dynamic>(_devicePtr, _rows, _cols);
		}

		[[nodiscard]] auto ConstView() const noexcept
		{
			return la::DenseMatrixView<const T, la::MemoryDomain::Device, LaLayout, la::Dynamic, la::Dynamic,
									   LaLayout == la::MatrixLayout::ColumnMajor ? std::size_t { 1 } : la::Dynamic,
									   LaLayout == la::MatrixLayout::RowMajor ? std::size_t { 1 } : la::Dynamic>(_devicePtr, _rows, _cols);
		}
	#endif

	private:
		cudaGraphicsResource_t _resource = nullptr;
		T* _devicePtr = nullptr;
		std::size_t _rows = 0;
		std::size_t _cols = 0;
		cudaStream_t _stream = nullptr;
	};

	template<typename T>
	class GlCudaVector
	{
	public:
		using ScalarType = T;

		GlCudaVector() noexcept = default;
		explicit GlCudaVector(const std::size_t size) noexcept { Resize(size); }
		~GlCudaVector() noexcept { Reset(); }

		GlCudaVector(const GlCudaVector&) = delete;
		GlCudaVector& operator=(const GlCudaVector&) = delete;

		void Resize(const std::size_t size) noexcept
		{
			Reset();
			_size = size;
			if (_size == 0 || !Gpu::IsGlLoaded())
			{
				return;
			}
			_buffer.EnsureCreated(Gpu::GlShaderStorageBuffer);
			_buffer.Allocate(_size * sizeof(T), nullptr, Gpu::GlDynamicDraw);
			cudaGraphicsGLRegisterBuffer(&_cudaResource, _buffer.Id(), cudaGraphicsRegisterFlagsNone);
		}

		void Reset() noexcept
		{
			if (_cudaResource != nullptr)
			{
				cudaGraphicsUnregisterResource(_cudaResource);
				_cudaResource = nullptr;
			}
			_buffer.Reset();
			_size = 0;
		}

		[[nodiscard]] ScopedCudaVectorMap<T> MapCuda(const cudaStream_t stream = nullptr) noexcept
		{
			return ScopedCudaVectorMap<T>(_cudaResource, _size, stream);
		}

		[[nodiscard]] std::size_t Size() const noexcept { return _size; }
		[[nodiscard]] std::uint32_t GlBufferId() const noexcept { return _buffer.Id(); }

	private:
		Gpu::GlBuffer _buffer {};
		cudaGraphicsResource_t _cudaResource = nullptr;
		std::size_t _size = 0;
	};

	template<typename T, Data::Layout2D LayoutT = Data::Layout2D::ColumnMajor>
	class GlCudaMatrix
	{
	public:
		using ScalarType = T;

		GlCudaMatrix() noexcept = default;
		GlCudaMatrix(const std::size_t rows, const std::size_t cols) noexcept { Resize(rows, cols); }
		~GlCudaMatrix() noexcept { Reset(); }

		GlCudaMatrix(const GlCudaMatrix&) = delete;
		GlCudaMatrix& operator=(const GlCudaMatrix&) = delete;

		void Resize(const std::size_t rows, const std::size_t cols) noexcept
		{
			Reset();
			_rows = rows;
			_cols = cols;
			if (_rows == 0 || _cols == 0 || !Gpu::IsGlLoaded())
			{
				return;
			}
			_buffer.EnsureCreated(Gpu::GlShaderStorageBuffer);
			_buffer.Allocate(_rows * _cols * sizeof(T), nullptr, Gpu::GlDynamicDraw);
			cudaGraphicsGLRegisterBuffer(&_cudaResource, _buffer.Id(), cudaGraphicsRegisterFlagsNone);
		}

		void Reset() noexcept
		{
			if (_cudaResource != nullptr)
			{
				cudaGraphicsUnregisterResource(_cudaResource);
				_cudaResource = nullptr;
			}
			_buffer.Reset();
			_rows = 0;
			_cols = 0;
		}

		[[nodiscard]] ScopedCudaMatrixMap<T, LayoutT> MapCuda(const cudaStream_t stream = nullptr) noexcept
		{
			return ScopedCudaMatrixMap<T, LayoutT>(_cudaResource, _rows, _cols, stream);
		}

		[[nodiscard]] std::size_t Rows() const noexcept { return _rows; }
		[[nodiscard]] std::size_t Cols() const noexcept { return _cols; }
		[[nodiscard]] std::size_t RowStride() const noexcept { return (LayoutT == Data::Layout2D::ColumnMajor) ? 1 : _cols; }
		[[nodiscard]] std::size_t ColStride() const noexcept { return (LayoutT == Data::Layout2D::ColumnMajor) ? _rows : 1; }
		[[nodiscard]] static constexpr Data::Layout2D Layout() noexcept { return LayoutT; }
		[[nodiscard]] std::uint32_t GlBufferId() const noexcept { return _buffer.Id(); }

	private:
		Gpu::GlBuffer _buffer {};
		cudaGraphicsResource_t _cudaResource = nullptr;
		std::size_t _rows = 0;
		std::size_t _cols = 0;
	};

	// Double-buffered ping-pong matrix for explicit/semi-implicit PDE time-stepping
	template<typename T, Data::Layout2D LayoutT = Data::Layout2D::ColumnMajor>
	class PingPongGlCudaMatrix
	{
	public:
		PingPongGlCudaMatrix(const std::size_t rows, const std::size_t cols) noexcept
			: _buffers { GlCudaMatrix<T, LayoutT>(rows, cols), GlCudaMatrix<T, LayoutT>(rows, cols) }
		{
		}

		[[nodiscard]] GlCudaMatrix<T, LayoutT>& Current() noexcept { return _buffers[_currentIdx]; }
		[[nodiscard]] const GlCudaMatrix<T, LayoutT>& Current() const noexcept { return _buffers[_currentIdx]; }
		[[nodiscard]] GlCudaMatrix<T, LayoutT>& Next() noexcept { return _buffers[1U - _currentIdx]; }
		[[nodiscard]] const GlCudaMatrix<T, LayoutT>& Next() const noexcept { return _buffers[1U - _currentIdx]; }

		void Swap() noexcept { _currentIdx = 1U - _currentIdx; }

	private:
		GlCudaMatrix<T, LayoutT> _buffers[2];
		std::size_t _currentIdx = 0;
	};

	template<typename T>
	class [[nodiscard]] ScopedCudaVolumeMap
	{
	public:
		ScopedCudaVolumeMap(cudaGraphicsResource_t resource, const std::size_t rows, const std::size_t cols, const std::size_t slices, const cudaStream_t stream = nullptr) noexcept
			: _resource(resource)
			, _rows(rows)
			, _cols(cols)
			, _slices(slices)
			, _stream(stream)
		{
			if (_resource != nullptr)
			{
				cudaGraphicsMapResources(1, &_resource, _stream);
				void* devPtr = nullptr;
				std::size_t bytes = 0;
				cudaGraphicsResourceGetMappedPointer(&devPtr, &bytes, _resource);
				_devicePtr = static_cast<T*>(devPtr);
			}
		}

		~ScopedCudaVolumeMap() noexcept
		{
			if (_resource != nullptr)
			{
				cudaGraphicsUnmapResources(1, &_resource, _stream);
			}
		}

		ScopedCudaVolumeMap(const ScopedCudaVolumeMap&) = delete;
		ScopedCudaVolumeMap& operator=(const ScopedCudaVolumeMap&) = delete;
		ScopedCudaVolumeMap(ScopedCudaVolumeMap&&) = delete;
		ScopedCudaVolumeMap& operator=(ScopedCudaVolumeMap&&) = delete;

		[[nodiscard]] T* DeviceData() noexcept { return _devicePtr; }
		[[nodiscard]] const T* DeviceData() const noexcept { return _devicePtr; }
		[[nodiscard]] std::size_t Rows() const noexcept { return _rows; }
		[[nodiscard]] std::size_t Cols() const noexcept { return _cols; }
		[[nodiscard]] std::size_t Slices() const noexcept { return _slices; }

	private:
		cudaGraphicsResource_t _resource = nullptr;
		T* _devicePtr = nullptr;
		std::size_t _rows = 0;
		std::size_t _cols = 0;
		std::size_t _slices = 0;
		cudaStream_t _stream = nullptr;
	};

	// True Zero-Copy 3D Volume Buffer (SSBO registered with CUDA) for real-time 3D PDEs -> Slice3D / VolShow
	// Memory layout: slice-major row-major: index(r, c, s) = (s * rows + r) * cols + c
	template<typename T>
	class GlCudaVolume
	{
	public:
		using ScalarType = T;

		GlCudaVolume() noexcept = default;
		GlCudaVolume(const std::size_t rows, const std::size_t cols, const std::size_t slices) noexcept { Resize(rows, cols, slices); }
		~GlCudaVolume() noexcept { Reset(); }

		GlCudaVolume(const GlCudaVolume&) = delete;
		GlCudaVolume& operator=(const GlCudaVolume&) = delete;

		void Resize(const std::size_t rows, const std::size_t cols, const std::size_t slices) noexcept
		{
			Reset();
			_rows = rows;
			_cols = cols;
			_slices = slices;
			if (_rows == 0 || _cols == 0 || _slices == 0 || !Gpu::IsGlLoaded())
			{
				return;
			}
			_buffer.EnsureCreated(Gpu::GlShaderStorageBuffer);
			_buffer.Allocate(_rows * _cols * _slices * sizeof(T), nullptr, Gpu::GlDynamicDraw);
			cudaGraphicsGLRegisterBuffer(&_cudaResource, _buffer.Id(), cudaGraphicsRegisterFlagsNone);
		}

		void Reset() noexcept
		{
			if (_cudaResource != nullptr)
			{
				cudaGraphicsUnregisterResource(_cudaResource);
				_cudaResource = nullptr;
			}
			_buffer.Reset();
			_rows = 0;
			_cols = 0;
			_slices = 0;
		}

		[[nodiscard]] ScopedCudaVolumeMap<T> MapCuda(const cudaStream_t stream = nullptr) noexcept
		{
			return ScopedCudaVolumeMap<T>(_cudaResource, _rows, _cols, _slices, stream);
		}

		[[nodiscard]] std::size_t Rows() const noexcept { return _rows; }
		[[nodiscard]] std::size_t Cols() const noexcept { return _cols; }
		[[nodiscard]] std::size_t Slices() const noexcept { return _slices; }
		[[nodiscard]] std::size_t StrideRow() const noexcept { return _cols; }
		[[nodiscard]] std::size_t StrideCol() const noexcept { return 1U; }
		[[nodiscard]] std::size_t StrideSlice() const noexcept { return _rows * _cols; }
		[[nodiscard]] std::uint32_t GlBufferId() const noexcept { return _buffer.Id(); }

	private:
		Gpu::GlBuffer _buffer {};
		cudaGraphicsResource_t _cudaResource = nullptr;
		std::size_t _rows = 0;
		std::size_t _cols = 0;
		std::size_t _slices = 0;
	};

	template<typename T>
	class PingPongGlCudaVolume
	{
	public:
		PingPongGlCudaVolume(const std::size_t rows, const std::size_t cols, const std::size_t slices) noexcept
			: _buffers { GlCudaVolume<T>(rows, cols, slices), GlCudaVolume<T>(rows, cols, slices) }
		{
		}

		[[nodiscard]] GlCudaVolume<T>& Current() noexcept { return _buffers[_currentIdx]; }
		[[nodiscard]] const GlCudaVolume<T>& Current() const noexcept { return _buffers[_currentIdx]; }
		[[nodiscard]] GlCudaVolume<T>& Next() noexcept { return _buffers[1U - _currentIdx]; }
		[[nodiscard]] const GlCudaVolume<T>& Next() const noexcept { return _buffers[1U - _currentIdx]; }

		void Swap() noexcept { _currentIdx = 1U - _currentIdx; }

	private:
		GlCudaVolume<T> _buffers[2];
		std::size_t _currentIdx = 0;
	};

	namespace Data
	{
		template<typename T>
		struct IsGlCudaVectorTrait<ImVis::GlCudaVector<T>> : std::true_type
		{
		};

		template<typename T, Layout2D LayoutT>
		struct IsGlCudaMatrixTrait<ImVis::GlCudaMatrix<T, LayoutT>> : std::true_type
		{
		};

		template<typename T>
		struct IsGlCudaVolumeTrait<ImVis::GlCudaVolume<T>> : std::true_type
		{
		};
	}	 // namespace Data

	// =========================================================================
	// Tier-1 GPU Fast Path: Pooled Async D2D Staging (0 H2D, 0 D2H, 0 PCIe)
	// Allows passing existing cudaMalloc-backed la::Vector / la::DenseMatrix
	// directly to Surf / Imagesc / Quiver / LicField / Plot.
	// =========================================================================
	namespace CudaDetail
	{
		inline void CudaCheck(const cudaError_t err, const char* const call) noexcept
		{
			if (err != cudaSuccess)
			{
				std::fprintf(stderr, "ImVis CUDA error in %s: %s (%d)\n", call, cudaGetErrorString(err), static_cast<int>(err));
				std::exit(EXIT_FAILURE);
			}
		}

		struct StagedGlCudaBuffer
		{
			Gpu::GlBuffer buffer {};
			cudaGraphicsResource_t resource = nullptr;
			std::size_t capacityBytes = 0;

			StagedGlCudaBuffer() noexcept = default;
			~StagedGlCudaBuffer() noexcept { Reset(); }

			StagedGlCudaBuffer(const StagedGlCudaBuffer&) = delete;
			StagedGlCudaBuffer& operator=(const StagedGlCudaBuffer&) = delete;
			StagedGlCudaBuffer(StagedGlCudaBuffer&& other) noexcept
				: buffer(std::move(other.buffer))
				, resource(std::exchange(other.resource, nullptr))
				, capacityBytes(std::exchange(other.capacityBytes, 0U))
			{
			}

			void Reset() noexcept
			{
				if (resource != nullptr)
				{
					cudaGraphicsUnregisterResource(resource);
					resource = nullptr;
				}
				buffer.Reset();
				capacityBytes = 0;
			}

			void EnsureCapacity(const std::size_t bytes) noexcept
			{
				if (bytes <= capacityBytes && resource != nullptr && buffer.Valid())
				{
					return;
				}
				Reset();
				if (bytes == 0 || !Gpu::IsGlLoaded())
				{
					return;
				}
				buffer.EnsureCreated(Gpu::GlShaderStorageBuffer);
				buffer.Allocate(bytes, nullptr, Gpu::GlDynamicDraw);
				CudaCheck(cudaGraphicsGLRegisterBuffer(&resource, buffer.Id(), cudaGraphicsRegisterFlagsWriteDiscard), "cudaGraphicsGLRegisterBuffer");
				capacityBytes = bytes;
			}
		};

		[[nodiscard]] inline std::uint32_t StageDeviceBufferD2D(
			const std::string_view key,
			const void* deviceSrcPtr,
			const std::size_t sizeBytes,
			const cudaStream_t stream = nullptr)
		{
			if (deviceSrcPtr == nullptr || sizeBytes == 0 || !Gpu::IsGlLoaded())
			{
				return 0;
			}

			const ZeroCopyPolicy policy = GlobalZeroCopyPolicy();
			if (policy == ZeroCopyPolicy::WarnOnD2D)
			{
				std::fprintf(stderr, "ImVis::ZeroCopyPolicy Warning: D2D staging copy for '%.*s' (%zu bytes). Use GlCudaMatrix/GlCudaVector for 0-D2D.\n",
							 static_cast<int>(key.size()), key.data(), sizeBytes);
			}
			else if (policy == ZeroCopyPolicy::StrictAssert)
			{
				assert(false && "ImVis::ZeroCopyPolicy::StrictAssert triggered: D2D staging copy disallowed. Use GlCudaMatrix/GlCudaVector.");
			}

			static std::unordered_map<std::string, StagedGlCudaBuffer> pool;
			auto& entry = pool[std::string(key)];
			entry.EnsureCapacity(sizeBytes);
			if (entry.resource == nullptr)
			{
				return 0;
			}

			CudaCheck(cudaGraphicsMapResources(1, &entry.resource, stream), "cudaGraphicsMapResources");
			void* mappedDst = nullptr;
			std::size_t mappedBytes = 0;
			CudaCheck(cudaGraphicsResourceGetMappedPointer(&mappedDst, &mappedBytes, entry.resource), "cudaGraphicsResourceGetMappedPointer");
			if (mappedDst != nullptr && mappedBytes >= sizeBytes)
			{
				CudaCheck(cudaMemcpyAsync(mappedDst, deviceSrcPtr, sizeBytes, cudaMemcpyDeviceToDevice, stream), "cudaMemcpyAsync");
			}
			CudaCheck(cudaGraphicsUnmapResources(1, &entry.resource, stream), "cudaGraphicsUnmapResources");
			if (stream == nullptr)
			{
				CudaCheck(cudaDeviceSynchronize(), "cudaDeviceSynchronize");
			}
			else
			{
				CudaCheck(cudaStreamSynchronize(stream), "cudaStreamSynchronize");
			}
			return entry.buffer.Id();
		}
	}	 // namespace CudaDetail

#endif
}	 // namespace ImVis
