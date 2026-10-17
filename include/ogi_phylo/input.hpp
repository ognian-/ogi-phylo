#pragma once

#include <ogi_phylo/base.hpp>

namespace ogi_phylo {

struct input_limits {
  uint64_t max_input_bytes = uint64_t{1} << 40;
  uint64_t max_spool_bytes = uint64_t{1} << 40;
  size_t buffer_bytes = 64 * 1024;
};

struct input_metrics {
  uint64_t source_bytes = 0;
  uint64_t decoded_bytes = 0;
  uint64_t spool_bytes = 0;
  uint64_t mapped_bytes = 0;
  uint64_t codec_peak_bytes = 0;
  bool compressed = false;
  bool spooled = false;
};

// File-backed pages are bounded by max_input_bytes and reported separately
// from owned heap memory. Buffers and codec allocations use memory_budget.
// The source must remain unchanged until this object is destroyed.
class input_source {
  const uint8_t* data_ = nullptr;
  size_t size_ = 0;
  int mapped_fd_ = -1;
  input_metrics metrics_{};

 public:
  input_source() = default;
  input_source(const input_source&) = delete;
  input_source& operator=(const input_source&) = delete;
  ~input_source();

  bool open(const char* path, const input_limits&, memory_budget&, error&);
  byte_view view() const { return {data_, size_, 0}; }
  const input_metrics& metrics() const { return metrics_; }
};

}  // namespace ogi_phylo
