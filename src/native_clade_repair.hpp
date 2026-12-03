#pragma once

#include <larch3/graph.hpp>

namespace matsen::native_detail {
// Only decoded, unfinalized native input is eligible. All proposed clade IDs
// remain temporary until the entire repair has succeeded.
bool repair_imported_clades(graph&, const load_options&, error&) noexcept;
}
