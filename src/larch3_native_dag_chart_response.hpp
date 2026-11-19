#pragma once
#include <stdio.h>
namespace ogi_phylo {struct error;}
namespace ogi_phylo::larch3 {
struct resident_native_dag_chart_report;
bool write_native_dag_chart_response(FILE*,const char*,const resident_native_dag_chart_report&,
                                     bool accepted,const error&) noexcept;
}
