#pragma once
#include <ogi/coro/stop_token.hpp>
#include <stddef.h>
namespace ordinary384_fault {
void begin(size_t ordinal=0,ogi::stop_source* cancellation=nullptr) noexcept;
size_t finish() noexcept;
bool hit() noexcept;
}
