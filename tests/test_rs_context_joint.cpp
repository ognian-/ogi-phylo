#include "rs_context_joint_fixture.hpp"
#include <stdlib.h>
using namespace ogi_phylo;
namespace {
namespace cj=rs_context_joint_test;namespace jf=rs_joint_test;namespace ef=rs_envelope_test;namespace cf=rs_context_test;namespace xf=rs_context_envelope_test;namespace uf=rs_union_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS context joint:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
rs_joint_limits full_limits(){rs_joint_limits out{};out.context_candidate_completion=false;return out;}
void fixed(rs_fold& out,memory_budget& memory,const ef::configuration& data){memory_budget raw{32*mib};graph g{};error err{};rs_fold_metrics report{};CHECK(ef::fixture(g,{.memory=&raw},err,data)&&out.initialize(g,{.memory=&memory,.force_hash_collisions=true},{},report,err));}
void shaped(rs_fold& out,memory_budget& memory,const char* shape,const ef::configuration& data){memory_budget raw{32*mib};graph g{};error err{};rs_fold_metrics report{};CHECK(cf::fixture(g,{.memory=&raw},err,shape,jf::direct_domain(data))&&out.initialize(g,{.memory=&memory,.force_hash_collisions=true},{},report,err));}
void joined(rs_fold& out,const rs_fold& a,const rs_fold& b,memory_budget& memory,memory_budget& query){rs_union_metrics report{};error err{};CHECK(out.union_from(a,b,{.memory=&memory,.force_hash_collisions=true},query,{},report,err));}
void zero(const rs_fold& out,const rs_context_joint_metrics& r){CHECK(!out.usable()&&!r.prepared&&!r.completed&&!r.optimal&&!r.verified&&!r.baseline_total&&!r.score&&!r.ua_score&&!r.verification.completed&&!r.verification.score&&!r.verification.ua_score&&r.selected_candidate==cf::none&&!r.selected_identity&&!r.improved);}
void verify(const rs_context& context,const rs_fold& grammar,uint64_t p,uint64_t s,const char* carrier,uint64_t cut,const ef::configuration& data,const rs_fold& out,const rs_context_joint_metrics& r,memory_budget& query){
  error err{};cj::candidates all{};CHECK(cj::full_splices(grammar,p,s,carrier,cut,all,err));const auto exact=cj::exhaustive(all,data);const auto baseline=cf::full_score(carrier,jf::direct_domain(data));const auto* pinned=context.carrier_view(err);CHECK(pinned);
  CHECK(r.status==rs_status::complete&&r.prepared&&r.completed&&r.optimal&&r.verified&&r.compatibility.completed&&r.compatibility.compatible);
  CHECK(r.candidates==all.count&&r.candidates_scored==all.count&&r.listed_alternatives+1==all.count&&r.selected_candidate==exact.ordinal&&r.baseline_total==baseline.total&&r.score==exact.total&&r.ua_score==exact.ua);
  CHECK(r.classes==pinned->observations().class_count()&&r.sites==data.sites&&r.logical_leaves==pinned->observations().leaf_count()&&r.root_partition==p&&r.root_slot==s);
  for(uint64_t i=0;i<all.count;++i)CHECK(cj::endpoint_join(carrier,cut,all.parts[i],data)==cf::full_score(all.trees[i],jf::direct_domain(data)).total);
  CHECK(r.selected_identity==!exact.ordinal&&r.improved==(exact.total<baseline.total)&&r.class_candidate_cells==(all.count-1)*r.classes&&r.classes_completed==r.classes&&r.node_class_cells==xf::reachable(grammar,p,s,err)*r.classes);
  CHECK(out.usable()&&!out.metrics().root_union&&out.metrics().direct_parents==1&&out.metrics().parent_depth==1&& &out.observations()==&pinned->observations()&&jf::topology(out,all.trees[exact.ordinal],err));
  CHECK(r.verification.completed&&r.verification.score==exact.total&&r.verification.ua_score==exact.ua&&r.materialized_nodes==out.node_count());rs_score_metrics score{};CHECK(out.score({},score,err,&query)&&score.score==exact.total&&score.ua_score==exact.ua);
}
void weighted_joint_and_selected_domain(){const jf::scenario modes[]{jf::scenario::gap,jf::scenario::mixed,jf::scenario::ambiguous};
  for(auto mode:modes){memory_budget a_mem{32*mib},b_mem{32*mib},u_mem{32*mib},c_mem{32*mib},v_mem{32*mib},context_out{32*mib},output{32*mib},query{32*mib};
    {auto data=jf::observations(mode),other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},u{};fixed(a,a_mem,data);fixed(b,b_mem,other);joined(u,a,b,u_mem,query);rs_context context{};rs_context_metrics prepared{};error err{};
      CHECK(context.initialize(a,cf::form_for_clade(a,7),context_out,query,{},prepared,err));const uint64_t tiles[]{1,4};for(auto tile:tiles){rs_fold winner{};rs_joint_limits limits=full_limits();limits.tile_classes=tile;rs_context_joint_metrics r{};
        CHECK(context.optimize_candidate_slot(u,0,0,winner,{.memory=&output},query,limits,r,err));verify(context,u,0,0,uf::product_trees[0],7,data,winner,r,query);
        CHECK(r.candidates==3&&r.reachable_forms==10&&r.node_class_cells==r.classes*10&&r.tiles==(tile==1?r.classes:((r.classes+3)/4)));
        if(mode==jf::scenario::gap){CHECK(r.baseline_total==12&&r.score==9&&r.selected_candidate==2&&r.improved);buffer<rs_context_envelope_row> rows{};rs_context_envelope_metrics bound{};
          CHECK(context.envelopes_candidate_slot(u,0,0,query,{},rows,bound,err)&&bound.contextual_relaxation==7&&bound.contextual_relaxation<r.score);}
        if(mode==jf::scenario::mixed)CHECK(r.baseline_total==19&&r.score==16&&r.ua_score==2&&r.selected_candidate==2&&jf::topology(winner,uf::product_trees[2],err));
        if(mode==jf::scenario::ambiguous)CHECK(r.classes==5&&r.score==3&&r.ua_score==3&&!r.selected_candidate&&r.selected_identity&&!r.improved);}
      auto cross=data;cross.topology.crossing=true;rs_fold c{},v{},winner{};fixed(c,c_mem,cross);joined(v,u,c,v_mem,query);uint64_t p{},s{};CHECK(xf::locate_clade_slot(v,7,p,s,err));rs_context_joint_metrics r{};
      CHECK(context.optimize_candidate_slot(v,p,s,winner,{.memory=&output},query,full_limits(),r,err));verify(context,v,p,s,uf::product_trees[0],7,data,winner,r,query);CHECK(r.candidates==3&&r.reachable_forms==10);
      CHECK(xf::locate_clade_slot(v,13,p,s,err));rs_fold denied{};CHECK(!context.optimize_candidate_slot(v,p,s,denied,{.memory=&output},query,full_limits(),r,err));zero(denied,r);
    }CHECK(!a_mem.current()&&!b_mem.current()&&!u_mem.current()&&!c_mem.current()&&!v_mem.current()&&!context_out.current()&&!output.current()&&!query.current());}
}
void better_unlisted_worse_and_identity_ties(){memory_budget carrier_mem{32*mib},good_mem{32*mib},same_mem{32*mib},better_carrier_mem{32*mib},context_out{32*mib},output{32*mib},query{32*mib};
  {auto data=jf::observations();data.sites=1;for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][0]=leaf<2?1:2;const char* good_shape="(((a,b),c),(d,e))",*same_shape="((a,(b,c)),(d,e))";
    rs_fold carrier{},good{},same{},better_carrier{};shaped(carrier,carrier_mem,cf::ranked_carrier,data);shaped(good,good_mem,good_shape,data);shaped(same,same_mem,same_shape,data);shaped(better_carrier,better_carrier_mem,cf::ranked_candidate,data);error err{};
    CHECK(&carrier.observations()!=&good.observations()&& &carrier.observations()!=&same.observations());rs_context context{};rs_context_metrics preparation{};CHECK(context.initialize(carrier,cf::form_for_clade(carrier,7),context_out,query,{},preparation,err));
    CHECK(preparation.baseline_total==3&&cf::full_score(same_shape,jf::direct_domain(data)).total==2&&cj::endpoint_join(cf::ranked_carrier,7,"(a,(b,c))",data)==3);
    for(unsigned v=0;v<2;++v){const auto& candidate=v?good:same;rs_fold winner{};rs_context_joint_metrics r{};CHECK(context.optimize_candidate_slot(candidate,0,0,winner,{.memory=&output},query,full_limits(),r,err));verify(context,candidate,0,0,cf::ranked_carrier,7,data,winner,r,query);
      CHECK(r.candidates==2&&r.score==(v?2:3)&&r.ua_score==1&&r.selected_candidate==v&&r.selected_identity==!v&&r.improved==bool(v)&&!winner.shares_backing(carrier)&&output.current());
      if(v)CHECK(jf::topology(winner,cf::ranked_candidate,err));}
    rs_context already_better{};CHECK(already_better.initialize(better_carrier,cf::form_for_clade(better_carrier,7),context_out,query,{},preparation,err));rs_fold identity{};rs_context_joint_metrics r{};
    CHECK(already_better.optimize_candidate_slot(same,0,0,identity,{.memory=&output},query,full_limits(),r,err));verify(already_better,same,0,0,cf::ranked_candidate,7,data,identity,r,query);CHECK(!r.selected_candidate&&r.selected_identity&&!r.improved&&r.score==2);
  }CHECK(!carrier_mem.current()&&!good_mem.current()&&!same_mem.current()&&!better_carrier_mem.current()&&!context_out.current()&&!output.current()&&!query.current());}
void duplicates_limits_and_domain_fences(){memory_budget a_mem{32*mib},b_mem{32*mib},copy_mem{32*mib},u_mem{32*mib},v_mem{32*mib},context_out{32*mib},output{32*mib},query{32*mib};
  {auto data=jf::observations(),other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},copy{},u{},v{};fixed(a,a_mem,data);fixed(b,b_mem,other);fixed(copy,copy_mem,other);joined(u,a,b,u_mem,query);joined(v,u,copy,v_mem,query);
    rs_context context{};rs_context_metrics prepared{};error err{};CHECK(context.initialize(a,cf::form_for_clade(a,7),context_out,query,{},prepared,err));rs_context_joint_metrics full{};
    {rs_fold winner{};CHECK(context.optimize_candidate_slot(v,0,0,winner,{.memory=&output},query,full_limits(),full,err));verify(context,v,0,0,uf::product_trees[0],7,data,winner,full,query);CHECK(full.candidates==4&&full.selected_candidate==2&&full.score==9);}CHECK(!output.current()&&!query.current());
    for(unsigned index=0;index<10;++index){rs_joint_limits limits=full_limits();ogi::stop_source stop{};if(!index)limits.work.max_work=full.work-1;if(index==1)limits.max_classes=1;if(index==2)limits.tile_classes=0;if(index==3)limits.max_derivations=3;
      if(index==4){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}memory_budget tiny{64};load_options out{.memory=index==5?&tiny:&output};if(index==6)out.max_nodes=10;if(index==7)out.max_edges=9;
      {rs_fold denied{};rs_context_joint_metrics r{};CHECK(!context.optimize_candidate_slot(v,index==8?99:0,index==9?1:0,denied,out,query,limits,r,err));zero(denied,r);if(!index)CHECK(r.work<=limits.work.max_work);if(index==4)CHECK(r.cancelled);}
      CHECK(!output.current()&&!tiny.current()&&!query.current()&&!query.scratch_current()&&context.usable());}
    {rs_fold denied{};rs_joint_limits limits=full_limits();limits.max_derivations=1;rs_context_joint_metrics r{};CHECK(!context.optimize_candidate_slot(b,0,0,denied,{.memory=&output},query,limits,r,err));zero(denied,r);}
    {memory_budget tiny{64};rs_fold denied{};rs_context_joint_metrics r{};CHECK(!context.optimize_candidate_slot(v,0,0,denied,{.memory=&output},tiny,full_limits(),r,err));zero(denied,r);}CHECK(!output.current());
    {rs_fold denied{};rs_context_joint_metrics r{};CHECK(!context.optimize_candidate_slot(v,0,0,denied,{.memory=&context_out},query,full_limits(),r,err));zero(denied,r);}
    {rs_fold denied{};rs_context_joint_metrics r{};CHECK(!context.optimize_candidate_slot(v,0,0,denied,{.memory=&output},context_out,full_limits(),r,err));zero(denied,r);}
    {memory_budget wrong_mem{32*mib};rs_fold wrong{},denied{};auto changed=data;changed.topology.identity="different-context-reference";fixed(wrong,wrong_mem,changed);rs_context_joint_metrics r{};
      CHECK(!context.optimize_candidate_slot(wrong,0,0,denied,{.memory=&output},query,full_limits(),r,err));zero(denied,r);CHECK(r.compatibility.completed&&!r.compatibility.compatible);}
    {rs_context root{};rs_context_metrics r{};CHECK(root.initialize(a,a.root(),context_out,query,{},r,err));rs_fold denied{};rs_context_joint_metrics failed_report{};CHECK(!root.optimize_candidate_slot(v,0,0,denied,{.memory=&output},query,full_limits(),failed_report,err));zero(denied,failed_report);}
    {rs_fold winner{};rs_context_joint_metrics r{};CHECK(context.optimize_candidate_slot(v,0,0,winner,{.memory=&output},query,full_limits(),r,err));verify(context,v,0,0,uf::product_trees[0],7,data,winner,r,query);}
    CHECK(context.inspect(prepared,err)&&prepared.baseline_total==12&&prepared.prepared);
  }CHECK(!a_mem.current()&&!b_mem.current()&&!copy_mem.current()&&!u_mem.current()&&!v_mem.current()&&!context_out.current()&&!output.current()&&!query.current());}
void uniform_raw_inside_and_valid_leafs(){
  {memory_budget a_mem{32*mib},b_mem{32*mib},u_mem{32*mib},context_out{32*mib},output{32*mib},query{32*mib};
    {auto data=jf::observations();for(unsigned site=0;site<7;++site)for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][site]=leaf<3?2:1;auto other=data;other.topology.left=other.topology.right=1;
      rs_fold a{},b{},u{},winner{};fixed(a,a_mem,data);fixed(b,b_mem,other);joined(u,a,b,u_mem,query);rs_context context{};rs_context_metrics prepared{};rs_context_joint_metrics r{};error err{};
      CHECK(context.initialize(a,cf::form_for_clade(a,7),context_out,query,{},prepared,err)&&context.optimize_candidate_slot(u,0,0,winner,{.memory=&output},query,full_limits(),r,err));verify(context,u,0,0,uf::product_trees[0],7,data,winner,r,query);CHECK(r.classes==1&&r.score==7&&r.selected_identity);
      buffer<rs_context_envelope_row> rows{};rs_context_envelope_metrics relaxed{};CHECK(context.envelopes_candidate_slot(u,0,0,query,{},rows,relaxed,err)&&rows[0].inside[0]==2&&rows[0].message[0]==1);}
    CHECK(!a_mem.current()&&!b_mem.current()&&!u_mem.current()&&!context_out.current()&&!output.current()&&!query.current());}
  for(unsigned mask=1;mask<16;++mask)for(unsigned reference=0;reference<4;++reference){memory_budget source{32*mib},context_out{32*mib},output{32*mib},query{32*mib};
    {auto data=jf::observations();data.sites=1;data.reference[0]=uint8_t(reference);data.masks[0][0]=uint8_t(mask);data.masks[1][0]=1;rs_fold a{},winner{};shaped(a,source,"(a,b)",data);rs_context context{};rs_context_metrics prepared{};rs_context_joint_metrics r{};error err{};
      CHECK(context.initialize(a,cf::form_for_clade(a,1),context_out,query,{},prepared,err)&&context.optimize_candidate_slot(a,0,0,winner,{.memory=&output},query,full_limits(),r,err));verify(context,a,0,0,"(a,b)",1,data,winner,r,query);CHECK(r.candidates==2&&r.selected_identity&&!r.improved&&r.materialized_nodes==3);}
    CHECK(!source.current()&&!context_out.current()&&!output.current()&&!query.current());}
}
void source_free_carrier_observations(){memory_budget a_mem{32*mib},b_mem{32*mib},u_mem{32*mib},context_out{32*mib},output{32*mib},second_out{32*mib},query{32*mib};
  {rs_fold second{};const rs_tree* original{};auto data=jf::observations();error err{};
    {rs_fold winner{};
      {auto other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},u{};fixed(a,a_mem,data);fixed(b,b_mem,other);joined(u,a,b,u_mem,query);original=&a.observations();rs_context context{};rs_context_metrics prepared{};rs_context_joint_metrics r{};
        CHECK(context.initialize(a,cf::form_for_clade(a,7),context_out,query,{},prepared,err)&&context.optimize_candidate_slot(u,0,0,winner,{.memory=&output},query,full_limits(),r,err));verify(context,u,0,0,uf::product_trees[0],7,data,winner,r,query);}
      CHECK(a_mem.current()&&!b_mem.current()&&!u_mem.current()&&!context_out.current()&& &winner.observations()==original);rs_score_metrics score{};CHECK(winner.score({},score,err,&query)&&score.score==9&&!score.ua_score);
      buffer<rs_envelope_row> rows{};rs_envelope_metrics bound{};CHECK(winner.envelopes(query,{},rows,bound,err)&&bound.relaxed_total==9);
      {rs_context response{};rs_context_metrics prepared{};CHECK(response.initialize(winner,winner.root(),context_out,query,{},prepared,err)&&prepared.identity_total==9);}
      {memory_budget other_mem{32*mib},union_mem{32*mib};auto other=data;other.topology.left=other.topology.right=1;rs_fold b{},u{};fixed(b,other_mem,other);rs_compat_metrics compatible{};CHECK(winner.compatible_with(b,query,{},compatible,err)&&compatible.compatible);joined(u,winner,b,union_mem,query);}
      rs_joint_metrics repeated{};CHECK(second.optimize_root_from(winner,{.memory=&second_out},query,{},repeated,err)&&repeated.score==9&&repeated.verified);
    }
    CHECK(a_mem.current()&&!output.current()&&!context_out.current()&& &second.observations()==original&&second.metrics().direct_parents==1&&second.metrics().parent_depth==1);rs_score_metrics score{};CHECK(second.score({},score,err,&query)&&score.score==9);
  }CHECK(!a_mem.current()&&!b_mem.current()&&!u_mem.current()&&!context_out.current()&&!output.current()&&!second_out.current()&&!query.current());}
}
int main(){weighted_joint_and_selected_domain();better_unlisted_worse_and_identity_ties();duplicates_limits_and_domain_fences();uniform_raw_inside_and_valid_leafs();source_free_carrier_observations();
  puts("RS contextual joint: identity plus exact listed fixed parts, independent full splices/TOTAL-UA verification, scoped ties, complete-only witnesses and flattened carrier observations hold");}
