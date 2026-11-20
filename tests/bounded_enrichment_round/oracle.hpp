#pragma once
// Frozen independent literal topology and exhaustive four-state helpers.
// No native search, chart, sampler or merger implementation is used here.
#include "../native_context_search/oracle.hpp"
namespace bounded_round_original {
using namespace context_original;
inline void require(bool okay,const error& err) {
  if(!okay){fprintf(stderr,"bounded round error=%u at=%llu: %s\n",unsigned(err.code),static_cast<unsigned long long>(err.offset),err.message);NC_CHECK(false);}
}
// No unary inner nodes: choices live directly on the parent's child groups.
// The three reached parses score8,6,7. The repeated second pattern makes the
// score-six witness unique and forces one positive PROPER tension carrier.
inline fixture supported_tension() {
  fixture f{"nonunary-unique-optimum-proper-tension","AAAA",17};
  add(f,0,1,0);add(f,1,2,0);add(f,1,3,0);add(f,1,16,1);
  add(f,2,4,0);add(f,2,5,0);add(f,2,15,1);
  add(f,4,6,0);add(f,4,7,1);add(f,5,8,0);add(f,5,9,1);
  add(f,6,11,0);add(f,6,12,1);add(f,7,13,0);add(f,7,14,1);
  add(f,8,11,0);add(f,8,13,1);add(f,9,12,0);add(f,9,14,1);
  add(f,3,6,0);add(f,3,10,1);add(f,10,7,0);add(f,10,15,1);
  const char* names[]{"y1","y2","y3","y4","e","z"};const char* states[]{"AAAA","ACCC","CAAA","CCCC","CAAA","AAAA"};
  for(size_t i=0;i<6;++i){f.names[11+i]=names[i];f.states[11+i]=states[i];}return f;
}
inline fixture outside_span_better() {
  fixture f{"literal-prior-better-than-input-span","AAAA",12};
  add(f,0,1,0);add(f,1,2,0);add(f,1,11,1);add(f,2,3,0);add(f,2,4,1);add(f,3,5,0);add(f,3,6,1);add(f,6,7,0);add(f,6,8,1);add(f,4,9,0);add(f,4,10,1);
  const size_t leaf[]{5,7,8,9,10,11};const char* name[]{"y1","y3","e","y2","y4","z"};const char* state[]{"AAAA","CAAA","CAAA","ACCC","CCCC","AAAA"};
  for(size_t i=0;i<6;++i){f.names[leaf[i]]=name[i];f.states[leaf[i]]=state[i];}return f;
}
inline region_score check_whole(const fixture& observations,const graph& witness,error& err) {
  memory_budget query{32*mib};require(validate_semantics(witness,options(query),err),err);exact_leaf_observations(observations,witness,err);
  NC_CHECK(witness.text_equal(witness.reference_id,{reinterpret_cast<const uint8_t*>("ref"),3}));
  const auto shape=model_of(observations,witness);const auto literal=endpoint_score(observations,witness,err);NC_CHECK(exact_score(observations,shape)==literal);
  uint64_t records{};for(uint64_t e=0;e<witness.edges.size();++e)records+=witness.edges[e].mutation_count;NC_CHECK(records==literal.total&&!query.current());return literal;
}
// Each decision chooses a distinct unary intermediate, all leading to the next
// decision. No parent repeats a child. Every parse has the same invariant unary
// shape, with PARALLEL^LINKS formal source-edge derivations.
inline void parallel_chain(size_t links,size_t parallel,memory_budget& memory,graph& g,error& err,size_t reference_bytes=1) {
  NC_CHECK(links&&links<256&&parallel&&parallel<8);const size_t decisions=links+1,nodes=decisions+links*parallel,edges=2*links*parallel;
  NC_CHECK(reference_bytes&&reference_bytes<=65536);
  require(g.initialize({.nodes=nodes,.edges=edges,.strings=reference_bytes+4,.samples=1},options(memory),err),err);
  size_t at{};g.reference_sequence={0,reference_bytes};for(;at<reference_bytes;++at)g.strings[at]='A';g.reference_id=append_text(g,at,"ref",3);const auto name=append_text(g,at,"x",1);
  for(size_t n=0;n<nodes;++n)g.nodes[n].source_id=int64_t(100+n);
  g.nodes[links].compat_sample_present=true;g.nodes[links].compat_sample=name;g.nodes[links].samples_begin=0;g.nodes[links].sample_count=1;g.samples[0]=name;
  size_t edge{};for(size_t n=0;n<links;++n)for(size_t a=0;a<parallel;++a){const size_t intermediate=decisions+n*parallel+a;
    g.edges[edge]={.source_id=int64_t(1000+edge),.parent=n,.child=intermediate,.clade=0};++edge;
    g.edges[edge]={.source_id=int64_t(1000+edge),.parent=intermediate,.child=n+1,.clade=0};++edge;}
  NC_CHECK(at==reference_bytes+4&&edge==edges);require(finalize_graph(g,options(memory),err),err);require(validate_semantics(g,options(memory),err),err);
}
inline fixture source_fixture(const fixture& observations,const graph& g) {
  NC_CHECK(g.nodes.size()<=max_nodes&&g.edges.size()<=max_edges);
  fixture out{"emitted-family-independent-parses",observations.reference,size_t(g.nodes.size())};
  uint64_t to[max_nodes]{};size_t next=1;to[g.root]=0;
  for(uint64_t n=0;n<g.nodes.size();++n)if(n!=g.root)to[n]=next++;
  for(uint64_t n=0;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::leaf) {
    size_t original=observations.node_count;
    for(size_t k=0;k<observations.node_count;++k)if(observations.leaf(k)&&g.text_equal(g.nodes[n].compat_sample,{reinterpret_cast<const uint8_t*>(observations.names[k]),strlen(observations.names[k])})){original=k;break;}
    NC_CHECK(original<observations.node_count);out.names[to[n]]=observations.names[original];out.states[to[n]]=observations.states[original];
  }
  for(uint64_t n=0;n<g.nodes.size();++n){uint64_t clades[max_edges]{};size_t groups{};const auto& node=g.nodes[n];
    for(uint64_t k=0;k<node.outgoing_count;++k){const auto& e=g.edges[g.outgoing[node.outgoing_begin+k]];size_t group{};for(;group<groups&&clades[group]!=e.clade;++group){}if(group==groups)clades[groups++]=e.clade;add(out,to[e.parent],to[e.child],group);}}
  return out;
}
inline region_model labelled_parse(const fixture& observations,const fixture& source,const topology& t) {
  auto model=fixture_model(source,t.edges);
  for(uint64_t n=0;n<model.slots;++n)if(model.active[n]&&source.leaf(n)) {
    size_t original=observations.node_count;for(size_t k=0;k<observations.node_count;++k)if(observations.leaf(k)&&!strcmp(source.names[n],observations.names[k])){original=k;break;}
    NC_CHECK(original<observations.node_count);model.leaf[n]=int(original);
  }
  return model;
}
inline bool member(const fixture& observations,const graph& family,const graph& witness) {
  const auto f=source_fixture(observations,family);const auto truth=exhaustive(f);const auto actual=model_of(observations,witness);
  for(size_t t=0;t<truth.count;++t){const auto parse=labelled_parse(observations,f,truth.trees[t]);if(same_tree(parse,parse.ua,actual,actual.ua))return true;}return false;
}
inline void preserves_span(const fixture& observations,const graph& before,const graph& after) {
  const auto old_f=source_fixture(observations,before),new_f=source_fixture(observations,after);const auto old_span=exhaustive(old_f),new_span=exhaustive(new_f);
  for(size_t i=0;i<old_span.count;++i){const auto old_tree=labelled_parse(observations,old_f,old_span.trees[i]);bool found=false;
    for(size_t j=0;j<new_span.count;++j){const auto new_tree=labelled_parse(observations,new_f,new_span.trees[j]);if(same_tree(old_tree,old_tree.ua,new_tree,new_tree.ua)){found=true;break;}}
    NC_CHECK(found);
  }
}
} // namespace bounded_round_original
