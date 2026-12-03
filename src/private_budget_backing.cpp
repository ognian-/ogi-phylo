#include <ogi_phylo/base.hpp>

namespace ogi_phylo::budget_detail {

void* try_allocate_backing(size_t bytes) noexcept {
  return malloc(bytes);
}

void release_backing(void* data) noexcept {
  free(data);
}

}  // namespace ogi_phylo::budget_detail
