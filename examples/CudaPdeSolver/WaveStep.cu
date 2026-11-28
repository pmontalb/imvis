#include "WaveStep.h"

#include <cmath>
#include <cuda_runtime.h>

namespace ImVisExample
{
	namespace
	{
		__global__ void InitKernel(double* uPrev, double* uCur, const std::size_t rows, const std::size_t cols)
		{
			const std::size_t c = (static_cast<std::size_t>(blockIdx.x) * blockDim.x) + threadIdx.x;
			const std::size_t r = (static_cast<std::size_t>(blockIdx.y) * blockDim.y) + threadIdx.y;
			if (r >= rows || c >= cols)
			{
				return;
			}
			const double x = -1.0 + (2.0 * static_cast<double>(c) / static_cast<double>(cols - 1));
			const double y = -1.0 + (2.0 * static_cast<double>(r) / static_cast<double>(rows - 1));
			const double d1 = ((x - 0.28) * (x - 0.28)) + ((y - 0.15) * (y - 0.15));
			const double d2 = ((x + 0.30) * (x + 0.30)) + ((y + 0.22) * (y + 0.22));
			const double val = exp(-45.0 * d1) - (0.85 * exp(-55.0 * d2));
			// Column-major index matching la::MatrixLayout::ColumnMajor
			const std::size_t idx = (c * rows) + r;
			uPrev[idx] = val;
			uCur[idx] = val;
		}

		__global__ void StepKernel(
			const double* uPrev,
			const double* uCur,
			double* uNext,
			const std::size_t rows,
			const std::size_t cols,
			const double alpha,
			const double damping)
		{
			const std::size_t c = (static_cast<std::size_t>(blockIdx.x) * blockDim.x) + threadIdx.x;
			const std::size_t r = (static_cast<std::size_t>(blockIdx.y) * blockDim.y) + threadIdx.y;
			if (r >= rows || c >= cols)
			{
				return;
			}
			const std::size_t idx = (c * rows) + r;
			if (r == 0 || r + 1 == rows || c == 0 || c + 1 == cols)
			{
				uNext[idx] = 0.0;
				return;
			}
			const double center = uCur[idx];
			const double lap = uCur[idx - 1] + uCur[idx + 1] + uCur[idx - rows] + uCur[idx + rows] - (4.0 * center);
			uNext[idx] = ((2.0 - damping) * center) - ((1.0 - damping) * uPrev[idx]) + (alpha * lap);
		}
	}	 // namespace

	void InitWaveFieldCuda(double* uPrev, double* uCur, const std::size_t rows, const std::size_t cols) noexcept
	{
		const dim3 block(16, 16);
		const dim3 grid(static_cast<unsigned int>((cols + block.x - 1) / block.x), static_cast<unsigned int>((rows + block.y - 1) / block.y));
		InitKernel<<<grid, block>>>(uPrev, uCur, rows, cols);
		cudaDeviceSynchronize();
	}

	void StepWavePdeCuda(
		const double* uPrev,
		const double* uCur,
		double* uNext,
		const std::size_t rows,
		const std::size_t cols,
		const double c2dt2OverDx2,
		const double damping) noexcept
	{
		const dim3 block(16, 16);
		const dim3 grid(static_cast<unsigned int>((cols + block.x - 1) / block.x), static_cast<unsigned int>((rows + block.y - 1) / block.y));
		StepKernel<<<grid, block>>>(uPrev, uCur, uNext, rows, cols, c2dt2OverDx2, damping);
	}
}	 // namespace ImVisExample
