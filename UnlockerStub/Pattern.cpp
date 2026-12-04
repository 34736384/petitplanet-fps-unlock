#include "Pattern.h"
#include <intrin.h>
#include <cstdlib>
#include <cstring>

namespace Pattern
{
	namespace
	{
		constexpr size_t ChunkSize = sizeof(__m128i);

		struct Parsed
		{
			std::vector<uint8_t> Bytes;
			std::vector<bool> Mask;
		};

		Parsed Parse(const char* pattern)
		{
			Parsed result;
			const char* current = pattern;
			while (*current)
			{
				if (*current == ' ')
				{
					++current;
					continue;
				}

				if (*current == '?')
				{
					result.Bytes.push_back(0);
					result.Mask.push_back(false);
					++current;
					if (*current == '?')
						++current;
					continue;
				}

				char* endPtr = nullptr;
				const auto converted = std::strtoul(current, &endPtr, 16);
				if (endPtr == current)
				{
					++current;
					continue;
				}

				result.Bytes.push_back(static_cast<uint8_t>(converted));
				result.Mask.push_back(true);
				current = endPtr;
			}
			return result;
		}

		bool MatchScalar(const uint8_t* data, const Parsed& pattern)
		{
			for (size_t i = 0; i < pattern.Bytes.size(); ++i)
			{
				if (pattern.Mask[i] && data[i] != pattern.Bytes[i])
					return false;
			}
			return true;
		}
	}

	std::vector<uint8_t*> ScanAll(std::span<uint8_t> bytes, const char* pattern)
	{
		std::vector<uint8_t*> results;

		const auto parsed = Parse(pattern);
		const auto patternSize = parsed.Bytes.size();
		if (patternSize == 0 || bytes.size() < patternSize)
			return results;

		const size_t chunkCount = (patternSize + ChunkSize - 1) / ChunkSize;
		const size_t paddedSize = chunkCount * ChunkSize;

		auto paddedBytes = parsed.Bytes;
		paddedBytes.resize(paddedSize, 0);

		std::vector<int32_t> chunkMasks(chunkCount, 0);
		for (size_t i = 0; i < patternSize; ++i)
		{
			if (parsed.Mask[i])
				chunkMasks[i / ChunkSize] |= 1 << (i % ChunkSize);
		}

		const auto data = bytes.data();
		const auto lastStart = data + bytes.size() - patternSize;
		const auto simdEnd = bytes.size() >= paddedSize ? data + bytes.size() - paddedSize : data - 1;

		const bool firstIsFixed = parsed.Mask[0];
		const uint8_t firstByte = parsed.Bytes[0];
		const __m128i firstChunk = _mm_loadu_si128(reinterpret_cast<const __m128i*>(paddedBytes.data()));

		for (auto p = data; p <= lastStart; ++p)
		{
			if (firstIsFixed)
			{
				p = static_cast<uint8_t*>(std::memchr(p, firstByte, static_cast<size_t>(lastStart - p) + 1));
				if (!p)
					break;
			}

			if (p > simdEnd)
			{
				if (MatchScalar(p, parsed))
					results.push_back(p);
				continue;
			}

			auto cmp = _mm_cmpeq_epi8(firstChunk, _mm_loadu_si128(reinterpret_cast<const __m128i*>(p)));
			if ((_mm_movemask_epi8(cmp) & chunkMasks[0]) != chunkMasks[0])
				continue;

			bool found = true;
			for (size_t i = 1; i < chunkCount; ++i)
			{
				const auto dataChunk = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + i * ChunkSize));
				const auto patternChunk = _mm_loadu_si128(reinterpret_cast<const __m128i*>(paddedBytes.data() + i * ChunkSize));
				cmp = _mm_cmpeq_epi8(dataChunk, patternChunk);
				if ((_mm_movemask_epi8(cmp) & chunkMasks[i]) != chunkMasks[i])
				{
					found = false;
					break;
				}
			}

			if (found)
				results.push_back(p);
		}

		return results;
	}
}
