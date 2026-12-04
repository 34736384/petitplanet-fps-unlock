#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace Code
{
	constexpr uint8_t CallRel32 = 0xE8;
	constexpr uint8_t JmpRel32 = 0xE9;
	constexpr uint8_t JmpRel8 = 0xEB;
	constexpr uint8_t RexW = 0x48;
	constexpr uint8_t Group5 = 0xFF;
	constexpr uint8_t ModRMRipDisp32Jmp = 0x25;

	constexpr size_t Rel32Length = 5;
	constexpr size_t Rel32Disp = 1;
	constexpr size_t JmpRipLength = 6;
	constexpr size_t JmpRipDisp = 2;
	constexpr size_t AbsoluteJumpSize = JmpRipLength + sizeof(uint64_t);

	struct BranchReference
	{
		uint8_t* Address;
		uint8_t* Target;
		bool IsCall;
	};

	uint8_t* ResolveRelative(uint8_t* instruction, size_t dispOffset, size_t instructionLength);
	uint8_t* ResolveRel32(uint8_t* instruction);
	uint8_t* FollowJumps(uint8_t* address, int maxDepth = 8);
	std::vector<BranchReference> FindBranchReferences(std::span<uint8_t> bytes, std::span<uint8_t* const> targets);
	uint8_t* GetFunctionStart(uint8_t* address);
	void WriteAbsoluteJump(uint8_t* destination, const void* target);
}
