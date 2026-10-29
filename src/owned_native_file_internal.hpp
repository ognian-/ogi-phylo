#pragma once
#include <ogi_phylo/base.hpp>

namespace ogi_phylo::native_detail {
// One exclusive sibling temporary. link() is the no-replace commit point;
// after it succeeds, temporary cleanup cannot withdraw publication success.
class owned_native_file {
  memory_budget& memory_;buffer<char> destination_,temporary_;
  int descriptor_{-1};uint64_t device_{},inode_{};
  bool attempted_{},owned_{},created_{},published_{},cleaned_{true};
  bool matches_owned() const noexcept;
  void cleanup() noexcept;
 public:
  explicit owned_native_file(memory_budget&) noexcept;
  ~owned_native_file();
  owned_native_file(const owned_native_file&)=delete;
  owned_native_file& operator=(const owned_native_file&)=delete;
  bool create(const char* destination,error&) noexcept;
  int release_descriptor() noexcept;
  const char* path() const noexcept{return temporary_.empty()?nullptr:temporary_.data();}
  bool publish_no_replace(error&) noexcept;
  bool temporary_created() const noexcept{return created_;}
  bool published() const noexcept{return published_;}
  bool temporary_cleaned() const noexcept{return cleaned_;}
};
} // namespace ogi_phylo::native_detail
