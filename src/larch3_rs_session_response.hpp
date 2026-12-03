#pragma once
#include <stdio.h>
namespace matsen {struct error;}
namespace matsen::larch3 {
struct resident_rs_local_session_report;
bool write_rs_local_session_response(FILE*,const char* verb,const char* name,
    const resident_rs_local_session_report&,bool accepted,const error&) noexcept;
}
