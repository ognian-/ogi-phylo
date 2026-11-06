#pragma once
#include <ogi_phylo/base.hpp>
#include <ogi/io/owned_temporary_file.hpp>

namespace ogi_phylo::native_detail {
// One exclusive sibling temporary. link() is the no-replace commit point;
// after it succeeds, temporary cleanup cannot withdraw publication success.
class owned_native_file {
  memory_budget& memory_;buffer<char> destination_,temporary_;
  bool attempted_{};
  // Destroy the publisher before retiring its borrowed path buffers.
  ogi::io::owned_temporary_file file_{};
 public:
  explicit owned_native_file(memory_budget&) noexcept;
  ~owned_native_file()=default;
  owned_native_file(const owned_native_file&)=delete;
  owned_native_file& operator=(const owned_native_file&)=delete;
  bool create(const char* destination,error&) noexcept;
  int release_descriptor() noexcept;
  const char* path() const noexcept{return temporary_.empty()?nullptr:temporary_.data();}
  bool publish_no_replace(error&) noexcept;
  // The writer must finish/destruct first; this only cleans the owned path.
  void cleanup_temporary() noexcept { file_.cleanup_temporary(); }
  bool temporary_created() const noexcept{return file_.temporary_created();}
  bool published() const noexcept{return file_.published();}
  bool temporary_cleaned() const noexcept{return file_.temporary_cleaned();}
};
} // namespace ogi_phylo::native_detail
