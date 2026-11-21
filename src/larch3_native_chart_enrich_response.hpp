#pragma once
#include <stdio.h>
#include <ogi_phylo/larch3_native_chart_enrich.hpp>
#include <ogi/io/prepared_output.hpp>
namespace ogi_phylo {struct error;}
namespace ogi_phylo::larch3 {
struct resident_native_chart_enrich_report;
bool write_native_chart_enrich_response(FILE*,const char*,const resident_native_chart_enrich_report&,bool,const error&) noexcept;
// Joined optional file consumer. No lease survives receive(); final publication
// is no-replace after successful flush/close. Its small owner is independent of
// native capture owners and is explicitly reserved by the workspace adapter.
class native_chart_response_file {
  memory_budget memory_{16384};buffer<uint8_t> scratch_{memory_,true};
  char path_[4096]{},temporary_[4128]{};ogi::io::prepared_output output_{};
  native_chart_response_file_report& report_;const graph* witness_{};bool ready_{},io_failed_{};
  bool line(bool final,const char*,...) noexcept;
  bool reject(errc,uint64_t,const char*) noexcept;
  static bool receive(void*,const native_context_response_view&,error&) noexcept;
 public:
  explicit native_chart_response_file(native_chart_response_file_report& r) noexcept:report_{r}{}
  ~native_chart_response_file();
  static constexpr uint64_t reservation_bytes() noexcept{return 16384;}
  bool open(const char*,uint64_t,const resident_native_chart_enrich_report&,const graph&,error&) noexcept;
  native_context_response_capture capture() noexcept;
  void finish(bool,const resident_native_chart_enrich_report&) noexcept;
};
}
