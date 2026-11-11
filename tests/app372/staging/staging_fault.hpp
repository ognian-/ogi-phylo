#pragma once
#include <ogi_phylo/rs_fold.hpp>
namespace staging372_fault {
struct control {bool armed{},fail_after_score{},hit{};uint64_t scores{},completed{},allocations{};ogi::stop_source* cancel_after_score{};};
inline control current{};
inline void arm(bool fail=false,ogi::stop_source* stop=nullptr){current={true,fail,false,0,0,0,stop};}
inline control disarm(){current.armed=false;return current;}
}
