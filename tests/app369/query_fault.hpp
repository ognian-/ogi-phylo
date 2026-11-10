#pragma once
#include "query_fixture.hpp"
namespace app369::fault {
struct control {
 bool armed{},allocation_hit{};
 uint64_t allocations{},fail_allocation{},scores{},score_work{},completed{},refuse_score{},change_ua_score{},cancel_score{};
 ogi::stop_source* cancellation{};
};
inline control current{};
inline void arm(control state={}){state.armed=true;current=state;}
inline control disarm(){current.armed=false;return current;}
}
