#pragma once
#include <stdint.h>
namespace u333::fault {
enum class kind { allocation, share };
void begin(kind,uint64_t ordinal=0) noexcept;
uint64_t end() noexcept;
uint64_t calls() noexcept;
uint64_t request(uint64_t ordinal) noexcept;
}
