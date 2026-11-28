#pragma once

#include <cstddef>

namespace ImVisExample
{
	void InitWaveFieldCuda(double* uPrev, double* uCur, std::size_t rows, std::size_t cols) noexcept;
	void StepWavePdeCuda(const double* uPrev, const double* uCur, double* uNext, std::size_t rows, std::size_t cols, double c2dt2OverDx2, double damping) noexcept;
}	 // namespace ImVisExample
