#pragma once
#include <ogi/coro/stop_token.hpp>
#include <stdint.h>
#include <stddef.h>

namespace app368_io {
enum class fault { none, short_writes, write_error, read_close_error, cancel_after_map, cancel_after_write };
struct io_observation {
  uint64_t writes{},written{},interrupts{},partials{},maps{},unmaps{},map_bytes{},closes{};
  uint64_t active_mappings{};bool triggered{};
};
void arm(fault,const char* archive=nullptr,ogi::stop_source* cancellation=nullptr);
io_observation disarm();
struct allocation_observation {uint64_t attempts{},rejected{};};
void reject_allocation(uint64_t ordinal);
allocation_observation finish_allocation();
} // namespace app368_io
