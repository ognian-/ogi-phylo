#pragma once
#include <stddef.h>
namespace app385_fault {void begin(size_t ordinal=0,void(*hook)()=nullptr) noexcept;size_t finish() noexcept;bool hit() noexcept;}
