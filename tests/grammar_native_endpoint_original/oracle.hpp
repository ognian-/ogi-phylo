#pragma once
// Independent fixture and raw-column oracle inherited from the qualified
// continuation Original. No endpoint implementation or endpoint score is used.
#include "../grammar_native_continuation_original/fixtures.hpp"

namespace grammar_endpoint_original {
using namespace grammar_continuation_test;

struct named_shape {
 uint64_t clades[max_nodes]{};
 size_t count{};
};

// Leaf positions belong to the literal fixture, independent of runtime node IDs.
// The universal root and singleton leaves do not identify proper topology.
inline uint64_t named_descendants(const fixture& f,uint64_t selected,size_t n,
 named_shape& out) {
 if(f.leaf(n))return uint64_t{1}<<n;
 uint64_t names{};size_t children{};
 for(size_t e=0;e<f.edge_count;++e)if(has(selected,e)&&f.edges[e].parent==n){
  const auto part=named_descendants(f,selected,f.edges[e].child,out);
  NC_CHECK(!(names&part));names|=part;++children;
 }
 NC_CHECK(children&&names);
 // Unary root/connector rows do not create an extra named clade.
 if(n!=0&&children>1){NC_CHECK(out.count<max_nodes);out.clades[out.count++]=names;}
 return names;
}

inline named_shape topology(const fixture& f,uint64_t selected) {
 named_shape out{};const auto all=named_descendants(f,selected,0,out);
 uint64_t expected{};for(size_t n=0;n<f.node_count;++n)
  if(f.leaf(n))expected|=uint64_t{1}<<n;
 NC_CHECK(all==expected);
 // A proper named topology excludes the full-observation clade as well.
 size_t kept{};for(size_t i=0;i<out.count;++i)
  if(out.clades[i]!=all)out.clades[kept++]=out.clades[i];
 out.count=kept;
 for(size_t i=1;i<out.count;++i){const auto value=out.clades[i];size_t j=i;
  while(j&&out.clades[j-1]>value){out.clades[j]=out.clades[j-1];--j;}
  out.clades[j]=value;
 }
 for(size_t i=1;i<out.count;++i)NC_CHECK(out.clades[i-1]!=out.clades[i]);
 return out;
}

inline bool same_topology(const named_shape& a,const named_shape& b) {
 if(a.count!=b.count)return false;
 for(size_t i=0;i<a.count;++i)if(a.clades[i]!=b.clades[i])return false;
 return true;
}

inline void literal_controls() {
 const unsigned panels[]{1,3};
 for(unsigned columns:panels){
  const fixture frames[]{siblings(columns),after_a(columns),
   after_b(siblings(columns)),after_b(after_a(columns))};
  const uint64_t expected[]{4,4,4,3};const size_t parses[]{1,2,2,4};
  for(size_t k=0;k<4;++k){const auto truth=whole(frames[k]);
   const auto brute=exhaustive(frames[k]);
   NC_CHECK(truth.count==parses[k]&&brute.count==truth.count&&
    truth.minimum==expected[k]*columns&&brute.minimum==truth.minimum);
   for(size_t i=0;i<truth.count;++i){bool found=false;
    for(size_t j=0;j<brute.count;++j)if(truth.trees[i].edges==brute.trees[j].edges){
     NC_CHECK(truth.trees[i].total==brute.trees[j].score);found=true;
    }
    NC_CHECK(found);(void)topology(frames[k],truth.trees[i].edges);
   }
  }
 }
}
}
