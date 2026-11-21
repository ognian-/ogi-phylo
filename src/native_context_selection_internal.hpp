#pragma once
#include <ogi_phylo/native_context_selection.hpp>
namespace ogi_phylo::native_context_detail {
class checked_context_session;
// Requires this session's actual Source binding and original shared witness.
// No trusted public boolean/score is accepted; all selection WORK stays local.
bool select_checked_context_carriers(const graph&,const checked_context_session&,
 memory_budget&,memory_budget&,native_context_selection_limits,
 native_context_selection_report&,error&,ogi::stop_token={}) noexcept;
}
