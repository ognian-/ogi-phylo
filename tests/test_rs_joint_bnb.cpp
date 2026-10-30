#include "rs_joint_fixture.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace jf=rs_joint_test;namespace ef=rs_envelope_test;namespace cf=rs_context_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
const char* stage="setup";
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS joint BnB:%d %s stage=%s\n",line,expression,stage);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
constexpr const char* first="(((a,b),c),((d,e),f))";
constexpr const char* second="(((a,c),b),((d,f),e))";
ef::configuration proper(unsigned repeats=1){auto out=jf::observations();out.sites=repeats;const uint8_t masks[]{1,2,1,2,1,2};for(unsigned site=0;site<repeats;++site)for(unsigned leaf=0;leaf<6;++leaf)out.masks[leaf][site]=masks[leaf];return out;}
rs_joint_limits direct_limits(){rs_joint_limits out{};out.response_cache_cells=0;out.bound_completion=false;out.candidate_completion=false;out.reduce_dominated=false;return out;}
void fixed(rs_fold& out,memory_budget& owner,const char* shape,const ef::configuration& data,bool collision){memory_budget raw{16*mib};graph graph{};error err{};rs_fold_metrics report{};CHECK(cf::fixture(graph,{.memory=&raw},err,shape,jf::direct_domain(data))&&out.initialize(graph,{.memory=&owner,.force_hash_collisions=collision},{},report,err));}
void unite(rs_fold& out,memory_budget& owner,const rs_fold& a,const rs_fold& b,memory_budget& query,bool collision){error err{};rs_union_metrics report{};CHECK(out.union_from(a,b,{.memory=&owner,.force_hash_collisions=collision},query,{},report,err)&&!query.current());}
struct classes {uint64_t count{},site[8]{},weight[8]{};};
classes dense_classes(const ef::configuration& data){classes out{};for(uint64_t site=0;site<data.sites;++site){uint64_t selected=none;
  for(uint64_t id=0;id<out.count;++id){bool same=data.reference[site]==data.reference[out.site[id]];for(unsigned leaf=0;leaf<6;++leaf)same=same&&data.masks[leaf][site]==data.masks[leaf][out.site[id]];if(same){selected=id;break;}}
  if(selected==none){selected=out.count++;out.site[selected]=site;}++out.weight[selected];}return out;
}
struct response {uint64_t baseline{},message[8][4]{};uint8_t mask[8]{};bool keep{true};};
struct slot {uint64_t count{};response alternatives[8]{};};
struct expected {uint64_t raw{},retained{},scored{},pruned{},prefixes{},cuts{},partial{},depth{},seed{none},incumbents{},winner{},total{},ua{},classes{};bool branched{};};
expected independent(const rs_fold& grammar,const ef::configuration& data,bool reduce,bool branch){
  error err{};jf::derivations raw{};CHECK(jf::enumerate_current(grammar,raw,err));const auto global=dense_classes(data);slot slots[4][2]{};rs_form_view root{};CHECK(grammar.form_view(grammar.root_form(),root,err)&&root.partition_count<=4);
  for(uint64_t p=0;p<root.partition_count;++p){rs_partition_ref part{};rs_partition_view pv{};CHECK(grammar.partition_at(grammar.root_form(),p,part,err)&&grammar.partition_view(part,pv,err)&&pv.slot_count==2);
    for(unsigned s=0;s<2;++s){rs_slot_ref selected{};rs_slot_view view{};CHECK(grammar.slot_at(part,s,selected,err)&&grammar.slot_view(selected,view,err)&&view.alternative_count<=8);auto& output=slots[p][s];output.count=view.alternative_count;
      for(uint64_t a=0;a<output.count;++a){rs_form_ref form{};char shape[128]{};CHECK(grammar.alternative_at(selected,a,form,err)&&jf::fixed_display(grammar,form,shape,err));auto& profile=output.alternatives[a];
        for(uint64_t c=0;c<global.count;++c){const auto row=ef::exhaustive(shape,data,global.site[c]);uint64_t minimum=none;for(unsigned state=0;state<4;++state)if(row.inside[state]<minimum)minimum=row.inside[state];profile.baseline+=minimum*global.weight[c];
          for(unsigned state=0;state<4;++state){profile.message[c][state]=row.message[state];if(row.inside[state]==minimum)profile.mask[c]|=uint8_t(1u<<state);}}
      }
      if(reduce)for(uint64_t a=0;a<output.count;++a)for(uint64_t b=0;b<output.count;++b){const auto& x=output.alternatives[a];const auto& y=output.alternatives[b];bool equal=true;for(uint64_t c=0;c<global.count;++c)equal=equal&&x.mask[c]==y.mask[c];if(equal&&(y.baseline<x.baseline||(y.baseline==x.baseline&&b<a)))output.alternatives[a].keep=false;}
    }
  }
  expected out{};out.raw=raw.count;out.classes=global.count;
  for(uint64_t i=0;i<raw.count;++i)if(slots[raw.partitions[i]][0].alternatives[raw.choices[i][0]].keep&&slots[raw.partitions[i]][1].alternatives[raw.choices[i][1]].keep){++out.retained;if(out.seed==none)out.seed=i;}
  CHECK(out.retained&&out.seed!=none);const auto domain=jf::direct_domain(data);const auto initial=cf::full_score(raw.trees[out.seed],domain);out.winner=out.seed;out.total=initial.total;out.ua=initial.ua;
  const auto leaf=[&](uint64_t p,const uint64_t (&choices)[2])->uint64_t{for(uint64_t i=0;i<raw.count;++i)if(raw.partitions[i]==p&&raw.choices[i][0]==choices[0]&&raw.choices[i][1]==choices[1])return i;CHECK(false);return none;};
  out.branched=branch&&out.retained>1;
  if(!out.branched){out.scored=out.retained;const auto best=jf::exhaustive(raw,data);out.winner=best.ordinal;out.total=best.total;out.ua=best.ua;out.seed=none;return out;}
  out.scored=1;out.incumbents=1;
  for(uint64_t p=0;p<root.partition_count;++p){uint64_t choices[2]{};
    const auto visit=[&](auto&& self,unsigned depth)->void{
      if(depth==2){const auto id=leaf(p,choices);if(id==out.seed)return;++out.scored;const auto score=cf::full_score(raw.trees[id],domain);if(score.total<out.total){out.winner=id;out.total=score.total;out.ua=score.ua;++out.incumbents;}return;}
      ++out.prefixes;if(depth>out.depth)out.depth=depth;uint64_t bound{};
      for(uint64_t c=0;c<global.count;++c){uint64_t minimum=none;for(unsigned state=0;state<4;++state){uint64_t sum=state!=data.reference[global.site[c]];
        for(unsigned s=0;s<2;++s){uint64_t value=none;if(s<depth)value=slots[p][s].alternatives[choices[s]].message[c][state];else for(uint64_t a=0;a<slots[p][s].count;++a)if(slots[p][s].alternatives[a].keep&&slots[p][s].alternatives[a].message[c][state]<value)value=slots[p][s].alternatives[a].message[c][state];sum+=value;}if(sum<minimum)minimum=sum;}
        bound+=global.weight[c]*minimum;}
      if(bound>=out.total){uint64_t span{},uncovered{};for(uint64_t i=0;i<raw.count;++i){if(raw.partitions[i]!=p)continue;bool matches=slots[p][0].alternatives[raw.choices[i][0]].keep&&slots[p][1].alternatives[raw.choices[i][1]].keep;for(unsigned s=0;s<depth;++s)matches=matches&&raw.choices[i][s]==choices[s];span+=matches;uncovered+=matches&&i!=out.seed;}out.pruned+=uncovered;if(uncovered){++out.cuts;out.partial+=span>1;}return;}
      for(uint64_t a=0;a<slots[p][depth].count;++a)if(slots[p][depth].alternatives[a].keep){choices[depth]=a;self(self,depth+1);}
    };visit(visit,0);
  }
  CHECK(out.scored+out.pruned==out.retained);const auto exact=jf::exhaustive(raw,data);CHECK(out.winner==exact.ordinal&&out.total==exact.total&&out.ua==exact.ua);return out;
}
void unavailable(const rs_fold& out,const rs_joint_metrics& r){CHECK(!out.usable()&&!r.completed&&!r.prepared&&!r.optimal&&!r.verified&&!r.score&&!r.ua_score&&!r.verification.completed&&!r.verification.score&&!r.verification.ua_score);}
void no_branch(const rs_joint_metrics& r){CHECK(!r.branched&&!r.derivations_pruned&&!r.prefixes_visited&&!r.prefixes_pruned&&!r.partial_prefixes_pruned&&!r.max_prefix_depth&&!r.bound_passes&&!r.bound_class_cells&&!r.bound_work&&!r.leaf_work&&!r.seed_derivations&&r.seed_derivation==none&&!r.incumbent_attempts&&!r.incumbents_verified&&!r.incumbent_work&&!r.incumbent_score_work&&!r.incumbent_materialized_nodes&&!r.incumbent_topology_copy_bytes);}
void verify(const rs_fold& grammar,const rs_fold& winner,const ef::configuration& data,const rs_joint_limits& limits,const rs_joint_metrics& r,memory_budget& query){
  const auto expected=independent(grammar,data,limits.reduce_profiles,limits.branch_and_bound);error err{};jf::derivations raw{};CHECK(jf::enumerate_current(grammar,raw,err));
  CHECK(r.completed&&r.prepared&&r.optimal&&r.verified&&r.status==rs_status::complete&&winner.usable()&&r.branched==expected.branched);
  CHECK(r.derivations==expected.raw&&r.retained_derivations==expected.retained&&r.derivations_scored==expected.scored&&r.derivations_pruned==expected.pruned&&r.derivations_scored+r.derivations_pruned==r.retained_derivations);
  CHECK(r.selected_derivation==expected.winner&&r.selected_partition==raw.partitions[expected.winner]&&r.score==expected.total&&r.ua_score==expected.ua&&jf::topology(winner,raw.trees[expected.winner],err));
  CHECK(r.verification.completed&&r.verification.score==expected.total&&r.verification.ua_score==expected.ua&&r.classes==expected.classes&&r.classes_completed==expected.classes&&r.class_derivation_cells==expected.classes*expected.scored);
  if(expected.branched){CHECK(!r.batches&&!r.batch_capacity&&r.seed_derivations==1&&r.seed_derivation==expected.seed&&r.prefixes_visited==expected.prefixes&&r.bound_passes==expected.prefixes&&r.prefixes_pruned==expected.cuts&&r.partial_prefixes_pruned==expected.partial&&r.max_prefix_depth==expected.depth);
    CHECK(r.bound_class_cells==expected.classes*expected.prefixes&&r.incumbent_attempts==expected.incumbents&&r.incumbents_verified==expected.incumbents&&r.incumbent_work&&r.incumbent_score_work&&r.bound_work&&r.leaf_work);
    CHECK(r.incumbent_materialized_nodes==expected.incumbents*winner.node_count()&&r.incumbent_topology_copy_bytes==expected.incumbents*r.topology_copy_bytes);
    CHECK(r.work>=r.profile_work+r.bound_work+r.leaf_work+r.incumbent_work+r.verification.work);
  }else{no_branch(r);CHECK(r.batches&&r.batch_capacity);}
  const auto passes=(r.profile_alternatives?1+r.profile_equality_passes:0)+(expected.branched?expected.prefixes+expected.scored:r.batches);
  const auto width=expected.classes<limits.tile_classes?expected.classes:limits.tile_classes;
  CHECK(r.tiles==((expected.classes+width-1)/width)*passes&&r.node_class_cells==r.reachable_forms*expected.classes*passes);
  rs_score_metrics direct{};CHECK(winner.score({},direct,err,&query)&&direct.completed&&direct.score==expected.total&&direct.ua_score==expected.ua&&!query.current());
}
uint64_t envelope(const rs_fold& grammar,const ef::configuration& data){memory_budget query{16*mib};error err{};jf::derivations raw{};CHECK(jf::enumerate_current(grammar,raw,err));uint64_t expected{};
  for(uint64_t site=0;site<data.sites;++site){auto single=data;single.sites=1;single.reference[0]=data.reference[site];for(unsigned leaf=0;leaf<6;++leaf)single.masks[leaf][0]=data.masks[leaf][site];expected+=jf::exhaustive(raw,single).total;}
  {buffer<rs_envelope_row> rows{};rs_envelope_metrics report{};CHECK(grammar.envelopes(query,{},rows,report,err)&&report.completed&&report.relaxed_total==expected);}CHECK(!query.current());return expected;
}
void matrix(const rs_fold& grammar,const ef::configuration& data,bool emit=false){const bool modes[]{false,true};const uint64_t tiles[]{1,4};const auto before=envelope(grammar,data);
  for(bool reduction:modes)for(bool branch:modes)for(auto tile:tiles){memory_budget output{16*mib},query{16*mib};error err{};
    {buffer<uint8_t> baseline_storage{output};CHECK(baseline_storage.resize(37,err));const auto baseline=output.current();CHECK(baseline);
      {rs_fold winner{};rs_joint_limits limits=direct_limits();limits.reduce_profiles=reduction;limits.branch_and_bound=branch;limits.tile_classes=tile;limits.batch_derivations=3;rs_joint_metrics report{};CHECK(winner.optimize_root_from(grammar,{.memory=&output},query,limits,report,err));
        if(emit&&reduction&&tile==1)printf("bnb_proper branch=%u raw=%llu retained=%llu scored=%llu pruned=%llu proper_prefix_prunes=%llu incumbents=%llu work=%llu query_peak_bytes=%llu output_peak_bytes=%llu output_baseline_bytes=%llu\n",unsigned(branch),static_cast<unsigned long long>(report.derivations),static_cast<unsigned long long>(report.retained_derivations),static_cast<unsigned long long>(report.derivations_scored),static_cast<unsigned long long>(report.derivations_pruned),static_cast<unsigned long long>(report.partial_prefixes_pruned),static_cast<unsigned long long>(report.incumbents_verified),static_cast<unsigned long long>(report.work),static_cast<unsigned long long>(query.peak()),static_cast<unsigned long long>(output.peak()),static_cast<unsigned long long>(baseline));
        verify(grammar,winner,data,limits,report,query);}
      CHECK(output.current()==baseline&&!query.current());
    }CHECK(!output.current()&&!query.current());
  }CHECK(envelope(grammar,data)==before);
}
void directed_weighted_reordered_generated(){stage="true proper-prefix incumbent improvement";const bool modes[]{false,true};const unsigned weights[]{1,3};
  for(bool collision:modes)for(bool reversed:modes)for(auto weight:weights){memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},query{16*mib};const auto data=proper(weight);
    {rs_fold a{},b{},grammar{};fixed(a,a_memory,reversed?second:first,data,collision);fixed(b,b_memory,reversed?first:second,data,collision);unite(grammar,u_memory,a,b,query,collision);
      if(!reversed&&weight==1){jf::derivations raw{};error err{};CHECK(jf::enumerate_current(grammar,raw,err)&&raw.count==4);const uint64_t total[]{3,2,3,2},ua[]{0,0,1,0};for(unsigned i=0;i<4;++i){const auto exact=cf::full_score(raw.trees[i],jf::direct_domain(data));CHECK(exact.total==total[i]&&exact.ua==ua[i]);}
        const auto expected=independent(grammar,data,true,true);CHECK(expected.retained==4&&expected.scored==2&&expected.pruned==2&&expected.seed==0&&expected.incumbents==2&&expected.winner==1&&expected.total==2&&expected.prefixes==3&&expected.cuts==1&&expected.partial==1&&expected.depth==1);}
      matrix(grammar,data,!collision&&!reversed&&weight==1);matrix(a,data);
    }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current());
  }
  stage="gap and earlier-UA1 TOTAL ties";
  for(unsigned test=0;test<2;++test){auto data=jf::observations();if(test){data.sites=1;const uint8_t masks[]{1,1,2,2,1,2};for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][0]=masks[leaf];}
    memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},query{16*mib};
    {rs_fold a{},b{},grammar{};fixed(a,a_memory,first,data,true);fixed(b,b_memory,"((a,(b,c)),(d,(e,f)))",data,true);unite(grammar,u_memory,a,b,query,true);const auto exact=independent(grammar,data,true,true);
      if(!test)CHECK(envelope(grammar,data)==7&&exact.total==9);else CHECK(exact.winner==0&&exact.total==3&&exact.ua==1);matrix(grammar,data);
    }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current());
  }
  stage="earliest retained raw seed2 across root partitions";auto weighted=proper(3);const uint8_t x[]{1,1,2,2,1,1},y[]{1,2,1,2,1,1};for(unsigned leaf=0;leaf<6;++leaf)for(unsigned site=0;site<3;++site)weighted.masks[leaf][site]=site?y[leaf]:x[leaf];
  {memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},c_memory{16*mib},v_memory{16*mib},query{16*mib};
    {rs_fold a{},b{},grammar{},cross{},both{};fixed(a,a_memory,"(((a,b),(c,d)),(e,f))",weighted,true);fixed(b,b_memory,"(((a,c),(b,d)),(e,f))",weighted,true);unite(grammar,u_memory,a,b,query,true);fixed(cross,c_memory,"(((a,d),e),((b,c),f))",weighted,true);unite(both,v_memory,grammar,cross,query,true);
      const auto exact=independent(both,weighted,true,true);CHECK(exact.raw==5&&exact.retained==2&&exact.branched&&exact.seed==2&&exact.winner==2&&exact.total==4);matrix(both,weighted);
    }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!c_memory.current()&&!v_memory.current()&&!query.current());
  }
  stage="generated singleton/ambiguous/missing weighted classes";uint32_t random=0x2440abcd;const auto next=[&]() noexcept{random=random*1664525u+1013904223u;return random;};
  for(unsigned trial=0;trial<8;++trial){auto data=proper(3);for(unsigned site=0;site<2;++site){data.reference[site]=uint8_t((next()>>24)%4);for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][site]=uint8_t(1u<<((next()>>24)%4));}
    if(trial%4==0)data.masks[0][0]=15;if(trial%4==1)data.masks[1][1]=3;data.reference[2]=data.reference[0];for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][2]=data.masks[leaf][0];
    memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},query{16*mib};
    {rs_fold a{},b{},grammar{};fixed(a,a_memory,trial&1?second:first,data,bool(trial&2));fixed(b,b_memory,trial&1?first:second,data,bool(trial&2));unite(grammar,u_memory,a,b,query,bool(trial&2));matrix(grammar,data);}
    CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current());
  }
}
bool reached(unsigned phase,const rs_joint_metrics& r){if(phase==0)return r.incumbent_materialized_nodes;if(phase==1)return r.incumbent_score_work;if(phase==2)return r.incumbent_attempts>=2;if(phase==3)return r.incumbents_verified>=2;if(phase==4)return r.derivations_pruned;return r.verification.work;}
void phase_censors(){stage="seed/improver/bound/final censors";memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},query{16*mib},output{16*mib};
  {const auto data=proper();rs_fold a{},b{},grammar{};fixed(a,a_memory,first,data,true);fixed(b,b_memory,second,data,true);unite(grammar,u_memory,a,b,query,true);rs_joint_limits limits=direct_limits();limits.tile_classes=1;rs_joint_metrics full{};error err{};uint64_t query_peak{},output_peak{};
    {memory_budget q{16*mib},o{16*mib};buffer<uint8_t> saved{o};CHECK(saved.resize(37,err));const auto baseline=o.current();{rs_fold winner{};CHECK(winner.optimize_root_from(grammar,{.memory=&o},q,limits,full,err));query_peak=q.peak();output_peak=o.peak();verify(grammar,winner,data,limits,full,q);}CHECK(o.current()==baseline&&!q.current());}
    const auto denied=[&](uint64_t cap)->rs_joint_metrics{auto bounded=limits;bounded.work.max_work=cap;rs_joint_metrics report{};buffer<uint8_t> saved{output};CHECK(saved.resize(37,err));const auto baseline=output.current();
      {rs_fold winner{};CHECK(!winner.optimize_root_from(grammar,{.memory=&output},query,bounded,report,err)&&err.code==errc::resource_limit&&report.status==rs_status::incomplete&&report.work<=cap);unavailable(winner,report);}CHECK(output.current()==baseline&&!query.current()&&!query.scratch_current()&&grammar.usable());return report;};
    CHECK(!denied(0).work);denied(full.work-1);CHECK(denied(full.work-full.verification.work).materialized_nodes);
    // Six monotone admission boundaries, logarithmic probes, never one run per
    // work unit: partial temp emission, seed score, improvement, prune, verify.
    for(unsigned phase=0;phase<6;++phase){uint64_t low{},high=full.work;CHECK(reached(phase,full));while(high-low>1){const auto middle=low+(high-low)/2;if(reached(phase,denied(middle)))high=middle;else low=middle;}const auto before=denied(low),after=denied(high);CHECK(high<full.work&&!reached(phase,before)&&reached(phase,after));if(!phase)CHECK(after.incumbent_materialized_nodes<full.materialized_nodes&&!after.incumbent_score_work&&!after.materialized_nodes&&!after.incumbents_verified);}
    {memory_budget q{query_peak},o{output_peak};buffer<uint8_t> saved{o};CHECK(saved.resize(37,err));const auto baseline=o.current();{rs_fold winner{};auto exact=limits;exact.work.max_work=full.work;rs_joint_metrics report{};CHECK(winner.optimize_root_from(grammar,{.memory=&o},q,exact,report,err)&&report.work==full.work);verify(grammar,winner,data,exact,report,q);}CHECK(o.current()==baseline&&!q.current());}
    for(unsigned which=0;which<2;++which){memory_budget q{which?16*mib:query_peak-1},o{which?output_peak-1:16*mib};buffer<uint8_t> saved{o};CHECK(saved.resize(37,err));const auto baseline=o.current();
      {rs_fold winner{};rs_joint_metrics report{};CHECK(!winner.optimize_root_from(grammar,{.memory=&o},q,limits,report,err)&&err.code==errc::resource_limit&&report.status==rs_status::incomplete);unavailable(winner,report);if(which)CHECK(report.incumbent_attempts);}CHECK(o.current()==baseline&&!q.current());}
    {ogi::stop_source stop{};CHECK(stop.request_stop());auto stopped=limits;stopped.cancellation=stop.get_token();rs_fold winner{};rs_joint_metrics report{};CHECK(!winner.optimize_root_from(grammar,{.memory=&output},query,stopped,report,err)&&report.cancelled&&report.status==rs_status::incomplete);unavailable(winner,report);}
  }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current()&&!output.current());
}
void retired_checkpoint(){stage="retired source verified BnB checkpoint";const auto data=proper();memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},output{16*mib},query{16*mib},writer{65552},reload_graph{8*mib},reload_fold{8*mib};char path[]="/tmp/ogi-rs-bnb-checkpoint-XXXXXX";const auto descriptor=mkstemp(path);CHECK(descriptor>=0&&!close(descriptor)&&!unlink(path));
  {buffer<uint8_t> saved{output};error err{};CHECK(saved.resize(37,err));const auto baseline=output.current();
    {rs_fold winner{};{rs_fold a{},b{},grammar{};fixed(a,a_memory,first,data,true);fixed(b,b_memory,second,data,true);unite(grammar,u_memory,a,b,query,true);rs_joint_limits limits=direct_limits();rs_joint_metrics report{};CHECK(winner.optimize_root_from(grammar,{.memory=&output},query,limits,report,err));verify(grammar,winner,data,limits,report,query);CHECK(report.derivations_scored==2&&report.derivations_pruned==2&&report.incumbents_verified==2);}
      CHECK(a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current());rs_score_metrics score{};CHECK(winner.score({},score,err,&query)&&score.completed&&score.score==2&&!score.ua_score);rs_checkpoint_metrics checkpoint{};CHECK(winner.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&query},{},checkpoint,err)&&checkpoint.completed&&checkpoint.verified&&checkpoint.published&&checkpoint.source_score.score==2&&checkpoint.reload_score.score==2&&!checkpoint.reload_score.ua_score);CHECK(!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current());
    }CHECK(output.current()==baseline);
  }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!output.current()&&!query.current()&&!unlink(path));
}
} // namespace
int main(){directed_weighted_reordered_generated();phase_censors();retired_checkpoint();puts("RS root prefix BnB: exhaustive/profile/prefix oracles, verified improvements, complete coverage and owned retirement hold");}
