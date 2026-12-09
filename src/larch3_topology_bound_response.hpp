#pragma once

#include <stdio.h>

namespace matsen {
struct error;
struct topology_bound_certificate;
struct topology_bound_report;
}

namespace matsen::larch3 {

bool write_topology_bound_response(FILE*,const char*,const char*,const topology_bound_report&,
                                   const topology_bound_certificate&,bool,const error&) noexcept;

} // namespace matsen::larch3
