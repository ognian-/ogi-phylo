#include "rs_sort_internal.hpp"

namespace ogi_phylo::rs_sort_detail {
bool sort_ids(uint64_t* values,size_t count,compare_ids compare,void* context,error& err) noexcept {
  const auto sift=[&](size_t start,size_t end) noexcept {
    auto root=start;while(root<end/2){size_t child=root*2+1;int order{};
      if(child+1<end){if(!compare(context,values[child],values[child+1],order,err))return false;if(order<0)++child;}
      if(!compare(context,values[root],values[child],order,err))return false;
      if(order>=0)break;
      const auto tmp=values[root];values[root]=values[child];values[child]=tmp;root=child;
    }return true;
  };
  for(size_t i=count/2;i-- >0;)if(!sift(i,count))return false;
  for(size_t end=count;end>1;--end){const auto tmp=values[0];values[0]=values[end-1];values[end-1]=tmp;if(!sift(0,end-1))return false;}
  return true;
}
} // namespace ogi_phylo::rs_sort_detail
