#pragma once
#include <stdio.h>
namespace ogi_phylo {struct error;}
namespace ogi_phylo::larch3 {
struct resident_rs_local_session_report;
bool write_rs_local_session_response(FILE*,const char* verb,const char* name,
    const resident_rs_local_session_report&,bool accepted,const error&) noexcept;
}
