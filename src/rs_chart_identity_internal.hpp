#pragma once
#include <ogi_phylo/rs_fold.hpp>

namespace ogi_phylo::rs_chart_identity_detail {
// One small compiled scientific schema seam. Bindings are synchronous and
// preserve their local phase-before-I/O/error/measurement policies.
struct codec {
  void* context{};error* problem{};
  bool (*number)(void*,uint64_t&) noexcept{};
  bool (*same)(void*,uint64_t) noexcept{};
  bool (*bytes)(void*,byte_view) noexcept{};
  bool (*named)(void*,byte_view) noexcept{};
  bool (*take)(void*,uint64_t) noexcept{};
  bool (*complete)(void*) noexcept{};
};
bool snapshot(codec,const rs_fold* const*,size_t,uint64_t*) noexcept;
}
