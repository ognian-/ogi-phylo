#pragma once
// A missing ac context is supplied only by another requested DAG. These are
// literal models, not production selection/merge outputs or old test runners.
#include "subdag_context_fixture.hpp"
namespace subdags_test {
namespace sd=subdag_test;
using sd::model;
using sd::add;
inline model first() {
  auto out=sd::base(); out.name[7]='c'; out.name[8]='b';
  out.state[4][0]=1; out.state[5][2]=3; return out;
}
inline model second() {
  model out{}; out.nodes=12; out.state[1][0]=2; out.state[2][0]=1; out.state[2][1]=1;
  out.state[3][0]=3; out.state[3][1]=1; out.state[4][1]=1; out.state[5][0]=1; out.state[6][0]=2;
  for (unsigned n=7;n<12;++n) out.name[n]=uint8_t('a'+n-7);
  add(out,0,1,0,11); add(out,1,3,0,-0.0f); add(out,1,11,1,14);
  add(out,0,2,0,12); add(out,2,3,0,-3.5f); add(out,2,11,1,16);
  add(out,3,4,0,17); add(out,3,10,1,19); add(out,4,5,0,20); add(out,4,6,0,22); add(out,4,8,1,21);
  add(out,5,7,0,24); add(out,5,9,1,25); add(out,6,7,0,26); add(out,6,9,1,27); return out;
}
inline model expected() {
  auto out=sd::base(); out.nodes=15; out.state[11][2]=3; out.state[12][1]=1; out.state[13][0]=1; out.state[14][0]=2;
  add(out,11,6,0,21); add(out,11,8,1,22);
  add(out,12,13,0,20); add(out,12,14,0,22); add(out,12,7,1,21);
  add(out,13,6,0,24); add(out,13,8,1,25); add(out,14,6,0,26); add(out,14,8,1,27);
  add(out,3,12,0,17); add(out,12,11,0,19); return out;
}
inline uint64_t selected(const model& value,bool first) {
  for (uint64_t e=0;e<value.edges;++e) {
    const auto& arc=value.arcs[e]; const auto* state=value.state[arc.child];
    if (first ? state[0]==0 && state[1]==0 && state[2]==3 : state[0]==0 && state[1]==1 && state[2]==0) return e;
  }
  return sd::none;
}
} // namespace subdags_test
