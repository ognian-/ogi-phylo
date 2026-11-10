#pragma once
#include <ogi_phylo/rs_fold.hpp>
namespace batch372_fault {
constexpr unsigned event_limit=8192;
struct control {bool armed{},allocation_hit{},track_allocations{};uint64_t allocations{},fail_allocation{},scores{},completed{},cancel_before{},cancel_after{},refuse_score{};ogi::stop_source* stop{};};
inline control current{};
inline void arm(control c={}){c.armed=true;current=c;}
inline control disarm(){current.armed=false;return current;}
}
