#include "Code.h"
#include <Windows.h>
#include <cstring>

namespace Code
{
	namespace
	{
		constexpr uint8_t UnwindFlagChainInfo = 0x4;
		constexpr int MaxUnwindChain = 32;
		constexpr size_t JmpRel8Length = 2;
		constexpr size_t RexJmpRipLength = 7;
		constexpr size_t RexJmpRipDisp = 3;
	}

	uint8_t* ResolveRelative(uint8_t* instruction, size_t dispOffset, size_t instructionLength)
	{
		int32_t disp = 0;
		std::memcpy(&disp, instruction + dispOffset, sizeof(disp));
		return instruction + instructionLength + disp;
	}

	uint8_t* ResolveRel32(uint8_t* instruction)
	{
		return ResolveRelative(instruction, Rel32Disp, Rel32Length);
	}

	uint8_t* FollowJumps(uint8_t* address, int maxDepth)
	{
		for (int depth = 0; address && depth < maxDepth; ++depth)
		{
			if (address[0] == JmpRel32)
				address = ResolveRel32(address);
			else if (address[0] == JmpRel8)
				address = address + JmpRel8Length + static_cast<int8_t>(address[1]);
			else if (address[0] == Group5 && address[1] == ModRMRipDisp32Jmp)
				address = *reinterpret_cast<uint8_t**>(ResolveRelative(address, JmpRipDisp, JmpRipLength));
			else if (address[0] == RexW && address[1] == Group5 && address[2] == ModRMRipDisp32Jmp)
				address = *reinterpret_cast<uint8_t**>(ResolveRelative(address, RexJmpRipDisp, RexJmpRipLength));
			else
				break;
		}
		return address;
	}

	std::vector<BranchReference> FindBranchReferences(std::span<uint8_t> bytes, std::span<uint8_t* const> targets)
	{
		std::vector<BranchReference> results;
		if (bytes.size() < Rel32Length || targets.empty())
			return results;

		uint8_t* const begin = bytes.data();
		const size_t last = bytes.size() - Rel32Length;
		for (size_t i = 0; i <= last; ++i)
		{
			const uint8_t opcode = begin[i];
			if (opcode != CallRel32 && opcode != JmpRel32)
				continue;

			uint8_t* const target = ResolveRel32(begin + i);
			for (const auto candidate : targets)
			{
				if (target == candidate)
				{
					results.push_back({ begin + i, candidate, opcode == CallRel32 });
					break;
				}
			}
		}

		return results;
	}

	uint8_t* GetFunctionStart(uint8_t* address)
	{
		DWORD64 imageBase = 0;
		auto entry = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(address), &imageBase, nullptr);
		if (!entry)
			return nullptr;

		for (int i = 0; i < MaxUnwindChain; ++i)
		{
			const auto unwindInfo = reinterpret_cast<uint8_t*>(imageBase + entry->UnwindData);
			const uint8_t flags = unwindInfo[0] >> 3;
			if (!(flags & UnwindFlagChainInfo))
				break;

			const uint8_t codeCount = unwindInfo[2];
			const auto chained = unwindInfo + 4 + ((codeCount + 1) & ~1) * sizeof(uint16_t);
			entry = reinterpret_cast<PRUNTIME_FUNCTION>(chained);
		}

		return reinterpret_cast<uint8_t*>(imageBase + entry->BeginAddress);
	}

	void WriteAbsoluteJump(uint8_t* destination, const void* target)
	{
		destination[0] = Group5;
		destination[1] = ModRMRipDisp32Jmp;
		std::memset(destination + JmpRipDisp, 0, sizeof(int32_t));
		const auto address = reinterpret_cast<uint64_t>(target);
		std::memcpy(destination + JmpRipLength, &address, sizeof(address));
	}
}
