#pragma once
#include <cstdint>

class EntryHook
{
public:
	bool Create(uint8_t* target, const void* detour);
	void Install();
	void Uninstall();

	template<typename Fn>
	Fn Target() const { return reinterpret_cast<Fn>(m_Target); }

private:
	void WriteEntry(uint64_t value);

	uint8_t* m_Target = nullptr;
	uint8_t* m_Thunk = nullptr;
	uint64_t m_OriginalEntry = 0;
};
