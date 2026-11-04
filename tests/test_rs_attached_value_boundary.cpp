// Independent App334 original; selected producer bodies remain unread.
#include <stdlib.h>
#include <stdio.h>
#include "../src/rs_context_internal.hpp"
#include "../src/rs_attached_minimum.hpp"

using namespace ogi_phylo;
namespace {
using message=rs_context_detail::message;
using pair_status=rs_joint_detail::attached_pair_status;
using triple_status=rs_joint_detail::attached_triple_status;
using pair_signature=rs_joint_detail::attached_pair_result(*)(message,message) noexcept;
using triple_signature=rs_joint_detail::attached_triple_result(*)(message,message,message) noexcept;
constexpr pair_signature pair_value=&rs_joint_detail::combine_two_attached;
constexpr triple_signature triple_value=&rs_joint_detail::minimum_three_attached;
constexpr uint64_t none=__UINT64_MAX__;
enum class disposition { matched,invalid_response,overflow };
struct expected {disposition status;unsigned state;uint64_t minimum;uint8_t states;};
unsigned pair_calls{},triple_calls{},pair_literals{},triple_literals{},permutations{},alias_calls{};
[[noreturn]] void failed(const char* expression,int line){
  fprintf(stderr,"attached value boundary:%d %s\n",line,expression);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)

// Enumerate states and ordered scalar costs. No production classifier, mask
// intersection/union shortcut, response kernel or attached-minimum helper.
expected reference(const message* values,unsigned arity){
  CHECK(arity==2||arity==3);uint64_t minimum=none;uint8_t states{};
  for(unsigned state=0;state<4;++state){
    uint64_t costs[3]{};
    for(unsigned operand=0;operand<arity;++operand){
      const auto& value=values[operand];
      if(!value.states||value.states>15||value.minimum==none)
        return {disposition::invalid_response,state,0,0};
      costs[operand]=value.minimum;
      if(!(value.states&(1u<<state))){
        if(costs[operand]==none-1)return {disposition::overflow,state,0,0};
        ++costs[operand];
      }
    }
    uint64_t total{};
    for(unsigned operand=0;operand<arity;++operand){
      if(costs[operand]>none-1-total)return {disposition::overflow,state,0,0};
      total+=costs[operand];
    }
    if(total<minimum){minimum=total;states=uint8_t(1u<<state);}
    else if(total==minimum)states|=uint8_t(1u<<state);
  }
  return {disposition::matched,4,minimum,arity==2?states:uint8_t{0}};
}
bool same(const message& a,const message& b){return a.minimum==b.minimum&&a.states==b.states;}
void literal_equal(const expected& actual,const expected& wanted){
  CHECK(actual.status==wanted.status&&actual.state==wanted.state&&
        actual.minimum==wanted.minimum&&actual.states==wanted.states);
}
void pair(const message& a,const message& b,expected wanted){
  const auto saved_a=a,saved_b=b;const message values[]{a,b};
  literal_equal(reference(values,2),wanted);
  const auto actual=pair_value(a,b);++pair_calls;
  const auto status=wanted.status==disposition::matched?pair_status::matched:
    wanted.status==disposition::overflow?pair_status::overflow:pair_status::invalid_response;
  CHECK(actual.status==status&&actual.failure_state==wanted.state&&
        actual.minimum==wanted.minimum&&actual.states==wanted.states);
  CHECK(same(a,saved_a)&&same(b,saved_b));
  if(actual.status==pair_status::matched)CHECK(actual.failure_state==4&&actual.minimum<none&&actual.states&&actual.states<=15);
  else CHECK(actual.failure_state<4&&!actual.minimum&&!actual.states);
}
void triple(const message& a,const message& b,const message& c,expected wanted){
  const auto saved_a=a,saved_b=b,saved_c=c;const message values[]{a,b,c};
  literal_equal(reference(values,3),wanted);
  const auto actual=triple_value(a,b,c);++triple_calls;
  const auto status=wanted.status==disposition::matched?triple_status::matched:
    wanted.status==disposition::overflow?triple_status::overflow:triple_status::invalid_response;
  CHECK(actual.status==status&&actual.failure_state==wanted.state&&actual.minimum==wanted.minimum);
  CHECK(same(a,saved_a)&&same(b,saved_b)&&same(c,saved_c));
  if(actual.status==triple_status::matched)CHECK(actual.failure_state==4&&actual.minimum<none);
  else CHECK(actual.failure_state<4&&!actual.minimum);
}
void literals(){
  struct pair_row {message a,b;expected result;};
  const pair_row pairs[]{
    {{none-1,1},{0,255},{disposition::invalid_response,0,0,0}},
    {{0,15},{none-1,1},{disposition::overflow,1,0,0}},
    {{none-2,15},{1,15},{disposition::matched,4,none-1,15}},
    {{none-2,5},{0,5},{disposition::overflow,1,0,0}},
    {{none-3,3},{0,3},{disposition::matched,4,none-3,3}},
    {{uint64_t{1}<<63,8},{(uint64_t{1}<<62)+7,8},{disposition::matched,4,0xc000000000000007ull,8}},
    {{none-1,0},{none-1,2},{disposition::invalid_response,0,0,0}},
    {{none-1,15},{1,15},{disposition::overflow,0,0,0}}
  };
  for(const auto& row:pairs){pair(row.a,row.b,row.result);++pair_literals;}
  struct triple_row {message a,b,c;expected result;};
  const triple_row triples[]{
    {{none-1,1},{0,15},{0,255},{disposition::invalid_response,0,0,0}},
    {{none-1,15},{1,15},{0,16},{disposition::invalid_response,0,0,0}},
    {{none-1,1},{0,15},{0,15},{disposition::overflow,1,0,0}},
    {{none-3,5},{0,5},{0,5},{disposition::overflow,1,0,0}},
    {{none-4,3},{0,3},{0,3},{disposition::matched,4,none-4,0}},
    {{none-2,15},{0,15},{1,15},{disposition::matched,4,none-1,0}},
    {{uint64_t{1}<<63,8},{uint64_t{1}<<62,8},{123,8},{disposition::matched,4,0xc00000000000007bull,0}},
    {{none,15},{0,15},{0,15},{disposition::invalid_response,0,0,0}}
  };
  for(const auto& row:triples){triple(row.a,row.b,row.c,row.result);++triple_literals;}
  CHECK(pair_literals==8&&triple_literals==8);
}
void ordered(){
  const message O{none-1,2},E{0,0},F{0,15};
  const expected overflow{disposition::overflow,0,0,0},invalid{disposition::invalid_response,0,0,0};
  pair(O,E,overflow);++permutations;
  pair(E,O,invalid);++permutations;
  triple(O,E,F,overflow);++permutations;
  triple(O,F,E,overflow);++permutations;
  triple(E,O,F,invalid);++permutations;
  triple(E,F,O,invalid);++permutations;
  triple(F,O,E,overflow);++permutations;
  triple(F,E,O,invalid);++permutations;
  CHECK(permutations==8);
}
void aliased_arguments(){
  message A{5,5},B{2,10},H{none/3,15};const auto saved_A=A,saved_B=B,saved_H=H;
  pair(A,A,{disposition::matched,4,10,5});++alias_calls;
  pair(A,B,{disposition::matched,4,8,15});++alias_calls;
  pair(B,A,{disposition::matched,4,8,15});++alias_calls;
  pair(H,H,{disposition::matched,4,2*(none/3),15});++alias_calls;
  triple(A,A,A,{disposition::matched,4,15,0});++alias_calls;
  triple(A,A,B,{disposition::matched,4,13,0});++alias_calls;
  triple(A,B,A,{disposition::matched,4,13,0});++alias_calls;
  triple(B,A,A,{disposition::matched,4,13,0});++alias_calls;
  triple(H,H,H,{disposition::overflow,0,0,0});++alias_calls;
  CHECK(alias_calls==9&&same(A,saved_A)&&same(B,saved_B)&&same(H,saved_H));
}
}
int main(){
  literals();ordered();aliased_arguments();CHECK(pair_calls==14&&triple_calls==19);
  printf("attached_values references=33 pair=14 triple=19 pair_literals=8 triple_literals=8 ordered_permutations=8 alias_calls=9 value_signatures=2 full64=1 inputs_unchanged=1\n");
}
