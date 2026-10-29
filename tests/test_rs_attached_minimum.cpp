#include "../src/rs_attached_minimum.hpp"
#include "../src/rs_envelope_internal.hpp"
#include <stdio.h>
#include <stdlib.h>

using namespace ogi_phylo;
namespace {
using rs_envelope_detail::message;
using rs_joint_detail::attached_minimum;
constexpr uint64_t infinity=rs_envelope_infinity;
[[noreturn]] void failed(const char* text,int line){
  fprintf(stderr,"RS attached minimum:%d %s\n",line,text);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
uint64_t response(message m,unsigned state){
  CHECK(state<4&&m.states&&m.states<=15&&m.minimum!=infinity);
  const uint64_t penalty=(m.states&(1u<<state))?0:1;
  CHECK(m.minimum<infinity-penalty);return m.minimum+penalty;
}
void same_error(const error& a,const error& b){CHECK(a.code==b.code&&a.offset==b.offset&&a.message==b.message);}
void same_message(message a,message b){CHECK(a.minimum==b.minimum&&a.states==b.states);}
void scalar_oracle(const message* inputs,unsigned count,const message& actual){
  CHECK(count&&actual.states&&actual.states<=15);
  uint64_t values[4]{infinity,infinity,infinity,infinity};
  // Direct four scalar responses; no mask-minimum/union algorithm is reused.
  for(unsigned state=0;state<4;++state)for(unsigned i=0;i<count;++i){
    const uint64_t value=response(inputs[i],state);if(value<values[state])values[state]=value;
  }
  uint64_t minimum=values[0];for(unsigned state=1;state<4;++state)if(values[state]<minimum)minimum=values[state];
  CHECK(actual.minimum==minimum);
  for(unsigned state=0;state<4;++state){
    CHECK(response(actual,state)==values[state]);
    CHECK(bool(actual.states&(1u<<state))==(values[state]==minimum));
  }
}
void trial(const message* inputs,unsigned count){
  attached_minimum accumulator{};const error sentinel{errc::unsupported,739,"caller-owned error"};error err=sentinel;
  for(unsigned i=0;i<count;++i){CHECK(accumulator.add(inputs[i],err,91));same_error(err,sentinel);}
  message actual{123,8};CHECK(accumulator.finish(actual,err,91));same_error(err,sentinel);
  scalar_oracle(inputs,count,actual);
  message repeated{};CHECK(accumulator.finish(repeated,err,92));same_message(actual,repeated);same_error(err,sentinel);
}
void exhaustive_pairs(){
  const uint64_t baselines[][2]{{3,3},{3,5},{5,3}};unsigned pairs{};
  for(uint8_t a=1;a<=15;++a)for(uint8_t b=1;b<=15;++b)for(const auto& base:baselines){
    const message forward[]{{base[0],a},{base[1],b}},reverse[]{forward[1],forward[0]};
    trial(forward,2);trial(reverse,2);++pairs;
  }
  CHECK(pairs==675);
  // Every valid mask also works as a singleton, including the largest finite
  // nonfull baseline. The all-state INF-1 row is finite and must remain valid.
  for(uint8_t mask=1;mask<=15;++mask){const message inputs[]{{infinity-2,mask}};trial(inputs,1);}
  const message largest[]{{infinity-1,15}};trial(largest,1);
}
void minimum_baseline_only_and_permutations(){
  const message inputs[]{{7,1},{7,2},{8,12}};
  for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)if(b!=a)for(unsigned c=0;c<3;++c)if(c!=a&&c!=b){
    const message order[]{inputs[a],inputs[b],inputs[c]};trial(order,3);
    attached_minimum accumulator{};error err{};for(const auto& m:order)CHECK(accumulator.add(m,err,0));
    message actual{};CHECK(accumulator.finish(actual,err,0));CHECK(actual.minimum==7&&actual.states==3);
  }
  // A later lower baseline replaces the earlier full mask; a later losing
  // full-mask row cannot donate states to the lower-baseline result.
  const message reset[]{{8,15},{7,1},{7,2}},losing[]{{7,1},{8,15}};
  trial(reset,3);trial(losing,2);
}
void rejected_inputs_preserve_state(){
  attached_minimum empty{};message output{183,9};error err{};
  CHECK(!empty.finish(output,err,42)&&err.code==errc::invalid_graph&&err.offset==42);
  same_message(output,{183,9});
  const uint8_t invalid_masks[]{0,16,255};
  for(auto mask:invalid_masks){
    attached_minimum accumulator{};err={};CHECK(!accumulator.add({0,mask},err,71)&&err.code==errc::overflow&&err.offset==71);
    output={183,9};CHECK(!accumulator.finish(output,err,72)&&err.code==errc::invalid_graph&&err.offset==72);same_message(output,{183,9});
  }
  for(uint8_t mask=1;mask<=15;++mask){
    attached_minimum accumulator{};err={};CHECK(accumulator.add({0,5},err,0)&&accumulator.add({0,10},err,0));
    // An already complete mask must never short-circuit remaining validation.
    CHECK(!accumulator.add({infinity,mask},err,73)&&err.code==errc::overflow&&err.offset==73);
    output={};CHECK(accumulator.finish(output,err,0));same_message(output,{0,15});
    if(mask!=15){
      CHECK(!accumulator.add({infinity-1,mask},err,74)&&err.code==errc::overflow&&err.offset==74);
      output={};CHECK(accumulator.finish(output,err,0));same_message(output,{0,15});
      attached_minimum first_bad{};CHECK(!first_bad.add({infinity-1,mask},err,75));
      output={183,9};CHECK(!first_bad.finish(output,err,76));same_message(output,{183,9});
    }
  }
  // Overflow in an unchosen state is still invalid, even though state A would
  // have finite INF-1 and the accumulator already has a better baseline.
  attached_minimum staged{};err={};CHECK(staged.add({3,1},err,0));
  CHECK(!staged.add({infinity-1,1},err,77));output={};CHECK(staged.finish(output,err,0));same_message(output,{3,1});
  CHECK(staged.add({3,2},err,0));output={};CHECK(staged.finish(output,err,0));same_message(output,{3,3});
}
} // namespace
int main(){
  exhaustive_pairs();minimum_baseline_only_and_permutations();rejected_inputs_preserve_state();
  puts("RS attached minimum: 675 independent four-state mask-pair cases in both orders, numeric guards and staged failures hold");
}
