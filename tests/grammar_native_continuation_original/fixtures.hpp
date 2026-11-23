#pragma once
#include "../grammar_native_donor_original/fixtures.hpp"
namespace grammar_continuation_test {
using namespace grammar_donor_test;
inline fixture siblings(unsigned repeats=1){NC_CHECK(repeats==1||repeats==3);fixture f{"continuation-neutral-sibling-exterior",repeats==3?"GGG":"G",17};
 add(f,0,1,0);add(f,1,2,0);add(f,1,9,1);add(f,1,16,2);
 add(f,2,3,0);add(f,2,6,1);add(f,3,4,0);add(f,3,5,1);add(f,4,7,0);add(f,4,8,1);
 add(f,9,10,0);add(f,9,13,1);add(f,10,11,0);add(f,10,12,1);add(f,11,14,0);add(f,11,15,1);
 const size_t nodes[]{5,6,7,8,12,13,14,15,16};const char* names[]{"a0","a1","c0","c1","b0","b1","d0","d1","out"};for(size_t i=0;i<9;++i){f.names[nodes[i]]=names[i];f.states[nodes[i]]=(i<2||(i>=4&&i<6))?(repeats==3?"AAA":"A"):(repeats==3?"CCC":"C");}return f;
}
inline native_grammar_patch_request four_a(){return {.parent=1,.clade=0,.root=2,.nested_edge=4,.kind=native_grammar_patch_kind::four_block,.second_nested_edge=6,.topology=0};}
inline native_grammar_patch_request fragment_b(){return {.parent=1,.clade=1,.root=9,.kind=native_grammar_patch_kind::donor_fragment,.topology=0,.donors={{10,1},{9,1},{10,0}}};}
inline fixture after_a(unsigned repeats=1){auto f=siblings(repeats);f.node_count=20;add(f,17,5,0);add(f,17,6,1);add(f,18,8,0);add(f,18,17,1);add(f,19,7,0);add(f,19,18,1);add(f,1,19,0);return f;}
inline fixture after_b(const fixture& old){auto f=old;const auto n=f.node_count;f.node_count+=2;NC_CHECK(f.node_count<=max_nodes);add(f,n,12,0);add(f,n,13,1);add(f,n+1,n,0);add(f,n+1,11,1);add(f,1,n+1,1);return f;}
inline uint64_t through(const fixture& f,size_t root){const auto all=whole(f);uint64_t score=UINT64_MAX;for(size_t i=0;i<all.count;++i)if(has(all.trees[i].nodes,root)&&all.trees[i].total<score)score=all.trees[i].total;NC_CHECK(score!=UINT64_MAX);return score;}
}
