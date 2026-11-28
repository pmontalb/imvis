#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#if defined(__clang__) && defined(__has_cpp_attribute)
	#if __has_cpp_attribute(clang::lifetimebound)
		#define IMVIS_LIFETIMEBOUND [[clang::lifetimebound]]
	#else
		#define IMVIS_LIFETIMEBOUND
	#endif
#else
	#define IMVIS_LIFETIMEBOUND
#endif

namespace ImVis
{
	struct Vec2
	{
		float x = 0.0f;
		float y = 0.0f;

		[[nodiscard]] constexpr Vec2 operator+(const Vec2 rhs) const noexcept { return { x + rhs.x, y + rhs.y }; }
		[[nodiscard]] constexpr Vec2 operator-(const Vec2 rhs) const noexcept { return { x - rhs.x, y - rhs.y }; }
		[[nodiscard]] constexpr Vec2 operator*(const float s) const noexcept { return { x * s, y * s }; }
	};

	struct Vec3
	{
		float x = 0.0f;
		float y = 0.0f;
		float z = 0.0f;

		[[nodiscard]] constexpr Vec3 operator+(const Vec3 rhs) const noexcept { return { x + rhs.x, y + rhs.y, z + rhs.z }; }
		[[nodiscard]] constexpr Vec3 operator-(const Vec3 rhs) const noexcept { return { x - rhs.x, y - rhs.y, z - rhs.z }; }
		[[nodiscard]] constexpr Vec3 operator*(const float s) const noexcept { return { x * s, y * s, z * s }; }
		[[nodiscard]] constexpr Vec3 operator-() const noexcept { return { -x, -y, -z }; }

		[[nodiscard]] static constexpr float Dot(const Vec3 a, const Vec3 b) noexcept
		{
			return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);
		}

		[[nodiscard]] static constexpr Vec3 Cross(const Vec3 a, const Vec3 b) noexcept
		{
			return {
				(a.y * b.z) - (a.z * b.y),
				(a.z * b.x) - (a.x * b.z),
				(a.x * b.y) - (a.y * b.x)
			};
		}

		[[nodiscard]] float Length() const noexcept
		{
			return std::sqrt(Dot(*this, *this));
		}

		[[nodiscard]] Vec3 Normalized() const noexcept
		{
			const float len = Length();
			if (len <= 1e-12f)
			{
				return { 0.0f, 0.0f, 0.0f };
			}
			return (*this) * (1.0f / len);
		}
	};

	struct Vec4
	{
		float x = 0.0f;
		float y = 0.0f;
		float z = 0.0f;
		float w = 0.0f;
	};

	// Column-major 4x4 matrix matching OpenGL conventions
	struct Mat4
	{
		std::array<float, 16> m {
			1.0f, 0.0f, 0.0f, 0.0f,
			0.0f, 1.0f, 0.0f, 0.0f,
			0.0f, 0.0f, 1.0f, 0.0f,
			0.0f, 0.0f, 0.0f, 1.0f
		};

		[[nodiscard]] static constexpr Mat4 Identity() noexcept { return {}; }

		[[nodiscard]] constexpr float& At(const std::size_t row, const std::size_t col) noexcept IMVIS_LIFETIMEBOUND
		{
			return m[(col * 4) + row];
		}

		[[nodiscard]] constexpr float At(const std::size_t row, const std::size_t col) const noexcept
		{
			return m[(col * 4) + row];
		}

		[[nodiscard]] constexpr Mat4 operator*(const Mat4& rhs) const noexcept
		{
			Mat4 res {};
			for (std::size_t c = 0; c < 4; ++c)
			{
				for (std::size_t r = 0; r < 4; ++r)
				{
					res.At(r, c) = (At(r, 0) * rhs.At(0, c))
								 + (At(r, 1) * rhs.At(1, c))
								 + (At(r, 2) * rhs.At(2, c))
								 + (At(r, 3) * rhs.At(3, c));
				}
			}
			return res;
		}

		[[nodiscard]] constexpr Vec4 operator*(const Vec4 v) const noexcept
		{
			return {
				(At(0, 0) * v.x) + (At(0, 1) * v.y) + (At(0, 2) * v.z) + (At(0, 3) * v.w),
				(At(1, 0) * v.x) + (At(1, 1) * v.y) + (At(1, 2) * v.z) + (At(1, 3) * v.w),
				(At(2, 0) * v.x) + (At(2, 1) * v.y) + (At(2, 2) * v.z) + (At(2, 3) * v.w),
				(At(3, 0) * v.x) + (At(3, 1) * v.y) + (At(3, 2) * v.z) + (At(3, 3) * v.w)
			};
		}

		[[nodiscard]] static Mat4 Perspective(const float fovYRadians, const float aspect, const float zNear, const float zFar) noexcept
		{
			const float f = 1.0f / std::tan(fovYRadians * 0.5f);
			Mat4 res {};
			res.m.fill(0.0f);
			res.At(0, 0) = f / aspect;
			res.At(1, 1) = f;
			res.At(2, 2) = (zFar + zNear) / (zNear - zFar);
			res.At(3, 2) = -1.0f;
			res.At(2, 3) = (2.0f * zFar * zNear) / (zNear - zFar);
			return res;
		}

		[[nodiscard]] static constexpr Mat4 Ortho(const float left, const float right, const float bottom, const float top, const float zNear, const float zFar) noexcept
		{
			Mat4 res {};
			res.m.fill(0.0f);
			res.At(0, 0) = 2.0f / (right - left);
			res.At(1, 1) = 2.0f / (top - bottom);
			res.At(2, 2) = -2.0f / (zFar - zNear);
			res.At(0, 3) = -(right + left) / (right - left);
			res.At(1, 3) = -(top + bottom) / (top - bottom);
			res.At(2, 3) = -(zFar + zNear) / (zFar - zNear);
			res.At(3, 3) = 1.0f;
			return res;
		}

		[[nodiscard]] static Mat4 LookAt(const Vec3 eye, const Vec3 center, const Vec3 up) noexcept
		{
			const Vec3 f = (center - eye).Normalized();
			const Vec3 s = Vec3::Cross(f, up).Normalized();
			const Vec3 u = Vec3::Cross(s, f);

			Mat4 res {};
			res.At(0, 0) = s.x;
			res.At(0, 1) = s.y;
			res.At(0, 2) = s.z;
			res.At(1, 0) = u.x;
			res.At(1, 1) = u.y;
			res.At(1, 2) = u.z;
			res.At(2, 0) = -f.x;
			res.At(2, 1) = -f.y;
			res.At(2, 2) = -f.z;
			res.At(0, 3) = -Vec3::Dot(s, eye);
			res.At(1, 3) = -Vec3::Dot(u, eye);
			res.At(2, 3) = Vec3::Dot(f, eye);
			return res;
		}
	};

	struct Color4
	{
		float r = 0.0f;
		float g = 0.0f;
		float b = 0.0f;
		float a = 1.0f;

		[[nodiscard]] static constexpr Color4 Hex(const std::uint32_t rgb, const float alpha = 1.0f) noexcept
		{
			return {
				static_cast<float>((rgb >> 16U) & 0xFFU) / 255.0f,
				static_cast<float>((rgb >> 8U) & 0xFFU) / 255.0f,
				static_cast<float>(rgb & 0xFFU) / 255.0f,
				alpha
			};
		}

		[[nodiscard]] constexpr Color4 WithAlpha(const float alpha) const noexcept { return { r, g, b, alpha }; }

		[[nodiscard]] constexpr std::uint32_t ToU32() const noexcept
		{
			const auto toByte = [](const float v) constexpr noexcept -> std::uint32_t
			{
				const float clamped = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
				return static_cast<std::uint32_t>((clamped * 255.0f) + 0.5f);
			};
			return (toByte(a) << 24U) | (toByte(b) << 16U) | (toByte(g) << 8U) | toByte(r);
		}

		[[nodiscard]] static constexpr Color4 Black(const float alpha = 1.0f) noexcept { return { 0.0f, 0.0f, 0.0f, alpha }; }
		[[nodiscard]] static constexpr Color4 White(const float alpha = 1.0f) noexcept { return { 1.0f, 1.0f, 1.0f, alpha }; }
		[[nodiscard]] static constexpr Color4 Red(const float alpha = 1.0f) noexcept { return Hex(0xD95319U, alpha); }
		[[nodiscard]] static constexpr Color4 Blue(const float alpha = 1.0f) noexcept { return Hex(0x0072BDU, alpha); }
		[[nodiscard]] static constexpr Color4 Green(const float alpha = 1.0f) noexcept { return Hex(0x77AC30U, alpha); }
		[[nodiscard]] static constexpr Color4 Yellow(const float alpha = 1.0f) noexcept { return Hex(0xEDB120U, alpha); }
		[[nodiscard]] static constexpr Color4 Purple(const float alpha = 1.0f) noexcept { return Hex(0x7E2F8EU, alpha); }
		[[nodiscard]] static constexpr Color4 Cyan(const float alpha = 1.0f) noexcept { return Hex(0x4DBEEEU, alpha); }
		[[nodiscard]] static constexpr Color4 Magenta(const float alpha = 1.0f) noexcept { return Hex(0xA2142FU, alpha); }
		[[nodiscard]] static constexpr Color4 Transparent() noexcept { return { 0.0f, 0.0f, 0.0f, 0.0f }; }
	};

	enum class RenderBackend : std::uint8_t
	{
		Auto,
		GpuShader,
		Cpu
	};

	struct RangeD
	{
		double min = 0.0;
		double max = 1.0;

		[[nodiscard]] constexpr double Span() const noexcept { return max - min; }
	};

	template<typename EnumT>
	struct EnableBitmaskOperators : std::false_type
	{
	};

	template<typename EnumT>
		requires EnableBitmaskOperators<EnumT>::value
	[[nodiscard]] constexpr EnumT operator|(const EnumT lhs, const EnumT rhs) noexcept
	{
		using U = std::underlying_type_t<EnumT>;
		return static_cast<EnumT>(static_cast<U>(lhs) | static_cast<U>(rhs));
	}

	template<typename EnumT>
		requires EnableBitmaskOperators<EnumT>::value
	[[nodiscard]] constexpr EnumT operator&(const EnumT lhs, const EnumT rhs) noexcept
	{
		using U = std::underlying_type_t<EnumT>;
		return static_cast<EnumT>(static_cast<U>(lhs) & static_cast<U>(rhs));
	}

	template<typename EnumT>
		requires EnableBitmaskOperators<EnumT>::value
	[[nodiscard]] constexpr bool HasFlag(const EnumT value, const EnumT flag) noexcept
	{
		using U = std::underlying_type_t<EnumT>;
		return (static_cast<U>(value) & static_cast<U>(flag)) != 0;
	}
}	 // namespace ImVis
