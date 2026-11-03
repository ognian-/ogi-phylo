#pragma once

#include <ogi_phylo/base.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>

namespace ogi_phylo::retained_spr_path_detail {

// Prefix/suffix are live immutable C strings disjoint from out. The diagnostic
// is a caller-owned static literal. Resize precedes construction and need not
// roll back on failure; callers retain all earlier file publication effects.
inline bool numbered_path(buffer<char>& out,const char* prefix,uint64_t id,const char* suffix,
    error& err,const char* overflow_message) {
  const auto prefix_bytes=strlen(prefix),suffix_bytes=strlen(suffix);
  uint64_t extra{},size{};
  if(!checked_add(suffix_bytes,32,extra)||!checked_add(prefix_bytes,extra,size)||size>__SIZE_MAX__)
    return fail(err,errc::overflow,0,overflow_message);
  if(!out.resize(size_t(size),err))return false;
  char digits[20]{};
  const auto used=ogi::try_format_decimal_u64(digits,sizeof(digits),id);
  if(!used)return fail(err,errc::overflow,0,overflow_message);
  const ogi::string_view fragments[]{{prefix,prefix_bytes},{".",1},{digits,*used},
    {".",1},{suffix,suffix_bytes}};
  return bool(ogi::try_build_c_string(out.data(),out.size(),fragments,5))||
    fail(err,errc::overflow,0,overflow_message);
}

inline bool global_path(buffer<char>& out,const char* prefix,const char* suffix,
    error& err,const char* overflow_message) {
  const auto prefix_bytes=strlen(prefix),suffix_bytes=strlen(suffix);
  uint64_t extra{},size{};
  if(!checked_add(suffix_bytes,2,extra)||!checked_add(prefix_bytes,extra,size)||size>__SIZE_MAX__)
    return fail(err,errc::overflow,0,overflow_message);
  if(!out.resize(size_t(size),err))return false;
  const ogi::string_view fragments[]{{prefix,prefix_bytes},{".",1},{suffix,suffix_bytes}};
  return bool(ogi::try_build_c_string(out.data(),out.size(),fragments,3))||
    fail(err,errc::overflow,0,overflow_message);
}

} // namespace ogi_phylo::retained_spr_path_detail
