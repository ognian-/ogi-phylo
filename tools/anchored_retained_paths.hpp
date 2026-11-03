#pragma once

#include <ogi_phylo/base.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>

namespace ogi_phylo::anchored_retained_path_detail {

// Prefix/suffix are live, immutable C strings disjoint from out. Keep the
// existing scratch allocation before construction; failure need not roll back
// that resize. Callers own file publication and its already-completed prefix.
inline bool path(buffer<char>& out,const char* prefix,uint64_t id,const char* suffix,
    error& err,uint64_t wave=__UINT64_MAX__) {
  const auto prefix_bytes=strlen(prefix),suffix_bytes=strlen(suffix);
  uint64_t extra{},n{};
  if(!checked_add(suffix_bytes,80,extra)||!checked_add(prefix_bytes,extra,n)||n>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"retained session proof path overflow");
  if(!out.resize(size_t(n),err))return false;

  char id_bytes[20]{};
  const auto id_size=ogi::try_format_decimal_u64(id_bytes,sizeof(id_bytes),id);
  if(!id_size)return fail(err,errc::overflow,0,"retained session proof path overflow");
  if(wave==__UINT64_MAX__){
    const ogi::string_view fragments[]{{prefix,prefix_bytes},{".",1},{id_bytes,*id_size},
      {".",1},{suffix,suffix_bytes}};
    return bool(ogi::try_build_c_string(out.data(),out.size(),fragments,5))||
      fail(err,errc::overflow,0,"retained session proof path overflow");
  }
  char wave_bytes[20]{};
  const auto wave_size=ogi::try_format_decimal_u64(wave_bytes,sizeof(wave_bytes),wave);
  if(!wave_size)return fail(err,errc::overflow,0,"retained session proof path overflow");
  const ogi::string_view fragments[]{{prefix,prefix_bytes},{".wave-",6},{wave_bytes,*wave_size},
    {".",1},{id_bytes,*id_size},{".",1},{suffix,suffix_bytes}};
  return bool(ogi::try_build_c_string(out.data(),out.size(),fragments,7))||
    fail(err,errc::overflow,0,"retained session proof path overflow");
}

inline bool global_path(buffer<char>& out,const char* prefix,const char* suffix,error& err) {
  const auto prefix_bytes=strlen(prefix),suffix_bytes=strlen(suffix);
  uint64_t extra{},n{};
  if(!checked_add(suffix_bytes,2,extra)||!checked_add(prefix_bytes,extra,n)||n>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"retained session proof path overflow");
  if(!out.resize(size_t(n),err))return false;
  const ogi::string_view fragments[]{{prefix,prefix_bytes},{".",1},{suffix,suffix_bytes}};
  return bool(ogi::try_build_c_string(out.data(),out.size(),fragments,3))||
    fail(err,errc::overflow,0,"retained session proof path overflow");
}

} // namespace ogi_phylo::anchored_retained_path_detail
