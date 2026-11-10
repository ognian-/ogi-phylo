#pragma once
#include <ogi_phylo/rs_fold.hpp>
namespace app370_fault {
constexpr uint64_t event_limit=4096;
struct control {
  bool armed{},allocation_hit{};
  uint64_t allocations{},fail_allocation{},scores{},completed{},refuse_score{},change_ua_score{},cancel_score{};
  uint64_t bytes[event_limit]{};
  ogi::stop_source* cancellation{};
};
inline control current{};
inline void arm(control value={}){value.armed=true;current=value;}
inline control disarm(){current.armed=false;return current;}
}
