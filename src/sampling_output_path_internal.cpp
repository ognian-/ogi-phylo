#include "sampling_output_path_internal.hpp"
#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>

namespace ogi_phylo::sampling_output_path_detail {
sample_id_text format_sample_id(uint64_t id) noexcept {
  sample_id_text value{};
  const auto used=ogi::try_format_decimal_u64(value.bytes,sizeof(value.bytes),id);
  value.complete=bool(used);
  if(used)value.size=*used;
  return value;
}

bool build_sample_path(char* destination,size_t capacity,const char* prefix,
    size_t prefix_bytes,const sample_id_text& digits,ogi::string_view suffix) noexcept {
  if(!digits.complete||digits.size>sizeof(digits.bytes))return false;
  const auto fixed=size_t{8}+digits.size;
  // Check each suffix only at its caller's original publication phase.
  if(suffix.size()>size_t(__INT_MAX__)-fixed||
     prefix_bytes>size_t(__INT_MAX__)-fixed-suffix.size())return false;
  const ogi::string_view fragments[]{{prefix,prefix_bytes},{".sample-",8},
    {digits.bytes,digits.size},suffix};
  return bool(ogi::try_build_c_string(destination,capacity,fragments,4));
}

} // namespace ogi_phylo::sampling_output_path_detail
