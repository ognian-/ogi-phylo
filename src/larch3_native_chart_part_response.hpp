#pragma once
#include <stdio.h>
namespace ogi_phylo {struct error;}
namespace ogi_phylo::larch3 {
struct resident_native_chart_part_plan_report;
struct resident_native_chart_part_extraction_report;
struct resident_native_chart_part_summary_report;
bool write_native_chart_part_plan_response(FILE*,const char*,const resident_native_chart_part_plan_report&,bool,const error&) noexcept;
bool write_native_chart_part_extraction_response(FILE*,const char*,const resident_native_chart_part_extraction_report&,bool,const error&) noexcept;
bool write_native_chart_part_summary_response(FILE*,const char*,const char*,const resident_native_chart_part_summary_report&,bool,const error&) noexcept;
}
