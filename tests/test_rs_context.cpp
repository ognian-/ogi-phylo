#include "rs_context_fixture.hpp"
#include <ogi_phylo/rs_context.hpp>
#include <stdlib.h>
using namespace ogi_phylo;
namespace {
namespace cf=rs_context_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS fixed context:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
void fixed(rs_fold& fold,memory_budget& memory,const char* shape,const cf::domain& data,storage_backend storage=storage_backend::chain){memory_budget source{32*mib};graph g{};error err{};rs_fold_metrics m{};
  CHECK(cf::fixture(g,{.memory=&source,.storage=storage,.workers=storage==storage_backend::chain?1u:4u},err,shape,data)&&fold.initialize(g,{.memory=&memory,.force_hash_collisions=true},{},m,err));}
uint64_t cardinality(uint64_t bits){uint64_t n{};while(bits){bits&=bits-1;++n;}return n;}
void verify(const rs_context& context,const char* shape,uint64_t bits,const cf::domain& data,const rs_context_metrics& metrics){
  error err{};const auto* carrier=context.carrier_view(err);CHECK(carrier&&context.usable()&&metrics.prepared&&context.row_count()==carrier->observations().class_count());
  const auto full=cf::full_score(shape,data);CHECK(metrics.baseline_total==full.total&&metrics.baseline_ua==full.ua&&metrics.identity_total==full.total&&metrics.part_leaves==cardinality(bits));
  CHECK(metrics.classes==context.row_count()&&metrics.classes_completed==metrics.classes&&metrics.sites==data.sites&&metrics.carrier_forms==carrier->node_count());uint64_t identity{},weight{};
  for(uint64_t i=0;i<context.row_count();++i){const auto* row=context.row(i);CHECK(row);const auto* cls=carrier->observations().class_info(row->class_id);
    CHECK(cls&&row->representative_site==cls->representative_site&&row->weight==cls->weight&&row->reference==cls->reference);const auto exact=cf::context(shape,bits,data,row->representative_site-1);uint64_t joined=cf::none;
    for(unsigned a=0;a<4;++a){CHECK(row->outside[a]==exact.outside[a]&&row->incoming[a]==exact.attachment[a]&&row->identity_inside[a]==exact.inside[a]);
      if(row->incoming[a]!=cf::none&&row->identity_inside[a]!=cf::none){const auto score=row->incoming[a]+row->identity_inside[a];if(score<joined)joined=score;}}
    identity+=row->weight*joined;weight+=row->weight;}
  CHECK(identity==full.total&&weight==data.sites&&!context.row(context.row_count()));rs_context_metrics inspected{};CHECK(context.inspect(inspected,err)&&inspected.identity_total==metrics.identity_total&&inspected.cut==metrics.cut);
}
void every_root_internal_and_leaf_cut(){
  memory_budget carrier_memory{32*mib},output{mib},query{8*mib};
  {cf::domain data{};rs_fold carrier{};fixed(carrier,carrier_memory,cf::ranked_carrier,data,storage_backend::cdra);const auto current=carrier_memory.current(),copies=carrier_memory.tracked_copy_bytes(),allocations=carrier_memory.allocation_count();error err{};
    for(uint64_t cut=0;cut<carrier.node_count();++cut){const auto bits=rs_fold_test::members(carrier,cut);
      {rs_context context{};rs_context_metrics report{};CHECK(context.initialize(carrier,cut,output,query,{},report,err));verify(context,cf::ranked_carrier,bits,data,report);
        CHECK(report.cut==cut&&report.root_cut==(cut==carrier.root())&&(report.root_cut?report.parent==cf::none:report.parent<carrier.node_count()));
        CHECK(context.carrier_view(err)->shares_backing(carrier)&&carrier_memory.current()==current&&carrier_memory.tracked_copy_bytes()==copies&&carrier_memory.allocation_count()==allocations);
        rs_context_score_metrics score{};CHECK(context.score_fixed_candidate(carrier,cut,query,{},score,err)&&score.completed&&score.contextual_total==report.baseline_total);
        CHECK(score.part_forms==2*cardinality(bits)-1&&score.classes==report.classes&&score.classes_completed==report.classes&&!query.current());}
      CHECK(!output.current()&&!query.current()&&carrier_memory.current()==current);}
  }CHECK(!carrier_memory.current()&&!output.current()&&!query.current());
}
void ranking_splice_and_carrier_binding_survive_source_retirement(){
  memory_budget carrier_memory{32*mib},better_memory{32*mib},outside_memory{32*mib},part_memory{32*mib},output{mib},query{8*mib};
  {rs_context context{};cf::domain data{};error err{};rs_context_metrics prepared{};
    {rs_fold carrier{};fixed(carrier,carrier_memory,cf::ranked_carrier,data);const auto cut=cf::form_for_clade(carrier,7);CHECK(cut!=cf::none&&context.initialize(carrier,cut,output,query,{},prepared,err));}
    CHECK(carrier_memory.current());verify(context,cf::ranked_carrier,7,data,prepared);CHECK(prepared.baseline_total==3&&prepared.baseline_ua==1);
    const uint64_t outside[]{2,1,3,3},incoming[]{2,1,2,2};for(unsigned state=0;state<4;++state)CHECK(context.row(0)->outside[state]==outside[state]&&context.row(0)->incoming[state]==incoming[state]);
    CHECK(cf::full_score("((a,b),c)",data).total==1&&cf::full_score("(a,(b,c))",data).total==1);
    rs_fold better{},other_outside{},partial{};fixed(better,better_memory,cf::ranked_candidate,data);fixed(other_outside,outside_memory,"((a,(b,c)),(d,e))",data);fixed(partial,part_memory,"((a,b),c)",data);
    const auto candidate_cut=cf::form_for_clade(better,7);rs_context_score_metrics score{};CHECK(context.score_fixed_candidate(better,candidate_cut,query,{},score,err)&&score.completed&&score.contextual_total==2&&score.part_forms==5);
    char spliced[128]{};CHECK(cf::splice(cf::ranked_carrier,7,cf::ranked_candidate,spliced)&&!strcmp(spliced,cf::ranked_candidate)&&cf::full_score(spliced,data).total==score.contextual_total);
    rs_score_metrics whole{};CHECK(other_outside.score({},whole,err)&&whole.score==2&&whole.ua_score==0&&!context.carrier_view(err)->shares_backing(other_outside));
    CHECK(context.score_fixed_candidate(other_outside,cf::form_for_clade(other_outside,7),query,{},score,err)&&score.completed&&score.contextual_total==3);
    CHECK(cf::splice(cf::ranked_carrier,7,"((a,(b,c)),(d,e))",spliced)&&!strcmp(spliced,cf::ranked_carrier)&&cf::full_score(spliced,data).total==score.contextual_total);
    CHECK(!context.score_fixed_candidate(better,cf::form_for_clade(better,1),query,{},score,err)&&!score.completed&&!score.contextual_total);
    CHECK(!context.score_fixed_candidate(partial,partial.root(),query,{},score,err)&&!score.completed&&!score.contextual_total&&score.compatibility.completed&&!score.compatibility.compatible);
    CHECK(!query.current());verify(context,cf::ranked_carrier,7,data,prepared);
  }CHECK(!carrier_memory.current()&&!better_memory.current()&&!outside_memory.current()&&!part_memory.current()&&!output.current()&&!query.current());
}
void raw_outside_edge_transform_root_and_singletons(){
  memory_budget carrier_memory{32*mib},output{mib},query{8*mib};
  {cf::domain data{};rs_fold carrier{};fixed(carrier,carrier_memory,"(a,b)",data);error err{};constexpr uint64_t cuts[]{1,3};
    for(auto bits:cuts){rs_context context{};rs_context_metrics metrics{};CHECK(context.initialize(carrier,cf::form_for_clade(carrier,bits),output,query,{},metrics,err));verify(context,"(a,b)",bits,data,metrics);
      for(unsigned state=0;state<4;++state){const uint64_t O=state?(bits==3?cf::none:2):0;CHECK(context.row(0)->outside[state]==O&&context.row(0)->incoming[state]==uint64_t(state!=0));}}}
  CHECK(!carrier_memory.current()&&!output.current()&&!query.current());
  for(unsigned reference=0;reference<4;++reference)for(uint8_t allowed=1;allowed<16;++allowed){cf::domain data{};data.reference[0]=uint8_t(reference);data.masks[0][0]=allowed;
    {rs_fold carrier{};fixed(carrier,carrier_memory,"a",data);rs_context context{};rs_context_metrics metrics{};error err{};
      CHECK(context.initialize(carrier,carrier.root(),output,query,{},metrics,err));verify(context,"a",1,data,metrics);CHECK(metrics.root_cut&&metrics.parent==cf::none&&!metrics.outside_steps);
      for(unsigned state=0;state<4;++state)CHECK(context.row(0)->outside[state]==(state==reference?0:cf::none)&&context.row(0)->incoming[state]==uint64_t(state!=reference));}
    CHECK(!carrier_memory.current()&&!output.current()&&!query.current());}
}
cf::domain varied_domain(){cf::domain data{};data.sites=4;
  for(unsigned site=0;site<3;++site)for(unsigned leaf=0;leaf<5;++leaf)data.masks[leaf][site]=site==0&&leaf>=3?1:2;
  data.reference[2]=1;data.reference[3]=3;data.masks[0][3]=3;data.masks[1][3]=15;data.masks[2][3]=4;data.masks[3][3]=2;data.masks[4][3]=6;return data;
}
void global_classes_uniform_parts_ambiguity_and_tiles(){
  memory_budget carrier_memory{32*mib},output{mib},query{8*mib};
  {const auto data=varied_domain();rs_fold carrier{};fixed(carrier,carrier_memory,cf::ranked_carrier,data);error err{};const auto cut=cf::form_for_clade(carrier,7);constexpr uint64_t tiles[]{1,2,16};rs_context_row expected[4]{};
    for(auto tile:tiles){rs_context context{};rs_context_metrics metrics{};rs_context_limits limits{};limits.tile_classes=tile;CHECK(context.initialize(carrier,cut,output,query,limits,metrics,err));verify(context,cf::ranked_carrier,7,data,metrics);
      CHECK(metrics.classes==4&&metrics.node_class_cells==carrier.node_count()*4&&metrics.outside_steps==8&&metrics.max_tile_classes<=tile&&metrics.tiles==(4+tile-1)/tile);
      for(unsigned i=0;i<4;++i){const auto& row=*context.row(i);if(tile==1)expected[i]=row;else for(unsigned s=0;s<4;++s)CHECK(row.outside[s]==expected[i].outside[s]&&row.incoming[s]==expected[i].incoming[s]&&row.identity_inside[s]==expected[i].identity_inside[s]);}
      CHECK(context.row(0)->outside[0]==0&&context.row(1)->outside[0]==2&&context.row(2)->outside[1]==0);
      for(unsigned state=0;state<4;++state)CHECK(context.row(0)->identity_inside[state]==context.row(1)->identity_inside[state]&&context.row(1)->identity_inside[state]==context.row(2)->identity_inside[state]);
      rs_context_score_metrics score{};CHECK(context.score_fixed_candidate(carrier,cut,query,limits,score,err)&&score.completed&&score.contextual_total==metrics.identity_total&&score.node_class_cells==score.part_forms*metrics.classes);}
  }CHECK(!carrier_memory.current()&&!output.current()&&!query.current());
}
void constructor_and_candidate_limits_publish_no_partial_result(){
  memory_budget carrier_memory{32*mib},output{mib},query{8*mib};
  {const auto data=varied_domain();rs_fold carrier{};fixed(carrier,carrier_memory,cf::ranked_carrier,data);error err{};rs_context_metrics full{};
    {rs_context context{};CHECK(context.initialize(carrier,carrier.root(),output,query,{},full,err));}
    for(unsigned v=0;v<6;++v){memory_budget owned{v==3?64:mib},scratch{v==4?64:8*mib};rs_context_limits limits{};ogi::stop_source stop{};
      if(v==0)limits.work.max_work=full.work-1;if(v==1)limits.max_classes=full.classes-1;if(v==2)limits.tile_classes=0;if(v==5){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
      {rs_context denied{};rs_context_metrics report{};CHECK(!denied.initialize(carrier,carrier.root(),owned,scratch,limits,report,err)&&!denied.usable()&&!denied.row_count()&&!report.prepared&&!report.baseline_total&&!report.baseline_ua&&!report.identity_total);
        if(v==2)CHECK(report.status==rs_status::invalid);else CHECK(report.status==rs_status::incomplete);if(v==5)CHECK(report.cancelled);}
      CHECK(!owned.current()&&!scratch.current());}
    {rs_context denied{};rs_context_metrics report{};CHECK(!denied.initialize(carrier,carrier.node_count(),output,query,{},report,err)&&!denied.usable()&&!report.prepared&&!report.identity_total);}
    rs_context context{};CHECK(context.initialize(carrier,carrier.root(),output,query,{},full,err));rs_context_score_metrics entire{};CHECK(context.score_fixed_candidate(carrier,carrier.root(),query,{},entire,err)&&entire.completed);
    for(unsigned v=0;v<5;++v){rs_context_limits limits{};ogi::stop_source stop{};memory_budget tiny{64};memory_budget& scratch=v==3?tiny:query;
      if(v==0)limits.work.max_work=entire.work-1;if(v==1)limits.max_classes=full.classes-1;if(v==2)limits.tile_classes=0;if(v==4){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}rs_context_score_metrics report{};
      CHECK(!context.score_fixed_candidate(carrier,carrier.root(),scratch,limits,report,err)&&!report.completed&&!report.contextual_total);
      if(v==2)CHECK(report.status==rs_status::invalid);else CHECK(report.status==rs_status::incomplete);if(v==4)CHECK(report.cancelled);CHECK(!scratch.current());}
    rs_context_metrics repeated{};CHECK(!context.initialize(carrier,carrier.root(),output,query,{},repeated,err)&&context.usable());verify(context,cf::ranked_carrier,31,data,full);
    rs_context_score_metrics again{};CHECK(context.score_fixed_candidate(carrier,carrier.root(),query,{},again,err)&&again.completed&&again.contextual_total==full.identity_total);
    rs_context empty{};CHECK(!empty.score_fixed_candidate(carrier,carrier.root(),query,{},again,err)&&!again.completed&&!again.contextual_total&&!empty.row_count()&&!empty.row(0)&&!empty.carrier_view(err));
  }CHECK(!carrier_memory.current()&&!output.current()&&!query.current());
}
void exact_domain_and_fixed_carrier_guards(){
  memory_budget am{32*mib},bm{32*mib},cm{32*mib},um{mib},output{mib},other_output{mib},query{8*mib};
  {cf::domain data{};rs_fold a{},bad_mask{},bad_reference{};fixed(a,am,cf::ranked_carrier,data);auto changed=data;changed.masks[0][0]=3;fixed(bad_mask,bm,cf::ranked_candidate,changed);
    changed=data;changed.identity="another-reference";fixed(bad_reference,cm,cf::ranked_candidate,changed);error err{};const auto cut=cf::form_for_clade(a,7);rs_context context{};rs_context_metrics prepared{};
    CHECK(context.initialize(a,cut,output,query,{},prepared,err));rs_context_score_metrics score{};
    CHECK(!context.score_fixed_candidate(bad_mask,cf::form_for_clade(bad_mask,7),query,{},score,err)&&!score.completed&&!score.contextual_total&&score.compatibility.completed&&!score.compatibility.compatible&&score.compatibility.reason==rs_compatibility::masks);
    CHECK(!context.score_fixed_candidate(bad_reference,cf::form_for_clade(bad_reference,7),query,{},score,err)&&!score.completed&&!score.contextual_total&&score.compatibility.reason==rs_compatibility::reference_identity);
    rs_fold same{};fixed(same,cm,cf::ranked_candidate,data);rs_fold grammar{};rs_union_metrics merged{};CHECK(grammar.union_from(a,same,{.memory=&um},query,{},merged,err));
    CHECK(!context.score_fixed_candidate(grammar,cut,query,{},score,err)&&!score.completed&&!score.contextual_total);
    {rs_context denied{};rs_context_metrics report{};CHECK(!denied.initialize(grammar,cut,other_output,query,{},report,err)&&!denied.usable()&&!report.prepared&&!report.baseline_total&&!report.identity_total);}
    CHECK(!other_output.current()&&!query.current());verify(context,cf::ranked_carrier,7,data,prepared);
  }CHECK(!am.current()&&!bm.current()&&!cm.current()&&!um.current()&&!output.current()&&!query.current());
}
}
int main(){every_root_internal_and_leaf_cut();ranking_splice_and_carrier_binding_survive_source_retirement();raw_outside_edge_transform_root_and_singletons();global_classes_uniform_parts_ambiguity_and_tiles();
  constructor_and_candidate_limits_publish_no_partial_result();exact_domain_and_fixed_carrier_guards();
  puts("RS context: independent endpoint/splice oracles, allcuts/60singletons, rawOversusedgeD, contextualranking, carrierbinding, ownedclasses and atomiclimits hold");}
