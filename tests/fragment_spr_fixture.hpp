#pragma once
#include "larch3_science_fixture.hpp"
#include "scored_spr_fixture.hpp"

// Bounded test-only adaptation of test_larch3_spr_batch.cpp's independent
// parent/ordered-child model. No production proposal/apply/score/snapshot calls.
namespace fragment_spr_test {
using namespace ogi_phylo;
constexpr uint64_t none=__UINT64_MAX__,capacity=64,site_capacity=8;
inline bool fixture(graph& g,const load_options& options,error& err,bool uniform=false){
  constexpr uint64_t parents[]{none,0,1,2,2,3,3,4,4,1};
  constexpr int32_t noisy[]{0,0,1,2,2,0,1,0,1,0};
  uint64_t changes{};for(uint64_t n=1;n<10;++n)changes+=uint64_t(!uniform&&noisy[n]!=noisy[parents[n]])+uint64_t(n==1);
  if(!g.initialize({.nodes=10,.edges=9,.mutations=changes,.alleles=changes,.strings=40,.samples=5},options,err))return false;
  for(uint64_t i=0;i<40;++i)g.strings[i]=uint8_t((i*37)%251);g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  constexpr uint8_t reference_id[]{'r','e','f',0,'c','l','i','p'};for(unsigned i=0;i<8;++i)g.strings[3+i]=reference_id[i];g.reference_id={3,8};
  uint64_t clades[10]{},at{},leaf{};for(uint64_t n=0;n<10;++n){g.nodes[n].source_id=n%2?-17:991;if(n>=5){g.strings[16+leaf*2]='L';g.strings[17+leaf*2]=uint8_t('0'+leaf);g.samples[leaf]={16+leaf*2,2};g.nodes[n].samples_begin=leaf++;g.nodes[n].sample_count=1;}
    if(!n)continue;auto& e=g.edges[n-1];e={.source_id=int64_t(n*17),.parent=parents[n],.child=n,.clade=clades[parents[n]]++,.mutation_begin=at,.weight=n==1?-0.0f:float(n+1)};
    if(!uniform&&noisy[n]!=noisy[parents[n]]){++e.mutation_count;g.mutations[at]={.position=1,.parent=noisy[parents[n]],.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=noisy[n];}
    if(n==1){++e.mutation_count;g.mutations[at]={.position=2,.parent=0,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=1;}}
  return at==changes&&finalize_graph(g,options,err);
}
struct node {uint64_t parent{none},incoming{none},children[capacity]{},degree{};int32_t bases[site_capacity]{};node_kind kind{};bool active{};};
struct edge {uint64_t parent{},child{};float weight{};bool active{};};
struct model {
  node nodes[capacity]{};edge edges[256]{};uint64_t active[capacity]{},active_count{},slots{},edge_slots{},root{},sites{};
  bool initialize(const graph& source){if(source.nodes.size()>capacity-8||source.edges.size()>220||source.reference_sequence.size>site_capacity)return false;
    slots=source.nodes.size();edge_slots=source.edges.size();active_count=slots;root=source.root;sites=source.reference_sequence.size;
    for(uint64_t n=0;n<slots;++n){auto& out=nodes[n];out.active=true;out.kind=source.nodes[n].kind;active[n]=n;for(uint64_t p=0;p<sites;++p)out.bases[p]=larch3_test::base(source,n,int32_t(p+1));
      if(n!=root){out.incoming=source.incoming[source.nodes[n].incoming_begin];out.parent=source.edges[out.incoming].parent;}for(uint64_t j=0;j<source.nodes[n].outgoing_count;++j)out.children[out.degree++]=source.edges[source.outgoing[source.nodes[n].outgoing_begin+j]].child;}
    for(uint64_t e=0;e<edge_slots;++e)edges[e]={source.edges[e].parent,source.edges[e].child,source.edges[e].weight,true};return true;}
  bool valid(uint64_t src,uint64_t dst)const{if(src==root||dst==root||src==dst||src==nodes[root].children[0])return false;const auto parent=nodes[src].parent;
    if(nodes[parent].degree==2&&(dst==parent||nodes[dst].parent==parent))return false;for(auto n=dst;n!=root;n=nodes[n].parent)if(n==src)return false;return true;}
  void remove_child(uint64_t parent,uint64_t child){auto& n=nodes[parent];uint64_t at{};while(at<n.degree&&n.children[at]!=child)++at;for(uint64_t i=at+1;i<n.degree;++i)n.children[i-1]=n.children[i];--n.degree;}
  uint64_t add_edge(uint64_t parent,uint64_t child){const auto id=edge_slots++;edges[id]={parent,child,1.0f,true};nodes[parent].children[nodes[parent].degree++]=child;nodes[child].parent=parent;nodes[child].incoming=id;return id;}
  spr_result apply(uint64_t src,uint64_t dst){const auto parent=nodes[src].parent,dp=nodes[dst].parent;const bool suppress=nodes[parent].degree==2;const auto graft=slots++;
    spr_result move{.src=src,.dst=dst,.old_parent=parent,.old_destination_parent=dp,.new_parent=graft,.suppressed=suppress};move.removed_edges[move.removed_count++]=nodes[src].incoming;uint64_t grand=none;
    if(suppress){grand=nodes[parent].parent;move.bridge_child=nodes[parent].children[nodes[parent].children[0]==src?1:0];move.removed_edges[move.removed_count++]=nodes[parent].incoming;move.removed_edges[move.removed_count++]=nodes[move.bridge_child].incoming;}move.removed_edges[move.removed_count++]=nodes[dst].incoming;
    nodes[graft]={};nodes[graft].active=true;nodes[graft].kind=node_kind::inner;for(uint64_t p=0;p<sites;++p)nodes[graft].bases[p]=nodes[dp].bases[p];remove_child(parent,src);remove_child(dp,dst);for(unsigned i=0;i<move.removed_count;++i)edges[move.removed_edges[i]].active=false;
    if(suppress){remove_child(grand,parent);nodes[parent].active=false;uint64_t at{};while(active[at]!=parent)++at;active[at]=active[--active_count];move.new_edges[move.new_count++]=add_edge(grand,move.bridge_child);}active[active_count++]=graft;
    move.new_edges[move.new_count++]=add_edge(dp,graft);move.new_edges[move.new_count++]=add_edge(graft,dst);move.new_edges[move.new_count++]=add_edge(graft,src);return move;}
  uint64_t endpoint_score()const{uint64_t score{};for(uint64_t e=0;e<edge_slots;++e)if(edges[e].active)for(uint64_t p=0;p<sites;++p)score+=nodes[edges[e].parent].bases[p]!=nodes[edges[e].child].bases[p];return score;}
  bool score(uint64_t& total,uint64_t& ua,int32_t (&assigned)[capacity][site_capacity])const{uint64_t order[capacity]{root},count=1;
    for(uint64_t head=0;head<count;++head)for(uint64_t c=0;c<nodes[order[head]].degree;++c){if(count==capacity)return false;order[count++]=nodes[order[head]].children[c];}if(count!=active_count)return false;
    total=ua=0;uint64_t costs[capacity][4]{};uint8_t masks[capacity]{};for(uint64_t p=0;p<sites;++p){for(uint64_t at=count;at-- >0;){const auto n=order[at];uint64_t minimum=none;uint8_t mask{};
        for(int32_t b=0;b<4;++b){uint64_t cost{};if(nodes[n].kind==node_kind::leaf)cost=nodes[n].bases[p]==b?0:1000000;else for(uint64_t c=0;c<nodes[n].degree;++c){const auto child=nodes[n].children[c];uint64_t best=none;for(int32_t d=0;d<4;++d){const auto value=costs[child][d]+uint64_t(b!=d);if(value<best)best=value;}cost+=best;}
          costs[n][b]=cost;if(cost<minimum){minimum=cost;mask=uint8_t(1u<<b);}else if(cost==minimum)mask|=uint8_t(1u<<b);}masks[n]=mask;}
      const auto fixed=nodes[root].bases[p];total+=costs[root][fixed];for(uint64_t at=0;at<count;++at){const auto n=order[at];int32_t chosen=fixed;if(n!=root){chosen=assigned[nodes[n].parent][p];if(!(masks[n]&(1u<<chosen))){chosen=0;while(!(masks[n]&(1u<<chosen)))++chosen;}}assigned[n][p]=chosen;}
      for(uint64_t c=0;c<nodes[root].degree;++c)ua+=assigned[root][p]!=assigned[nodes[root].children[c]][p];}return true;}
};
inline uint64_t draw(uint64_t& state){if(!state)state=0x9e3779b97f4a7c15ULL;state^=state>>12;state^=state<<25;state^=state>>27;return state*2685821657736338717ULL;}
inline uint64_t key(uint64_t seed,uint64_t id){uint64_t x=seed+0x9e3779b97f4a7c15ULL*(id+1);x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
inline bool same_move(const spr_result& a,const spr_result& b){if(a.src!=b.src||a.dst!=b.dst||a.old_parent!=b.old_parent||a.old_destination_parent!=b.old_destination_parent||a.new_parent!=b.new_parent||a.bridge_child!=b.bridge_child||a.suppressed!=b.suppressed||a.removed_count!=b.removed_count||a.new_count!=b.new_count)return false;
  for(unsigned i=0;i<4;++i)if(a.removed_edges[i]!=b.removed_edges[i]||a.new_edges[i]!=b.new_edges[i])return false;return true;}
inline bool payload(const graph& source,const ogi_phylo::node& old,const graph& output,const ogi_phylo::node& actual){
  if(old.kind!=actual.kind||old.compat_sample_present!=actual.compat_sample_present||old.sample_count!=actual.sample_count||old.annotation_count!=actual.annotation_count||!larch3_test::same_text(source,old.label,output,actual.label)||!larch3_test::same_text(source,old.compat_sample,output,actual.compat_sample))return false;
  for(uint64_t i=0;i<old.sample_count;++i)if(!larch3_test::same_text(source,source.samples[old.samples_begin+i],output,output.samples[actual.samples_begin+i]))return false;
  for(uint64_t i=0;i<old.annotation_count;++i)if(!larch3_test::same_text(source,source.annotations[old.annotations_begin+i],output,output.annotations[actual.annotations_begin+i]))return false;return true;
}
inline bool exact_output(const graph& source,const model& m,const graph& output,uint64_t score,uint64_t ua){int32_t assigned[capacity][site_capacity]{};uint64_t expected{},expected_ua{};
  if(!m.score(expected,expected_ua,assigned)||expected!=score||expected_ua!=ua||output.nodes.size()!=m.active_count||output.edges.size()+1!=m.active_count||output.newick.size||!larch3_test::same_text(source,source.reference_id,output,output.reference_id)||!larch3_test::same_text(source,source.reference_sequence,output,output.reference_sequence))return false;
  uint64_t remap[capacity]{},at{};for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){remap[n]=at;const auto& actual=output.nodes[at++];if(actual.source_id!=int64_t(n)||actual.kind!=m.nodes[n].kind)return false;
    if(n<source.nodes.size()){if(!payload(source,source.nodes[n],output,actual))return false;}else if(actual.label.size||actual.compat_sample_present||actual.sample_count||actual.annotation_count)return false;for(uint64_t p=0;p<m.sites;++p)if(larch3_test::base(output,at-1,int32_t(p+1))!=assigned[n][p])return false;}
  if(output.root!=remap[m.root])return false;uint64_t edge_at{},mutations{};for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active)for(uint64_t c=0;c<m.nodes[n].degree;++c){const auto child=m.nodes[n].children[c],id=m.nodes[child].incoming;const auto& edge=output.edges[edge_at++];
    if(edge.parent!=remap[n]||edge.child!=remap[child]||edge.source_id!=int64_t(id)||edge.clade!=c||larch3_test::float_bits(edge.weight)!=larch3_test::float_bits(m.edges[id].weight))return false;uint64_t cursor{};
    for(uint64_t p=0;p<m.sites;++p)if(assigned[n][p]!=assigned[child][p]){if(cursor>=edge.mutation_count)return false;const auto& mutation=output.mutations[edge.mutation_begin+cursor++];
      if(mutation.position!=int32_t(p+1)||mutation.parent!=assigned[n][p]||!mutation.has_reference||mutation.reference!=fitch_test::reference(source.strings[source.reference_sequence.offset+p])||mutation.allele_count!=1||output.alleles[mutation.alleles_begin]!=assigned[child][p]||mutation.chromosome.size)return false;++mutations;}if(cursor!=edge.mutation_count)return false;}
  return mutations==score&&output.mutations.size()==score&&output.alleles.size()==score;
}
inline bool replay(const graph& source,uint64_t seed,uint64_t id,uint64_t trials,uint64_t attempts_limit,const larch3::resident_spr_job_report& actual,model& m,bool published=true){
  if(!m.initialize(source))return false;uint64_t score{},ua{},accepted{},ties{},worse{};int32_t assigned[capacity][site_capacity]{};if(!m.score(score,ua,assigned))return false;uint64_t state=key(seed,id);
  if(actual.initial_rng_state!=state||actual.initial.score!=score||actual.initial.ua_score!=ua||actual.initial_node_slots!=m.slots||actual.initial_edge_slots!=m.edge_slots)return false;
  for(uint64_t k=0;k<trials;++k){const auto& t=actual.trials[k];if(t.state_before!=state||t.incumbent_score!=score||t.incumbent_ua_score!=ua)return false;uint64_t attempts{},src{},dst{};
    do{src=m.active[draw(state)%m.active_count];dst=m.active[draw(state)%m.active_count];if(++attempts>attempts_limit)return false;}while(!m.valid(src,dst));
    const auto before=m;const auto move=m.apply(src,dst);uint64_t candidate{},candidate_ua{};
    if(!m.score(candidate,candidate_ua,assigned)||!same_move(move,t.move)||t.state_after!=state||t.attempts!=attempts||t.invalid_proposals+1!=attempts||t.candidate_score!=candidate||t.candidate_ua_score!=candidate_ua||t.query.score!=candidate||t.query.ua_score!=candidate_ua||t.node_slots!=m.slots||t.edge_slots!=m.edge_slots||t.candidate_nodes!=m.active_count||t.candidate_edges+1!=m.active_count||t.accepted!=(candidate<score))return false;
    if(candidate<score){score=candidate;ua=candidate_ua;++accepted;}else{candidate==score?++ties:++worse;const auto slots=m.slots,edges=m.edge_slots;m=before;m.slots=slots;m.edge_slots=edges;}
    if(t.retained_nodes!=m.active_count||t.retained_edges+1!=m.active_count)return false;}
  return actual.completed_trials==trials&&actual.query_count==trials+1&&actual.accepted==accepted&&actual.ties==ties&&actual.worse==worse&&actual.final_score==score&&actual.final_ua_score==ua&&actual.final_rng_state==state&&actual.working.node_slots==m.slots&&actual.working.edge_slots==m.edge_slots&&(!published||(actual.compact.mutations==m.endpoint_score()&&actual.reassignment.source_score==m.endpoint_score()&&actual.reassignment.score==score&&actual.validation.score==score&&actual.validation.ua_score==ua));
}
} // namespace fragment_spr_test
