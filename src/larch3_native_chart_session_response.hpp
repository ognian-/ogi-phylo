#pragma once
#include <stdio.h>
namespace ogi_phylo {struct error;}
namespace ogi_phylo::larch3 {
struct resident_native_chart_session_report;
struct native_chart_frontier_page;
struct resident_native_chart_port_report;
bool write_native_chart_session_response(FILE*,const char* verb,const char* name,
    const resident_native_chart_session_report&,bool accepted,const error&) noexcept;
bool write_native_chart_frontier_response(FILE*,const char* name,
    const native_chart_frontier_page&,bool accepted,const error&) noexcept;
bool write_native_chart_port_response(FILE*,const char* name,
    const resident_native_chart_port_report&,bool accepted,const error&) noexcept;
}
