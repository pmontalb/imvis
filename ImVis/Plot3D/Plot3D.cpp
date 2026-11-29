#include "ImVis/Plot3D/Plot3D.h"
#include "ImVis/Core/Theme.h"
#include "ImVis/Core/ThirdParty.h"
#include "ImVis/Gpu/GlLoader.h"
#include "ImVis/Gpu/GlObjects.h"
#include "ImVis/Gui/Scopes.h"
#include "ImVis/Plot2D/Plot2D.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <unordered_map>

namespace ImVis
{
	namespace
	{
		// OpenGL 4.30 Core SSBO vertex-pulling surface shader (float32)
		inline constexpr std::string_view kSurfVertF32 = R"glsl(
#version 430 core
layout(std430, binding = 0) readonly buffer HeightField {
	float zVals[];
};

uniform mat4 uViewProj;
uniform uint uRows;
uniform uint uCols;
uniform uint uRowStride;
uniform uint uColStride;
uniform float uZMin;
uniform float uZMax;
uniform int uFlattenFloor;

out vec3 vNormal;
out float vNormZ;

float fetchZ(uint r, uint c) {
	return zVals[r * uRowStride + c * uColStride];
}

void main() {
	uint r = uint(gl_VertexID) / uCols;
	uint c = uint(gl_VertexID) % uCols;

	float u = (uCols > 1u) ? float(c) / float(uCols - 1u) : 0.0;
	float v = (uRows > 1u) ? float(r) / float(uRows - 1u) : 0.0;
	float zRaw = fetchZ(r, c);
	float zSpan = max(uZMax - uZMin, 1e-6);
	float zNorm = (zRaw - uZMin) / zSpan;

	// Map domain to normalized [-1, 1]^3 plot box (or flatten onto floor for surfc)
	float zPos = (uFlattenFloor != 0) ? -0.998 : (zNorm * 2.0 - 1.0);
	vec3 pos = vec3(u * 2.0 - 1.0, v * 2.0 - 1.0, zPos);

	// Central-difference normal directly from SSBO
	uint rPrev = (r > 0u) ? (r - 1u) : r;
	uint rNext = (r + 1u < uRows) ? (r + 1u) : r;
	uint cPrev = (c > 0u) ? (c - 1u) : c;
	uint cNext = (c + 1u < uCols) ? (c + 1u) : c;

	float dzdu = ((fetchZ(r, cNext) - fetchZ(r, cPrev)) / zSpan) * float(uCols - 1u) * 0.5;
	float dzdv = ((fetchZ(rNext, c) - fetchZ(rPrev, c)) / zSpan) * float(uRows - 1u) * 0.5;
	vNormal = normalize(vec3(-dzdu, -dzdv, 1.0));
	vNormZ = clamp(zNorm, 0.0, 1.0);

	gl_Position = uViewProj * vec4(pos, 1.0);
}
)glsl";

		// OpenGL 4.30 + ARB_gpu_shader_fp64 SSBO vertex-pulling surface shader (native double zero-copy!)
		inline constexpr std::string_view kSurfVertF64 = R"glsl(
#version 430 core
#extension GL_ARB_gpu_shader_fp64 : require
layout(std430, binding = 0) readonly buffer HeightField {
	double zVals[];
};

uniform mat4 uViewProj;
uniform uint uRows;
uniform uint uCols;
uniform uint uRowStride;
uniform uint uColStride;
uniform float uZMin;
uniform float uZMax;
uniform int uFlattenFloor;

out vec3 vNormal;
out float vNormZ;

float fetchZ(uint r, uint c) {
	return float(zVals[r * uRowStride + c * uColStride]);
}

void main() {
	uint r = uint(gl_VertexID) / uCols;
	uint c = uint(gl_VertexID) % uCols;

	float u = (uCols > 1u) ? float(c) / float(uCols - 1u) : 0.0;
	float v = (uRows > 1u) ? float(r) / float(uRows - 1u) : 0.0;
	float zRaw = fetchZ(r, c);
	float zSpan = max(uZMax - uZMin, 1e-6);
	float zNorm = (zRaw - uZMin) / zSpan;

	float zPos = (uFlattenFloor != 0) ? -0.998 : (zNorm * 2.0 - 1.0);
	vec3 pos = vec3(u * 2.0 - 1.0, v * 2.0 - 1.0, zPos);

	uint rPrev = (r > 0u) ? (r - 1u) : r;
	uint rNext = (r + 1u < uRows) ? (r + 1u) : r;
	uint cPrev = (c > 0u) ? (c - 1u) : c;
	uint cNext = (c + 1u < uCols) ? (c + 1u) : c;

	float dzdu = ((fetchZ(r, cNext) - fetchZ(r, cPrev)) / zSpan) * float(uCols - 1u) * 0.5;
	float dzdv = ((fetchZ(rNext, c) - fetchZ(rPrev, c)) / zSpan) * float(uRows - 1u) * 0.5;
	vNormal = normalize(vec3(-dzdu, -dzdv, 1.0));
	vNormZ = clamp(zNorm, 0.0, 1.0);

	gl_Position = uViewProj * vec4(pos, 1.0);
}
)glsl";

		inline constexpr std::string_view kSurfFrag = R"glsl(
#version 430 core
in vec3 vNormal;
in float vNormZ;

uniform sampler1D uColormap;
uniform vec4 uOverrideColor;
uniform int uUseOverride;
uniform int uFloorContourMode;
uniform float uContourLevels;
uniform float uAlpha;

out vec4 fragColor;

void main() {
	if (uUseOverride != 0) {
		fragColor = uOverrideColor;
		return;
	}
	vec3 base = texture(uColormap, vNormZ).rgb;
	if (uFloorContourMode != 0) {
		float scaled = vNormZ * uContourLevels;
		float fw = fwidth(scaled);
		if (fw > 1e-4) {
			float dist = abs(fract(scaled - 0.5) - 0.5) / fw;
			float line = 1.0 - smoothstep(0.6, 1.5, dist);
			if (line < 0.05) { discard; }
			fragColor = vec4(base, line * 0.95);
			return;
		}
		discard;
	}
	vec3 n = normalize(gl_FrontFacing ? vNormal : -vNormal);
	vec3 lightDir = normalize(vec3(0.45, -0.55, 0.75));
	float diff = max(dot(n, lightDir), 0.0);
	float amb = 0.35;
	vec3 lit = base * (amb + 0.65 * diff);
	fragColor = vec4(lit, uAlpha);
}
)glsl";

		inline constexpr std::string_view kSimpleVert = R"glsl(
#version 430 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aCol;

uniform mat4 uViewProj;
uniform float uPointSize;

out vec4 vCol;

void main() {
	vCol = aCol;
	gl_PointSize = uPointSize;
	gl_Position = uViewProj * vec4(aPos, 1.0);
}
)glsl";

		inline constexpr std::string_view kSimpleFrag = R"glsl(
#version 430 core
in vec4 vCol;
out vec4 fragColor;
void main() {
	fragColor = vCol;
}
)glsl";

		inline constexpr std::string_view kVolBoxVert = R"glsl(
#version 430 core
layout(location = 0) in vec3 aPos;
uniform mat4 uViewProj;
out vec3 vBoxPos;
void main() {
	vBoxPos = aPos;
	gl_Position = uViewProj * vec4(aPos, 1.0);
}
)glsl";

		inline constexpr std::string_view kVolRayFragF32 = R"glsl(
#version 430 core
layout(std430, binding = 0) readonly buffer VolumeField {
	float vVals[];
};

in vec3 vBoxPos;
uniform sampler1D uColormap;
uniform vec3 uCameraPos;
uniform vec3 uViewDir;
uniform int uOrtho;
uniform uint uRows;
uniform uint uCols;
uniform uint uSlices;
uniform uint uStrideRow;
uniform uint uStrideCol;
uniform uint uStrideSlice;
uniform float uValMin;
uniform float uValMax;
uniform int uTransferMode;
uniform float uOpacityScale;
uniform float uMinThresh;
uniform float uIsoCenter;
uniform float uIsoWidth;
uniform int uNumSteps;

out vec4 fragColor;

float fetchV(uint r, uint c, uint s) {
	return vVals[r * uStrideRow + c * uStrideCol + s * uStrideSlice];
}

float sampleTrilinear(vec3 uvw) {
	vec3 f = clamp(uvw, vec3(0.0), vec3(1.0)) * vec3(float(uCols - 1u), float(uRows - 1u), float(uSlices - 1u));
	uvec3 i0 = uvec3(floor(f));
	uvec3 i1 = min(i0 + uvec3(1u), uvec3(uCols - 1u, uRows - 1u, uSlices - 1u));
	vec3 w = f - vec3(i0);

	float c000 = fetchV(i0.y, i0.x, i0.z);
	float c100 = fetchV(i0.y, i1.x, i0.z);
	float c010 = fetchV(i1.y, i0.x, i0.z);
	float c110 = fetchV(i1.y, i1.x, i0.z);
	float c001 = fetchV(i0.y, i0.x, i1.z);
	float c101 = fetchV(i0.y, i1.x, i1.z);
	float c011 = fetchV(i1.y, i0.x, i1.z);
	float c111 = fetchV(i1.y, i1.x, i1.z);

	float c00 = mix(c000, c100, w.x);
	float c10 = mix(c010, c110, w.x);
	float c01 = mix(c001, c101, w.x);
	float c11 = mix(c011, c111, w.x);
	return mix(mix(c00, c10, w.y), mix(c01, c11, w.y), w.z);
}

void main() {
	vec3 rd = (uOrtho != 0) ? normalize(uViewDir) : normalize(vBoxPos - uCameraPos);
	vec3 ro = (uOrtho != 0) ? (vBoxPos - rd * 10.0) : uCameraPos;

	vec3 safeRd = vec3(
		abs(rd.x) < 1e-6 ? 1e-6 : rd.x,
		abs(rd.y) < 1e-6 ? 1e-6 : rd.y,
		abs(rd.z) < 1e-6 ? 1e-6 : rd.z);
	vec3 invRd = 1.0 / safeRd;
	vec3 t0 = (-1.0 - ro) * invRd;
	vec3 t1 = ( 1.0 - ro) * invRd;
	vec3 tMinV = min(t0, t1);
	vec3 tMaxV = max(t0, t1);
	float tNear = max(max(tMinV.x, max(tMinV.y, tMinV.z)), 0.0);
	float tFar = min(tMaxV.x, min(tMaxV.y, tMaxV.z));
	if (tFar <= tNear) {
		discard;
	}

	int steps = max(uNumSteps, 16);
	float dt = (tFar - tNear) / float(steps);
	float jitter = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
	float t = tNear + jitter * dt;
	float vSpan = max(uValMax - uValMin, 1e-6);

	if (uTransferMode == 3) {
		float maxNorm = 0.0;
		for (int i = 0; i < steps; ++i) {
			vec3 p = ro + rd * t;
			float v = sampleTrilinear((p + 1.0) * 0.5);
			float vn = clamp((v - uValMin) / vSpan, 0.0, 1.0);
			maxNorm = max(maxNorm, vn);
			t += dt;
		}
		float alpha = smoothstep(uMinThresh, min(uMinThresh + 0.15, 1.0), maxNorm) * clamp(uOpacityScale * 0.55, 0.0, 1.0);
		if (alpha < 0.004) {
			discard;
		}
		fragColor = vec4(texture(uColormap, maxNorm).rgb, alpha);
		return;
	}

	vec3 accRgb = vec3(0.0);
	float accAlpha = 0.0;
	for (int i = 0; i < steps; ++i) {
		vec3 p = ro + rd * t;
		float v = sampleTrilinear((p + 1.0) * 0.5);
		float vn = clamp((v - uValMin) / vSpan, 0.0, 1.0);

		float density = 0.0;
		if (uTransferMode == 0) {
			density = (vn > uMinThresh) ? ((vn - uMinThresh) / max(1.0 - uMinThresh, 1e-4)) : 0.0;
		} else if (uTransferMode == 1) {
			float b = (vn > uMinThresh) ? ((vn - uMinThresh) / max(1.0 - uMinThresh, 1e-4)) : 0.0;
			density = b * b;
		} else {
			float d = (vn - uIsoCenter) / max(uIsoWidth, 1e-3);
			density = exp(-0.5 * d * d);
		}

		if (density > 1e-4) {
			float stepAlpha = 1.0 - exp(-density * uOpacityScale * dt * 2.5);
			vec3 col = texture(uColormap, vn).rgb;
			accRgb += (1.0 - accAlpha) * col * stepAlpha;
			accAlpha += (1.0 - accAlpha) * stepAlpha;
			if (accAlpha > 0.985) {
				break;
			}
		}
		t += dt;
	}

	if (accAlpha < 0.004) {
		discard;
	}
	fragColor = vec4(accRgb / accAlpha, accAlpha);
}
)glsl";

		inline constexpr std::string_view kVolRayFragF64 = R"glsl(
#version 430 core
#extension GL_ARB_gpu_shader_fp64 : require
layout(std430, binding = 0) readonly buffer VolumeField {
	double vVals[];
};

in vec3 vBoxPos;
uniform sampler1D uColormap;
uniform vec3 uCameraPos;
uniform vec3 uViewDir;
uniform int uOrtho;
uniform uint uRows;
uniform uint uCols;
uniform uint uSlices;
uniform uint uStrideRow;
uniform uint uStrideCol;
uniform uint uStrideSlice;
uniform float uValMin;
uniform float uValMax;
uniform int uTransferMode;
uniform float uOpacityScale;
uniform float uMinThresh;
uniform float uIsoCenter;
uniform float uIsoWidth;
uniform int uNumSteps;

out vec4 fragColor;

float fetchV(uint r, uint c, uint s) {
	return float(vVals[r * uStrideRow + c * uStrideCol + s * uStrideSlice]);
}

float sampleTrilinear(vec3 uvw) {
	vec3 f = clamp(uvw, vec3(0.0), vec3(1.0)) * vec3(float(uCols - 1u), float(uRows - 1u), float(uSlices - 1u));
	uvec3 i0 = uvec3(floor(f));
	uvec3 i1 = min(i0 + uvec3(1u), uvec3(uCols - 1u, uRows - 1u, uSlices - 1u));
	vec3 w = f - vec3(i0);

	float c000 = fetchV(i0.y, i0.x, i0.z);
	float c100 = fetchV(i0.y, i1.x, i0.z);
	float c010 = fetchV(i1.y, i0.x, i0.z);
	float c110 = fetchV(i1.y, i1.x, i0.z);
	float c001 = fetchV(i0.y, i0.x, i1.z);
	float c101 = fetchV(i0.y, i1.x, i1.z);
	float c011 = fetchV(i1.y, i0.x, i1.z);
	float c111 = fetchV(i1.y, i1.x, i1.z);

	float c00 = mix(c000, c100, w.x);
	float c10 = mix(c010, c110, w.x);
	float c01 = mix(c001, c101, w.x);
	float c11 = mix(c011, c111, w.x);
	return mix(mix(c00, c10, w.y), mix(c01, c11, w.y), w.z);
}

void main() {
	vec3 rd = (uOrtho != 0) ? normalize(uViewDir) : normalize(vBoxPos - uCameraPos);
	vec3 ro = (uOrtho != 0) ? (vBoxPos - rd * 10.0) : uCameraPos;

	vec3 safeRd = vec3(
		abs(rd.x) < 1e-6 ? 1e-6 : rd.x,
		abs(rd.y) < 1e-6 ? 1e-6 : rd.y,
		abs(rd.z) < 1e-6 ? 1e-6 : rd.z);
	vec3 invRd = 1.0 / safeRd;
	vec3 t0 = (-1.0 - ro) * invRd;
	vec3 t1 = ( 1.0 - ro) * invRd;
	vec3 tMinV = min(t0, t1);
	vec3 tMaxV = max(t0, t1);
	float tNear = max(max(tMinV.x, max(tMinV.y, tMinV.z)), 0.0);
	float tFar = min(tMaxV.x, min(tMaxV.y, tMaxV.z));
	if (tFar <= tNear) {
		discard;
	}

	int steps = max(uNumSteps, 16);
	float dt = (tFar - tNear) / float(steps);
	float jitter = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
	float t = tNear + jitter * dt;
	float vSpan = max(uValMax - uValMin, 1e-6);

	if (uTransferMode == 3) {
		float maxNorm = 0.0;
		for (int i = 0; i < steps; ++i) {
			vec3 p = ro + rd * t;
			float v = sampleTrilinear((p + 1.0) * 0.5);
			float vn = clamp((v - uValMin) / vSpan, 0.0, 1.0);
			maxNorm = max(maxNorm, vn);
			t += dt;
		}
		float alpha = smoothstep(uMinThresh, min(uMinThresh + 0.15, 1.0), maxNorm) * clamp(uOpacityScale * 0.55, 0.0, 1.0);
		if (alpha < 0.004) {
			discard;
		}
		fragColor = vec4(texture(uColormap, maxNorm).rgb, alpha);
		return;
	}

	vec3 accRgb = vec3(0.0);
	float accAlpha = 0.0;
	for (int i = 0; i < steps; ++i) {
		vec3 p = ro + rd * t;
		float v = sampleTrilinear((p + 1.0) * 0.5);
		float vn = clamp((v - uValMin) / vSpan, 0.0, 1.0);

		float density = 0.0;
		if (uTransferMode == 0) {
			density = (vn > uMinThresh) ? ((vn - uMinThresh) / max(1.0 - uMinThresh, 1e-4)) : 0.0;
		} else if (uTransferMode == 1) {
			float b = (vn > uMinThresh) ? ((vn - uMinThresh) / max(1.0 - uMinThresh, 1e-4)) : 0.0;
			density = b * b;
		} else {
			float d = (vn - uIsoCenter) / max(uIsoWidth, 1e-3);
			density = exp(-0.5 * d * d);
		}

		if (density > 1e-4) {
			float stepAlpha = 1.0 - exp(-density * uOpacityScale * dt * 2.5);
			vec3 col = texture(uColormap, vn).rgb;
			accRgb += (1.0 - accAlpha) * col * stepAlpha;
			accAlpha += (1.0 - accAlpha) * stepAlpha;
			if (accAlpha > 0.985) {
				break;
			}
		}
		t += dt;
	}

	if (accAlpha < 0.004) {
		discard;
	}
	fragColor = vec4(accRgb / accAlpha, accAlpha);
}
)glsl";

		inline constexpr std::string_view kSlice3DFragF32 = R"glsl(
#version 430 core
layout(std430, binding = 0) readonly buffer VolumeField {
	float vVals[];
};

in vec3 vBoxPos;
uniform sampler1D uColormap;
uniform uint uRows;
uniform uint uCols;
uniform uint uSlices;
uniform uint uStrideRow;
uniform uint uStrideCol;
uniform uint uStrideSlice;
uniform float uValMin;
uniform float uValMax;
uniform float uAlpha;

out vec4 fragColor;

float fetchV(uint r, uint c, uint s) {
	return vVals[r * uStrideRow + c * uStrideCol + s * uStrideSlice];
}

void main() {
	vec3 uvw = clamp((vBoxPos + 1.0) * 0.5, vec3(0.0), vec3(1.0));
	vec3 f = uvw * vec3(float(uCols - 1u), float(uRows - 1u), float(uSlices - 1u));
	uvec3 i0 = uvec3(floor(f));
	uvec3 i1 = min(i0 + uvec3(1u), uvec3(uCols - 1u, uRows - 1u, uSlices - 1u));
	vec3 w = f - vec3(i0);

	float c00 = mix(fetchV(i0.y, i0.x, i0.z), fetchV(i0.y, i1.x, i0.z), w.x);
	float c10 = mix(fetchV(i1.y, i0.x, i0.z), fetchV(i1.y, i1.x, i0.z), w.x);
	float c01 = mix(fetchV(i0.y, i0.x, i1.z), fetchV(i0.y, i1.x, i1.z), w.x);
	float c11 = mix(fetchV(i1.y, i0.x, i1.z), fetchV(i1.y, i1.x, i1.z), w.x);
	float val = mix(mix(c00, c10, w.y), mix(c01, c11, w.y), w.z);
	float vn = clamp((val - uValMin) / max(uValMax - uValMin, 1e-6), 0.0, 1.0);
	fragColor = vec4(texture(uColormap, vn).rgb, uAlpha);
}
)glsl";

		inline constexpr std::string_view kSlice3DFragF64 = R"glsl(
#version 430 core
#extension GL_ARB_gpu_shader_fp64 : require
layout(std430, binding = 0) readonly buffer VolumeField {
	double vVals[];
};

in vec3 vBoxPos;
uniform sampler1D uColormap;
uniform uint uRows;
uniform uint uCols;
uniform uint uSlices;
uniform uint uStrideRow;
uniform uint uStrideCol;
uniform uint uStrideSlice;
uniform float uValMin;
uniform float uValMax;
uniform float uAlpha;

out vec4 fragColor;

float fetchV(uint r, uint c, uint s) {
	return float(vVals[r * uStrideRow + c * uStrideCol + s * uStrideSlice]);
}

void main() {
	vec3 uvw = clamp((vBoxPos + 1.0) * 0.5, vec3(0.0), vec3(1.0));
	vec3 f = uvw * vec3(float(uCols - 1u), float(uRows - 1u), float(uSlices - 1u));
	uvec3 i0 = uvec3(floor(f));
	uvec3 i1 = min(i0 + uvec3(1u), uvec3(uCols - 1u, uRows - 1u, uSlices - 1u));
	vec3 w = f - vec3(i0);

	float c00 = mix(fetchV(i0.y, i0.x, i0.z), fetchV(i0.y, i1.x, i0.z), w.x);
	float c10 = mix(fetchV(i1.y, i0.x, i0.z), fetchV(i1.y, i1.x, i0.z), w.x);
	float c01 = mix(fetchV(i0.y, i0.x, i1.z), fetchV(i0.y, i1.x, i1.z), w.x);
	float c11 = mix(fetchV(i1.y, i0.x, i1.z), fetchV(i1.y, i1.x, i1.z), w.x);
	float val = mix(mix(c00, c10, w.y), mix(c01, c11, w.y), w.z);
	float vn = clamp((val - uValMin) / max(uValMax - uValMin, 1e-6), 0.0, 1.0);
	fragColor = vec4(texture(uColormap, vn).rgb, uAlpha);
}
)glsl";

		struct ColoredVertex
		{
			float x;
			float y;
			float z;
			float r;
			float g;
			float b;
			float a;
		};

		struct Plot3DRenderState
		{
			Gpu::GlFramebufferMsaa fbo {};
			Gpu::GlShaderProgram surfProgF32 {};
			Gpu::GlShaderProgram surfProgF64 {};
			Gpu::GlShaderProgram lineProg {};
			Gpu::GlShaderProgram volRayProgF32 {};
			Gpu::GlShaderProgram volRayProgF64 {};
			Gpu::GlShaderProgram slice3DProgF32 {};
			Gpu::GlShaderProgram slice3DProgF64 {};
			Gpu::GlColormapTexture cmapTex {};
			Gpu::GlVertexArray emptyVao {};
			Gpu::GlVertexArray lineVao {};
			Gpu::GlVertexArray volCubeVao {};
			Gpu::GlBuffer lineVbo {};
			Gpu::GlBuffer volCubeVbo {};
			Gpu::GlBuffer hostSurfSsbo {};
			Gpu::GlBuffer hostVolSsbo {};
			Gpu::GlBuffer gridEbo {};
			std::size_t cachedRows = 0;
			std::size_t cachedCols = 0;
			std::size_t indexCount = 0;
			bool shadersBuilt = false;
			bool hasFp64Shader = false;
			bool hasVolRayShader = false;
			bool hasVolRayFp64Shader = false;
			bool hasSlice3DShader = false;
			bool hasSlice3DFp64Shader = false;

			void EnsureInitialized() noexcept
			{
				if (shadersBuilt || !Gpu::IsGlLoaded())
				{
					return;
				}
				shadersBuilt = surfProgF32.Build(kSurfVertF32, kSurfFrag) && lineProg.Build(kSimpleVert, kSimpleFrag);
				hasFp64Shader = surfProgF64.Build(kSurfVertF64, kSurfFrag);
				hasVolRayShader = volRayProgF32.Build(kVolBoxVert, kVolRayFragF32);
				hasVolRayFp64Shader = volRayProgF64.Build(kVolBoxVert, kVolRayFragF64);
				hasSlice3DShader = slice3DProgF32.Build(kVolBoxVert, kSlice3DFragF32);
				hasSlice3DFp64Shader = slice3DProgF64.Build(kVolBoxVert, kSlice3DFragF64);
				emptyVao.EnsureCreated();
				lineVao.EnsureCreated();
				volCubeVao.EnsureCreated();
				lineVbo.EnsureCreated(Gpu::GlArrayBuffer);
				volCubeVbo.EnsureCreated(Gpu::GlArrayBuffer);
				hostSurfSsbo.EnsureCreated(Gpu::GlShaderStorageBuffer);
				hostVolSsbo.EnsureCreated(Gpu::GlShaderStorageBuffer);
				gridEbo.EnsureCreated(Gpu::GlElementArrayBuffer);

				// Static [-1, 1]^3 bounding cube (outward CCW triangles) for volume ray-marching
				static constexpr std::array<Vec3, 36> kUnitCube = {
					// +X
					Vec3 { 1.0f, -1.0f, -1.0f }, Vec3 { 1.0f, 1.0f, -1.0f }, Vec3 { 1.0f, 1.0f, 1.0f },
					Vec3 { 1.0f, -1.0f, -1.0f }, Vec3 { 1.0f, 1.0f, 1.0f }, Vec3 { 1.0f, -1.0f, 1.0f },
					// -X
					Vec3 { -1.0f, -1.0f, 1.0f }, Vec3 { -1.0f, 1.0f, 1.0f }, Vec3 { -1.0f, 1.0f, -1.0f },
					Vec3 { -1.0f, -1.0f, 1.0f }, Vec3 { -1.0f, 1.0f, -1.0f }, Vec3 { -1.0f, -1.0f, -1.0f },
					// +Y
					Vec3 { -1.0f, 1.0f, -1.0f }, Vec3 { -1.0f, 1.0f, 1.0f }, Vec3 { 1.0f, 1.0f, 1.0f },
					Vec3 { -1.0f, 1.0f, -1.0f }, Vec3 { 1.0f, 1.0f, 1.0f }, Vec3 { 1.0f, 1.0f, -1.0f },
					// -Y
					Vec3 { -1.0f, -1.0f, 1.0f }, Vec3 { -1.0f, -1.0f, -1.0f }, Vec3 { 1.0f, -1.0f, -1.0f },
					Vec3 { -1.0f, -1.0f, 1.0f }, Vec3 { 1.0f, -1.0f, -1.0f }, Vec3 { 1.0f, -1.0f, 1.0f },
					// +Z
					Vec3 { -1.0f, -1.0f, 1.0f }, Vec3 { 1.0f, -1.0f, 1.0f }, Vec3 { 1.0f, 1.0f, 1.0f },
					Vec3 { -1.0f, -1.0f, 1.0f }, Vec3 { 1.0f, 1.0f, 1.0f }, Vec3 { -1.0f, 1.0f, 1.0f },
					// -Z
					Vec3 { 1.0f, -1.0f, -1.0f }, Vec3 { -1.0f, -1.0f, -1.0f }, Vec3 { -1.0f, 1.0f, -1.0f },
					Vec3 { 1.0f, -1.0f, -1.0f }, Vec3 { -1.0f, 1.0f, -1.0f }, Vec3 { 1.0f, 1.0f, -1.0f }
				};
				volCubeVao.Bind();
				volCubeVbo.Bind();
				volCubeVbo.Allocate(sizeof(kUnitCube), kUnitCube.data(), Gpu::GlStaticDraw);
				const auto& gl = Gpu::Gl();
				gl.EnableVertexAttribArray(0);
				gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(Vec3), nullptr);
			}

			void EnsureGridIndices(const std::size_t rows, const std::size_t cols)
			{
				if (rows == cachedRows && cols == cachedCols && indexCount > 0)
				{
					return;
				}
				if (rows < 2 || cols < 2)
				{
					indexCount = 0;
					return;
				}
				std::vector<std::uint32_t> indices;
				indices.reserve((rows - 1) * (cols - 1) * 6);
				for (std::size_t r = 0; r + 1 < rows; ++r)
				{
					for (std::size_t c = 0; c + 1 < cols; ++c)
					{
						const auto i0 = static_cast<std::uint32_t>((r * cols) + c);
						const std::uint32_t i1 = i0 + 1U;
						const auto i2 = static_cast<std::uint32_t>(((r + 1) * cols) + c);
						const std::uint32_t i3 = i2 + 1U;
						indices.push_back(i0);
						indices.push_back(i1);
						indices.push_back(i3);
						indices.push_back(i0);
						indices.push_back(i3);
						indices.push_back(i2);
					}
				}
				gridEbo.Allocate(indices.size() * sizeof(std::uint32_t), indices.data(), Gpu::GlStaticDraw);
				cachedRows = rows;
				cachedCols = cols;
				indexCount = indices.size();
			}
		};

		std::unordered_map<std::string, Plot3DRenderState>& GetRenderStates()
		{
			static std::unordered_map<std::string, Plot3DRenderState> states;
			return states;
		}

		[[nodiscard]] Vec3 MapToBox(const Vec3 p, const RangeD xLim, const RangeD yLim, const RangeD zLim) noexcept
		{
			const auto mapAxis = [](const double v, const RangeD r) noexcept -> float
			{
				const double span = std::abs(r.Span()) > 1e-12 ? r.Span() : 1.0;
				return static_cast<float>(((v - r.min) / span) * 2.0 - 1.0);
			};
			return {
				mapAxis(static_cast<double>(p.x), xLim),
				mapAxis(static_cast<double>(p.y), yLim),
				mapAxis(static_cast<double>(p.z), zLim)
			};
		}
	}	 // namespace

	Axes3D& Axes3D::Title(const std::string_view title)
	{
		_title.assign(title.data(), title.size());
		return *this;
	}

	Axes3D& Axes3D::Labels(const std::string_view xLabel, const std::string_view yLabel, const std::string_view zLabel)
	{
		_xLabel.assign(xLabel.data(), xLabel.size());
		_yLabel.assign(yLabel.data(), yLabel.size());
		_zLabel.assign(zLabel.data(), zLabel.size());
		return *this;
	}

	Axes3D& Axes3D::XLim(const double minVal, const double maxVal) noexcept
	{
		_xLim = { minVal, maxVal };
		_hasExplicitXLim = true;
		return *this;
	}

	Axes3D& Axes3D::YLim(const double minVal, const double maxVal) noexcept
	{
		_yLim = { minVal, maxVal };
		_hasExplicitYLim = true;
		return *this;
	}

	Axes3D& Axes3D::ZLim(const double minVal, const double maxVal) noexcept
	{
		_zLim = { minVal, maxVal };
		_hasExplicitZLim = true;
		return *this;
	}

	void Axes3D::SubmitSurfGlZeroCopy(
		const std::uint32_t glBufferId,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t rowStride,
		const std::size_t colStride,
		const bool isFp64,
		const SurfOptions& opts)
	{
		if (!_hasExplicitXLim) { _xLim = opts.domainX; }
		if (!_hasExplicitYLim) { _yLim = opts.domainY; }
		if (!_hasExplicitZLim && opts.zRange.has_value()) { _zLim = *opts.zRange; }

		SurfCmd cmd {};
		cmd.isGlZeroCopy = true;
		cmd.isFp64 = isFp64;
		cmd.glBufferId = glBufferId;
		cmd.rows = rows;
		cmd.cols = cols;
		cmd.rowStride = rowStride;
		cmd.colStride = colStride;
		cmd.opts = opts;
		_surfs.push_back(std::move(cmd));
	}

	void Axes3D::SubmitSurfHostFloat(std::vector<float> hostFloats, const std::size_t rows, const std::size_t cols, const SurfOptions& opts)
	{
		if (!_hasExplicitXLim) { _xLim = opts.domainX; }
		if (!_hasExplicitYLim) { _yLim = opts.domainY; }
		if (!_hasExplicitZLim)
		{
			if (opts.zRange.has_value())
			{
				_zLim = *opts.zRange;
			}
			else if (!hostFloats.empty())
			{
				const auto [mn, mx] = std::minmax_element(hostFloats.begin(), hostFloats.end());
				_zLim = { static_cast<double>(*mn), static_cast<double>(*mx) };
			}
		}

		SurfCmd cmd {};
		cmd.isGlZeroCopy = false;
		cmd.isFp64 = false;
		cmd.hostFloats = std::move(hostFloats);
		cmd.rows = rows;
		cmd.cols = cols;
		cmd.rowStride = cols;
		cmd.colStride = 1;
		cmd.opts = opts;
		_surfs.push_back(std::move(cmd));
	}

	void Axes3D::SubmitCurve3D(std::vector<Vec3> points, const LineSpec& spec)
	{
		const Color4 col = spec.color.has_value() ? *spec.color : GetCycleColor(ActiveTheme().colorCycle, _seriesCounter++);
		_curves.push_back({ std::move(points), spec, col });
	}

	void Axes3D::SubmitQuiver3D(std::vector<Vec3> origins, std::vector<Vec3> dirs, const Quiver3Options& opts)
	{
		_quivers.push_back({ std::move(origins), std::move(dirs), opts });
	}

	void Axes3D::SubmitTriSurf(std::vector<Vec3> vertices, std::vector<std::uint32_t> indices, const bool wireframe)
	{
		if (!_hasExplicitXLim || !_hasExplicitYLim || !_hasExplicitZLim)
		{
			double minX = std::numeric_limits<double>::max();
			double maxX = std::numeric_limits<double>::lowest();
			double minY = std::numeric_limits<double>::max();
			double maxY = std::numeric_limits<double>::lowest();
			double minZ = std::numeric_limits<double>::max();
			double maxZ = std::numeric_limits<double>::lowest();
			for (const Vec3 v : vertices)
			{
				minX = std::min(minX, static_cast<double>(v.x));
				maxX = std::max(maxX, static_cast<double>(v.x));
				minY = std::min(minY, static_cast<double>(v.y));
				maxY = std::max(maxY, static_cast<double>(v.y));
				minZ = std::min(minZ, static_cast<double>(v.z));
				maxZ = std::max(maxZ, static_cast<double>(v.z));
			}
			if (!_hasExplicitXLim) { _xLim = { minX, maxX }; }
			if (!_hasExplicitYLim) { _yLim = { minY, maxY }; }
			if (!_hasExplicitZLim) { _zLim = { minZ, maxZ }; }
		}
		_triSurfs.push_back({ std::move(vertices), std::move(indices), wireframe });
	}

	void Axes3D::SubmitContour3D(std::vector<Vec3> segVerts, std::vector<float> segNormZ, std::vector<LinePattern> segPatterns, const float lineWidth)
	{
		_contours3.push_back({ std::move(segVerts), std::move(segNormZ), std::move(segPatterns), lineWidth });
	}

	void Axes3D::SubmitSlice3D(std::vector<double> volume, const std::size_t rows, const std::size_t cols, const std::size_t slices, const RangeD valueRange, const Slice3DOptions& opts)
	{
		_slices3.push_back({ std::move(volume), rows, cols, slices, valueRange, opts });
	}

	void Axes3D::SubmitSlice3DGpu(
		const std::uint32_t glBufferId,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t slices,
		const std::size_t strideRow,
		const std::size_t strideCol,
		const std::size_t strideSlice,
		const bool isFp64,
		const RangeD valueRange,
		const Slice3DOptions& opts)
	{
		Slice3DGpuCmd cmd {};
		cmd.glBufferId = glBufferId;
		cmd.isFp64 = isFp64;
		cmd.rows = rows;
		cmd.cols = cols;
		cmd.slices = slices;
		cmd.strideRow = strideRow;
		cmd.strideCol = strideCol;
		cmd.strideSlice = strideSlice;
		cmd.valueRange = valueRange;
		cmd.opts = opts;
		_slices3Gpu.push_back(cmd);
	}

	void Axes3D::SubmitVolShowGpu(
		const std::uint32_t glBufferId,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t slices,
		const std::size_t strideRow,
		const std::size_t strideCol,
		const std::size_t strideSlice,
		const bool isFp64,
		const RangeD valueRange,
		const VolShowOptions& opts)
	{
		VolShowCmd cmd {};
		cmd.isGlZeroCopy = true;
		cmd.isFp64 = isFp64;
		cmd.glBufferId = glBufferId;
		cmd.rows = rows;
		cmd.cols = cols;
		cmd.slices = slices;
		cmd.strideRow = strideRow;
		cmd.strideCol = strideCol;
		cmd.strideSlice = strideSlice;
		cmd.valueRange = valueRange;
		cmd.opts = opts;
		_volShows.push_back(std::move(cmd));
	}

	void Axes3D::SubmitVolShowHost(
		std::vector<float> hostFloats,
		const std::size_t rows,
		const std::size_t cols,
		const std::size_t slices,
		const RangeD valueRange,
		const VolShowOptions& opts)
	{
		VolShowCmd cmd {};
		cmd.isGlZeroCopy = false;
		cmd.isFp64 = false;
		cmd.hostFloats = std::move(hostFloats);
		cmd.rows = rows;
		cmd.cols = cols;
		cmd.slices = slices;
		cmd.strideRow = cols;
		cmd.strideCol = 1U;
		cmd.strideSlice = rows * cols;
		cmd.valueRange = valueRange;
		cmd.opts = opts;
		_volShows.push_back(std::move(cmd));
	}

	void Axes3D::SubmitWaterfall(std::vector<float> values, const std::size_t rows, const std::size_t cols, const WaterfallOptions& opts)
	{
		_waterfalls.push_back({ std::move(values), rows, cols, opts });
	}

	void Axes3D::SubmitBar3(std::vector<float> values, const std::size_t rows, const std::size_t cols, const Bar3Options& opts)
	{
		_bars3.push_back({ std::move(values), rows, cols, opts });
	}

	Plot3DScope::Plot3DScope(const std::string_view id, Camera3D& camera, const Plot3DOptions& opts)
		: _id(id.data(), id.size())
		, _camera(camera)
		, _opts(opts)
	{
	}

	Plot3DScope::~Plot3DScope() noexcept
	{
		Render();
	}

	void Plot3DScope::Render() noexcept
	{
		if (ImGui::GetCurrentContext() == nullptr || !Gpu::IsGlLoaded())
		{
			return;
		}

		ImVec2 avail = ImGui::GetContentRegionAvail();
		const float colorbarReserve = _opts.showColorbar ? 78.0f : 0.0f;
		const float width = (_opts.size.x > 0.0f) ? _opts.size.x : std::max(120.0f, avail.x - colorbarReserve);
		const float height = (_opts.size.y > 0.0f) ? _opts.size.y : std::max(120.0f, avail.y);

		auto& state = GetRenderStates()[_id];
		state.EnsureInitialized();
		if (!state.shadersBuilt)
		{
			return;
		}

		const int fbW = static_cast<int>(width);
		const int fbH = static_cast<int>(height);
		state.fbo.EnsureSize(fbW, fbH, _opts.msaaSamples);
		state.cmapTex.Update(_opts.colormap);

		// Reserve interactive canvas area in ImGui
		const ImVec2 canvasMin = ImGui::GetCursorScreenPos();
		const ImVec2 canvasSize(width, height);
		const ImVec2 canvasMax(canvasMin.x + canvasSize.x, canvasMin.y + canvasSize.y);

		const std::string btnId = "##Plot3D_" + _id;
		ImGui::InvisibleButton(btnId.c_str(), canvasSize, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
		const bool hovered = ImGui::IsItemHovered();
		const bool active = ImGui::IsItemActive();

		if (active && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
		{
			const ImVec2 delta = ImGui::GetIO().MouseDelta;
			_camera.Orbit(delta.x * 0.45f, delta.y * 0.45f);
		}
		if (active && (ImGui::IsMouseDragging(ImGuiMouseButton_Right) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle)))
		{
			const ImVec2 delta = ImGui::GetIO().MouseDelta;
			_camera.Pan(delta.x, delta.y);
		}
		if (hovered)
		{
			const float wheel = ImGui::GetIO().MouseWheel;
			if (std::abs(wheel) > 1e-4f)
			{
				_camera.Zoom(wheel);
			}
			if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
			{
				_camera.Reset();
			}
		}

		// ---- Render 3D Scene into MSAA FBO ----
		const auto& gl = Gpu::Gl();
		const Theme& theme = ActiveTheme();
		const Mat4 vp = _camera.ViewProjectionMatrix(width / height);

		state.fbo.BindForDrawing();
		gl.Enable(Gpu::GlDepthTest);
		gl.DepthFunc(Gpu::GlLess);
		gl.Enable(Gpu::GlBlend);
		gl.BlendFunc(Gpu::GlSrcAlpha, Gpu::GlOneMinusSrcAlpha);
		gl.Enable(Gpu::GlMultisample);
		gl.Enable(Gpu::GlProgramPointSize);
		gl.ClearColor(theme.plotBg.r, theme.plotBg.g, theme.plotBg.b, 1.0f);
		gl.Clear(Gpu::GlColorBufferBit | Gpu::GlDepthBufferBit);

		// 1. Axis Bounding Box & Gridlines
		if (_opts.showAxisBox || _opts.showGrid)
		{
			std::vector<ColoredVertex> boxVerts;
			const Color4 bc = theme.plotBorder;
			const Color4 gc = theme.gridColor;

			const auto addSeg = [&](const Vec3 a, const Vec3 b, const Color4 c)
			{
				boxVerts.push_back({ a.x, a.y, a.z, c.r, c.g, c.b, c.a });
				boxVerts.push_back({ b.x, b.y, b.z, c.r, c.g, c.b, c.a });
			};

			if (_opts.showAxisBox)
			{
				// Bottom square z = -1
				addSeg({ -1, -1, -1 }, { 1, -1, -1 }, bc);
				addSeg({ 1, -1, -1 }, { 1, 1, -1 }, bc);
				addSeg({ 1, 1, -1 }, { -1, 1, -1 }, bc);
				addSeg({ -1, 1, -1 }, { -1, -1, -1 }, bc);
				// Top square z = +1
				addSeg({ -1, -1, 1 }, { 1, -1, 1 }, bc.WithAlpha(0.4f));
				addSeg({ 1, -1, 1 }, { 1, 1, 1 }, bc.WithAlpha(0.4f));
				addSeg({ 1, 1, 1 }, { -1, 1, 1 }, bc.WithAlpha(0.4f));
				addSeg({ -1, 1, 1 }, { -1, -1, 1 }, bc.WithAlpha(0.4f));
				// Vertical edges
				addSeg({ -1, -1, -1 }, { -1, -1, 1 }, bc);
				addSeg({ 1, -1, -1 }, { 1, -1, 1 }, bc.WithAlpha(0.6f));
				addSeg({ 1, 1, -1 }, { 1, 1, 1 }, bc.WithAlpha(0.6f));
				addSeg({ -1, 1, -1 }, { -1, 1, 1 }, bc.WithAlpha(0.6f));
			}

			if (_opts.showGrid)
			{
				// MATLAB-style dynamic back-face grid walls (whichever 3 faces are behind the camera)
				const Vec3 eye = _camera.EyePosition();
				const float backX = (eye.x >= 0.0f) ? -1.0f : 1.0f;
				const float backY = (eye.y >= 0.0f) ? -1.0f : 1.0f;
				const float backZ = (eye.z >= 0.0f) ? -1.0f : 1.0f;
				for (int i = 1; i <= 3; ++i)
				{
					const float t = -1.0f + (static_cast<float>(i) * 0.5f);
					// Z wall (floor or ceiling)
					addSeg({ t, -1.0f, backZ }, { t, 1.0f, backZ }, gc);
					addSeg({ -1.0f, t, backZ }, { 1.0f, t, backZ }, gc);
					// X back wall
					addSeg({ backX, t, -1.0f }, { backX, t, 1.0f }, gc);
					addSeg({ backX, -1.0f, t }, { backX, 1.0f, t }, gc);
					// Y back wall
					addSeg({ t, backY, -1.0f }, { t, backY, 1.0f }, gc);
					addSeg({ -1.0f, backY, t }, { 1.0f, backY, t }, gc);
				}
			}

			state.lineProg.Use();
			state.lineProg.SetMat4("uViewProj", vp);
			state.lineProg.SetFloat("uPointSize", 4.0f);
			state.lineVao.Bind();
			state.lineVbo.Bind();
			state.lineVbo.Allocate(boxVerts.size() * sizeof(ColoredVertex), boxVerts.data(), Gpu::GlStreamDraw);
			gl.EnableVertexAttribArray(0);
			gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
			gl.EnableVertexAttribArray(1);
			// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
			gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
			gl.LineWidth(1.0f);
			gl.DrawArrays(Gpu::GlLines, 0, static_cast<Gpu::GLsizei>(boxVerts.size()));
		}

		// 2. Surfaces / Meshes (SSBO Vertex Pulling — float32 or native fp64 zero-copy)
		for (const auto& surf : _axes._surfs)
		{
			if (surf.rows < 2 || surf.cols < 2)
			{
				continue;
			}
			state.EnsureGridIndices(surf.rows, surf.cols);
			if (state.indexCount == 0)
			{
				continue;
			}

			const Gpu::GlShaderProgram& prog = (surf.isFp64 && state.hasFp64Shader) ? state.surfProgF64 : state.surfProgF32;
			prog.Use();
			prog.SetMat4("uViewProj", vp);
			prog.SetUInt("uRows", static_cast<std::uint32_t>(surf.rows));
			prog.SetUInt("uCols", static_cast<std::uint32_t>(surf.cols));
			prog.SetUInt("uRowStride", static_cast<std::uint32_t>(surf.rowStride));
			prog.SetUInt("uColStride", static_cast<std::uint32_t>(surf.colStride));
			prog.SetFloat("uZMin", static_cast<float>(_axes._zLim.min));
			prog.SetFloat("uZMax", static_cast<float>(_axes._zLim.max));
			prog.SetInt("uFlattenFloor", 0);
			prog.SetInt("uFloorContourMode", 0);
			prog.SetFloat("uContourLevels", static_cast<float>(std::max(1, surf.opts.floorContourLevels)));
			prog.SetFloat("uAlpha", surf.opts.alpha);
			prog.SetInt("uColormap", 0);
			state.cmapTex.Bind(0);

			if (surf.isGlZeroCopy)
			{
				gl.BindBufferBase(Gpu::GlShaderStorageBuffer, 0, surf.glBufferId);
			}
			else
			{
				state.hostSurfSsbo.Allocate(surf.hostFloats.size() * sizeof(float), surf.hostFloats.data(), Gpu::GlStreamDraw);
				state.hostSurfSsbo.BindBase(0);
			}

			state.emptyVao.Bind();
			state.gridEbo.Bind();

			// Optional MATLAB surfc / meshc projected floor contours (same SSBO, zero extra memory!)
			if (surf.opts.floorContours)
			{
				prog.SetInt("uFlattenFloor", 1);
				prog.SetInt("uFloorContourMode", 1);
				prog.SetInt("uUseOverride", 0);
				gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlFill);
				gl.DrawElements(Gpu::GlTriangles, static_cast<Gpu::GLsizei>(state.indexCount), Gpu::GlUnsignedInt, nullptr);
				prog.SetInt("uFlattenFloor", 0);
				prog.SetInt("uFloorContourMode", 0);
			}

			if (!surf.opts.wireframe)
			{
				prog.SetInt("uUseOverride", 0);
				gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlFill);
				if (surf.opts.showEdges)
				{
					gl.Enable(Gpu::GlPolygonOffsetFill);
					gl.PolygonOffset(1.0f, 1.0f);
				}
				gl.DrawElements(Gpu::GlTriangles, static_cast<Gpu::GLsizei>(state.indexCount), Gpu::GlUnsignedInt, nullptr);
				if (surf.opts.showEdges)
				{
					gl.Disable(Gpu::GlPolygonOffsetFill);
				}
			}

			if (surf.opts.wireframe || surf.opts.showEdges)
			{
				prog.SetInt("uUseOverride", surf.opts.wireframe ? 0 : 1);
				prog.SetColor("uOverrideColor", surf.opts.edgeColor);
				gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlLine);
				gl.LineWidth(1.0f);
				gl.DrawElements(Gpu::GlTriangles, static_cast<Gpu::GLsizei>(state.indexCount), Gpu::GlUnsignedInt, nullptr);
				gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlFill);
			}
		}

		// 3. 3D Curves & Scatter3 (supports Solid, Dashed, Dotted, DashDot in 3D!)
		for (const auto& curve : _axes._curves)
		{
			std::vector<Vec3> boxPts;
			boxPts.reserve(curve.points.size());
			for (const Vec3 p : curve.points)
			{
				boxPts.push_back(MapToBox(p, _axes._xLim, _axes._yLim, _axes._zLim));
			}

			state.lineProg.Use();
			state.lineProg.SetMat4("uViewProj", vp);
			state.lineProg.SetFloat("uPointSize", curve.spec.markerSize * 1.5f);
			state.lineVao.Bind();
			state.lineVbo.Bind();
			const Color4 cc = curve.color.WithAlpha(curve.color.a * curve.spec.alpha);

			if (curve.spec.pattern == LinePattern::Solid)
			{
				std::vector<ColoredVertex> verts;
				verts.reserve(boxPts.size());
				for (const Vec3 b : boxPts)
				{
					verts.push_back({ b.x, b.y, b.z, cc.r, cc.g, cc.b, cc.a });
				}
				state.lineVbo.Allocate(verts.size() * sizeof(ColoredVertex), verts.data(), Gpu::GlStreamDraw);
				gl.EnableVertexAttribArray(0);
				gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
				gl.EnableVertexAttribArray(1);
				// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
				gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
				gl.LineWidth(curve.spec.lineWidth);
				gl.DrawArrays(Gpu::GlLineStrip, 0, static_cast<Gpu::GLsizei>(verts.size()));
			}
			else if (curve.spec.pattern != LinePattern::None && boxPts.size() >= 2)
			{
				std::array<float, 4> pat {};
				std::size_t patLen = 2;
				if (curve.spec.pattern == LinePattern::Dashed)
				{
					pat = { 0.08f, 0.05f, 0.0f, 0.0f };
					patLen = 2;
				}
				else if (curve.spec.pattern == LinePattern::Dotted)
				{
					pat = { 0.02f, 0.04f, 0.0f, 0.0f };
					patLen = 2;
				}
				else
				{
					pat = { 0.08f, 0.035f, 0.02f, 0.035f };
					patLen = 4;
				}

				std::vector<ColoredVertex> segs;
				std::size_t patIdx = 0;
				float rem = pat[0];
				for (std::size_t i = 0; i + 1 < boxPts.size(); ++i)
				{
					const Vec3 a = boxPts[i];
					const Vec3 d = boxPts[i + 1] - a;
					const float len = d.Length();
					if (len <= 1e-6f) { continue; }
					const Vec3 dir = d * (1.0f / len);
					float cur = 0.0f;
					while (cur < len)
					{
						const float step = std::min(rem, len - cur);
						if ((patIdx % 2U) == 0U)
						{
							const Vec3 p0 = a + (dir * cur);
							const Vec3 p1 = a + (dir * (cur + step));
							segs.push_back({ p0.x, p0.y, p0.z, cc.r, cc.g, cc.b, cc.a });
							segs.push_back({ p1.x, p1.y, p1.z, cc.r, cc.g, cc.b, cc.a });
						}
						cur += step;
						rem -= step;
						if (rem <= 1e-5f)
						{
							patIdx = (patIdx + 1U) % patLen;
							rem = pat[patIdx];
						}
					}
				}
				if (!segs.empty())
				{
					state.lineVbo.Allocate(segs.size() * sizeof(ColoredVertex), segs.data(), Gpu::GlStreamDraw);
					gl.EnableVertexAttribArray(0);
					gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
					gl.EnableVertexAttribArray(1);
					// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
					gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
					gl.LineWidth(curve.spec.lineWidth);
					gl.DrawArrays(Gpu::GlLines, 0, static_cast<Gpu::GLsizei>(segs.size()));
				}
			}

			if (curve.spec.marker != MarkerStyle::None)
			{
				std::vector<ColoredVertex> pts;
				pts.reserve(boxPts.size());
				for (const Vec3 b : boxPts)
				{
					pts.push_back({ b.x, b.y, b.z, cc.r, cc.g, cc.b, cc.a });
				}
				state.lineVbo.Allocate(pts.size() * sizeof(ColoredVertex), pts.data(), Gpu::GlStreamDraw);
				gl.EnableVertexAttribArray(0);
				gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
				gl.EnableVertexAttribArray(1);
				// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
				gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
				gl.DrawArrays(Gpu::GlPoints, 0, static_cast<Gpu::GLsizei>(pts.size()));
			}
		}

		// 4. Quiver3 (3D Vector Arrows with 3D Cone Tips)
		for (const auto& q : _axes._quivers)
		{
			float maxMag = 1e-6f;
			for (const Vec3 d : q.dirs)
			{
				maxMag = std::max(maxMag, d.Length());
			}
			std::vector<ColoredVertex> lineVerts;
			std::vector<ColoredVertex> coneVerts;
			lineVerts.reserve(q.origins.size() * 2U);
			coneVerts.reserve(q.origins.size() * 18U);
			constexpr int kConeSides = 6;
			constexpr float kTwoPiF = 6.28318530718f;

			for (std::size_t i = 0; i < q.origins.size(); ++i)
			{
				const float mag = q.dirs[i].Length();
				if (mag <= 1e-9f)
				{
					continue;
				}
				const Vec3 a = MapToBox(q.origins[i], _axes._xLim, _axes._yLim, _axes._zLim);
				const Vec3 dirUnit = q.dirs[i] * (1.0f / mag);
				const float arrowLen = q.opts.lengthScale * (mag / maxMag);
				const Vec3 tip = a + (dirUnit * arrowLen);
				const Vec3 base = a + (dirUnit * (arrowLen * 0.70f));
				const Color4 c = q.opts.colorByMagnitude ? SampleColormap(_opts.colormap, std::clamp(mag / maxMag, 0.0f, 1.0f)) : q.opts.fixedColor;

				lineVerts.push_back({ a.x, a.y, a.z, c.r, c.g, c.b, c.a });
				lineVerts.push_back({ base.x, base.y, base.z, c.r, c.g, c.b, c.a });

				// Build orthonormal basis around dirUnit for 3D cone
				const Vec3 ref = (std::abs(dirUnit.z) < 0.9f) ? Vec3 { 0.0f, 0.0f, 1.0f } : Vec3 { 1.0f, 0.0f, 0.0f };
				const Vec3 u = Vec3::Cross(dirUnit, ref).Normalized();
				const Vec3 v = Vec3::Cross(dirUnit, u);
				const float coneRad = arrowLen * 0.14f;

				for (int s = 0; s < kConeSides; ++s)
				{
					const float a0 = (kTwoPiF * static_cast<float>(s)) / static_cast<float>(kConeSides);
					const float a1 = (kTwoPiF * static_cast<float>(s + 1)) / static_cast<float>(kConeSides);
					const Vec3 r0 = base + (u * (std::cos(a0) * coneRad)) + (v * (std::sin(a0) * coneRad));
					const Vec3 r1 = base + (u * (std::cos(a1) * coneRad)) + (v * (std::sin(a1) * coneRad));
					coneVerts.push_back({ tip.x, tip.y, tip.z, c.r, c.g, c.b, c.a });
					coneVerts.push_back({ r0.x, r0.y, r0.z, c.r * 0.8f, c.g * 0.8f, c.b * 0.8f, c.a });
					coneVerts.push_back({ r1.x, r1.y, r1.z, c.r * 0.8f, c.g * 0.8f, c.b * 0.8f, c.a });
				}
			}

			state.lineProg.Use();
			state.lineProg.SetMat4("uViewProj", vp);
			state.lineVao.Bind();
			state.lineVbo.Bind();
			if (!lineVerts.empty())
			{
				state.lineVbo.Allocate(lineVerts.size() * sizeof(ColoredVertex), lineVerts.data(), Gpu::GlStreamDraw);
				gl.EnableVertexAttribArray(0);
				gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
				gl.EnableVertexAttribArray(1);
				// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
				gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
				gl.LineWidth(q.opts.lineWidth);
				gl.DrawArrays(Gpu::GlLines, 0, static_cast<Gpu::GLsizei>(lineVerts.size()));
			}
			if (!coneVerts.empty())
			{
				state.lineVbo.Allocate(coneVerts.size() * sizeof(ColoredVertex), coneVerts.data(), Gpu::GlStreamDraw);
				gl.EnableVertexAttribArray(0);
				gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
				gl.EnableVertexAttribArray(1);
				// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
				gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
				gl.DrawArrays(Gpu::GlTriangles, 0, static_cast<Gpu::GLsizei>(coneVerts.size()));
			}
		}

		// 5. TriSurf (Unstructured 3D Triangular Mesh)
		for (const auto& ts : _axes._triSurfs)
		{
			const std::size_t nTris = ts.indices.size() / 3U;
			if (nTris == 0)
			{
				continue;
			}
			std::vector<ColoredVertex> verts;
			verts.reserve(nTris * 3U);
			const double zSpan = std::abs(_axes._zLim.Span()) > 1e-12 ? _axes._zLim.Span() : 1.0;
			const Vec3 lightDir = Vec3 { 0.45f, -0.55f, 0.75f }.Normalized();

			for (std::size_t t = 0; t < nTris; ++t)
			{
				const std::uint32_t i0 = ts.indices[(t * 3U) + 0U];
				const std::uint32_t i1 = ts.indices[(t * 3U) + 1U];
				const std::uint32_t i2 = ts.indices[(t * 3U) + 2U];
				if (i0 >= ts.vertices.size() || i1 >= ts.vertices.size() || i2 >= ts.vertices.size())
				{
					continue;
				}
				const Vec3 p0 = MapToBox(ts.vertices[i0], _axes._xLim, _axes._yLim, _axes._zLim);
				const Vec3 p1 = MapToBox(ts.vertices[i1], _axes._xLim, _axes._yLim, _axes._zLim);
				const Vec3 p2 = MapToBox(ts.vertices[i2], _axes._xLim, _axes._yLim, _axes._zLim);
				const Vec3 nrm = Vec3::Cross(p1 - p0, p2 - p0).Normalized();
				const float diff = std::abs(Vec3::Dot(nrm, lightDir));
				const float shade = 0.35f + (0.65f * diff);

				const auto pushV = [&](const Vec3 raw, const Vec3 mapped)
				{
					const float zNorm = static_cast<float>(std::clamp((static_cast<double>(raw.z) - _axes._zLim.min) / zSpan, 0.0, 1.0));
					const Color4 c = SampleColormap(_opts.colormap, zNorm);
					verts.push_back({ mapped.x, mapped.y, mapped.z, c.r * shade, c.g * shade, c.b * shade, 1.0f });
				};
				pushV(ts.vertices[i0], p0);
				pushV(ts.vertices[i1], p1);
				pushV(ts.vertices[i2], p2);
			}

			if (!verts.empty())
			{
				state.lineProg.Use();
				state.lineProg.SetMat4("uViewProj", vp);
				state.lineVao.Bind();
				state.lineVbo.Bind();
				state.lineVbo.Allocate(verts.size() * sizeof(ColoredVertex), verts.data(), Gpu::GlStreamDraw);
				gl.EnableVertexAttribArray(0);
				gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
				gl.EnableVertexAttribArray(1);
				// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
				gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
				gl.PolygonMode(Gpu::GlFrontAndBack, ts.wireframe ? Gpu::GlLine : Gpu::GlFill);
				gl.DrawArrays(Gpu::GlTriangles, 0, static_cast<Gpu::GLsizei>(verts.size()));
				gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlFill);
			}
		}

		// 6. Contour3 (3D Iso-Contour Curves — supports Solid, Dashed, Dotted, DashDot)
		for (const auto& c3 : _axes._contours3)
		{
			if (c3.segVerts.size() < 2)
			{
				continue;
			}
			std::vector<ColoredVertex> verts;
			verts.reserve(c3.segVerts.size());
			const std::size_t nSegs = c3.segVerts.size() / 2U;
			for (std::size_t s = 0; s < nSegs; ++s)
			{
				const Vec3 a = MapToBox(c3.segVerts[(s * 2U) + 0U], _axes._xLim, _axes._yLim, _axes._zLim);
				const Vec3 b = MapToBox(c3.segVerts[(s * 2U) + 1U], _axes._xLim, _axes._yLim, _axes._zLim);
				const Color4 col = SampleColormap(_opts.colormap, c3.segNormZ[s * 2U]);
				const LinePattern pat = (s < c3.segPatterns.size()) ? c3.segPatterns[s] : LinePattern::Solid;

				if (pat == LinePattern::Solid)
				{
					verts.push_back({ a.x, a.y, a.z, col.r, col.g, col.b, 1.0f });
					verts.push_back({ b.x, b.y, b.z, col.r, col.g, col.b, 1.0f });
				}
				else if (pat != LinePattern::None)
				{
					const Vec3 d = b - a;
					const float len = d.Length();
					if (len <= 1e-6f) { continue; }
					const Vec3 dir = d * (1.0f / len);
					std::array<float, 4> p {};
					std::size_t pLen = 2;
					if (pat == LinePattern::Dashed)
					{
						p = { 0.045f, 0.03f, 0.0f, 0.0f };
					}
					else if (pat == LinePattern::Dotted)
					{
						p = { 0.015f, 0.025f, 0.0f, 0.0f };
					}
					else
					{
						p = { 0.045f, 0.022f, 0.015f, 0.022f };
						pLen = 4;
					}
					float cur = 0.0f;
					std::size_t idx = 0;
					while (cur < len)
					{
						const float step = std::min(p[idx], len - cur);
						if ((idx % 2U) == 0U)
						{
							const Vec3 p0 = a + (dir * cur);
							const Vec3 p1 = a + (dir * (cur + step));
							verts.push_back({ p0.x, p0.y, p0.z, col.r, col.g, col.b, 1.0f });
							verts.push_back({ p1.x, p1.y, p1.z, col.r, col.g, col.b, 1.0f });
						}
						cur += step;
						idx = (idx + 1U) % pLen;
					}
				}
			}
			if (verts.empty())
			{
				continue;
			}
			state.lineProg.Use();
			state.lineProg.SetMat4("uViewProj", vp);
			state.lineVao.Bind();
			state.lineVbo.Bind();
			state.lineVbo.Allocate(verts.size() * sizeof(ColoredVertex), verts.data(), Gpu::GlStreamDraw);
			gl.EnableVertexAttribArray(0);
			gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
			gl.EnableVertexAttribArray(1);
			// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
			gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
			gl.LineWidth(c3.lineWidth);
			gl.DrawArrays(Gpu::GlLines, 0, static_cast<Gpu::GLsizei>(verts.size()));
		}

		// 7. Slice3D (Orthogonal X/Y/Z Slice Planes through 3D Volumes)
		for (const auto& sl : _axes._slices3)
		{
			const double vSpan = std::abs(sl.valueRange.Span()) > 1e-12 ? sl.valueRange.Span() : 1.0;
			const auto atVol = [&](const std::size_t r, const std::size_t c, const std::size_t s) noexcept -> float
			{
				const double val = sl.volume[((s * sl.rows) + r) * sl.cols + c];
				return static_cast<float>(std::clamp((val - sl.valueRange.min) / vSpan, 0.0, 1.0));
			};

			std::vector<ColoredVertex> verts;
			const float alpha = sl.opts.alpha;
			const auto pushQuad = [&](const Vec3 p0, const float t0, const Vec3 p1, const float t1, const Vec3 p2, const float t2, const Vec3 p3, const float t3)
			{
				const Color4 c0 = SampleColormap(_opts.colormap, t0);
				const Color4 c1 = SampleColormap(_opts.colormap, t1);
				const Color4 c2 = SampleColormap(_opts.colormap, t2);
				const Color4 c3 = SampleColormap(_opts.colormap, t3);
				verts.push_back({ p0.x, p0.y, p0.z, c0.r, c0.g, c0.b, alpha });
				verts.push_back({ p1.x, p1.y, p1.z, c1.r, c1.g, c1.b, alpha });
				verts.push_back({ p2.x, p2.y, p2.z, c2.r, c2.g, c2.b, alpha });
				verts.push_back({ p0.x, p0.y, p0.z, c0.r, c0.g, c0.b, alpha });
				verts.push_back({ p2.x, p2.y, p2.z, c2.r, c2.g, c2.b, alpha });
				verts.push_back({ p3.x, p3.y, p3.z, c3.r, c3.g, c3.b, alpha });
			};

			// Z slice plane
			if (sl.opts.sliceZ.has_value())
			{
				const double fz = std::clamp(*sl.opts.sliceZ, 0.0, 1.0);
				const auto sIdx = static_cast<std::size_t>(fz * static_cast<double>(sl.slices - 1));
				const float zBox = -1.0f + (2.0f * static_cast<float>(fz));
				for (std::size_t r = 0; r + 1 < sl.rows; ++r)
				{
					const float y0 = -1.0f + (2.0f * static_cast<float>(r) / static_cast<float>(sl.rows - 1));
					const float y1 = -1.0f + (2.0f * static_cast<float>(r + 1) / static_cast<float>(sl.rows - 1));
					for (std::size_t c = 0; c + 1 < sl.cols; ++c)
					{
						const float x0 = -1.0f + (2.0f * static_cast<float>(c) / static_cast<float>(sl.cols - 1));
						const float x1 = -1.0f + (2.0f * static_cast<float>(c + 1) / static_cast<float>(sl.cols - 1));
						pushQuad({ x0, y0, zBox }, atVol(r, c, sIdx), { x1, y0, zBox }, atVol(r, c + 1, sIdx),
								 { x1, y1, zBox }, atVol(r + 1, c + 1, sIdx), { x0, y1, zBox }, atVol(r + 1, c, sIdx));
					}
				}
			}

			// X slice plane
			if (sl.opts.sliceX.has_value())
			{
				const double fx = std::clamp(*sl.opts.sliceX, 0.0, 1.0);
				const auto cIdx = static_cast<std::size_t>(fx * static_cast<double>(sl.cols - 1));
				const float xBox = -1.0f + (2.0f * static_cast<float>(fx));
				for (std::size_t s = 0; s + 1 < sl.slices; ++s)
				{
					const float z0 = -1.0f + (2.0f * static_cast<float>(s) / static_cast<float>(sl.slices - 1));
					const float z1 = -1.0f + (2.0f * static_cast<float>(s + 1) / static_cast<float>(sl.slices - 1));
					for (std::size_t r = 0; r + 1 < sl.rows; ++r)
					{
						const float y0 = -1.0f + (2.0f * static_cast<float>(r) / static_cast<float>(sl.rows - 1));
						const float y1 = -1.0f + (2.0f * static_cast<float>(r + 1) / static_cast<float>(sl.rows - 1));
						pushQuad({ xBox, y0, z0 }, atVol(r, cIdx, s), { xBox, y1, z0 }, atVol(r + 1, cIdx, s),
								 { xBox, y1, z1 }, atVol(r + 1, cIdx, s + 1), { xBox, y0, z1 }, atVol(r, cIdx, s + 1));
					}
				}
			}

			// Y slice plane
			if (sl.opts.sliceY.has_value())
			{
				const double fy = std::clamp(*sl.opts.sliceY, 0.0, 1.0);
				const auto rIdx = static_cast<std::size_t>(fy * static_cast<double>(sl.rows - 1));
				const float yBox = -1.0f + (2.0f * static_cast<float>(fy));
				for (std::size_t s = 0; s + 1 < sl.slices; ++s)
				{
					const float z0 = -1.0f + (2.0f * static_cast<float>(s) / static_cast<float>(sl.slices - 1));
					const float z1 = -1.0f + (2.0f * static_cast<float>(s + 1) / static_cast<float>(sl.slices - 1));
					for (std::size_t c = 0; c + 1 < sl.cols; ++c)
					{
						const float x0 = -1.0f + (2.0f * static_cast<float>(c) / static_cast<float>(sl.cols - 1));
						const float x1 = -1.0f + (2.0f * static_cast<float>(c + 1) / static_cast<float>(sl.cols - 1));
						pushQuad({ x0, yBox, z0 }, atVol(rIdx, c, s), { x1, yBox, z0 }, atVol(rIdx, c + 1, s),
								 { x1, yBox, z1 }, atVol(rIdx, c + 1, s + 1), { x0, yBox, z1 }, atVol(rIdx, c, s + 1));
					}
				}
			}

			if (!verts.empty())
			{
				state.lineProg.Use();
				state.lineProg.SetMat4("uViewProj", vp);
				state.lineVao.Bind();
				state.lineVbo.Bind();
				state.lineVbo.Allocate(verts.size() * sizeof(ColoredVertex), verts.data(), Gpu::GlStreamDraw);
				gl.EnableVertexAttribArray(0);
				gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
				gl.EnableVertexAttribArray(1);
				// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
				gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
				gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlFill);
				gl.DrawArrays(Gpu::GlTriangles, 0, static_cast<Gpu::GLsizei>(verts.size()));
			}
		}

		// 7b. GPU Slice3D (Zero-Copy GlCudaVolume & Tier-1 CUDA Tensor)
		for (const auto& sl : _axes._slices3Gpu)
		{
			const bool useFp64 = sl.isFp64 && state.hasSlice3DFp64Shader;
			if ((!useFp64 && !state.hasSlice3DShader) || sl.glBufferId == 0)
			{
				continue;
			}
			std::vector<Vec3> quadVerts;
			if (sl.opts.sliceZ.has_value())
			{
				const float z = -1.0f + (2.0f * static_cast<float>(std::clamp(*sl.opts.sliceZ, 0.0, 1.0)));
				quadVerts.push_back({ -1.0f, -1.0f, z });
				quadVerts.push_back({ 1.0f, -1.0f, z });
				quadVerts.push_back({ 1.0f, 1.0f, z });
				quadVerts.push_back({ -1.0f, -1.0f, z });
				quadVerts.push_back({ 1.0f, 1.0f, z });
				quadVerts.push_back({ -1.0f, 1.0f, z });
			}
			if (sl.opts.sliceX.has_value())
			{
				const float x = -1.0f + (2.0f * static_cast<float>(std::clamp(*sl.opts.sliceX, 0.0, 1.0)));
				quadVerts.push_back({ x, -1.0f, -1.0f });
				quadVerts.push_back({ x, 1.0f, -1.0f });
				quadVerts.push_back({ x, 1.0f, 1.0f });
				quadVerts.push_back({ x, -1.0f, -1.0f });
				quadVerts.push_back({ x, 1.0f, 1.0f });
				quadVerts.push_back({ x, -1.0f, 1.0f });
			}
			if (sl.opts.sliceY.has_value())
			{
				const float y = -1.0f + (2.0f * static_cast<float>(std::clamp(*sl.opts.sliceY, 0.0, 1.0)));
				quadVerts.push_back({ -1.0f, y, -1.0f });
				quadVerts.push_back({ 1.0f, y, -1.0f });
				quadVerts.push_back({ 1.0f, y, 1.0f });
				quadVerts.push_back({ -1.0f, y, -1.0f });
				quadVerts.push_back({ 1.0f, y, 1.0f });
				quadVerts.push_back({ -1.0f, y, 1.0f });
			}
			if (quadVerts.empty())
			{
				continue;
			}
			gl.MemoryBarrier(Gpu::GlShaderStorageBarrierBit | Gpu::GlBufferUpdateBarrierBit);
			gl.BindBufferBase(Gpu::GlShaderStorageBuffer, 0, sl.glBufferId);
			Gpu::GlShaderProgram& prog = useFp64 ? state.slice3DProgF64 : state.slice3DProgF32;
			prog.Use();
			prog.SetMat4("uViewProj", vp);
			prog.SetInt("uColormap", 0);
			prog.SetUInt("uRows", static_cast<std::uint32_t>(sl.rows));
			prog.SetUInt("uCols", static_cast<std::uint32_t>(sl.cols));
			prog.SetUInt("uSlices", static_cast<std::uint32_t>(sl.slices));
			prog.SetUInt("uStrideRow", static_cast<std::uint32_t>(sl.strideRow));
			prog.SetUInt("uStrideCol", static_cast<std::uint32_t>(sl.strideCol));
			prog.SetUInt("uStrideSlice", static_cast<std::uint32_t>(sl.strideSlice));
			prog.SetFloat("uValMin", static_cast<float>(sl.valueRange.min));
			prog.SetFloat("uValMax", static_cast<float>(sl.valueRange.max));
			prog.SetFloat("uAlpha", sl.opts.alpha);

			state.cmapTex.Bind(0);
			state.lineVao.Bind();
			state.lineVbo.Bind();
			state.lineVbo.Allocate(quadVerts.size() * sizeof(Vec3), quadVerts.data(), Gpu::GlStreamDraw);
			gl.EnableVertexAttribArray(0);
			gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(Vec3), nullptr);
			gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlFill);
			gl.DrawArrays(Gpu::GlTriangles, 0, static_cast<Gpu::GLsizei>(quadVerts.size()));
		}

		// 8. GPU Ray-Marched Volume Rendering (VolShow: Host, Zero-Copy GlCudaVolume, Tier-1 CUDA Tensor)
		for (const auto& vol : _axes._volShows)
		{
			const bool useFp64 = vol.isGlZeroCopy && vol.isFp64 && state.hasVolRayFp64Shader;
			if (!useFp64 && !state.hasVolRayShader)
			{
				continue;
			}
			std::uint32_t ssboId = 0;
			if (vol.isGlZeroCopy)
			{
				ssboId = vol.glBufferId;
				gl.MemoryBarrier(Gpu::GlShaderStorageBarrierBit | Gpu::GlBufferUpdateBarrierBit);
			}
			else
			{
				if (vol.hostFloats.empty())
				{
					continue;
				}
				state.hostVolSsbo.Bind();
				state.hostVolSsbo.Allocate(vol.hostFloats.size() * sizeof(float), vol.hostFloats.data(), Gpu::GlStreamDraw);
				ssboId = state.hostVolSsbo.Id();
			}
			if (ssboId == 0)
			{
				continue;
			}

			gl.BindBufferBase(Gpu::GlShaderStorageBuffer, 0, ssboId);
			Gpu::GlShaderProgram& prog = useFp64 ? state.volRayProgF64 : state.volRayProgF32;
			prog.Use();
			const Vec3 eye = _camera.EyePosition();
			const Vec3 viewDir = (_camera.target - eye).Normalized();
			prog.SetMat4("uViewProj", vp);
			prog.SetInt("uColormap", 0);
			prog.SetVec3("uCameraPos", eye);
			prog.SetVec3("uViewDir", viewDir);
			prog.SetInt("uOrtho", _camera.orthographic ? 1 : 0);
			prog.SetUInt("uRows", static_cast<std::uint32_t>(vol.rows));
			prog.SetUInt("uCols", static_cast<std::uint32_t>(vol.cols));
			prog.SetUInt("uSlices", static_cast<std::uint32_t>(vol.slices));
			prog.SetUInt("uStrideRow", static_cast<std::uint32_t>(vol.strideRow));
			prog.SetUInt("uStrideCol", static_cast<std::uint32_t>(vol.strideCol));
			prog.SetUInt("uStrideSlice", static_cast<std::uint32_t>(vol.strideSlice));
			prog.SetFloat("uValMin", static_cast<float>(vol.valueRange.min));
			prog.SetFloat("uValMax", static_cast<float>(vol.valueRange.max));
			prog.SetInt("uTransferMode", static_cast<int>(vol.opts.transfer));
			prog.SetFloat("uOpacityScale", vol.opts.opacityScale);
			prog.SetFloat("uMinThresh", vol.opts.minThreshold);
			prog.SetFloat("uIsoCenter", vol.opts.isoCenter);
			prog.SetFloat("uIsoWidth", vol.opts.isoWidth);
			prog.SetInt("uNumSteps", vol.opts.numSteps);

			state.cmapTex.Bind(0);
			state.volCubeVao.Bind();
			gl.DepthMask(Gpu::GlFalse);
			gl.Enable(Gpu::GlCullFace);
			gl.CullFace(Gpu::GlFront);
			gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlFill);
			gl.DrawArrays(Gpu::GlTriangles, 0, 36);
			gl.Disable(Gpu::GlCullFace);
			gl.DepthMask(Gpu::GlTrue);
		}

		// 9. Waterfall (3D Ribbon / Curtain Slices)
		for (const auto& wf : _axes._waterfalls)
		{
			if (wf.rows < 2 || wf.cols < 2 || wf.values.size() < wf.rows * wf.cols)
			{
				continue;
			}
			const std::size_t stride = std::max<std::size_t>(1, wf.opts.rowStride);
			const double zSpan = std::abs(_axes._zLim.Span()) > 1e-12 ? _axes._zLim.Span() : 1.0;
			std::vector<ColoredVertex> fillVerts;
			std::vector<ColoredVertex> ridgeVerts;
			for (std::size_t r = 0; r < wf.rows; r += stride)
			{
				const float yBox = -1.0f + (2.0f * static_cast<float>(r) / static_cast<float>(wf.rows - 1));
				for (std::size_t c = 0; c + 1 < wf.cols; ++c)
				{
					const float x0 = -1.0f + (2.0f * static_cast<float>(c) / static_cast<float>(wf.cols - 1));
					const float x1 = -1.0f + (2.0f * static_cast<float>(c + 1) / static_cast<float>(wf.cols - 1));
					const float t0 = static_cast<float>(std::clamp((static_cast<double>(wf.values[(r * wf.cols) + c]) - _axes._zLim.min) / zSpan, 0.0, 1.0));
					const float t1 = static_cast<float>(std::clamp((static_cast<double>(wf.values[(r * wf.cols) + c + 1]) - _axes._zLim.min) / zSpan, 0.0, 1.0));
					const float z0 = -1.0f + (2.0f * t0);
					const float z1 = -1.0f + (2.0f * t1);
					const Color4 c0 = SampleColormap(_opts.colormap, t0);
					const Color4 c1 = SampleColormap(_opts.colormap, t1);

					// Curtain quad from z = -1.0 up to ridge
					fillVerts.push_back({ x0, yBox, -1.0f, c0.r * 0.55f, c0.g * 0.55f, c0.b * 0.55f, wf.opts.fillAlpha });
					fillVerts.push_back({ x1, yBox, -1.0f, c1.r * 0.55f, c1.g * 0.55f, c1.b * 0.55f, wf.opts.fillAlpha });
					fillVerts.push_back({ x1, yBox, z1, c1.r, c1.g, c1.b, wf.opts.fillAlpha });
					fillVerts.push_back({ x0, yBox, -1.0f, c0.r * 0.55f, c0.g * 0.55f, c0.b * 0.55f, wf.opts.fillAlpha });
					fillVerts.push_back({ x1, yBox, z1, c1.r, c1.g, c1.b, wf.opts.fillAlpha });
					fillVerts.push_back({ x0, yBox, z0, c0.r, c0.g, c0.b, wf.opts.fillAlpha });

					// Crisp ridge line
					ridgeVerts.push_back({ x0, yBox, z0, c0.r, c0.g, c0.b, 1.0f });
					ridgeVerts.push_back({ x1, yBox, z1, c1.r, c1.g, c1.b, 1.0f });
				}
			}
			state.lineProg.Use();
			state.lineProg.SetMat4("uViewProj", vp);
			state.lineVao.Bind();
			state.lineVbo.Bind();
			if (!fillVerts.empty())
			{
				state.lineVbo.Allocate(fillVerts.size() * sizeof(ColoredVertex), fillVerts.data(), Gpu::GlStreamDraw);
				gl.EnableVertexAttribArray(0);
				gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
				gl.EnableVertexAttribArray(1);
				// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
				gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
				gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlFill);
				gl.DrawArrays(Gpu::GlTriangles, 0, static_cast<Gpu::GLsizei>(fillVerts.size()));
			}
			if (!ridgeVerts.empty())
			{
				state.lineVbo.Allocate(ridgeVerts.size() * sizeof(ColoredVertex), ridgeVerts.data(), Gpu::GlStreamDraw);
				gl.EnableVertexAttribArray(0);
				gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
				gl.EnableVertexAttribArray(1);
				// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
				gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
				gl.LineWidth(wf.opts.lineWidth);
				gl.DrawArrays(Gpu::GlLines, 0, static_cast<Gpu::GLsizei>(ridgeVerts.size()));
			}
		}

		// 10. Bar3 (3D Extruded Shaded Bars)
		for (const auto& b3 : _axes._bars3)
		{
			if (b3.rows == 0 || b3.cols == 0 || b3.values.size() < b3.rows * b3.cols)
			{
				continue;
			}
			const double zSpan = std::abs(_axes._zLim.Span()) > 1e-12 ? _axes._zLim.Span() : 1.0;
			const float zBaseBox = static_cast<float>(std::clamp((b3.opts.baseZ - _axes._zLim.min) / zSpan, 0.0, 1.0) * 2.0 - 1.0);
			const float cellW = 2.0f / static_cast<float>(b3.cols);
			const float cellH = 2.0f / static_cast<float>(b3.rows);
			const float hw = 0.5f * cellW * std::clamp(b3.opts.barWidth, 0.1f, 0.98f);
			const float hh = 0.5f * cellH * std::clamp(b3.opts.barWidth, 0.1f, 0.98f);

			std::vector<ColoredVertex> verts;
			verts.reserve(b3.rows * b3.cols * 36U);
			const auto pushFace = [&](const Vec3 p0, const Vec3 p1, const Vec3 p2, const Vec3 p3, const Color4 c, const float shade)
			{
				const float r = c.r * shade;
				const float g = c.g * shade;
				const float b = c.b * shade;
				verts.push_back({ p0.x, p0.y, p0.z, r, g, b, 1.0f });
				verts.push_back({ p1.x, p1.y, p1.z, r, g, b, 1.0f });
				verts.push_back({ p2.x, p2.y, p2.z, r, g, b, 1.0f });
				verts.push_back({ p0.x, p0.y, p0.z, r, g, b, 1.0f });
				verts.push_back({ p2.x, p2.y, p2.z, r, g, b, 1.0f });
				verts.push_back({ p3.x, p3.y, p3.z, r, g, b, 1.0f });
			};

			for (std::size_t r = 0; r < b3.rows; ++r)
			{
				const float cy = -1.0f + ((static_cast<float>(r) + 0.5f) * cellH);
				for (std::size_t c = 0; c < b3.cols; ++c)
				{
					const float cx = -1.0f + ((static_cast<float>(c) + 0.5f) * cellW);
					const float t = static_cast<float>(std::clamp((static_cast<double>(b3.values[(r * b3.cols) + c]) - _axes._zLim.min) / zSpan, 0.0, 1.0));
					const float zTop = -1.0f + (2.0f * t);
					const float zLo = std::min(zBaseBox, zTop);
					const float zHi = std::max(zBaseBox, zTop);
					const Color4 col = b3.opts.colorByHeight
						? SampleColormap(_opts.colormap, t)
						: GetCycleColor(ActiveTheme().colorCycle, c);

					const float x0 = cx - hw;
					const float x1 = cx + hw;
					const float y0 = cy - hh;
					const float y1 = cy + hh;

					// Top (+Z), Bottom (-Z), +X, -X, +Y, -Y with directional shading
					pushFace({ x0, y0, zHi }, { x1, y0, zHi }, { x1, y1, zHi }, { x0, y1, zHi }, col, 1.00f);
					pushFace({ x0, y0, zLo }, { x0, y1, zLo }, { x1, y1, zLo }, { x1, y0, zLo }, col, 0.45f);
					pushFace({ x1, y0, zLo }, { x1, y1, zLo }, { x1, y1, zHi }, { x1, y0, zHi }, col, 0.82f);
					pushFace({ x0, y1, zLo }, { x0, y0, zLo }, { x0, y0, zHi }, { x0, y1, zHi }, col, 0.68f);
					pushFace({ x0, y1, zLo }, { x1, y1, zLo }, { x1, y1, zHi }, { x0, y1, zHi }, col, 0.76f);
					pushFace({ x1, y0, zLo }, { x0, y0, zLo }, { x0, y0, zHi }, { x1, y0, zHi }, col, 0.62f);
				}
			}
			if (!verts.empty())
			{
				state.lineProg.Use();
				state.lineProg.SetMat4("uViewProj", vp);
				state.lineVao.Bind();
				state.lineVbo.Bind();
				state.lineVbo.Allocate(verts.size() * sizeof(ColoredVertex), verts.data(), Gpu::GlStreamDraw);
				gl.EnableVertexAttribArray(0);
				gl.VertexAttribPointer(0, 3, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), nullptr);
				gl.EnableVertexAttribArray(1);
				// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
				gl.VertexAttribPointer(1, 4, Gpu::GlFloat, Gpu::GlFalse, sizeof(ColoredVertex), reinterpret_cast<const void*>(3 * sizeof(float)));
				gl.PolygonMode(Gpu::GlFrontAndBack, Gpu::GlFill);
				gl.DrawArrays(Gpu::GlTriangles, 0, static_cast<Gpu::GLsizei>(verts.size()));
			}
		}

		gl.Disable(Gpu::GlDepthTest);
		state.fbo.ResolveAndUnbind();

		// ---- Composite Resolved Texture + Projected HiDPI Axis Labels onto ImGui ----
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const auto texId = static_cast<ImTextureID>(static_cast<std::uintptr_t>(state.fbo.ResolvedColorTexture()));
		dl->AddImage(texId, canvasMin, canvasMax, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
		dl->AddRect(canvasMin, canvasMax, theme.plotBorder.ToU32());

		const ImU32 textCol = theme.axisText.ToU32();
		if (!_axes._title.empty())
		{
			const ImVec2 sz = ImGui::CalcTextSize(_axes._title.c_str());
			dl->AddText(ImVec2(canvasMin.x + (width - sz.x) * 0.5f, canvasMin.y + 8.0f), textCol, _axes._title.c_str());
		}

		const Vec2 vpMin { canvasMin.x, canvasMin.y };
		const Vec2 vpSize { width, height };
		const auto drawLabel3D = [&](const Vec3 pos, const std::string& label)
		{
			Vec2 screen {};
			if (_camera.ProjectToScreen(pos, vpMin, vpSize, screen))
			{
				dl->AddText(ImVec2(screen.x, screen.y), textCol, label.c_str());
			}
		};

		drawLabel3D({ 0.0f, -1.32f, -1.08f }, _axes._xLabel);
		drawLabel3D({ 1.32f, 0.0f, -1.08f }, _axes._yLabel);
		drawLabel3D({ -1.32f, -1.32f, 0.0f }, _axes._zLabel);

		// Numeric 3D axis tick labels along X, Y, Z bounding-box edges
		const ImU32 tickCol = theme.axisText.WithAlpha(0.75f).ToU32();
		const auto drawTick = [&](const Vec3 pos, const double value)
		{
			Vec2 screen {};
			if (_camera.ProjectToScreen(pos, vpMin, vpSize, screen))
			{
				std::array<char, 24> buf {};
				std::snprintf(buf.data(), buf.size(), "%.2g", value);
				dl->AddText(ImVec2(screen.x - 8.0f, screen.y - 6.0f), tickCol, buf.data());
			}
		};

		constexpr int kTicks = 5;
		for (int i = 0; i < kTicks; ++i)
		{
			const float frac = static_cast<float>(i) / static_cast<float>(kTicks - 1);
			const float boxCoord = -1.0f + (2.0f * frac);
			drawTick({ boxCoord, -1.12f, -1.04f }, _axes._xLim.min + (_axes._xLim.Span() * static_cast<double>(frac)));
			drawTick({ 1.12f, boxCoord, -1.04f }, _axes._yLim.min + (_axes._yLim.Span() * static_cast<double>(frac)));
			drawTick({ -1.12f, -1.12f, boxCoord }, _axes._zLim.min + (_axes._zLim.Span() * static_cast<double>(frac)));
		}

		// ---- Interactive 3D Data Cursor / Hover Picking ----
		if (_opts.enableDataCursor && ImGui::IsItemHovered() && !ImGui::IsMouseDragging(ImGuiMouseButton_Left) && !ImGui::IsMouseDragging(ImGuiMouseButton_Middle) && !ImGui::IsMouseDragging(ImGuiMouseButton_Right))
		{
			const ImVec2 mouse = ImGui::GetIO().MousePos;
			bool hasPick = false;
			float bestDistSq = 18.0f * 18.0f;
			Vec3 pickedData {};
			Vec2 pickedScreen {};

			const auto testPoint = [&](const Vec3 dataPt, const Vec3 boxPt) noexcept
			{
				Vec2 sc {};
				if (_camera.ProjectToScreen(boxPt, vpMin, vpSize, sc))
				{
					const float dx = sc.x - mouse.x;
					const float dy = sc.y - mouse.y;
					const float d2 = (dx * dx) + (dy * dy);
					if (d2 < bestDistSq)
					{
						bestDistSq = d2;
						pickedData = dataPt;
						pickedScreen = sc;
						hasPick = true;
					}
				}
			};

			for (const auto& curve : _axes._curves)
			{
				const std::size_t step = std::max<std::size_t>(1, curve.points.size() / 400U);
				for (std::size_t i = 0; i < curve.points.size(); i += step)
				{
					testPoint(curve.points[i], MapToBox(curve.points[i], _axes._xLim, _axes._yLim, _axes._zLim));
				}
			}
			for (const auto& s : _axes._surfs)
			{
				if (!s.isGlZeroCopy && s.rows >= 2 && s.cols >= 2 && s.hostFloats.size() >= s.rows * s.cols)
				{
					const std::size_t rStep = std::max<std::size_t>(1, s.rows / 24U);
					const std::size_t cStep = std::max<std::size_t>(1, s.cols / 24U);
					for (std::size_t r = 0; r < s.rows; r += rStep)
					{
						const double fy = static_cast<double>(r) / static_cast<double>(s.rows - 1);
						const double yVal = s.opts.domainY.min + (s.opts.domainY.Span() * fy);
						for (std::size_t c = 0; c < s.cols; c += cStep)
						{
							const double fx = static_cast<double>(c) / static_cast<double>(s.cols - 1);
							const double xVal = s.opts.domainX.min + (s.opts.domainX.Span() * fx);
							const float zVal = s.hostFloats[(r * s.cols) + c];
							const Vec3 dp { static_cast<float>(xVal), static_cast<float>(yVal), zVal };
							testPoint(dp, MapToBox(dp, _axes._xLim, _axes._yLim, _axes._zLim));
						}
					}
				}
			}
			for (const auto& wf : _axes._waterfalls)
			{
				const std::size_t stride = std::max<std::size_t>(1, wf.opts.rowStride);
				const std::size_t cStep = std::max<std::size_t>(1, wf.cols / 24U);
				for (std::size_t r = 0; r < wf.rows; r += stride)
				{
					const double yVal = wf.opts.domainY.min + (wf.opts.domainY.Span() * static_cast<double>(r) / static_cast<double>(wf.rows - 1));
					for (std::size_t c = 0; c < wf.cols; c += cStep)
					{
						const double xVal = wf.opts.domainX.min + (wf.opts.domainX.Span() * static_cast<double>(c) / static_cast<double>(wf.cols - 1));
						const Vec3 dp { static_cast<float>(xVal), static_cast<float>(yVal), wf.values[(r * wf.cols) + c] };
						testPoint(dp, MapToBox(dp, _axes._xLim, _axes._yLim, _axes._zLim));
					}
				}
			}
			for (const auto& b3 : _axes._bars3)
			{
				for (std::size_t r = 0; r < b3.rows; ++r)
				{
					for (std::size_t c = 0; c < b3.cols; ++c)
					{
						const Vec3 dp { static_cast<float>(c) + 0.5f, static_cast<float>(r) + 0.5f, b3.values[(r * b3.cols) + c] };
						testPoint(dp, MapToBox(dp, _axes._xLim, _axes._yLim, _axes._zLim));
					}
				}
			}

			if (hasPick)
			{
				dl->AddCircle(ImVec2(pickedScreen.x, pickedScreen.y), 5.5f, Color4::Yellow().ToU32(), 16, 2.0f);
				std::array<char, 96> tip {};
				std::snprintf(tip.data(), tip.size(), "X: %.3g  Y: %.3g  Z: %.3g",
							  static_cast<double>(pickedData.x), static_cast<double>(pickedData.y), static_cast<double>(pickedData.z));
				const ImVec2 txtSz = ImGui::CalcTextSize(tip.data());
				const ImVec2 boxMin(pickedScreen.x + 10.0f, pickedScreen.y - txtSz.y - 10.0f);
				const ImVec2 boxMax(boxMin.x + txtSz.x + 10.0f, boxMin.y + txtSz.y + 6.0f);
				dl->AddRectFilled(boxMin, boxMax, Color4::Black(0.82f).ToU32(), 4.0f);
				dl->AddRect(boxMin, boxMax, Color4::Yellow(0.9f).ToU32(), 4.0f);
				dl->AddText(ImVec2(boxMin.x + 5.0f, boxMin.y + 3.0f), Color4::White().ToU32(), tip.data());
			}
		}

		if (_opts.showColorbar)
		{
			ImGui::SameLine();
			Colorbar("##cb3d_" + _id, _axes._zLim.min, _axes._zLim.max, _opts.colormap, { 70.0f, height });
		}
	}
}	 // namespace ImVis
