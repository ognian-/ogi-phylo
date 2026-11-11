#pragma once
#include <stddef.h>
#include <stdint.h>
namespace ogi_phylo { class memory_budget; }
namespace u342::fault {
// Serial libc seams using the completed U339 original pattern. Target0 observes;
// a positive target refuses that malloc/calloc/realloc; deny refuses all.
void begin(uint64_t target=0,bool deny=false,const ogi_phylo::memory_budget* memory=nullptr) noexcept;
uint64_t end() noexcept;
uint64_t calls() noexcept;
size_t request(uint64_t ordinal) noexcept;
uint64_t current_at(uint64_t ordinal) noexcept;
}
