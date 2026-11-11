#pragma once
#include <ogi_phylo/rs_fold.hpp>
namespace attempt372_fault {
struct control { bool armed{},hit{};uint64_t scores{},refuse{}; };
inline control current{};
inline void arm(uint64_t refuse=0){current={true,false,0,refuse};}
inline control disarm(){current.armed=false;return current;}
}
