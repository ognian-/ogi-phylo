#pragma once
#include "../grammar_native_reuse_original/fixtures.hpp"
namespace grammar_preflight_test {
using namespace grammar_reuse_test;
inline native_grammar_patch_preparation_limits preparation_limits(){return {.max_nodes=32,.max_edges=64,.max_work=50000000,.max_attempts=256};}
inline fixture unattached_sufficient(){auto f=three_blocks(true,2);f.name="sufficient-root-below-wrapper";f.node_count=13;bool replaced=false;for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==1&&f.edges[e].child==11&&f.edges[e].clade==0){f.edges[e].child=12;replaced=true;}NC_CHECK(replaced);add(f,12,11,0);return f;}
inline native_grammar_patch_request choose(bool second){return request(second?native_grammar_reassociation::b_with_c:native_grammar_reassociation::a_with_c);}
}
