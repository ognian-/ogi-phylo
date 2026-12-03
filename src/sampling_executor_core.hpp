#pragma once

#include <ogi_phylo/sampling.hpp>
#include <ogi/owned_aligned_region.hpp>
#include <ogi/coro/task_scope.hpp>
#include <ogi/thread_pool.hpp>

namespace ogi_phylo::sampling_executor_detail {
struct job_traits : ogi::planned_io_trait {
  static constexpr ogi::error_kind error_mode = ogi::error_kind::fail_fast;
};
using scope_type = ogi::task_scope<job_traits>;
using pool_type = ogi::thread_pool<>;
inline uint64_t add(uint64_t a, uint64_t b) noexcept {
  return b > __UINT64_MAX__ - a ? __UINT64_MAX__ : a + b;
}
struct runtime_plan {
  ogi::thread_pool_options pool_options{};
  ogi::frame_class_options frame_class{};
  ogi::frame_domain_options frame_options{};
  ogi::resource_requirements pool{}, frames{}, scope{};
  uint64_t pool_payload{}, frame_payload{}, scope_payload{};
};
} // namespace ogi_phylo::sampling_executor_detail

namespace ogi_phylo {
struct sampling_executor_impl {
  using pool_type = sampling_executor_detail::pool_type;
  memory_budget& controller;
  sampling_batch_options options;
  size_t capacity;
  sampling_executor_detail::runtime_plan plan{};
  sampling_batch_metrics geometry{};
  ogi::owned_aligned_region pool_root{}, frame_root{}, scope_root{};
  ogi::frame_domain_ref domain{};
  alignas(pool_type) uint8_t pool_storage[sizeof(pool_type)]{};
  pool_type* pool{};
  bool ready{};
  sampling_executor_impl(memory_budget& memory, size_t count, const sampling_batch_options& requested) noexcept
      : controller{memory}, options{requested}, capacity{count} {}
  ~sampling_executor_impl() { if (pool) pool->~pool_type(); }
  bool prepare(error&) noexcept;
};
} // namespace ogi_phylo
