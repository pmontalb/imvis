#pragma once

#include "IgnoreWarning.h"

__START_IGNORING_WARNINGS__
#if defined(__clang__)
	__IGNORE_WARNING__("-Weverything")
#elif defined(_MSC_VER)
	__IGNORE_WARNING__(4100)
	__IGNORE_WARNING__(4127)
	__IGNORE_WARNING__(4201)
	__IGNORE_WARNING__(4244)
	__IGNORE_WARNING__(4267)
	__IGNORE_WARNING__(4365)
	__IGNORE_WARNING__(4464)
	__IGNORE_WARNING__(4514)
	__IGNORE_WARNING__(4625)
	__IGNORE_WARNING__(4626)
	__IGNORE_WARNING__(4820)
	__IGNORE_WARNING__(5026)
	__IGNORE_WARNING__(5027)
	__IGNORE_WARNING__(5045)
	__IGNORE_WARNING__(5219)
#else
	__IGNORE_WARNING__("-Wconversion")
	__IGNORE_WARNING__("-Wsign-conversion")
	__IGNORE_WARNING__("-Wdouble-promotion")
	__IGNORE_WARNING__("-Wold-style-cast")
	__IGNORE_WARNING__("-Wshadow")
	__IGNORE_WARNING__("-Wfloat-equal")
	__IGNORE_WARNING__("-Wuseless-cast")
	__IGNORE_WARNING__("-Wzero-as-null-pointer-constant")
	__IGNORE_WARNING__("-Weffc++")
	__IGNORE_WARNING__("-Wswitch-default")
	__IGNORE_WARNING__("-Wcast-qual")
#endif

#include <imgui.h>
#include <implot.h>

__STOP_IGNORING_WARNINGS__
