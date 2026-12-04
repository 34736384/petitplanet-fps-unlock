#include "EntryHook.h"
#include <Windows.h>
#include <cstring>
#include "Code.h"
#include "Memory.h"

namespace
{
	constexpr size_t ThunkPageSize = 0x1000;
}

bool EntryHook::Create(uint8_t* target, const void* detour)
{
	m_Thunk = Memory::AllocateNearPage(target, ThunkPageSize, PAGE_READWRITE);
	if (!m_Thunk)
		return false;

	Code::WriteAbsoluteJump(m_Thunk, detour);

	DWORD oldProtect = 0;
	VirtualProtect(m_Thunk, ThunkPageSize, PAGE_EXECUTE_READ, &oldProtect);

	m_Target = target;
	std::memcpy(&m_OriginalEntry, target, sizeof(m_OriginalEntry));
	return true;
}

void EntryHook::Install()
{
	uint8_t entry[sizeof(uint64_t)]{};
	std::memcpy(entry, &m_OriginalEntry, sizeof(entry));
	entry[0] = Code::JmpRel32;
	const auto disp = static_cast<int32_t>(m_Thunk - (m_Target + Code::Rel32Length));
	std::memcpy(entry + Code::Rel32Disp, &disp, sizeof(disp));

	uint64_t value = 0;
	std::memcpy(&value, entry, sizeof(value));
	WriteEntry(value);
}

void EntryHook::Uninstall()
{
	WriteEntry(m_OriginalEntry);
}

void EntryHook::WriteEntry(uint64_t value)
{
	DWORD oldProtect = 0;
	VirtualProtect(m_Target, sizeof(value), PAGE_EXECUTE_READWRITE, &oldProtect);
	if (reinterpret_cast<uintptr_t>(m_Target) % sizeof(value) == 0)
		InterlockedExchange64(reinterpret_cast<volatile LONG64*>(m_Target), static_cast<LONG64>(value));
	else
		std::memcpy(m_Target, &value, sizeof(value));
	VirtualProtect(m_Target, sizeof(value), oldProtect, &oldProtect);
}
