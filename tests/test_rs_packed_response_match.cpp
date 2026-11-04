// Independent final App335 original; selected producer bodies remain unread.
#include <stdio.h>
#include <stdlib.h>
#include "../src/rs_attached_minimum.hpp"

namespace {
using u64=ogi::uint64_t;
using u8=ogi::uint8_t;
using match=ogi_phylo::rs_joint_detail::packed_response_match;
using scalar_signature=match(*)(u64,u64,u8) noexcept;
constexpr scalar_signature compare=ogi_phylo::rs_joint_detail::compare_packed_response;
struct literal {u64 word,minimum;u8 states;match expected;};
#define CHECK(x) do{if(!(x)){::fprintf(stderr,"packed response match:%d %s\n",__LINE__,#x);::abort();}}while(false)

// Independent decoded-tuple oracle. It never packs, shifts or narrows current
// scalars and calls no production codec, classifier or response helper.
match reference(u64 word,u64 minimum,u8 states){
  const auto quotient=word/u64{16},remainder=word%u64{16};
  if(!remainder)return match::invalid_cached_response;
  return quotient==minimum&&remainder==states?match::matched:match::different;
}
constexpr literal cases[]{
  {0,0,0,match::invalid_cached_response},
  {16,0xffffffffffffffffULL,255,match::invalid_cached_response},
  {0xfffffffffffffff0ULL,0x0fffffffffffffffULL,15,match::invalid_cached_response},
  {15,0,15,match::matched},
  {1,0,1,match::matched},
  {0xffffffffffffffffULL,0x0fffffffffffffffULL,15,match::matched},
  {0xffffffffffffffefULL,0x0ffffffffffffffeULL,15,match::matched},
  {277,17,5,match::matched},
  {277,17,1,match::different},
  {277,18,5,match::different},
  {15,0x1000000000000000ULL,15,match::different},
  {0xffffffffffffffffULL,0xffffffffffffffffULL,15,match::different},
  {255,0,255,match::different},
  {17,0,17,match::different},
  {15,0,0,match::different},
  {15,0,16,match::different}
};
}
int main(){
  unsigned calls{},invalid{},matched{},different{};
  for(const auto& row:cases){
    u64 word=row.word,minimum=row.minimum;u8 states=row.states;
    const auto saved_word=word,saved_minimum=minimum;const auto saved_states=states;
    CHECK(reference(word,minimum,states)==row.expected);
    const auto actual=compare(word,minimum,states);++calls;
    CHECK(actual==row.expected&&word==saved_word&&minimum==saved_minimum&&states==saved_states);
    if(actual==match::invalid_cached_response)++invalid;
    else if(actual==match::matched)++matched;
    else {CHECK(actual==match::different);++different;}
  }
  CHECK(calls==16&&invalid==3&&matched==5&&different==8);
  ::puts("packed_response_match calls=16 invalid_cached=3 matched=5 different=8 value_signature=1 decoded_tuple_oracle=1 inputs_unchanged=1 packed_MAX_valid=1 full64_current_no_wrap=1");
}
