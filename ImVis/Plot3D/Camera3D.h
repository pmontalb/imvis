#pragma once

#include "ImVis/Core/Types.h"

namespace ImVis
{
	class Camera3D
	{
	public:
		float azimuthDeg = -37.5f;
		float elevationDeg = 30.0f;
		float distance = 3.2f;
		float fovDeg = 40.0f;
		Vec3 target { 0.0f, 0.0f, 0.0f };
		bool orthographic = false;

		[[nodiscard]] static constexpr Camera3D MatlabDefault() noexcept
		{
			return {};
		}

		[[nodiscard]] static constexpr Camera3D View(const float azDeg, const float elDeg, const float dist = 3.2f) noexcept
		{
			Camera3D cam {};
			cam.azimuthDeg = azDeg;
			cam.elevationDeg = elDeg;
			cam.distance = dist;
			return cam;
		}

		void Orbit(float deltaAzDeg, float deltaElDeg) noexcept;
		void Zoom(float scrollDelta) noexcept;
		void Pan(float deltaX, float deltaY) noexcept;
		void Reset() noexcept;

		[[nodiscard]] Vec3 EyePosition() const noexcept;
		[[nodiscard]] Mat4 ViewMatrix() const noexcept;
		[[nodiscard]] Mat4 ProjectionMatrix(float aspect) const noexcept;
		[[nodiscard]] Mat4 ViewProjectionMatrix(float aspect) const noexcept;

		// Project a 3D world point to 2D pixel coordinates within a viewport rect
		[[nodiscard]] bool ProjectToScreen(Vec3 worldPos, Vec2 viewportMin, Vec2 viewportSize, Vec2& outScreenPos) const noexcept;
	};
}	 // namespace ImVis
