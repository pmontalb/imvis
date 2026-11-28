#include "ImVis/Plot3D/Camera3D.h"

#include <algorithm>
#include <cmath>

namespace ImVis
{
	namespace
	{
		inline constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
	}	 // namespace

	void Camera3D::Orbit(const float deltaAzDeg, const float deltaElDeg) noexcept
	{
		azimuthDeg -= deltaAzDeg;
		elevationDeg = std::clamp(elevationDeg + deltaElDeg, -89.0f, 89.0f);
	}

	void Camera3D::Zoom(const float scrollDelta) noexcept
	{
		const float factor = std::pow(0.88f, scrollDelta);
		distance = std::clamp(distance * factor, 0.4f, 40.0f);
	}

	void Camera3D::Pan(const float deltaX, const float deltaY) noexcept
	{
		const Vec3 eye = EyePosition();
		const Vec3 forward = (target - eye).Normalized();
		const Vec3 right = Vec3::Cross(forward, Vec3 { 0.0f, 0.0f, 1.0f }).Normalized();
		const Vec3 up = Vec3::Cross(right, forward).Normalized();
		const float scale = distance * 0.002f;
		target = target - (right * (deltaX * scale)) + (up * (deltaY * scale));
	}

	void Camera3D::Reset() noexcept
	{
		*this = MatlabDefault();
	}

	Vec3 Camera3D::EyePosition() const noexcept
	{
		// MATLAB convention: Z is up; azimuth rotates around Z starting from -Y
		const float az = azimuthDeg * kDegToRad;
		const float el = elevationDeg * kDegToRad;
		const float cosEl = std::cos(el);
		const float x = distance * cosEl * std::sin(az);
		const float y = -distance * cosEl * std::cos(az);
		const float z = distance * std::sin(el);
		return target + Vec3 { x, y, z };
	}

	Mat4 Camera3D::ViewMatrix() const noexcept
	{
		return Mat4::LookAt(EyePosition(), target, Vec3 { 0.0f, 0.0f, 1.0f });
	}

	Mat4 Camera3D::ProjectionMatrix(const float aspect) const noexcept
	{
		const float safeAspect = aspect > 1e-4f ? aspect : 1.0f;
		if (orthographic)
		{
			const float halfH = distance * 0.45f;
			const float halfW = halfH * safeAspect;
			return Mat4::Ortho(-halfW, halfW, -halfH, halfH, -50.0f, 50.0f);
		}
		return Mat4::Perspective(fovDeg * kDegToRad, safeAspect, 0.05f, 100.0f);
	}

	Mat4 Camera3D::ViewProjectionMatrix(const float aspect) const noexcept
	{
		return ProjectionMatrix(aspect) * ViewMatrix();
	}

	bool Camera3D::ProjectToScreen(const Vec3 worldPos, const Vec2 viewportMin, const Vec2 viewportSize, Vec2& outScreenPos) const noexcept
	{
		if (viewportSize.x <= 1.0f || viewportSize.y <= 1.0f)
		{
			return false;
		}
		const Mat4 vp = ViewProjectionMatrix(viewportSize.x / viewportSize.y);
		const Vec4 clip = vp * Vec4 { worldPos.x, worldPos.y, worldPos.z, 1.0f };
		if (clip.w <= 1e-6f)
		{
			return false;
		}
		const float ndcX = clip.x / clip.w;
		const float ndcY = clip.y / clip.w;
		outScreenPos.x = viewportMin.x + ((ndcX * 0.5f + 0.5f) * viewportSize.x);
		outScreenPos.y = viewportMin.y + ((0.5f - (ndcY * 0.5f)) * viewportSize.y);
		return true;
	}
}	 // namespace ImVis
