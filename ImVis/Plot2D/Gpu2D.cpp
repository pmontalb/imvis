#include "ImVis/Plot2D/Gpu2D.h"
#include "ImVis/Core/Theme.h"
#include "ImVis/Core/ThirdParty.h"
#include "ImVis/Gpu/GlLoader.h"
#include "ImVis/Gpu/GlObjects.h"
#include "ImVis/Gui/Scopes.h"
#include "IgnoreWarning.h"

__START_IGNORING_WARNINGS__
#if defined(__clang__)
	__IGNORE_WARNING__("-Weverything")
#elif defined(_MSC_VER)
	__IGNORE_WARNING__(4100)
	__IGNORE_WARNING__(4244)
	__IGNORE_WARNING__(4267)
	__IGNORE_WARNING__(4365)
	__IGNORE_WARNING__(4464)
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
#include <implot_internal.h>
__STOP_IGNORING_WARNINGS__

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

namespace ImVis::Detail2D
{
	namespace
	{
		inline constexpr std::string_view kFullscreenVert = R"glsl(
#version 430 core
out vec2 vUv;
void main() {
	vec2 pos[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
	gl_Position = vec4(pos[gl_VertexID], 0.0, 1.0);
	vUv = (pos[gl_VertexID] + 1.0) * 0.5;
}
)glsl";

		inline constexpr std::string_view kImagescFragF32 = R"glsl(
#version 430 core
layout(std430, binding = 0) readonly buffer ScalarField {
	float vals[];
};

in vec2 vUv;
uniform sampler1D uColormap;
uniform uint uRows;
uniform uint uCols;
uniform uint uRowStride;
uniform uint uColStride;
uniform float uMin;
uniform float uMax;
uniform int uOverlayContours;
uniform float uContourLevels;
uniform float uContourWidth;

out vec4 fragColor;

float sampleField(vec2 uv) {
	float fx = clamp(uv.x, 0.0, 1.0) * float(uCols - 1u);
	float fy = clamp(uv.y, 0.0, 1.0) * float(uRows - 1u);
	uint c0 = uint(fx);
	uint r0 = uint(fy);
	uint c1 = min(c0 + 1u, uCols - 1u);
	uint r1 = min(r0 + 1u, uRows - 1u);
	float tx = fx - float(c0);
	float ty = fy - float(r0);
	float a = vals[r0 * uRowStride + c0 * uColStride];
	float b = vals[r0 * uRowStride + c1 * uColStride];
	float c = vals[r1 * uRowStride + c0 * uColStride];
	float d = vals[r1 * uRowStride + c1 * uColStride];
	return mix(mix(a, b, tx), mix(c, d, tx), ty);
}

void main() {
	float val = sampleField(vUv);
	float span = max(uMax - uMin, 1e-6);
	float t = clamp((val - uMin) / span, 0.0, 1.0);
	vec3 rgb = texture(uColormap, t).rgb;

	if (uOverlayContours != 0) {
		float scaled = t * uContourLevels;
		float dist = abs(fract(scaled - 0.5) - 0.5) / max(fwidth(scaled), 1e-4);
		float line = 1.0 - smoothstep(0.35 * uContourWidth, 0.95 * uContourWidth, dist);
		rgb = mix(rgb, vec3(0.05, 0.05, 0.05), line * 0.65);
	}
	fragColor = vec4(rgb, 1.0);
}
)glsl";

		inline constexpr std::string_view kImagescFragF64 = R"glsl(
#version 430 core
#extension GL_ARB_gpu_shader_fp64 : require
layout(std430, binding = 0) readonly buffer ScalarField {
	double vals[];
};

in vec2 vUv;
uniform sampler1D uColormap;
uniform uint uRows;
uniform uint uCols;
uniform uint uRowStride;
uniform uint uColStride;
uniform float uMin;
uniform float uMax;
uniform int uOverlayContours;
uniform float uContourLevels;
uniform float uContourWidth;

out vec4 fragColor;

float sampleField(vec2 uv) {
	float fx = clamp(uv.x, 0.0, 1.0) * float(uCols - 1u);
	float fy = clamp(uv.y, 0.0, 1.0) * float(uRows - 1u);
	uint c0 = uint(fx);
	uint r0 = uint(fy);
	uint c1 = min(c0 + 1u, uCols - 1u);
	uint r1 = min(r0 + 1u, uRows - 1u);
	float tx = fx - float(c0);
	float ty = fy - float(r0);
	float a = float(vals[r0 * uRowStride + c0 * uColStride]);
	float b = float(vals[r0 * uRowStride + c1 * uColStride]);
	float c = float(vals[r1 * uRowStride + c0 * uColStride]);
	float d = float(vals[r1 * uRowStride + c1 * uColStride]);
	return mix(mix(a, b, tx), mix(c, d, tx), ty);
}

void main() {
	float val = sampleField(vUv);
	float span = max(uMax - uMin, 1e-6);
	float t = clamp((val - uMin) / span, 0.0, 1.0);
	vec3 rgb = texture(uColormap, t).rgb;

	if (uOverlayContours != 0) {
		float scaled = t * uContourLevels;
		float dist = abs(fract(scaled - 0.5) - 0.5) / max(fwidth(scaled), 1e-4);
		float line = 1.0 - smoothstep(0.35 * uContourWidth, 0.95 * uContourWidth, dist);
		rgb = mix(rgb, vec3(0.05, 0.05, 0.05), line * 0.65);
	}
	fragColor = vec4(rgb, 1.0);
}
)glsl";

		inline constexpr std::string_view kLicFragF32 = R"glsl(
#version 430 core
layout(std430, binding = 0) readonly buffer FieldU { float uVals[]; };
layout(std430, binding = 1) readonly buffer FieldV { float vVals[]; };

in vec2 vUv;
uniform sampler1D uColormap;
uniform uint uRows;
uniform uint uCols;
uniform uint uRowStride;
uniform uint uColStride;
uniform float uMaxSpeed;
uniform float uStep;
uniform int uHalfSteps;
uniform float uContrast;

out vec4 fragColor;

float hash21(vec2 cell) {
	vec3 p3 = fract(vec3(cell.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

float smoothNoise(vec2 p) {
	vec2 gp = p * 256.0;
	vec2 i = floor(gp);
	vec2 f = fract(gp);
	float a = hash21(i);
	float b = hash21(i + vec2(1.0, 0.0));
	float c = hash21(i + vec2(0.0, 1.0));
	float d = hash21(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

vec2 sampleVel(vec2 uv) {
	float fx = clamp(uv.x, 0.0, 1.0) * float(uCols - 1u);
	float fy = clamp(uv.y, 0.0, 1.0) * float(uRows - 1u);
	uint c0 = uint(fx);
	uint r0 = uint(fy);
	uint c1 = min(c0 + 1u, uCols - 1u);
	uint r1 = min(r0 + 1u, uRows - 1u);
	float tx = fx - float(c0);
	float ty = fy - float(r0);
	uint i00 = r0 * uRowStride + c0 * uColStride;
	uint i01 = r0 * uRowStride + c1 * uColStride;
	uint i10 = r1 * uRowStride + c0 * uColStride;
	uint i11 = r1 * uRowStride + c1 * uColStride;
	float u = mix(mix(uVals[i00], uVals[i01], tx), mix(uVals[i10], uVals[i11], tx), ty);
	float v = mix(mix(vVals[i00], vVals[i01], tx), mix(vVals[i10], vVals[i11], tx), ty);
	return vec2(u, v);
}

vec2 rk2Step(vec2 p, float h) {
	vec2 v1 = sampleVel(p);
	float l1 = length(v1);
	if (l1 <= 1e-6) return p;
	vec2 d1 = v1 / l1;
	vec2 v2 = sampleVel(p + 0.5 * h * d1);
	float l2 = length(v2);
	if (l2 <= 1e-6) return p + h * d1;
	return p + h * (v2 / l2);
}

void main() {
	vec2 v0 = sampleVel(vUv);
	float speed = length(v0);
	float accum = smoothNoise(vUv);
	float weightSum = 1.0;

	vec2 pFwd = vUv;
	vec2 pBwd = vUv;
	float invN = 3.14159265 / float(uHalfSteps + 1);
	for (int i = 1; i <= uHalfSteps; ++i) {
		float w = 0.5 * (1.0 + cos(float(i) * invN));
		pFwd = rk2Step(pFwd, uStep);
		pBwd = rk2Step(pBwd, -uStep);
		accum += (smoothNoise(pFwd) + smoothNoise(pBwd)) * w;
		weightSum += 2.0 * w;
	}

	float lic = clamp(((accum / weightSum) - 0.5) * uContrast + 0.5, 0.0, 1.0);
	float speedNorm = clamp(speed / max(uMaxSpeed, 1e-6), 0.0, 1.0);
	vec3 cmap = texture(uColormap, speedNorm).rgb;
	vec3 rgb = cmap * (0.42 + 0.78 * lic);
	fragColor = vec4(rgb, 1.0);
}
)glsl";

		inline constexpr std::string_view kLicFragF64 = R"glsl(
#version 430 core
#extension GL_ARB_gpu_shader_fp64 : require
layout(std430, binding = 0) readonly buffer FieldU { double uVals[]; };
layout(std430, binding = 1) readonly buffer FieldV { double vVals[]; };

in vec2 vUv;
uniform sampler1D uColormap;
uniform uint uRows;
uniform uint uCols;
uniform uint uRowStride;
uniform uint uColStride;
uniform float uMaxSpeed;
uniform float uStep;
uniform int uHalfSteps;
uniform float uContrast;

out vec4 fragColor;

float hash21(vec2 cell) {
	vec3 p3 = fract(vec3(cell.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

float smoothNoise(vec2 p) {
	vec2 gp = p * 256.0;
	vec2 i = floor(gp);
	vec2 f = fract(gp);
	float a = hash21(i);
	float b = hash21(i + vec2(1.0, 0.0));
	float c = hash21(i + vec2(0.0, 1.0));
	float d = hash21(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

vec2 sampleVel(vec2 uv) {
	float fx = clamp(uv.x, 0.0, 1.0) * float(uCols - 1u);
	float fy = clamp(uv.y, 0.0, 1.0) * float(uRows - 1u);
	uint c0 = uint(fx);
	uint r0 = uint(fy);
	uint c1 = min(c0 + 1u, uCols - 1u);
	uint r1 = min(r0 + 1u, uRows - 1u);
	float tx = fx - float(c0);
	float ty = fy - float(r0);
	uint i00 = r0 * uRowStride + c0 * uColStride;
	uint i01 = r0 * uRowStride + c1 * uColStride;
	uint i10 = r1 * uRowStride + c0 * uColStride;
	uint i11 = r1 * uRowStride + c1 * uColStride;
	float u = mix(mix(float(uVals[i00]), float(uVals[i01]), tx), mix(float(uVals[i10]), float(uVals[i11]), tx), ty);
	float v = mix(mix(float(vVals[i00]), float(vVals[i01]), tx), mix(float(vVals[i10]), float(vVals[i11]), tx), ty);
	return vec2(u, v);
}

vec2 rk2Step(vec2 p, float h) {
	vec2 v1 = sampleVel(p);
	float l1 = length(v1);
	if (l1 <= 1e-6) return p;
	vec2 d1 = v1 / l1;
	vec2 v2 = sampleVel(p + 0.5 * h * d1);
	float l2 = length(v2);
	if (l2 <= 1e-6) return p + h * d1;
	return p + h * (v2 / l2);
}

void main() {
	vec2 v0 = sampleVel(vUv);
	float speed = length(v0);
	float accum = smoothNoise(vUv);
	float weightSum = 1.0;

	vec2 pFwd = vUv;
	vec2 pBwd = vUv;
	float invN = 3.14159265 / float(uHalfSteps + 1);
	for (int i = 1; i <= uHalfSteps; ++i) {
		float w = 0.5 * (1.0 + cos(float(i) * invN));
		pFwd = rk2Step(pFwd, uStep);
		pBwd = rk2Step(pBwd, -uStep);
		accum += (smoothNoise(pFwd) + smoothNoise(pBwd)) * w;
		weightSum += 2.0 * w;
	}

	float lic = clamp(((accum / weightSum) - 0.5) * uContrast + 0.5, 0.0, 1.0);
	float speedNorm = clamp(speed / max(uMaxSpeed, 1e-6), 0.0, 1.0);
	vec3 cmap = texture(uColormap, speedNorm).rgb;
	vec3 rgb = cmap * (0.42 + 0.78 * lic);
	fragColor = vec4(rgb, 1.0);
}
)glsl";

		// GPU-instanced 2D Quiver arrows (9 vertices = 3 triangles: shaft quad + triangular head)
		inline constexpr std::string_view kQuiverVertF32 = R"glsl(
#version 430 core
layout(std430, binding = 0) readonly buffer FieldU { float uVals[]; };
layout(std430, binding = 1) readonly buffer FieldV { float vVals[]; };

uniform uint uRows;
uniform uint uCols;
uniform uint uRowStride;
uniform uint uColStride;
uniform uint uStride;
uniform uint uGridCols;
uniform uint uGridRows;
uniform float uMaxMag;
uniform float uScale;
uniform float uArrowWidth;

out float vNormMag;

void main() {
	uint gx = uint(gl_InstanceID) % uGridCols;
	uint gy = uint(gl_InstanceID) / uGridCols;
	uint c = min(gx * uStride, uCols - 1u);
	uint r = min(gy * uStride, uRows - 1u);
	uint idx = r * uRowStride + c * uColStride;

	vec2 vel = vec2(uVals[idx], vVals[idx]);
	float mag = length(vel);
	vNormMag = clamp(mag / max(uMaxMag, 1e-6), 0.0, 1.0);

	vec2 cellSize = vec2(2.0 / float(max(uGridCols, 1u)), 2.0 / float(max(uGridRows, 1u)));
	vec2 origin = vec2(
		(float(c) / float(max(uCols - 1u, 1u))) * 2.0 - 1.0,
		(float(r) / float(max(uRows - 1u, 1u))) * 2.0 - 1.0
	);

	vec2 dir = (mag > 1e-6) ? (vel / mag) : vec2(1.0, 0.0);
	vec2 perp = vec2(-dir.y, dir.x);
	float arrowLen = min(cellSize.x, cellSize.y) * 0.85 * uScale * vNormMag;
	float shaftW = arrowLen * 0.06 * uArrowWidth;
	float headW = arrowLen * 0.22 * uArrowWidth;
	float shaftEnd = arrowLen * 0.65;

	// Local arrow coordinates (along dir, along perp)
	vec2 localPos[9] = vec2[9](
		vec2(0.0, -shaftW), vec2(shaftEnd, -shaftW), vec2(shaftEnd, shaftW),
		vec2(0.0, -shaftW), vec2(shaftEnd, shaftW),  vec2(0.0, shaftW),
		vec2(shaftEnd, -headW), vec2(arrowLen, 0.0), vec2(shaftEnd, headW)
	);

	vec2 lp = localPos[gl_VertexID];
	vec2 world = origin + (dir * lp.x) + (perp * lp.y);
	gl_Position = vec4(world, 0.0, 1.0);
}
)glsl";

		inline constexpr std::string_view kQuiverVertF64 = R"glsl(
#version 430 core
#extension GL_ARB_gpu_shader_fp64 : require
layout(std430, binding = 0) readonly buffer FieldU { double uVals[]; };
layout(std430, binding = 1) readonly buffer FieldV { double vVals[]; };

uniform uint uRows;
uniform uint uCols;
uniform uint uRowStride;
uniform uint uColStride;
uniform uint uStride;
uniform uint uGridCols;
uniform uint uGridRows;
uniform float uMaxMag;
uniform float uScale;
uniform float uArrowWidth;

out float vNormMag;

void main() {
	uint gx = uint(gl_InstanceID) % uGridCols;
	uint gy = uint(gl_InstanceID) / uGridCols;
	uint c = min(gx * uStride, uCols - 1u);
	uint r = min(gy * uStride, uRows - 1u);
	uint idx = r * uRowStride + c * uColStride;

	vec2 vel = vec2(float(uVals[idx]), float(vVals[idx]));
	float mag = length(vel);
	vNormMag = clamp(mag / max(uMaxMag, 1e-6), 0.0, 1.0);

	vec2 cellSize = vec2(2.0 / float(max(uGridCols, 1u)), 2.0 / float(max(uGridRows, 1u)));
	vec2 origin = vec2(
		(float(c) / float(max(uCols - 1u, 1u))) * 2.0 - 1.0,
		(float(r) / float(max(uRows - 1u, 1u))) * 2.0 - 1.0
	);

	vec2 dir = (mag > 1e-6) ? (vel / mag) : vec2(1.0, 0.0);
	vec2 perp = vec2(-dir.y, dir.x);
	float arrowLen = min(cellSize.x, cellSize.y) * 0.85 * uScale * vNormMag;
	float shaftW = arrowLen * 0.06 * uArrowWidth;
	float headW = arrowLen * 0.22 * uArrowWidth;
	float shaftEnd = arrowLen * 0.65;

	vec2 localPos[9] = vec2[9](
		vec2(0.0, -shaftW), vec2(shaftEnd, -shaftW), vec2(shaftEnd, shaftW),
		vec2(0.0, -shaftW), vec2(shaftEnd, shaftW),  vec2(0.0, shaftW),
		vec2(shaftEnd, -headW), vec2(arrowLen, 0.0), vec2(shaftEnd, headW)
	);

	vec2 lp = localPos[gl_VertexID];
	vec2 world = origin + (dir * lp.x) + (perp * lp.y);
	gl_Position = vec4(world, 0.0, 1.0);
}
)glsl";

		inline constexpr std::string_view kQuiverFrag = R"glsl(
#version 430 core
in float vNormMag;
uniform sampler1D uColormap;
uniform int uUseFixedColor;
uniform vec4 uFixedColor;
out vec4 fragColor;
void main() {
	fragColor = (uUseFixedColor != 0) ? uFixedColor : vec4(texture(uColormap, vNormMag).rgb, 1.0);
}
)glsl";

		inline constexpr std::string_view kPColorMeshVert = R"glsl(
#version 430 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in float aNormC;

uniform vec2 uMin;
uniform vec2 uMax;

out float vNormC;

void main() {
	vec2 span = max(uMax - uMin, vec2(1e-6));
	vec2 ndc = ((aPos - uMin) / span) * 2.0 - 1.0;
	vNormC = clamp(aNormC, 0.0, 1.0);
	gl_Position = vec4(ndc, 0.0, 1.0);
}
)glsl";

		inline constexpr std::string_view kPColorMeshFrag = R"glsl(
#version 430 core
in float vNormC;
uniform sampler1D uColormap;
uniform vec4 uOverrideColor;
uniform int uUseOverride;
uniform int uOverlayContours;
uniform float uContourLevels;
uniform float uContourWidth;

out vec4 fragColor;

void main() {
	if (uUseOverride != 0) {
		fragColor = uOverrideColor;
		return;
	}
	vec3 rgb = texture(uColormap, vNormC).rgb;
	if (uOverlayContours != 0) {
		float scaled = vNormC * uContourLevels;
		float fw = fwidth(scaled);
		if (fw > 1e-4) {
			float dist = abs(fract(scaled - 0.5) - 0.5) / fw;
			float line = 1.0 - smoothstep(0.5, 1.4, dist);
			rgb = mix(rgb, vec3(0.05, 0.05, 0.05), line * 0.65);
		}
	}
	fragColor = vec4(rgb, 1.0);
}
)glsl";

		inline constexpr std::string_view kLine1DVertF32 = R"glsl(
#version 430 core
layout(std430, binding = 0) readonly buffer BufX { float xs[]; };
layout(std430, binding = 1) readonly buffer BufY { float ys[]; };

uniform vec2 uMin;
uniform vec2 uMax;

void main() {
	vec2 p = vec2(xs[gl_VertexID], ys[gl_VertexID]);
	vec2 span = max(uMax - uMin, vec2(1e-6));
	vec2 ndc = ((p - uMin) / span) * 2.0 - 1.0;
	gl_Position = vec4(ndc, 0.0, 1.0);
}
)glsl";

		inline constexpr std::string_view kLine1DVertF64 = R"glsl(
#version 430 core
#extension GL_ARB_gpu_shader_fp64 : require
layout(std430, binding = 0) readonly buffer BufX { double xs[]; };
layout(std430, binding = 1) readonly buffer BufY { double ys[]; };

uniform vec2 uMin;
uniform vec2 uMax;

void main() {
	vec2 p = vec2(float(xs[gl_VertexID]), float(ys[gl_VertexID]));
	vec2 span = max(uMax - uMin, vec2(1e-6));
	vec2 ndc = ((p - uMin) / span) * 2.0 - 1.0;
	gl_Position = vec4(ndc, 0.0, 1.0);
}
)glsl";

		inline constexpr std::string_view kSolidColorFrag = R"glsl(
#version 430 core
uniform vec4 uColor;
out vec4 fragColor;
void main() {
	fragColor = uColor;
}
)glsl";

		struct Gpu2DShared
		{
			Gpu::GlShaderProgram imagescF32 {};
			Gpu::GlShaderProgram imagescF64 {};
			Gpu::GlShaderProgram licF32 {};
			Gpu::GlShaderProgram licF64 {};
			Gpu::GlShaderProgram quiverF32 {};
			Gpu::GlShaderProgram quiverF64 {};
			Gpu::GlShaderProgram pcolorMesh {};
			Gpu::GlShaderProgram line1DF32 {};
			Gpu::GlShaderProgram line1DF64 {};
			Gpu::GlVertexArray emptyVao {};
			Gpu::GlVertexArray meshVao {};
			Gpu::GlBuffer meshVbo {};
			Gpu::GlColormapTexture cmapTex {};
			Gpu::GlBuffer uploadBufA {};
			Gpu::GlBuffer uploadBufB {};
			bool ready = false;
			bool hasFp64 = false;

			void EnsureInit() noexcept
			{
				if (ready || !Gpu::IsGlLoaded())
				{
					return;
				}
				const bool ok1 = imagescF32.Build(kFullscreenVert, kImagescFragF32);
				const bool ok2 = licF32.Build(kFullscreenVert, kLicFragF32);
				const bool ok3 = quiverF32.Build(kQuiverVertF32, kQuiverFrag);
				const bool ok4 = pcolorMesh.Build(kPColorMeshVert, kPColorMeshFrag);
				const bool ok5 = line1DF32.Build(kLine1DVertF32, kSolidColorFrag);
				ready = ok1 && ok2 && ok3 && ok4 && ok5;

				const bool fp1 = imagescF64.Build(kFullscreenVert, kImagescFragF64);
				const bool fp2 = licF64.Build(kFullscreenVert, kLicFragF64);
				const bool fp3 = quiverF64.Build(kQuiverVertF64, kQuiverFrag);
				const bool fp4 = line1DF64.Build(kLine1DVertF64, kSolidColorFrag);
				hasFp64 = fp1 && fp2 && fp3 && fp4;

				emptyVao.EnsureCreated();
				meshVao.EnsureCreated();
				meshVbo.EnsureCreated(Gpu::GlArrayBuffer);
				uploadBufA.EnsureCreated(Gpu::GlShaderStorageBuffer);
				uploadBufB.EnsureCreated(Gpu::GlShaderStorageBuffer);
			}
		};

		Gpu2DShared& Shared()
		{
			static Gpu2DShared s;
			return s;
		}

		std::unordered_map<std::string, Gpu::GlFramebufferMsaa>& FboCache()
		{
			static std::unordered_map<std::string, Gpu::GlFramebufferMsaa> cache;
			return cache;
		}

		// Uploads a host 2D buffer to an SSBO, transparently down-casting double -> float
		// if the active OpenGL driver does not support GL_ARB_gpu_shader_fp64.
		void UploadHostField(
			Gpu::GlBuffer& buf,
			const void* hostData,
			const bool isFp64,
			const bool useFp64,
			const std::size_t rows,
			const std::size_t cols,
			const std::size_t rowStride,
			const std::size_t colStride,
			std::size_t& effectiveRowStride,
			std::size_t& effectiveColStride)
		{
			if (isFp64 && !useFp64)
			{
				const auto* src = static_cast<const double*>(hostData);
				static std::vector<float> tmp;
				tmp.resize(rows * cols);
				for (std::size_t r = 0; r < rows; ++r)
				{
					for (std::size_t c = 0; c < cols; ++c)
					{
						tmp[(r * cols) + c] = static_cast<float>(src[(r * rowStride) + (c * colStride)]);
					}
				}
				buf.UploadOrGrow(tmp.size() * sizeof(float), tmp.data(), Gpu::GlStreamDraw);
				effectiveRowStride = cols;
				effectiveColStride = 1;
				return;
			}

			const std::size_t elemSize = useFp64 ? sizeof(double) : sizeof(float);
			const std::size_t maxIdx = ((rows - 1) * rowStride) + ((cols - 1) * colStride) + 1;
			buf.UploadOrGrow(maxIdx * elemSize, hostData, Gpu::GlStreamDraw);
			effectiveRowStride = rowStride;
			effectiveColStride = colStride;
		}
	}	 // namespace

	void RenderImagescGpu(
		const std::string_view id,
		const bool isGlZeroCopy,
		const std::uint32_t glBufferId,
		const void* hostData,
		const bool isFp64,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t rowStride,
		const std::size_t colStride,
		const GpuImagescOptions& opts)
	{
		if (!Gpu::IsGlLoaded() || rows < 2 || cols < 2)
		{
			return;
		}
		auto& shared = Shared();
		shared.EnsureInit();
		if (!shared.ready)
		{
			return;
		}

		auto& fbo = FboCache()[std::string(id)];
		fbo.EnsureSize(opts.textureWidth, opts.textureHeight, 1);
		shared.cmapTex.Update(opts.colormap);

		const auto& gl = Gpu::Gl();
		fbo.BindForDrawing();
		gl.Disable(Gpu::GlDepthTest);
		gl.Disable(Gpu::GlBlend);

		const bool useFp64 = isFp64 && shared.hasFp64;
		std::size_t effRowStride = rowStride;
		std::size_t effColStride = colStride;
		if (isGlZeroCopy)
		{
			gl.BindBufferBase(Gpu::GlShaderStorageBuffer, 0, glBufferId);
		}
		else if (hostData != nullptr)
		{
			UploadHostField(shared.uploadBufA, hostData, isFp64, useFp64, rows, cols, rowStride, colStride, effRowStride, effColStride);
			shared.uploadBufA.BindBase(0);
		}

		const Gpu::GlShaderProgram& prog = useFp64 ? shared.imagescF64 : shared.imagescF32;
		prog.Use();
		prog.SetUInt("uRows", static_cast<std::uint32_t>(rows));
		prog.SetUInt("uCols", static_cast<std::uint32_t>(cols));
		prog.SetUInt("uRowStride", static_cast<std::uint32_t>(effRowStride));
		prog.SetUInt("uColStride", static_cast<std::uint32_t>(effColStride));
		prog.SetFloat("uMin", static_cast<float>(opts.scaleMin));
		prog.SetFloat("uMax", static_cast<float>(opts.scaleMax));
		prog.SetInt("uOverlayContours", opts.overlayContours ? 1 : 0);
		prog.SetFloat("uContourLevels", static_cast<float>(std::max(1, opts.contourLevels)));
		prog.SetFloat("uContourWidth", std::max(0.05f, opts.contourWidth));
		prog.SetInt("uColormap", 0);
		shared.cmapTex.Bind(0);

		shared.emptyVao.Bind();
		gl.DrawArrays(Gpu::GlTriangles, 0, 3);
		fbo.ResolveAndUnbind();

		const auto texId = static_cast<ImTextureID>(static_cast<std::uintptr_t>(fbo.ResolvedColorTexture()));
		ImPlot::PlotImage(
			detail::NullTermView(id).CStr(),
			texId,
			ImPlotPoint(opts.domainX.min, opts.domainY.min),
			ImPlotPoint(opts.domainX.max, opts.domainY.max),
			ImVec2(0.0f, 1.0f),
			ImVec2(1.0f, 0.0f));
	}

	void RenderQuiverGpu(
		const std::string_view id,
		const bool isGlZeroCopy,
		const std::uint32_t glBufferU,
		const std::uint32_t glBufferV,
		const void* hostU,
		const void* hostV,
		const bool isFp64,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t rowStride,
		const std::size_t colStride,
		const GpuQuiverOptions& opts)
	{
		if (!Gpu::IsGlLoaded() || rows < 2 || cols < 2)
		{
			return;
		}
		auto& shared = Shared();
		shared.EnsureInit();
		if (!shared.ready)
		{
			return;
		}

		auto& fbo = FboCache()[std::string(id)];
		fbo.EnsureSize(opts.textureWidth, opts.textureHeight, 4);
		shared.cmapTex.Update(opts.colormap);

		const auto& gl = Gpu::Gl();
		fbo.BindForDrawing();
		gl.Disable(Gpu::GlDepthTest);
		gl.Enable(Gpu::GlMultisample);
		gl.ClearColor(0.0f, 0.0f, 0.0f, 0.0f);
		gl.Clear(Gpu::GlColorBufferBit);

		const std::size_t step = std::max<std::size_t>(1, opts.stride);
		const std::size_t gridCols = (cols + step - 1) / step;
		const std::size_t gridRows = (rows + step - 1) / step;
		const std::size_t instanceCount = gridCols * gridRows;

		const bool useFp64 = isFp64 && shared.hasFp64;
		std::size_t effRowStride = rowStride;
		std::size_t effColStride = colStride;
		if (isGlZeroCopy)
		{
			gl.BindBufferBase(Gpu::GlShaderStorageBuffer, 0, glBufferU);
			gl.BindBufferBase(Gpu::GlShaderStorageBuffer, 1, glBufferV);
		}
		else if (hostU != nullptr && hostV != nullptr)
		{
			UploadHostField(shared.uploadBufA, hostU, isFp64, useFp64, rows, cols, rowStride, colStride, effRowStride, effColStride);
			UploadHostField(shared.uploadBufB, hostV, isFp64, useFp64, rows, cols, rowStride, colStride, effRowStride, effColStride);
			shared.uploadBufA.BindBase(0);
			shared.uploadBufB.BindBase(1);
		}

		const Gpu::GlShaderProgram& prog = useFp64 ? shared.quiverF64 : shared.quiverF32;
		prog.Use();
		prog.SetUInt("uRows", static_cast<std::uint32_t>(rows));
		prog.SetUInt("uCols", static_cast<std::uint32_t>(cols));
		prog.SetUInt("uRowStride", static_cast<std::uint32_t>(effRowStride));
		prog.SetUInt("uColStride", static_cast<std::uint32_t>(effColStride));
		prog.SetUInt("uStride", static_cast<std::uint32_t>(step));
		prog.SetUInt("uGridCols", static_cast<std::uint32_t>(gridCols));
		prog.SetUInt("uGridRows", static_cast<std::uint32_t>(gridRows));
		prog.SetFloat("uMaxMag", std::max(opts.maxMagnitude, 1e-6f));
		prog.SetFloat("uScale", opts.scale);
		prog.SetFloat("uArrowWidth", std::max(opts.lineWidth, 0.05f));
		prog.SetInt("uColormap", 0);
		prog.SetInt("uUseFixedColor", opts.colorByMagnitude ? 0 : 1);
		prog.SetColor("uFixedColor", opts.fixedColor);
		shared.cmapTex.Bind(0);

		shared.emptyVao.Bind();
		gl.DrawArraysInstanced(Gpu::GlTriangles, 0, 9, static_cast<Gpu::GLsizei>(instanceCount));
		fbo.ResolveAndUnbind();

		const auto texId = static_cast<ImTextureID>(static_cast<std::uintptr_t>(fbo.ResolvedColorTexture()));
		ImPlot::PlotImage(
			detail::NullTermView(id).CStr(),
			texId,
			ImPlotPoint(opts.domainX.min, opts.domainY.min),
			ImPlotPoint(opts.domainX.max, opts.domainY.max),
			ImVec2(0.0f, 1.0f),
			ImVec2(1.0f, 0.0f));
	}

	void RenderLicGpu(
		const std::string_view id,
		const bool isGlZeroCopy,
		const std::uint32_t glBufferU,
		const std::uint32_t glBufferV,
		const void* hostU,
		const void* hostV,
		const bool isFp64,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t rowStride,
		const std::size_t colStride,
		const LicOptions& opts)
	{
		if (!Gpu::IsGlLoaded() || rows < 2 || cols < 2)
		{
			return;
		}
		auto& shared = Shared();
		shared.EnsureInit();
		if (!shared.ready)
		{
			return;
		}

		auto& fbo = FboCache()[std::string(id)];
		fbo.EnsureSize(opts.textureWidth, opts.textureHeight, 1);
		shared.cmapTex.Update(opts.colormap);

		const auto& gl = Gpu::Gl();
		fbo.BindForDrawing();
		gl.Disable(Gpu::GlDepthTest);
		gl.Disable(Gpu::GlBlend);

		const bool useFp64 = isFp64 && shared.hasFp64;
		std::size_t effRowStride = rowStride;
		std::size_t effColStride = colStride;
		if (isGlZeroCopy)
		{
			gl.BindBufferBase(Gpu::GlShaderStorageBuffer, 0, glBufferU);
			gl.BindBufferBase(Gpu::GlShaderStorageBuffer, 1, glBufferV);
		}
		else if (hostU != nullptr && hostV != nullptr)
		{
			UploadHostField(shared.uploadBufA, hostU, isFp64, useFp64, rows, cols, rowStride, colStride, effRowStride, effColStride);
			UploadHostField(shared.uploadBufB, hostV, isFp64, useFp64, rows, cols, rowStride, colStride, effRowStride, effColStride);
			shared.uploadBufA.BindBase(0);
			shared.uploadBufB.BindBase(1);
		}

		const Gpu::GlShaderProgram& prog = useFp64 ? shared.licF64 : shared.licF32;
		prog.Use();
		prog.SetUInt("uRows", static_cast<std::uint32_t>(rows));
		prog.SetUInt("uCols", static_cast<std::uint32_t>(cols));
		prog.SetUInt("uRowStride", static_cast<std::uint32_t>(effRowStride));
		prog.SetUInt("uColStride", static_cast<std::uint32_t>(effColStride));
		prog.SetFloat("uMaxSpeed", std::max(opts.maxSpeed, 1e-6f));
		prog.SetFloat("uStep", opts.stepLength);
		prog.SetInt("uHalfSteps", std::max(2, opts.kernelHalfSteps));
		prog.SetFloat("uContrast", opts.contrast);
		prog.SetInt("uColormap", 0);
		shared.cmapTex.Bind(0);

		shared.emptyVao.Bind();
		gl.DrawArrays(Gpu::GlTriangles, 0, 3);
		fbo.ResolveAndUnbind();

		const auto texId = static_cast<ImTextureID>(static_cast<std::uintptr_t>(fbo.ResolvedColorTexture()));
		ImPlot::PlotImage(
			detail::NullTermView(id).CStr(),
			texId,
			ImPlotPoint(opts.domainX.min, opts.domainY.min),
			ImPlotPoint(opts.domainX.max, opts.domainY.max),
			ImVec2(0.0f, 1.0f),
			ImVec2(1.0f, 0.0f));
	}

	void RenderLicCpu(
		const std::string_view id,
		const double* uVals,
		const double* vVals,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t rowStride,
		const std::size_t colStride,
		const LicOptions& opts)
	{
		if (!Gpu::IsGlLoaded() || uVals == nullptr || vVals == nullptr || rows < 2 || cols < 2)
		{
			return;
		}

		// Use moderate resolution on CPU so interactive toggle stays responsive
		const int w = std::min(opts.textureWidth, 256);
		const int h = std::min(opts.textureHeight, 256);
		const auto lut = BuildColormapLut(opts.colormap);

		const auto hash21 = [](const float cx, const float cy) noexcept -> float
		{
			auto fractf = [](const float v) noexcept -> float { return v - std::floor(v); };
			float x = fractf(cx * 0.1031f);
			float y = fractf(cy * 0.1031f);
			float z = fractf(cx * 0.1031f);
			const float d = (x * (y + 33.33f)) + (y * (z + 33.33f)) + (z * (x + 33.33f));
			x += d;
			y += d;
			z += d;
			return fractf((x + y) * z);
		};

		const auto smoothNoise = [&](const float u, const float v) noexcept -> float
		{
			const float gx = u * 256.0f;
			const float gy = v * 256.0f;
			const float ix = std::floor(gx);
			const float iy = std::floor(gy);
			const float fx = gx - ix;
			const float fy = gy - iy;
			const float a = hash21(ix, iy);
			const float b = hash21(ix + 1.0f, iy);
			const float c = hash21(ix, iy + 1.0f);
			const float d = hash21(ix + 1.0f, iy + 1.0f);
			const float top = a + ((b - a) * fx);
			const float bot = c + ((d - c) * fx);
			return top + ((bot - top) * fy);
		};

		const auto sampleVel = [&](const float u, const float v) noexcept -> Vec2
		{
			const float fx = std::clamp(u, 0.0f, 1.0f) * static_cast<float>(cols - 1);
			const float fy = std::clamp(v, 0.0f, 1.0f) * static_cast<float>(rows - 1);
			const auto c0 = static_cast<std::size_t>(fx);
			const auto r0 = static_cast<std::size_t>(fy);
			const std::size_t c1 = std::min(c0 + 1, cols - 1);
			const std::size_t r1 = std::min(r0 + 1, rows - 1);
			const float tx = fx - static_cast<float>(c0);
			const float ty = fy - static_cast<float>(r0);
			const std::size_t i00 = (r0 * rowStride) + (c0 * colStride);
			const std::size_t i01 = (r0 * rowStride) + (c1 * colStride);
			const std::size_t i10 = (r1 * rowStride) + (c0 * colStride);
			const std::size_t i11 = (r1 * rowStride) + (c1 * colStride);
			const auto bilerp = [&](const double* arr) noexcept -> float
			{
				const float a = static_cast<float>(arr[i00]);
				const float b = static_cast<float>(arr[i01]);
				const float c = static_cast<float>(arr[i10]);
				const float d = static_cast<float>(arr[i11]);
				const float top = a + ((b - a) * tx);
				const float bot = c + ((d - c) * tx);
				return top + ((bot - top) * ty);
			};
			return { bilerp(uVals), bilerp(vVals) };
		};

		const auto rk2 = [&](const Vec2 p, const float step) noexcept -> Vec2
		{
			const Vec2 v1 = sampleVel(p.x, p.y);
			const float l1 = std::hypot(v1.x, v1.y);
			if (l1 <= 1e-6f) { return p; }
			const Vec2 d1 { v1.x / l1, v1.y / l1 };
			const Vec2 v2 = sampleVel(p.x + (0.5f * step * d1.x), p.y + (0.5f * step * d1.y));
			const float l2 = std::hypot(v2.x, v2.y);
			if (l2 <= 1e-6f) { return { p.x + (step * d1.x), p.y + (step * d1.y) }; }
			return { p.x + (step * (v2.x / l2)), p.y + (step * (v2.y / l2)) };
		};

		std::vector<std::uint8_t> rgba(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4U);
		const int halfSteps = std::max(2, opts.kernelHalfSteps);
		const float invN = 3.14159265f / static_cast<float>(halfSteps + 1);
		const float invMaxSpeed = 1.0f / std::max(opts.maxSpeed, 1e-6f);

		for (int py = 0; py < h; ++py)
		{
			const float uvY = static_cast<float>(py) / static_cast<float>(h - 1);
			for (int px = 0; px < w; ++px)
			{
				const float uvX = static_cast<float>(px) / static_cast<float>(w - 1);
				const Vec2 v0 = sampleVel(uvX, uvY);
				const float speed = std::hypot(v0.x, v0.y);
				float accum = smoothNoise(uvX, uvY);
				float wSum = 1.0f;
				Vec2 pFwd { uvX, uvY };
				Vec2 pBwd { uvX, uvY };

				for (int s = 1; s <= halfSteps; ++s)
				{
					const float wt = 0.5f * (1.0f + std::cos(static_cast<float>(s) * invN));
					pFwd = rk2(pFwd, opts.stepLength);
					pBwd = rk2(pBwd, -opts.stepLength);
					accum += (smoothNoise(pFwd.x, pFwd.y) + smoothNoise(pBwd.x, pBwd.y)) * wt;
					wSum += 2.0f * wt;
				}

				const float lic = std::clamp((((accum / wSum) - 0.5f) * opts.contrast) + 0.5f, 0.0f, 1.0f);
				const auto lutIdx = static_cast<std::size_t>(std::clamp(speed * invMaxSpeed, 0.0f, 1.0f) * 255.0f);
				const Color4 c = lut[lutIdx];
				const float shade = 0.42f + (0.78f * lic);

				const std::size_t outIdx = ((static_cast<std::size_t>(py) * static_cast<std::size_t>(w)) + static_cast<std::size_t>(px)) * 4U;
				rgba[outIdx + 0] = static_cast<std::uint8_t>(std::clamp(c.r * shade, 0.0f, 1.0f) * 255.0f);
				rgba[outIdx + 1] = static_cast<std::uint8_t>(std::clamp(c.g * shade, 0.0f, 1.0f) * 255.0f);
				rgba[outIdx + 2] = static_cast<std::uint8_t>(std::clamp(c.b * shade, 0.0f, 1.0f) * 255.0f);
				rgba[outIdx + 3] = 255U;
			}
		}

		static std::unordered_map<std::string, Gpu::GLuint> cpuTexCache;
		auto& tex = cpuTexCache[std::string(id)];
		const auto& gl = Gpu::Gl();
		if (tex == 0)
		{
			gl.GenTextures(1, &tex);
		}
		gl.BindTexture(Gpu::GlTexture2D, tex);
		gl.TexParameteri(Gpu::GlTexture2D, Gpu::GlTextureMinFilter, Gpu::GlLinear);
		gl.TexParameteri(Gpu::GlTexture2D, Gpu::GlTextureMagFilter, Gpu::GlLinear);
		gl.TexParameteri(Gpu::GlTexture2D, Gpu::GlTextureWrapS, Gpu::GlClampToEdge);
		gl.TexParameteri(Gpu::GlTexture2D, Gpu::GlTextureWrapT, Gpu::GlClampToEdge);
		gl.TexImage2D(Gpu::GlTexture2D, 0, static_cast<Gpu::GLint>(Gpu::GlRgba8), w, h, 0, Gpu::GlRgba, Gpu::GlUnsignedByte, rgba.data());

		const auto texId = static_cast<ImTextureID>(static_cast<std::uintptr_t>(tex));
		ImPlot::PlotImage(
			detail::NullTermView(id).CStr(),
			texId,
			ImPlotPoint(opts.domainX.min, opts.domainY.min),
			ImPlotPoint(opts.domainX.max, opts.domainY.max),
			ImVec2(0.0f, 1.0f),
			ImVec2(1.0f, 0.0f));
	}

	void RenderLine1DGpu(
		const std::string_view id,
		const std::uint32_t glBufferX,
		const std::uint32_t glBufferY,
		const bool isFp64,
		const std::size_t count,
		const GpuLine1DOptions& opts)
	{
		if (!Gpu::IsGlLoaded() || glBufferX == 0 || glBufferY == 0 || count < 2)
		{
			return;
		}
		auto& shared = Shared();
		shared.EnsureInit();
		if (!shared.ready)
		{
			return;
		}

		auto& fbo = FboCache()[std::string(id)];
		fbo.EnsureSize(opts.textureWidth, opts.textureHeight, 4);

		const auto& gl = Gpu::Gl();
		const Theme& theme = ActiveTheme();
		fbo.BindForDrawing();
		gl.Disable(Gpu::GlDepthTest);
		gl.Enable(Gpu::GlMultisample);
		gl.ClearColor(theme.plotBg.r, theme.plotBg.g, theme.plotBg.b, 0.0f);
		gl.Clear(Gpu::GlColorBufferBit);

		const bool useFp64 = isFp64 && shared.hasFp64;
		const Gpu::GlShaderProgram& prog = useFp64 ? shared.line1DF64 : shared.line1DF32;
		prog.Use();
		prog.SetVec2("uMin", { static_cast<float>(opts.domainX.min), static_cast<float>(opts.domainY.min) });
		prog.SetVec2("uMax", { static_cast<float>(opts.domainX.max), static_cast<float>(opts.domainY.max) });
		prog.SetColor("uColor", opts.color);

		gl.BindBufferBase(Gpu::GlShaderStorageBuffer, 0, glBufferX);
		gl.BindBufferBase(Gpu::GlShaderStorageBuffer, 1, glBufferY);
		shared.emptyVao.Bind();
		gl.LineWidth(opts.lineWidth);
		gl.DrawArrays(Gpu::GlLineStrip, 0, static_cast<Gpu::GLsizei>(count));
		fbo.ResolveAndUnbind();

		const auto texId = static_cast<ImTextureID>(static_cast<std::uintptr_t>(fbo.ResolvedColorTexture()));
		ImPlot::PlotImage(
			detail::NullTermView(id).CStr(),
			texId,
			ImPlotPoint(opts.domainX.min, opts.domainY.min),
			ImPlotPoint(opts.domainX.max, opts.domainY.max),
			ImVec2(0.0f, 1.0f),
			ImVec2(1.0f, 0.0f));
	}

	void RenderPColorCurvilinearGpu(
		const std::string_view id,
		const double* xCoords,
		const double* yCoords,
		const double* cVals,
		const std::size_t rows,
		const std::size_t cols,
		const PColorOptions& opts)
	{
		if (!Gpu::IsGlLoaded() || xCoords == nullptr || yCoords == nullptr || cVals == nullptr || rows < 2 || cols < 2)
		{
			return;
		}
		auto& shared = Shared();
		shared.EnsureInit();
		if (!shared.ready)
		{
			return;
		}

		double minX = std::numeric_limits<double>::max();
		double maxX = std::numeric_limits<double>::lowest();
		double minY = std::numeric_limits<double>::max();
		double maxY = std::numeric_limits<double>::lowest();
		double minC = opts.scaleMin;
		double maxC = opts.scaleMax;
		const bool autoC = (minC >= maxC);
		if (autoC)
		{
			minC = std::numeric_limits<double>::max();
			maxC = std::numeric_limits<double>::lowest();
		}

		const std::size_t total = rows * cols;
		for (std::size_t i = 0; i < total; ++i)
		{
			minX = std::min(minX, xCoords[i]);
			maxX = std::max(maxX, xCoords[i]);
			minY = std::min(minY, yCoords[i]);
			maxY = std::max(maxY, yCoords[i]);
			if (autoC)
			{
				minC = std::min(minC, cVals[i]);
				maxC = std::max(maxC, cVals[i]);
			}
		}
		const double spanC = (maxC - minC) > 1e-12 ? (maxC - minC) : 1.0;

		struct PColorVertex
		{
			float x;
			float y;
			float normC;
		};

		const std::size_t nCells = (rows - 1) * (cols - 1);
		static std::vector<PColorVertex> verts;
		verts.clear();
		verts.reserve(nCells * 6U);

		const bool isInterp = (opts.shading == ShadingMode::Interp);
		for (std::size_t r = 0; r + 1 < rows; ++r)
		{
			for (std::size_t c = 0; c + 1 < cols; ++c)
			{
				const std::size_t i00 = (r * cols) + c;
				const std::size_t i01 = i00 + 1U;
				const std::size_t i10 = ((r + 1) * cols) + c;
				const std::size_t i11 = i10 + 1U;

				const float c00 = static_cast<float>((cVals[i00] - minC) / spanC);
				const float c01 = isInterp ? static_cast<float>((cVals[i01] - minC) / spanC) : c00;
				const float c10 = isInterp ? static_cast<float>((cVals[i10] - minC) / spanC) : c00;
				const float c11 = isInterp ? static_cast<float>((cVals[i11] - minC) / spanC) : c00;

				const PColorVertex v00 { static_cast<float>(xCoords[i00]), static_cast<float>(yCoords[i00]), c00 };
				const PColorVertex v01 { static_cast<float>(xCoords[i01]), static_cast<float>(yCoords[i01]), c01 };
				const PColorVertex v10 { static_cast<float>(xCoords[i10]), static_cast<float>(yCoords[i10]), c10 };
				const PColorVertex v11 { static_cast<float>(xCoords[i11]), static_cast<float>(yCoords[i11]), c11 };

				verts.push_back(v00);
				verts.push_back(v01);
				verts.push_back(v11);
				verts.push_back(v00);
				verts.push_back(v11);
				verts.push_back(v10);
			}
		}

		auto& fbo = FboCache()[std::string(id)];
		fbo.EnsureSize(opts.textureWidth, opts.textureHeight, 4);
		shared.cmapTex.Update(opts.colormap);

		const auto& gl = Gpu::Gl();
		const Theme& theme = ActiveTheme();
		fbo.BindForDrawing();
		gl.Disable(Gpu::GlDepthTest);
		gl.Enable(Gpu::GlBlend);
		gl.BlendFunc(Gpu::GlSrcAlpha, Gpu::GlOneMinusSrcAlpha);
		gl.Enable(Gpu::GlMultisample);
		gl.ClearColor(theme.plotBg.r, theme.plotBg.g, theme.plotBg.b, 1.0f);
		gl.Clear(Gpu::GlColorBufferBit);

		shared.pcolorMesh.Use();
		shared.pcolorMesh.SetVec2("uMin", { static_cast<float>(minX), static_cast<float>(minY) });
		shared.pcolorMesh.SetVec2("uMax", { static_cast<float>(maxX), static_cast<float>(maxY) });
		shared.pcolorMesh.SetInt("uColormap", 0);
		shared.pcolorMesh.SetInt("uUseOverride", 0);
		shared.pcolorMesh.SetInt("uOverlayContours", (opts.overlayContours && isInterp) ? 1 : 0);
		shared.pcolorMesh.SetFloat("uContourLevels", static_cast<float>(std::max(1, opts.contourLevels)));
		shared.cmapTex.Bind(0);

		shared.meshVao.Bind();
		shared.meshVbo.Bind();
		shared.meshVbo.UploadOrGrow(verts.size() * sizeof(PColorVertex), verts.data(), Gpu::GlStreamDraw);
		gl.EnableVertexAttribArray(0);
		gl.VertexAttribPointer(0, 2, Gpu::GlFloat, Gpu::GlFalse, sizeof(PColorVertex), nullptr);
		gl.EnableVertexAttribArray(1);
		// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
		gl.VertexAttribPointer(1, 1, Gpu::GlFloat, Gpu::GlFalse, sizeof(PColorVertex), reinterpret_cast<const void*>(2 * sizeof(float)));

		gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlFill);
		gl.DrawArrays(Gpu::GlTriangles, 0, static_cast<Gpu::GLsizei>(verts.size()));

		if (opts.shading == ShadingMode::Faceted)
		{
			// Draw crisp quad boundaries (only cell edges, not triangle diagonals)
			static std::vector<PColorVertex> edgeVerts;
			edgeVerts.clear();
			edgeVerts.reserve(nCells * 8U);
			for (std::size_t r = 0; r + 1 < rows; ++r)
			{
				for (std::size_t c = 0; c + 1 < cols; ++c)
				{
					const std::size_t i00 = (r * cols) + c;
					const std::size_t i01 = i00 + 1U;
					const std::size_t i10 = ((r + 1) * cols) + c;
					const std::size_t i11 = i10 + 1U;
					const PColorVertex v00 { static_cast<float>(xCoords[i00]), static_cast<float>(yCoords[i00]), 0.0f };
					const PColorVertex v01 { static_cast<float>(xCoords[i01]), static_cast<float>(yCoords[i01]), 0.0f };
					const PColorVertex v10 { static_cast<float>(xCoords[i10]), static_cast<float>(yCoords[i10]), 0.0f };
					const PColorVertex v11 { static_cast<float>(xCoords[i11]), static_cast<float>(yCoords[i11]), 0.0f };
					edgeVerts.push_back(v00); edgeVerts.push_back(v01);
					edgeVerts.push_back(v01); edgeVerts.push_back(v11);
					edgeVerts.push_back(v11); edgeVerts.push_back(v10);
					edgeVerts.push_back(v10); edgeVerts.push_back(v00);
				}
			}
			shared.pcolorMesh.SetInt("uUseOverride", 1);
			shared.pcolorMesh.SetColor("uOverrideColor", opts.edgeColor);
			shared.meshVbo.UploadOrGrow(edgeVerts.size() * sizeof(PColorVertex), edgeVerts.data(), Gpu::GlStreamDraw);
			gl.LineWidth(1.0f);
			gl.DrawArrays(Gpu::GlLines, 0, static_cast<Gpu::GLsizei>(edgeVerts.size()));
		}

		fbo.ResolveAndUnbind();

		const auto texId = static_cast<ImTextureID>(static_cast<std::uintptr_t>(fbo.ResolvedColorTexture()));
		ImPlot::PlotImage(
			detail::NullTermView(id).CStr(),
			texId,
			ImPlotPoint(minX, minY),
			ImPlotPoint(maxX, maxY),
			ImVec2(0.0f, 1.0f),
			ImVec2(1.0f, 0.0f));
	}

	void RenderPColorCurvilinearCpu(
		const double* xCoords,
		const double* yCoords,
		const double* cVals,
		const std::size_t rows,
		const std::size_t cols,
		const PColorOptions& opts)
	{
		if (xCoords == nullptr || yCoords == nullptr || cVals == nullptr || rows < 2 || cols < 2)
		{
			return;
		}
		ImDrawList* dl = ImPlot::GetPlotDrawList();
		if (dl == nullptr)
		{
			return;
		}

		double minX = std::numeric_limits<double>::max();
		double maxX = std::numeric_limits<double>::lowest();
		double minY = std::numeric_limits<double>::max();
		double maxY = std::numeric_limits<double>::lowest();
		double minC = opts.scaleMin;
		double maxC = opts.scaleMax;
		const bool autoC = (minC >= maxC);
		if (autoC)
		{
			minC = std::numeric_limits<double>::max();
			maxC = std::numeric_limits<double>::lowest();
		}
		const std::size_t total = rows * cols;
		for (std::size_t i = 0; i < total; ++i)
		{
			minX = std::min(minX, xCoords[i]);
			maxX = std::max(maxX, xCoords[i]);
			minY = std::min(minY, yCoords[i]);
			maxY = std::max(maxY, yCoords[i]);
			if (autoC)
			{
				minC = std::min(minC, cVals[i]);
				maxC = std::max(maxC, cVals[i]);
			}
		}

		ImPlotSpec spec {};
		spec.Flags = ImPlotItemFlags_NoLegend;
		if (ImPlot::BeginItem("##ImVisPColor", spec))
		{
			if (ImPlot::FitThisFrame())
			{
				ImPlot::FitPoint(ImPlotPoint(minX, minY));
				ImPlot::FitPoint(ImPlotPoint(maxX, maxY));
			}
			ImPlot::EndItem();
		}

		const double spanC = (maxC - minC) > 1e-12 ? (maxC - minC) : 1.0;
		const ImU32 edgeCol = opts.edgeColor.ToU32();

		ImPlot::PushPlotClipRect();
		for (std::size_t r = 0; r + 1 < rows; ++r)
		{
			for (std::size_t c = 0; c + 1 < cols; ++c)
			{
				const std::size_t i00 = (r * cols) + c;
				const std::size_t i01 = i00 + 1U;
				const std::size_t i10 = ((r + 1) * cols) + c;
				const std::size_t i11 = i10 + 1U;

				const ImVec2 p0 = ImPlot::PlotToPixels(xCoords[i00], yCoords[i00]);
				const ImVec2 p1 = ImPlot::PlotToPixels(xCoords[i01], yCoords[i01]);
				const ImVec2 p2 = ImPlot::PlotToPixels(xCoords[i11], yCoords[i11]);
				const ImVec2 p3 = ImPlot::PlotToPixels(xCoords[i10], yCoords[i10]);

				const float t = static_cast<float>(std::clamp((cVals[i00] - minC) / spanC, 0.0, 1.0));
				const ImU32 fillCol = SampleColormap(opts.colormap, t).ToU32();
				dl->AddQuadFilled(p0, p1, p2, p3, fillCol);
				if (opts.shading == ShadingMode::Faceted)
				{
					dl->AddQuad(p0, p1, p2, p3, edgeCol, 1.0f);
				}
			}
		}
		ImPlot::PopPlotClipRect();
	}
}	 // namespace ImVis::Detail2D
