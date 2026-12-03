#pragma once
#include <stdio.h>
namespace matsen {struct error;}
namespace matsen::larch3 {
struct resident_native_dag_chart_report;
bool write_native_dag_chart_response(FILE*,const char*,const resident_native_dag_chart_report&,
                                     bool accepted,const error&) noexcept;
}
