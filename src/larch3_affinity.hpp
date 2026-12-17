#pragma once

#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::plateau_cli {
using ogi::string_view;
inline bool parse_affinity(string_view csv,unsigned (&cpus)[4]) noexcept {
  ogi::size_t first{};
  for (ogi::size_t i=0;i<4;++i) {
    auto last=first;
    while(last<csv.size()&&csv[last]!=',')++last;
    if((i<3)!=(last<csv.size()))return false;
    ogi::uint64_t value{};
    if(!ogi::parse_decimal_u64({csv.data()+first,last-first},value)||value>__UINT32_MAX__)return false;
    cpus[i]=unsigned(value);
    first=last+1;
  }
  return true;
}
} // namespace matsen::larch3::plateau_cli
