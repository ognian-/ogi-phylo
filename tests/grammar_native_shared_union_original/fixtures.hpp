#pragma once
#include "../grammar_native_donor_original/fixtures.hpp"
namespace grammar_shared_union_test {
using namespace grammar_donor_test;
// Three binary rootings on each fixed named triplet. Stored internal states
// are metadata; all proper-node scoring states remain free.
inline fixture diagonal(bool weighted=false,bool foreign=false){fixture f{"shared-facts-local-union",weighted?"AACAG":"AC",foreign?24u:23u};
 add(f,0,1,0);add(f,1,2,0);add(f,1,3,0);add(f,1,22,1);
 add(f,2,4,0);add(f,2,13,1);add(f,2,17,1); // C: A1 x {B1,B3}.
 add(f,3,6,0);add(f,3,8,0);add(f,3,15,1); // D: {A2,A3} x B2.
 add(f,4,10,0);add(f,4,5,1);add(f,5,11,0);add(f,5,12,1);
 add(f,6,11,0);add(f,6,7,1);add(f,7,10,0);add(f,7,12,1);
 add(f,8,12,0);add(f,8,9,1);add(f,9,10,0);add(f,9,11,1);
 add(f,13,19,0);add(f,13,14,1);add(f,14,20,0);add(f,14,21,1);
 add(f,15,20,0);add(f,15,16,1);add(f,16,19,0);add(f,16,21,1);
 add(f,17,21,0);add(f,17,18,1);add(f,18,19,0);add(f,18,20,1);
 const size_t nodes[]{10,11,12,19,20,21,22};const char* names[]{"a","b","c","d","e","f","out"};
 for(size_t i=0;i<7;++i){f.names[nodes[i]]=names[i];f.states[nodes[i]]=i==6?f.reference:((i==1||i==4||i==5)?(weighted?"CCCAG":"CC"):(weighted?"AAAAG":"AA"));}
 f.states[3]=weighted?"GGGGG":"GG";
 if(foreign){f.states[23]=weighted?"GGGGG":"GG";add(f,0,23,0);add(f,23,2,0);add(f,23,22,1);}return f;
}
inline native_grammar_patch_request union_request(){return donor(2,{3,0},{3,1});}
inline native_grammar_patch_request partial_request(){return donor(2,{2,0},{3,1});}
inline native_grammar_patch_request self_request(){return donor(2,{2,0},{2,1});}
inline fixture enlarged(const fixture& old,native_grammar_patch_request req){auto f=old;for(size_t g=0;g<2;++g)for(size_t e=0;e<old.edge_count;++e)if(old.edges[e].parent==req.donors[g].parent&&old.edges[e].clade==req.donors[g].clade){const auto child=old.edges[e].child;bool have=false;for(size_t k=0;k<f.edge_count;++k)have|=f.edges[k].parent==2&&f.edges[k].clade==g&&f.edges[k].child==child;if(!have)add(f,2,child,g);}return f;}
inline native_grammar_patch_preparation_limits preparation_limits(bool allow=true){auto l=prep_limits();l.allow_region_local_union=allow;return l;}
inline native_grammar_patch_limits materialization_limits(bool allow=true){auto l=patch_limits();l.allow_region_local_union=allow;return l;}
}
namespace grammar_shared_union_test {
// Same genotype panel, one reference-compatible exterior: proper R7 then R6.
inline fixture nested(bool weighted=false){auto f=diagonal(weighted);f.name="shared-facts-nested-union";f.node_count=25;NC_CHECK(f.edges[0].parent==0&&f.edges[0].child==1);f.edges[0].child=23;add(f,23,1,0);add(f,23,24,1);f.names[24]="outer";f.states[24]=f.reference;return f;}
}
