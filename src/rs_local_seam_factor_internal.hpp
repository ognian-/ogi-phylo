#pragma once
#include "rs_local_contributor_internal.hpp"
namespace ogi_phylo::rs_local_contributor_detail {
// Constant shape marker; validate() separately proves exact sorted full members
// and every annotation. Existing proper-only models do not satisfy this shape.
bool has_whole_envelope(const values&) noexcept;
// Introduce one mandatory grammar-only root port around the existing fixed
// outside. No represented word changes or disappears; all old references shift
// by one. PRIMARY/protected sets and epoch member keys stay byte-for-byte values.
// The new root0 is not a real-part acquisition key. Fresh private OUT only.
bool factor_whole_envelope(const values&,const rs_fold&,values&,memory_budget& scratch,
    rs_context_limits,metrics&,error&) noexcept;
}
