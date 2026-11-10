// Deliberately NO ogi::memory or other libogi link dependency. Root builds this
// as a separate executable with only the public include directory.
#include <ogi/fallible_sort_u64.hpp>
using u64=ogi::uint64_t;
namespace {
struct state {unsigned calls{},stop{};};
bool compare(void* p,u64 a,u64 b,int& order) noexcept {
  auto& s=*static_cast<state*>(p);if(++s.calls==s.stop)return false;
  order=a<b?-1:a>b?1:0;return true;
}
}
int main(){
  if(!ogi::fallible_sort_u64(nullptr,0,nullptr,nullptr)||!ogi::fallible_sort_u64(nullptr,1,nullptr,nullptr))return 1;
  u64 values[]{7,0,7,2,~u64{0},1},expected[]{0,1,2,7,7,~u64{0}};state s{};
  if(!ogi::fallible_sort_u64(values,6,compare,&s)||!s.calls)return 2;
  for(unsigned i=0;i<6;++i)if(values[i]!=expected[i])return 3;
  u64 failed[]{3,1,2};state denied{0,1};
  if(ogi::fallible_sort_u64(failed,3,compare,&denied)||denied.calls!=1||failed[0]!=3||failed[1]!=1||failed[2]!=2)return 4;
  return 0;
}
