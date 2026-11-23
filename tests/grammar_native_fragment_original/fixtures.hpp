#pragma once
#include "../grammar_native_donor_original/fixtures.hpp"
namespace grammar_fragment_test {
using namespace grammar_donor_test;
// T1=comb(X,[d,g,e,h,f]); T2=comb((Y,Z),[a,b,c]).
// X=((a,b),c),Y=((d,e),f),Z=(g,h): actual complete families.
inline fixture separated(bool weighted=false){fixture f{"fragment-separated-interior",weighted?"CCAG":"C",25};
 add(f,0,1,0);add(f,1,2,0);add(f,1,7,0);add(f,1,24,1);
 const uint8_t tips[]{21,23,20,22,19};for(size_t k=0;k<5;++k){add(f,2+k,k==4?11:3+k,0);add(f,2+k,tips[k],1);}
 for(size_t k=0;k<3;++k){add(f,7+k,k==2?10:8+k,0);add(f,7+k,18-k,1);}
 add(f,10,13,0);add(f,10,15,1);add(f,11,12,0);add(f,11,18,1);add(f,12,16,0);add(f,12,17,1);
 add(f,13,14,0);add(f,13,21,1);add(f,14,19,0);add(f,14,20,1);add(f,15,22,0);add(f,15,23,1);
 const char* names[]{"a","b","c","d","e","f","g","h","out"};for(size_t i=0;i<9;++i){f.names[16+i]=names[i];f.states[16+i]=i<6?(weighted?"AAAG":"A"):(weighted?"CCAG":"C");}
 f.states[2]=weighted?"GGGG":"G";return f;
}
inline native_grammar_patch_request fragment_request(uint64_t form=0){return {.parent=1,.clade=0,.root=2,.kind=native_grammar_patch_kind::donor_fragment,.topology=form,.donors={{6,0},{10,0},{10,1}}};}
inline constexpr uint8_t fragment_forms[3][2][2]{{{0,1},{3,2}},{{0,2},{3,1}},{{1,2},{3,0}}};
inline fixture fragmented(const fixture& source,native_grammar_patch_request r){NC_CHECK(r.kind==native_grammar_patch_kind::donor_fragment&&r.topology<3);auto f=source;const auto first=f.node_count;f.node_count+=2;NC_CHECK(f.node_count<=max_nodes);f.states[first]=f.states[first+1]=source.sequence(r.root);
 for(size_t i=0;i<2;++i)for(size_t g=0;g<2;++g){const auto token=fragment_forms[r.topology][i][g];if(token==3)add(f,first+i,first,g);else{bool found=false;for(size_t e=0;e<source.edge_count;++e)if(source.edges[e].parent==r.donors[token].parent&&source.edges[e].clade==r.donors[token].clade){add(f,first+i,source.edges[e].child,g);found=true;}NC_CHECK(found);}}add(f,r.parent,first+1,r.clade);return f;
}
inline fixture families(){auto f=separated();f.name="fragment-full-family-product";f.node_count=29;const char* states[]{"A","A","C","C","C","A","A","A"};for(size_t i=0;i<8;++i)f.states[16+i]=states[i];
 add(f,6,25,0);add(f,25,26,0);add(f,25,17,1);add(f,26,16,0);add(f,26,18,1);
 add(f,10,27,0);add(f,27,28,0);add(f,27,20,1);add(f,28,19,0);add(f,28,21,1);return f;
}
inline fixture canonical(bool sufficient=true){auto f=separated();f.name="fragment-full-canonical-extras";f.node_count=31;const char* states[]{"A","A","C","A","C","C","A","A"};for(size_t i=0;i<8;++i)f.states[16+i]=states[i];f.states[25]=f.states[26]=f.sequence(2);
 add(f,6,27,0);add(f,27,28,0);add(f,27,17,1);add(f,28,16,0);add(f,28,18,1);
 add(f,25,11,0);if(sufficient)add(f,25,27,0);add(f,25,13,1);add(f,26,25,0);add(f,26,29,0);add(f,26,15,1);add(f,1,26,0);
 add(f,29,12,0);add(f,29,30,1);add(f,30,18,0);add(f,30,13,1);return f;
}
inline fixture root_collision(){auto f=separated();f.name="fragment-insufficient-canonical-root";f.node_count=29;f.states[25]=f.sequence(2);add(f,1,25,0);add(f,25,26,0);add(f,25,11,1);add(f,26,19,0);add(f,26,28,1);add(f,27,20,0);add(f,27,21,1);add(f,28,27,0);add(f,28,15,1);return f;}
inline native_grammar_patch_preparation_limits preparation_limits(){auto p=prep_limits();p.max_attempts=256;return p;}
inline native_grammar_patch_limits materialization_limits(){return patch_limits();}
}
