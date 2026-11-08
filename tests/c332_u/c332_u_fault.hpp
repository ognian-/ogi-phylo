#pragma once
#include <stdint.h>
namespace u332::fault {
void begin(uint64_t ordinal);
uint64_t end();
uint64_t calls();
uint64_t size_at(uint64_t ordinal);
void arm_worker_mask();
void disarm_worker_mask();
uint64_t mask_hits();
}
