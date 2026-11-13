#pragma once
#include <stddef.h>
namespace app380_fault {
void begin(size_t fail_at=0,void(*hook)()=nullptr) noexcept;
size_t finish() noexcept;
bool hit() noexcept;
}
