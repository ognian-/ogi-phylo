#pragma once

#include <ogi_phylo/graph.hpp>

namespace ogi_phylo::native_detail {
// Only decoded, unfinalized native input is eligible. All proposed clade IDs
// remain temporary until the entire repair has succeeded.
bool repair_imported_clades(graph&, const load_options&, error&) noexcept;
}
