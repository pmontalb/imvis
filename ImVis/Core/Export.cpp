#include "ImVis/Core/Export.h"
#include "ImVis/Gpu/GlLoader.h"

#include <array>
#include <cstddef>
#include <fstream>
#include <vector>

namespace ImVis
{
	namespace
	{
		void AppendBe32(std::vector<std::uint8_t>& out, const std::uint32_t v)
		{
			const std::array<std::uint8_t, 4> bytes {
				static_cast<std::uint8_t>((v >> 24U) & 0xFFU),
				static_cast<std::uint8_t>((v >> 16U) & 0xFFU),
				static_cast<std::uint8_t>((v >> 8U) & 0xFFU),
				static_cast<std::uint8_t>(v & 0xFFU)
			};
			out.insert(out.end(), bytes.begin(), bytes.end());
		}

		[[nodiscard]] std::uint32_t ComputeCrc32(const std::span<const std::uint8_t> data) noexcept
		{
			std::uint32_t crc = 0xFFFFFFFFU;
			for (const std::uint8_t byte : data)
			{
				crc ^= static_cast<std::uint32_t>(byte);
				for (int bit = 0; bit < 8; ++bit)
				{
					const std::uint32_t mask = (crc & 1U) != 0U ? 0xEDB88320U : 0U;
					crc = (crc >> 1U) ^ mask;
				}
			}
			return ~crc;
		}

		[[nodiscard]] std::uint32_t ComputeAdler32(const std::span<const std::uint8_t> data) noexcept
		{
			std::uint32_t a = 1;
			std::uint32_t b = 0;
			constexpr std::uint32_t kMod = 65521U;
			for (const std::uint8_t byte : data)
			{
				a = (a + byte) % kMod;
				b = (b + a) % kMod;
			}
			return (b << 16U) | a;
		}

		void AppendChunk(std::vector<std::uint8_t>& out, const std::array<char, 4>& type, const std::span<const std::uint8_t> payload)
		{
			std::vector<std::uint8_t> block;
			block.reserve(payload.size() + 12U);
			AppendBe32(block, static_cast<std::uint32_t>(payload.size()));
			const std::size_t crcStart = block.size();
			for (const char c : type)
			{
				block.push_back(static_cast<std::uint8_t>(c));
			}
			block.insert(block.end(), payload.begin(), payload.end());
			const std::uint32_t crc = ComputeCrc32(std::span<const std::uint8_t>(block.data() + crcStart, block.size() - crcStart));
			AppendBe32(block, crc);
			out.insert(out.end(), block.begin(), block.end());
		}
	}	 // namespace

	bool WritePngRgba(const std::filesystem::path& path, const int width, const int height, const std::span<const std::uint8_t> rgbaPixels)
	{
		if (width <= 0 || height <= 0)
		{
			return false;
		}
		const auto w = static_cast<std::size_t>(width);
		const auto h = static_cast<std::size_t>(height);
		if (rgbaPixels.size() < w * h * 4U)
		{
			return false;
		}

		// Build raw filtered scanlines (filter type 0 = None per row)
		const std::size_t rowBytes = (w * 4U) + 1U;
		std::vector<std::uint8_t> raw(rowBytes * h);
		for (std::size_t y = 0; y < h; ++y)
		{
			raw[y * rowBytes] = 0U;
			const std::size_t srcOff = y * w * 4U;
			const std::size_t dstOff = (y * rowBytes) + 1U;
			for (std::size_t x = 0; x < w * 4U; ++x)
			{
				raw[dstOff + x] = rgbaPixels[srcOff + x];
			}
		}

		// Wrap raw scanlines in valid RFC 1950 zlib stream using stored (uncompressed) DEFLATE blocks
		std::vector<std::uint8_t> zlibStream;
		zlibStream.reserve(raw.size() + (raw.size() / 65535U) * 5U + 16U);
		zlibStream.push_back(0x78U); // CMF: deflate, 32K window
		zlibStream.push_back(0x01U); // FLG: no dict, check bits valid (0x7801 % 31 == 0)

		std::size_t offset = 0;
		while (offset < raw.size())
		{
			const std::size_t chunkLen = std::min<std::size_t>(65535U, raw.size() - offset);
			const bool isFinal = (offset + chunkLen) >= raw.size();
			zlibStream.push_back(isFinal ? 0x01U : 0x00U);
			const auto len16 = static_cast<std::uint16_t>(chunkLen);
			const auto nlen16 = static_cast<std::uint16_t>(~len16);
			zlibStream.push_back(static_cast<std::uint8_t>(len16 & 0xFFU));
			zlibStream.push_back(static_cast<std::uint8_t>((len16 >> 8U) & 0xFFU));
			zlibStream.push_back(static_cast<std::uint8_t>(nlen16 & 0xFFU));
			zlibStream.push_back(static_cast<std::uint8_t>((nlen16 >> 8U) & 0xFFU));
			zlibStream.insert(zlibStream.end(), raw.begin() + static_cast<std::ptrdiff_t>(offset),
							  raw.begin() + static_cast<std::ptrdiff_t>(offset + chunkLen));
			offset += chunkLen;
		}
		AppendBe32(zlibStream, ComputeAdler32(raw));

		// Assemble PNG file
		std::vector<std::uint8_t> png;
		png.reserve(zlibStream.size() + 64U);
		static constexpr std::array<std::uint8_t, 8> kSig { 0x89U, 'P', 'N', 'G', 0x0DU, 0x0AU, 0x1AU, 0x0AU };
		png.insert(png.end(), kSig.begin(), kSig.end());

		std::vector<std::uint8_t> ihdr;
		ihdr.reserve(13);
		AppendBe32(ihdr, static_cast<std::uint32_t>(w));
		AppendBe32(ihdr, static_cast<std::uint32_t>(h));
		ihdr.push_back(8U); // bit depth
		ihdr.push_back(6U); // color type RGBA
		ihdr.push_back(0U); // compression
		ihdr.push_back(0U); // filter
		ihdr.push_back(0U); // interlace
		AppendChunk(png, { 'I', 'H', 'D', 'R' }, ihdr);
		AppendChunk(png, { 'I', 'D', 'A', 'T' }, zlibStream);
		AppendChunk(png, { 'I', 'E', 'N', 'D' }, {});

		std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
		if (!ofs.is_open())
		{
			return false;
		}
		// Writing raw bytes to std::ofstream requires const char* pointer.
		// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
		ofs.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
		return ofs.good();
	}

	bool SaveFig(const std::filesystem::path& path, const int x, const int y, const int width, const int height)
	{
		if (!Gpu::IsGlLoaded() || Gpu::Gl().ReadPixels == nullptr || width <= 0 || height <= 0)
		{
			return false;
		}
		const auto w = static_cast<std::size_t>(width);
		const auto h = static_cast<std::size_t>(height);
		std::vector<std::uint8_t> bottomUp(w * h * 4U);
		Gpu::Gl().ReadPixels(x, y, width, height, Gpu::GlRgba, Gpu::GlUnsignedByte, bottomUp.data());

		// Flip vertically from OpenGL bottom-left origin to PNG top-left origin
		std::vector<std::uint8_t> topDown(w * h * 4U);
		const std::size_t rowBytes = w * 4U;
		for (std::size_t row = 0; row < h; ++row)
		{
			const std::size_t srcRow = (h - 1U - row) * rowBytes;
			const std::size_t dstRow = row * rowBytes;
			for (std::size_t b = 0; b < rowBytes; ++b)
			{
				topDown[dstRow + b] = bottomUp[srcRow + b];
			}
		}
		return WritePngRgba(path, width, height, topDown);
	}

	bool SaveFig(const std::filesystem::path& path, const int width, const int height)
	{
		return SaveFig(path, 0, 0, width, height);
	}
}	 // namespace ImVis
