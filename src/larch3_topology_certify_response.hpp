#pragma once

#include <larch3/topology_certify.hpp>

#include <stdio.h>

namespace matsen::larch3 {

bool write_topology_certify_response(FILE*,const char* source,const char* witness,
    const topology_certify_report&,const topology_certify_certificate&,bool accepted,const error&) noexcept;

} // namespace matsen::larch3
