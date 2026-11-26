#pragma once
#include <ogi_phylo/save_native.hpp>
#include <ogi/io/prepared_output.hpp>

namespace ogi_phylo::native_detail {
inline constexpr uint64_t writer_buffer_bytes=65536;
// Existing memory_budget::header is alignas(16) with two uint64_t members;
// buffer's one exact allocation therefore has this current owned charge.
inline constexpr uint64_t writer_budget_bytes=writer_buffer_bytes+2*sizeof(uint64_t);
class writer {
  buffer<uint8_t> data_;ogi::io::prepared_output& sink_;
  memory_budget& memory_;error& err_;native_save_metrics& metrics_;
  uint64_t byte_limit_;
  void synchronize() noexcept;
 public:
  writer(memory_budget&,error&,native_save_metrics&,ogi::io::prepared_output&,
         uint64_t byte_limit=__UINT64_MAX__) noexcept;
  ~writer();
  writer(const writer&)=delete;writer& operator=(const writer&)=delete;
  bool prepare() noexcept;
  bool open(const char*) noexcept;
  // The borrowed prepared output already owns its descriptor. Binding may
  // allocate scratch; failed encoder destruction cancels before scratch dies.
  bool attach() noexcept;
  bool flush() noexcept;
  bool byte(uint8_t) noexcept;
  bool raw(byte_view) noexcept;
  bool integer(uint64_t) noexcept;
  bool scalar(uint8_t field,uint64_t) noexcept;
  bool message(uint8_t field,uint64_t size) noexcept;
  bool text(uint8_t field,byte_view) noexcept;
  bool finish() noexcept;
};
} // namespace ogi_phylo::native_detail
