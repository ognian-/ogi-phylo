#pragma once
#include "spr_oracle.hpp"
namespace app384_observation {
namespace t=app384;namespace s=app384_spr;using namespace ogi_phylo;
constexpr size_t max_records=4096,max_groups=4;
struct record {uint64_t neighborhood{},cut{},target{},total{},ua{};size_t group{};};
struct group {uint64_t ordinal{};s::basis_key key{};size_t first{},count{};};
struct trace {record records[max_records]{};group groups[max_groups]{};size_t count{},group_count{};unsigned atoms{};uint64_t copied_bytes{};bool bad{};};
inline void capture(void* context,const rs_scaffold_spr_pair_observation& in) noexcept {
 auto& out=*static_cast<trace*>(context);
 if(out.bad)return;
 if(!in.basis_words||in.basis_word_count!=4*out.atoms-2||in.basis_word_count>4*t::max_atoms-2||out.count==max_records){out.bad=true;return;}
 if(!out.group_count||out.groups[out.group_count-1].ordinal!=in.neighborhood){
  if(out.group_count==max_groups||(out.group_count&&in.neighborhood!=out.groups[out.group_count-1].ordinal+1)){out.bad=true;return;}
  auto& g=out.groups[out.group_count++];g.ordinal=in.neighborhood;g.first=out.count;g.key.count=in.basis_word_count;::memcpy(g.key.words,in.basis_words,in.basis_word_count*sizeof(uint64_t));out.copied_bytes+=in.basis_word_count*sizeof(uint64_t);
 }
 auto& g=out.groups[out.group_count-1];if(g.key.count!=in.basis_word_count||::memcmp(g.key.words,in.basis_words,in.basis_word_count*sizeof(uint64_t))){out.bad=true;return;}
 out.records[out.count++]={in.neighborhood,in.cut,in.target,in.total,in.ua,out.group_count-1};++g.count;out.copied_bytes+=sizeof(record);
}
struct summary {t::key final_key{};t::objective final_score{};uint64_t pairs{},cuts{},accepted{};bool root_cut{},root_edge{},protected_move{},winning{},losing{},ties{};};
inline summary validate(const t::literal& f,const trace& observed,const rs_scaffold_spr_metrics& metrics,const t::members* required=nullptr,size_t required_count=0){
 A384(!observed.bad&&observed.atoms==f.input.atoms&&observed.count==metrics.spr.observations_emitted&&observed.count==metrics.spr.pairs_completed&&!metrics.spr.observation_saturated);
 const auto order=s::input_order(f);auto expected_basis=s::source(f,order);summary out{};out.final_key=t::canonical(f.whole,f.whole.envelope);out.final_score=t::scalar_score(f.whole,f.input);
 for(size_t gi=0;gi<observed.group_count;++gi){const auto& group=observed.groups[gi];const auto expected_key=s::encode(expected_basis);A384(group.key.count==expected_key.count&&!::memcmp(group.key.words,expected_key.words,expected_key.count*sizeof(uint64_t)));const auto basis=s::decode(group.key.words,group.key.count,f.input.atoms);A384(t::equal(out.final_key,s::key(f,basis,order)));const auto reference=s::enumerate(f,basis,order,required,required_count);A384(reference.pair_count==group.count&&reference.pair_count);
  out.root_cut|=reference.root_cut;out.root_edge|=reference.root_target;out.protected_move|=reference.protected_cut;
  for(size_t n=0;n<group.count;++n){const auto& got=observed.records[group.first+n];const auto& wanted=reference.pairs[n];A384(got.group==gi&&got.neighborhood==group.ordinal&&got.cut==wanted.cut&&got.target==wanted.target&&got.total==wanted.objective.total&&got.ua==wanted.objective.ua);
   const auto candidate=s::candidate(f,basis,order,reference,n,required,required_count);const auto expanded=s::expand(f,candidate,order);const auto truth=t::scalar_score(expanded,f.input);A384(truth.total==got.total&&truth.ua==got.ua);for(size_t r=0;r<required_count;++r)A384(t::has_clade(expanded,required[r]));
   out.winning|=got.total<reference.initial.total;out.losing|=got.total>reference.minimum;out.ties|=got.total==reference.initial.total;
  }
  out.pairs=t::add(out.pairs,reference.pair_count);out.cuts=t::add(out.cuts,reference.cut_count);out.final_score=reference.best;
  if(reference.minimum<reference.initial.total){++out.accepted;A384(reference.best_pair!=size_t(-1));const auto best=s::candidate(f,basis,order,reference,reference.best_pair,required,required_count);out.final_key=s::key(f,best,order);expected_basis=s::canonical(best,f,order);}else{A384(gi+1==observed.group_count);out.final_key=s::key(f,basis,order);}
 }
 A384(metrics.spr.pairs_available==out.pairs&&metrics.spr.pairs_completed==out.pairs&&metrics.spr.cuts_attempted==out.cuts&&metrics.spr.cuts_completed==out.cuts&&metrics.search.accepted==out.accepted);
 A384(metrics.search.candidates==1+observed.group_count+out.pairs+out.accepted&&metrics.search.score==out.final_score.total&&metrics.search.ua==out.final_score.ua);
 if(observed.group_count)A384(metrics.search.neighborhoods==observed.group_count&&metrics.spr.observation_work&&metrics.spr.observation_work<=metrics.search.work&&observed.copied_bytes);else A384(!out.pairs&&!out.accepted&&metrics.search.candidates==1);
 return out;
}
inline void same(const trace& a,const trace& b){A384(!a.bad&&!b.bad&&a.count==b.count&&a.group_count==b.group_count&&a.atoms==b.atoms);for(size_t n=0;n<a.group_count;++n){const auto& x=a.groups[n];const auto& y=b.groups[n];A384(x.ordinal==y.ordinal&&x.first==y.first&&x.count==y.count&&x.key.count==y.key.count&&!::memcmp(x.key.words,y.key.words,x.key.count*sizeof(uint64_t)));}for(size_t n=0;n<a.count;++n){const auto& x=a.records[n];const auto& y=b.records[n];A384(x.neighborhood==y.neighborhood&&x.cut==y.cut&&x.target==y.target&&x.total==y.total&&x.ua==y.ua&&x.group==y.group);}}
inline bool matches(const rs_scaffold_spr_endpoint& endpoint,const t::literal& f,const trace& trace,const t::members* required=nullptr,size_t required_count=0){const auto order=s::input_order(f);if(t::equal(t::canonical(f.whole,f.whole.envelope),endpoint)){const auto score=t::scalar_score(f.whole,f.input);A384(score.total==endpoint.total&&score.ua==endpoint.ua);return true;}for(size_t gi=0;gi<trace.group_count;++gi){const auto& g=trace.groups[gi];const auto basis=s::decode(g.key.words,g.key.count,f.input.atoms);const auto table=s::enumerate(f,basis,order,required,required_count);for(size_t n=0;n<g.count;++n){const auto candidate=s::candidate(f,basis,order,table,n,required,required_count);if(t::equal(s::key(f,candidate,order),endpoint)){A384(endpoint.total==table.pairs[n].objective.total&&endpoint.ua==table.pairs[n].objective.ua);return true;}}}return false;}
} // namespace app384_observation
