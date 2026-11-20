#pragma once
#include <stdio.h>
namespace ogi_phylo {struct error;}
namespace ogi_phylo::larch3 {
struct resident_native_chart_enrich_report;
bool write_native_chart_enrich_response(FILE*,const char*,const resident_native_chart_enrich_report&,bool,const error&) noexcept;
}
