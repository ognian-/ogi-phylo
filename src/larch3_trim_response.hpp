#pragma once

#include <ogi/magic/cstdint.hpp>
#include <stdio.h>

namespace ogi_phylo::larch3 {
struct resident_merger_trimmed_publish_report;
// Copied observations only: no source access, mutation or ownership.
bool write_merger_publish_trimmed_response(FILE*, const char* destination, const char* builder,
    const resident_merger_trimmed_publish_report&) noexcept;
}
