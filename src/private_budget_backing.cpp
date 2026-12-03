#include <larch3/base.hpp>

namespace matsen::budget_detail {

void* try_allocate_backing(size_t bytes) noexcept {
  return malloc(bytes);
}

void release_backing(void* data) noexcept {
  free(data);
}

}  // namespace matsen::budget_detail
