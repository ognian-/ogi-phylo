#include "rs_context_envelope_fixture.hpp"
#include <stdlib.h>
using namespace ogi_phylo;
namespace {
namespace xf=rs_context_envelope_test;namespace ef=rs_envelope_test;namespace cf=rs_context_test;namespace uf=rs_union_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"context slot envelopes:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
void fixed(rs_fold& fold,memory_budget& memory,const ef::configuration& c){memory_budget source{32*mib};graph g{};error err{};rs_fold_metrics report{};
  CHECK(ef::fixture(g,{.memory=&source},err,c)&&fold.initialize(g,{.memory=&memory,.force_hash_collisions=true},{},report,err));}
bool equal(const rs_context_envelope_row& a,const rs_context_envelope_row& b){if(a.class_id!=b.class_id||a.representative_site!=b.representative_site||a.weight!=b.weight||a.reference!=b.reference||a.contextual_cost!=b.contextual_cost)return false;
  for(unsigned state=0;state<4;++state)if(a.inside[state]!=b.inside[state]||a.message[state]!=b.message[state])return false;return true;}
void verify(const rs_context& context,const rs_fold& candidate,uint64_t partition,uint64_t slot,const char* carrier_shape,uint64_t cut_bits,const ef::configuration& data,
    const buffer<rs_context_envelope_row>& rows,const rs_context_envelope_metrics& report){
  CHECK(report.completed&&report.rows_retained&&report.compatibility.completed&&report.compatibility.compatible&&rows.size()==report.classes&&report.classes_completed==report.classes);
  error err{};uf::language language{};CHECK(xf::slot_language(candidate,partition,slot,language,err));const auto* carrier=context.carrier_view(err);CHECK(carrier);
  CHECK(report.reachable_forms==xf::reachable(candidate,partition,slot,err)&&report.node_class_cells==report.reachable_forms*report.classes&&report.root_partition==partition&&report.root_slot==slot);
  uint64_t total{},inside{},weight{};for(size_t i=0;i<rows.size();++i){const auto& row=rows[i];const auto* cls=carrier->observations().class_info(row.class_id);
    CHECK(cls&&row.representative_site==cls->representative_site&&row.weight==cls->weight&&row.reference==cls->reference);const auto exact=xf::oracle(language,carrier_shape,cut_bits,data,row.representative_site-1);uint64_t minimum=cf::none;
    for(unsigned state=0;state<4;++state){CHECK(row.inside[state]==exact.row.inside[state]&&row.message[state]==exact.row.message[state]);if(row.inside[state]<minimum)minimum=row.inside[state];}
    CHECK(row.contextual_cost==exact.contextual);total+=row.weight*row.contextual_cost;inside+=row.weight*minimum;weight+=row.weight;}
  CHECK(weight==data.sites&&report.sites==data.sites&&report.contextual_relaxation==total&&report.inside_relaxation==inside&&report.context_adjustment==total-inside);
}
void zero(const rs_context_envelope_metrics& r){CHECK(!r.completed&&!r.contextual_relaxation&&!r.inside_relaxation&&!r.context_adjustment);}
void weighted_language_and_retirement(){memory_budget a_memory{32*mib},b_memory{32*mib},u_memory{32*mib},cross_memory{32*mib},v_memory{32*mib},output{32*mib},query{32*mib};
  {buffer<rs_context_envelope_row> rows{};rs_context_envelope_row saved{};
    {ef::configuration data{},other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},u{};fixed(a,a_memory,data);fixed(b,b_memory,other);error err{};rs_union_metrics merged{};
      CHECK(u.union_from(a,b,{.memory=&u_memory,.force_hash_collisions=true},query,{},merged,err));rs_context context{};rs_context_metrics preparation{};
      const auto cut=cf::form_for_clade(a,7);CHECK(cut!=cf::none&&context.initialize(a,cut,output,query,{},preparation,err));uint64_t p{},s{};CHECK(xf::locate_clade_slot(u,7,p,s,err));
      rs_context_envelope_metrics report{};CHECK(context.envelopes_candidate_slot(u,p,s,query,{},rows,report,err));verify(context,u,p,s,uf::product_trees[0],7,data,rows,report);
      CHECK(report.listed_alternatives==2&&report.reachable_forms==10&&report.node_class_cells==20&&report.contextual_relaxation==7&&report.inside_relaxation==7&&!report.context_adjustment);
      uf::language language{};CHECK(xf::slot_language(u,p,s,language,err)&&language.count==2);CHECK(xf::joint_splice_best(language,uf::product_trees[0],7,data)==9&&report.contextual_relaxation<9);
      for(unsigned source=0;source<2;++source){const auto& candidate=source?b:a;buffer<rs_context_envelope_row> one{};rs_context_envelope_metrics singleton{};rs_context_score_metrics exact{};
        CHECK(context.envelopes_candidate_slot(candidate,0,0,query,{},one,singleton,err));verify(context,candidate,0,0,uf::product_trees[0],7,data,one,singleton);
        CHECK(context.score_fixed_candidate(candidate,cf::form_for_clade(candidate,7),query,{},exact,err)&&singleton.listed_alternatives==1&&singleton.contextual_relaxation==exact.contextual_total);
        CHECK(singleton.contextual_relaxation==(source?9:12)&&report.contextual_relaxation<=singleton.contextual_relaxation);
        for(size_t i=0;i<one.size();++i)for(unsigned state=0;state<4;++state)CHECK(rows[i].inside[state]<=one[i].inside[state]&&rows[i].message[state]<=one[i].message[state]);}
      const uint64_t tiles[]{1,3};for(uint64_t tile:tiles){buffer<rs_context_envelope_row> tiled{};rs_context_envelope_metrics t{};rs_envelope_limits limits{};limits.tile_classes=tile;
        CHECK(context.envelopes_candidate_slot(u,p,s,query,limits,tiled,t,err)&&t.tiles==(tile==1?2:1)&&t.contextual_relaxation==report.contextual_relaxation&&tiled.size()==rows.size());for(size_t i=0;i<rows.size();++i)CHECK(equal(rows[i],tiled[i]));}
      ef::configuration crossed=data;crossed.topology.crossing=true;rs_fold cross{},v{};fixed(cross,cross_memory,crossed);CHECK(v.union_from(u,cross,{.memory=&v_memory},query,{},merged,err));
      uint64_t vp{},vs{};CHECK(xf::locate_clade_slot(v,7,vp,vs,err));buffer<rs_context_envelope_row> restricted{};rs_context_envelope_metrics r{};
      CHECK(context.envelopes_candidate_slot(v,vp,vs,query,{},restricted,r,err));verify(context,v,vp,vs,uf::product_trees[0],7,data,restricted,r);CHECK(r.reachable_forms==10&&r.contextual_relaxation==7);
      uf::language excluded{};CHECK(xf::slot_language(v,vp,vs,excluded,err)&&excluded.count==language.count);for(uint64_t i=0;i<language.count;++i)CHECK(excluded.has(language.trees[i]));
      uint64_t wrongp{},wrongs{};CHECK(xf::locate_clade_slot(v,13,wrongp,wrongs,err));CHECK(!context.envelopes_candidate_slot(v,wrongp,wrongs,query,{},restricted,r,err));zero(r);CHECK(restricted.size()==rows.size());
      saved=rows[0];
    }
    CHECK(rows.size()==2&&equal(rows[0],saved));
  }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!cross_memory.current()&&!v_memory.current()&&!output.current()&&!query.current()&&!query.scratch_current());
}
void bounded_atomic_queries(){memory_budget a_memory{32*mib},b_memory{32*mib},u_memory{32*mib},output{32*mib},query{32*mib},tiny{64};
  {ef::configuration data{},other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},u{};fixed(a,a_memory,data);fixed(b,b_memory,other);error err{};rs_union_metrics merged{};
    CHECK(u.union_from(a,b,{.memory=&u_memory},query,{},merged,err));rs_context context{};rs_context_metrics prepared{};CHECK(context.initialize(a,cf::form_for_clade(a,7),output,query,{},prepared,err));
    buffer<rs_context_envelope_row> rows{};rs_context_envelope_metrics full{};CHECK(context.envelopes_candidate_slot(u,0,0,query,{},rows,full,err));const auto first=rows[0];const auto count=rows.size();const auto owned=query.current();
    for(unsigned v=0;v<6;++v){rs_envelope_limits limits{};ogi::stop_source stop{};if(v==0)limits.work.max_work=full.work-1;if(v==1)limits.max_classes=1;if(v==2)limits.tile_classes=0;
      if(v==3){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}rs_context_envelope_metrics denied{};
      const uint64_t p=v==4?99:0,s=v==5?1:0;CHECK(!context.envelopes_candidate_slot(u,p,s,query,limits,rows,denied,err));zero(denied);
      CHECK(rows.size()==count&&equal(rows[0],first)&&query.current()==owned&&!query.scratch_current()&&context.usable());if(v<2||v==3)CHECK(denied.status==rs_status::incomplete);if(v==3)CHECK(denied.cancelled);}
    rs_context_envelope_metrics denied{};CHECK(!context.envelopes_candidate_slot(u,0,0,tiny,{},rows,denied,err));zero(denied);CHECK(rows.size()==count&&equal(rows[0],first)&&!tiny.current()&&!tiny.scratch_current());
    ef::configuration changed=data;changed.topology.identity="different-reference-identity";memory_budget wrong_memory{32*mib};rs_fold wrong{};fixed(wrong,wrong_memory,changed);
    CHECK(!context.envelopes_candidate_slot(wrong,0,0,query,{},rows,denied,err));zero(denied);CHECK(denied.compatibility.completed&&!denied.compatibility.compatible&&rows.size()==count&&equal(rows[0],first));
    rs_envelope_limits aggregate{};aggregate.retain_rows=false;rs_context_envelope_metrics report{};CHECK(context.envelopes_candidate_slot(u,0,0,query,aggregate,rows,report,err));
    CHECK(report.completed&&!report.rows_retained&&!rows.size()&&report.contextual_relaxation==full.contextual_relaxation&&report.inside_relaxation==full.inside_relaxation&&report.context_adjustment==full.context_adjustment);
    CHECK(context.envelopes_candidate_slot(u,0,0,query,{},rows,report,err)&&equal(rows[0],first));
  }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!output.current()&&!query.current());
}
void pinned_carrier_and_part_after_source_retirement(){memory_budget a_memory{32*mib},b_memory{32*mib},u_memory{32*mib},output{32*mib},query{32*mib};
  {rs_context context{};rs_fold candidate{};ef::configuration data{};error err{};
    {rs_fold a{},b{},u{};auto other=data;other.topology.left=other.topology.right=1;fixed(a,a_memory,data);fixed(b,b_memory,other);rs_union_metrics merged{};rs_context_metrics prepared{};
      CHECK(u.union_from(a,b,{.memory=&u_memory},query,{},merged,err)&&candidate.share_from(u,err)&&context.initialize(a,cf::form_for_clade(a,7),output,query,{},prepared,err));}
    CHECK(a_memory.current()&&b_memory.current()&&u_memory.current());buffer<rs_context_envelope_row> rows{};rs_context_envelope_metrics report{};
    CHECK(context.envelopes_candidate_slot(candidate,0,0,query,{},rows,report,err));verify(context,candidate,0,0,uf::product_trees[0],7,data,rows,report);CHECK(report.contextual_relaxation==7);
  }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!output.current()&&!query.current());
}
void fixed_shape(rs_fold& fold,memory_budget& memory,const char* shape,const cf::domain& data){memory_budget source{32*mib};graph g{};error err{};rs_fold_metrics report{};
  CHECK(cf::fixture(g,{.memory=&source},err,shape,data)&&fold.initialize(g,{.memory=&memory,.force_hash_collisions=true},{},report,err));}
ef::configuration observed(const cf::domain& data){ef::configuration out{};out.sites=data.sites;out.topology.identity=data.identity;for(uint64_t site=0;site<data.sites;++site){out.reference[site]=data.reference[site];for(unsigned leaf=0;leaf<6;++leaf)out.masks[leaf][site]=data.masks[leaf][site];}return out;}
void candidate_outside_is_ignored(){memory_budget carrier_memory{32*mib},candidate_memory{32*mib},better_memory{32*mib},output{32*mib},query{32*mib};
  {cf::domain domain{};const auto data=observed(domain);const char* own_outside="((a,(b,c)),(d,e))";const char* improved="(((a,b),c),(d,e))";rs_fold carrier{},candidate{},better{};
    fixed_shape(carrier,carrier_memory,cf::ranked_carrier,domain);fixed_shape(candidate,candidate_memory,own_outside,domain);fixed_shape(better,better_memory,improved,domain);
    error err{};rs_context context{};rs_context_metrics preparation{};CHECK(context.initialize(carrier,cf::form_for_clade(carrier,7),output,query,{},preparation,err));
    CHECK(preparation.baseline_total==3&&preparation.baseline_ua==1);CHECK(cf::full_score(own_outside,domain).total==2&&cf::full_score(cf::ranked_carrier,domain).total==3);
    for(unsigned i=0;i<2;++i){const auto& part=i?better:candidate;buffer<rs_context_envelope_row> rows{};rs_context_envelope_metrics report{};
      CHECK(context.envelopes_candidate_slot(part,0,0,query,{},rows,report,err));verify(context,part,0,0,cf::ranked_carrier,7,data,rows,report);
      CHECK(report.contextual_relaxation==(i?2:3));uf::language language{};CHECK(xf::slot_language(part,0,0,language,err)&&language.count==1&&xf::joint_splice_best(language,cf::ranked_carrier,7,data)==report.contextual_relaxation);}
    const uint64_t outside[]{2,1,3,3},incoming[]{2,1,2,2};for(unsigned state=0;state<4;++state)CHECK(context.row(0)->outside[state]==outside[state]&&context.row(0)->incoming[state]==incoming[state]);
  }CHECK(!carrier_memory.current()&&!candidate_memory.current()&&!better_memory.current()&&!output.current()&&!query.current());
}
void original_classes_masks_and_raw_inside(){
  for(unsigned variant=0;variant<2;++variant){memory_budget a_memory{32*mib},b_memory{32*mib},u_memory{32*mib},output{32*mib},query{32*mib};
    {ef::configuration data{};if(!variant){data.sites=5;const uint8_t reference[]{0,1,0,2,3};for(unsigned site=0;site<5;++site){data.reference[site]=reference[site];for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][site]=site<2?1:((site==4&&!leaf)?15:3);}}
      else for(unsigned site=0;site<7;++site)for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][site]=leaf<3?2:1;
      auto other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},u{};fixed(a,a_memory,data);fixed(b,b_memory,other);error err{};rs_union_metrics merged{};
      CHECK(u.union_from(a,b,{.memory=&u_memory,.force_hash_collisions=true},query,{},merged,err));rs_context context{};rs_context_metrics prepared{};CHECK(context.initialize(a,cf::form_for_clade(a,7),output,query,{},prepared,err));
      buffer<rs_context_envelope_row> rows{};rs_context_envelope_metrics report{};CHECK(context.envelopes_candidate_slot(u,0,0,query,{},rows,report,err));verify(context,u,0,0,uf::product_trees[0],7,data,rows,report);
      if(!variant)CHECK(report.classes==5);else{CHECK(report.classes==1&&rows[0].weight==7&&rows[0].inside[0]==2&&rows[0].message[0]==1&&report.contextual_relaxation==7&&!report.inside_relaxation&&report.context_adjustment==7);}
    }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!output.current()&&!query.current());}
}
void leaf_slot_and_root_selector_boundaries(){
  for(unsigned mask=1;mask<16;++mask)for(unsigned reference=0;reference<4;++reference){memory_budget carrier_memory{32*mib},output{32*mib},query{32*mib};
    {cf::domain domain{};domain.masks[0][0]=uint8_t(mask);domain.masks[1][0]=1;domain.reference[0]=uint8_t(reference);rs_fold carrier{};fixed_shape(carrier,carrier_memory,"(a,b)",domain);
      error err{};rs_context context{};rs_context_metrics preparation{};CHECK(context.initialize(carrier,cf::form_for_clade(carrier,1),output,query,{},preparation,err));
      buffer<rs_context_envelope_row> rows{};rs_context_envelope_metrics report{};CHECK(context.envelopes_candidate_slot(carrier,0,0,query,{},rows,report,err));verify(context,carrier,0,0,"(a,b)",1,observed(domain),rows,report);
      CHECK(report.listed_alternatives==1&&report.reachable_forms==1&&report.part_leaves==1&&report.contextual_relaxation==cf::full_score("(a,b)",domain).total);
      for(unsigned state=0;state<4;++state)CHECK(rows[0].inside[state]==((mask&(1u<<state))?0:cf::none)&&rows[0].message[state]==((mask&(1u<<state))?0:1));
      if(mask==1&&!reference){rs_context root{};rs_context_metrics r{};CHECK(root.initialize(carrier,carrier.root(),output,query,{},r,err)&&r.root_cut);const auto before=rows[0];
        CHECK(!root.envelopes_candidate_slot(carrier,0,0,query,{},rows,report,err));zero(report);CHECK(rows.size()==1&&equal(rows[0],before));}
    }CHECK(!carrier_memory.current()&&!output.current()&&!query.current());}
  memory_budget source{32*mib},output{32*mib},query{32*mib};
  {cf::domain domain{};rs_fold singleton{};fixed_shape(singleton,source,"a",domain);rs_context context{};rs_context_metrics prepared{};error err{};CHECK(context.initialize(singleton,singleton.root(),output,query,{},prepared,err));
    buffer<rs_context_envelope_row> rows{};rs_context_envelope_metrics report{};CHECK(!context.envelopes_candidate_slot(singleton,0,0,query,{},rows,report,err));zero(report);CHECK(!rows.size());}
  CHECK(!source.current()&&!output.current()&&!query.current());
}
}
int main(){weighted_language_and_retirement();bounded_atomic_queries();pinned_carrier_and_part_after_source_retirement();candidate_outside_is_ignored();original_classes_masks_and_raw_inside();leaf_slot_and_root_selector_boundaries();
  puts("RS context envelopes: explicit slot language, independent conditional/full-splice oracles, strict weighted relaxation, original classes and complete-only owned output hold");}
