#include "rs_envelope_fixture.hpp"
#include <stdlib.h>
using namespace ogi_phylo;
namespace {
namespace ef=rs_envelope_test;namespace uf=rs_union_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS envelopes:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
void initialize(rs_fold& fold,memory_budget& memory,const ef::configuration& config){memory_budget source{16*mib};graph g{};error err{};rs_fold_metrics m{};
  CHECK(ef::fixture(g,{.memory=&source},err,config)&&fold.initialize(g,{.memory=&memory,.force_hash_collisions=true},{},m,err));}
uf::language language(const rs_fold& fold){uf::language out{};error err{};CHECK(uf::enumerate(fold,fold.root_form(),out,err));return out;}
bool equal(const rs_envelope_row& a,const rs_envelope_row& b){if(a.class_id!=b.class_id||a.representative_site!=b.representative_site||a.weight!=b.weight||a.reference!=b.reference)return false;
  for(unsigned state=0;state<4;++state)if(a.inside[state]!=b.inside[state]||a.message[state]!=b.message[state])return false;return true;}
void verify(const rs_fold& fold,const ef::configuration& config,const buffer<rs_envelope_row>& rows,const rs_envelope_metrics& report){
  CHECK(report.completed&&report.rows_retained&&report.status==rs_status::complete&&report.classes==rows.size()&&report.classes_completed==rows.size());const auto trees=language(fold);uint64_t total{},inside{},weight{};error err{};
  CHECK(report.reachable_forms==ef::reachable(fold,fold.root_form(),err)&&report.node_class_cells==report.reachable_forms*report.classes);
  for(size_t i=0;i<rows.size();++i){const auto& row=rows[i];const auto* cls=fold.observations().class_info(row.class_id);CHECK(cls&&row.representative_site==cls->representative_site&&row.weight==cls->weight&&row.reference==cls->reference);
    const auto expected=ef::envelope(trees,config,row.representative_site-1);auto minimum=expected.inside[0];
    for(unsigned state=0;state<4;++state){CHECK(row.inside[state]==expected.inside[state]&&row.message[state]==expected.message[state]);if(expected.inside[state]<minimum)minimum=expected.inside[state];}
    total+=row.weight*row.message[row.reference];inside+=row.weight*minimum;weight+=row.weight;}
  CHECK(weight==config.sites&&report.sites==config.sites&&report.logical_leaves==6&&report.relaxed_total==total&&report.inside_relaxation==inside&&report.reference_closure_adjustment==total-inside);
}
void weighted_strict_gap_tiles_reachability_and_owned_rows(){
  memory_budget query{8*mib};buffer<rs_envelope_row> retained{query};rs_envelope_row saved[2]{};
  {memory_budget am{32*mib},bm{32*mib},cm{32*mib},um{mib},vm{mib},union_query{8*mib};
    {rs_fold u{},v{};ef::configuration config{};error err{};
      {rs_fold a{},b{},c{};initialize(a,am,config);auto alternate=config;alternate.topology.left=alternate.topology.right=1;initialize(b,bm,alternate);auto cross=config;cross.topology.crossing=true;initialize(c,cm,cross);
        rs_score_metrics fixed{};CHECK(a.score({},fixed,err)&&fixed.score==12);buffer<rs_envelope_row> fixed_rows{query};rs_envelope_metrics fixed_report{};
        CHECK(a.envelopes(query,{},fixed_rows,fixed_report,err));verify(a,config,fixed_rows,fixed_report);CHECK(fixed_report.relaxed_total==fixed.score);
        rs_union_metrics merged{};CHECK(u.union_from(a,b,{.memory=&um},union_query,{},merged,err)&&v.union_from(u,c,{.memory=&vm},union_query,{},merged,err));}
      CHECK(am.current()&&bm.current()&&cm.current());const auto trees=language(u);CHECK(trees.count==4);uint64_t joint=ef::none;
      for(uint64_t tree=0;tree<trees.count;++tree){uint64_t score{};for(uint64_t site=0;site<config.sites;++site)score+=ef::exhaustive(trees.trees[tree],config,site).message[config.reference[site]];if(score<joint)joint=score;}
      CHECK(joint==9);constexpr uint64_t tiles[]{1,2,16};
      for(auto tile:tiles){buffer<rs_envelope_row> rows{query};rs_envelope_metrics report{};rs_envelope_limits limits{};limits.tile_classes=tile;
        CHECK(u.envelopes(query,limits,rows,report,err));verify(u,config,rows,report);CHECK(report.relaxed_total==7&&report.relaxed_total<joint&&report.inside_relaxation==7&&!report.reference_closure_adjustment);
        CHECK(report.reachable_forms==21&&report.node_class_cells==42&&report.tiles==(2+tile-1)/tile&&report.max_tile_classes<=tile);
        CHECK(rows.size()==2&&rows[0].weight==2&&rows[1].weight==5);
        if(tile==1){CHECK(retained.resize(rows.size(),err));for(size_t i=0;i<rows.size();++i){retained[i]=rows[i];saved[i]=rows[i];}}
        else for(size_t i=0;i<rows.size();++i)CHECK(equal(rows[i],saved[i]));}
      buffer<rs_envelope_row> crossed{query};rs_envelope_metrics report{};CHECK(v.envelopes(query,{},crossed,report,err));verify(v,config,crossed,report);CHECK(report.reachable_forms==31);
      buffer<rs_envelope_row> aggregate{query};CHECK(aggregate.resize(1,err));rs_envelope_limits limits{};limits.retain_rows=false;
      CHECK(u.envelopes(query,limits,aggregate,report,err)&&report.completed&&!report.rows_retained&&aggregate.empty()&&report.relaxed_total==7&&report.reachable_forms==21);
    }CHECK(!am.current()&&!bm.current()&&!cm.current()&&!um.current()&&!vm.current()&&!union_query.current());
  }
  CHECK(retained.size()==2&&equal(retained[0],saved[0])&&equal(retained[1],saved[1])&&retained[0].message[0]==1);
}
void ambiguity_missing_reference_keys_and_I_M_separation(){
  memory_budget am{32*mib},bm{32*mib},um{mib},union_query{8*mib},query{8*mib};
  {ef::configuration config{};config.sites=5;const uint8_t reference[]{0,1,0,2,3};
    for(unsigned site=0;site<5;++site){config.reference[site]=reference[site];for(unsigned leaf=0;leaf<6;++leaf)config.masks[leaf][site]=site<2?1:3;}config.masks[0][4]=15;
    rs_fold a{},b{},u{};initialize(a,am,config);auto other=config;other.topology.left=other.topology.right=1;initialize(b,bm,other);error err{};rs_union_metrics merged{};
    CHECK(u.union_from(a,b,{.memory=&um},union_query,{},merged,err));buffer<rs_envelope_row> rows{query};rs_envelope_metrics report{};
    CHECK(u.envelopes(query,{},rows,report,err));verify(u,config,rows,report);CHECK(rows.size()==5&&report.relaxed_total==3&&!report.inside_relaxation&&report.reference_closure_adjustment==3);
    CHECK(rows[0].reference==0&&rows[1].reference==1&&rows[2].reference==0&&rows[3].reference==2&&rows[4].reference==3);
  }CHECK(!am.current()&&!bm.current()&&!um.current()&&!query.current()&&!union_query.current());
  {ef::configuration config{};for(unsigned leaf=0;leaf<6;++leaf)for(unsigned site=0;site<7;++site)config.masks[leaf][site]=2;
    rs_fold fixed{};initialize(fixed,am,config);error err{};buffer<rs_envelope_row> rows{query};rs_envelope_metrics report{};
    CHECK(fixed.envelopes(query,{},rows,report,err));verify(fixed,config,rows,report);CHECK(rows.size()==1&&rows[0].inside[0]==2&&rows[0].message[0]==1);
    rs_score_metrics score{};CHECK(fixed.score({},score,err)&&score.score==7&&score.ua_score==7&&report.relaxed_total==score.score&&!report.inside_relaxation&&report.reference_closure_adjustment==7);
  }CHECK(!am.current()&&!query.current());
}
void incomplete_results_preserve_caller_rows_and_clear_totals(){
  memory_budget am{32*mib},bm{32*mib},um{mib},union_query{8*mib},query{8*mib};
  {ef::configuration config{};rs_fold a{},b{},u{};initialize(a,am,config);config.topology.left=config.topology.right=1;initialize(b,bm,config);error err{};rs_union_metrics merged{};
    CHECK(u.union_from(a,b,{.memory=&um},union_query,{},merged,err));buffer<rs_envelope_row> full_rows{query};rs_envelope_metrics full{};CHECK(u.envelopes(query,{},full_rows,full,err)&&full.work);
    buffer<rs_envelope_row> old{query};CHECK(old.resize(1,err));old[0].class_id=999;old[0].weight=777;old[0].inside[2]=123;const auto sentinel=old[0];const auto current=query.current();
    for(unsigned v=0;v<5;++v){rs_envelope_limits limits{};ogi::stop_source stop{};
      if(v==0)limits.work.max_work=full.work-1;if(v==1)limits.max_classes=1;if(v==2)limits.tile_classes=0;if(v==3)limits.work.max_work=0;
      if(v==4){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}rs_envelope_metrics report{};
      CHECK(!u.envelopes(query,limits,old,report,err)&&!report.completed&&!report.relaxed_total&&!report.inside_relaxation&&!report.reference_closure_adjustment);
      CHECK(old.size()==1&&equal(old[0],sentinel)&&query.current()==current&&!query.scratch_current());
      if(v==2)CHECK(report.status==rs_status::invalid);else CHECK(report.status==rs_status::incomplete);if(v==4)CHECK(report.cancelled);}
    memory_budget tiny{64};rs_envelope_metrics report{};CHECK(!u.envelopes(tiny,{},old,report,err)&&report.status==rs_status::incomplete&&!report.completed&&!report.relaxed_total);
    CHECK(old.size()==1&&equal(old[0],sentinel)&&!tiny.current());CHECK(u.envelopes(query,{},old,report,err)&&report.completed&&report.relaxed_total==7&&old.size()==2);
    rs_fold unavailable{};CHECK(!unavailable.envelopes(query,{},old,report,err)&&!report.completed&&!report.relaxed_total&&old.size()==2);
  }CHECK(!am.current()&&!bm.current()&&!um.current()&&!union_query.current()&&!query.current());
}
void singleton_infinite_inside_and_finite_attachment_rows(){
  for(unsigned reference=0;reference<4;++reference)for(uint8_t allowed=1;allowed<16;++allowed){memory_budget source{8*mib},backing{mib},query{mib};
    {rs_fold fold{};error err{};
      {graph g{};rs_tree_test::specification spec{};spec.nodes=2;spec.reference[0]=uint8_t(reference);spec.overrides[1][0]=allowed;rs_fold_metrics m{};
        CHECK(rs_tree_test::fixture(g,{.memory=&source},err,spec)&&fold.initialize(g,{.memory=&backing,.force_hash_collisions=true},{},m,err));}
      CHECK(!source.current());buffer<rs_envelope_row> rows{query};rs_envelope_metrics report{};CHECK(fold.envelopes(query,{},rows,report,err)&&report.completed&&rows.size()==1);
      ef::configuration config{};config.sites=1;config.reference[0]=uint8_t(reference);config.masks[0][0]=allowed;const auto direct=ef::exhaustive("a",config,0);const auto& row=rows[0];
      CHECK(row.reference==reference&&row.weight==1&&row.representative_site==1&&report.logical_leaves==1&&report.reachable_forms==1&&report.node_class_cells==1);
      for(unsigned state=0;state<4;++state){CHECK(row.inside[state]==direct.inside[state]&&row.message[state]==direct.message[state]);
        CHECK(row.inside[state]==((allowed&(1u<<state))?0:rs_envelope_infinity)&&row.message[state]<rs_envelope_infinity);}
      CHECK(report.relaxed_total==direct.message[reference]&&!report.inside_relaxation&&report.reference_closure_adjustment==direct.message[reference]);
    }CHECK(!source.current()&&!backing.current()&&!query.current()&&!query.scratch_current());}
}
}
int main(){weighted_strict_gap_tiles_reachability_and_owned_rows();ambiguity_missing_reference_keys_and_I_M_separation();incomplete_results_preserve_caller_rows_and_clear_totals();singleton_infinite_inside_and_finite_attachment_rows();
  puts("RS envelopes: direct display/state conditional oracles, strictweightedLB7<joint9, exactI/M andUAclosure, reachable-only tiles, ownedrows and atomic censors hold");}
