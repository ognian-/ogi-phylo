#pragma once
#include <ogi_phylo/base.hpp>
#include <ogi/io/prepared_output.hpp>

namespace ogi_phylo::native_detail {
// One exclusive sibling temporary. link() is the no-replace commit point;
// after it succeeds, temporary cleanup cannot withdraw publication success.
class owned_native_file {
  memory_budget& memory_;buffer<char> destination_,temporary_;
  bool attempted_{};
  // Destroy the publisher before retiring its borrowed path buffers.
  ogi::io::prepared_output file_{};
 public:
  explicit owned_native_file(memory_budget&) noexcept;
  ~owned_native_file()=default;
  owned_native_file(const owned_native_file&)=delete;
  owned_native_file& operator=(const owned_native_file&)=delete;
  bool create(const char* destination,error&) noexcept;
  ogi::io::prepared_output& output() noexcept {return file_;}
  const char* path() const noexcept{return temporary_.empty()?nullptr:temporary_.data();}
  bool publish_no_replace(error&) noexcept;
  // Retire without flushing, then observe real cleanup while paths are live.
  // Existing consumer error/verification policy outranks cleanup failures.
  void cancel() noexcept { (void)file_.cancel(); }
  bool temporary_created() const noexcept{return file_.temporary_created();}
  bool published() const noexcept{return file_.published();}
  bool temporary_cleaned() const noexcept{return file_.temporary_cleaned();}
};
} // namespace ogi_phylo::native_detail
