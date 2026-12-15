#pragma once

#include "larch3_root.hpp"

namespace matsen::larch3::root_detail {

struct screen_stats {
  uint64_t work{}, patterns{}, roots{}, live_roots{}, marks{}, reachable{}, survivors{};
  uint64_t inside{}, outside{}, threshold{};
};

// Only the current grammar's global optional prices are invariant.
// keep is indexed by the original mark. root_bounds follows p.roots.
// A false return invalidates both outputs. The threshold must be a
// known upper bound on the unmarked minimum, e.g. p.source.total.
bool screen(problem&, uint64_t threshold, buffer<uint8_t>& keep,
            buffer<uint64_t>& root_bounds, screen_stats&) noexcept;
bool screened_chart(problem&, const buffer<uint8_t>& keep) noexcept;
void screen_fields(ogi::io::json_writer&, const screen_stats&) noexcept;

} // namespace matsen::larch3::root_detail
