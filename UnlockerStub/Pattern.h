#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace Pattern
{
	std::vector<uint8_t*> ScanAll(std::span<uint8_t> bytes, const char* pattern);
}
