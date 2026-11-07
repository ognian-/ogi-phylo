#pragma once
#include <ogi_phylo/rs_context.hpp>
namespace ogi_phylo {
struct rs_context::state {
  uint64_t references{1};memory_budget* memory{};rs_fold carrier{};
  buffer<rs_context_row> rows{};buffer<uint64_t> members{};
  rs_context_metrics metrics{};bool ready{};
  explicit state(memory_budget& owner) noexcept:memory{&owner},rows{owner},members{owner}{}
};
} // namespace ogi_phylo
