// Complete public consumers, with old independent endpoint-assignment oracles.
// No selected member-sort implementation or private sorter entry is included.
#include "rs_context_envelope_fixture.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
using namespace ogi_phylo;
namespace ef=rs_envelope_test;namespace cf=rs_context_test;namespace xf=rs_context_envelope_test;namespace uf=rs_union_test;
constexpr uint64_t mib=uint64_t{1}<<20,large=16*mib;
constexpr size_t logged_requests=96,maximum_refusals=16;
const char* stage="setup";
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"U340 consumers:%d %s stage=%s\n",line,expression,stage);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct allocation_observer {bool active{};size_t calls{},deny{},denials{},sizes[logged_requests]{};} observation;
size_t context_calls{},envelope_calls{},refused_context{},refused_envelope{};
void observe(size_t deny=0){CHECK(!observation.active);observation={};observation.active=true;observation.deny=deny;}
allocation_observer stop_observing(){CHECK(observation.active);observation.active=false;return observation;}
void fixed(rs_fold& fold,memory_budget& memory,const ef::configuration& c){
  memory_budget source{large};graph g{};error e{};rs_fold_metrics m{};
  CHECK(ef::fixture(g,{.memory=&source},e,c)&&fold.initialize(g,{.memory=&memory,.force_hash_collisions=true},{},m,e));
}
bool equal(const rs_context_envelope_row& a,const rs_context_envelope_row& b){
  if(a.class_id!=b.class_id||a.representative_site!=b.representative_site||a.weight!=b.weight||a.reference!=b.reference||a.contextual_cost!=b.contextual_cost)return false;
  for(unsigned k=0;k<4;++k)if(a.inside[k]!=b.inside[k]||a.message[k]!=b.message[k])return false;return true;
}
void verify_context(const rs_context& context,const ef::configuration& data,const rs_context_metrics& m){
  CHECK(context.usable()&&m.prepared&&m.status==rs_status::complete&&m.part_leaves==3&&m.classes==context.row_count()&&m.classes_completed==m.classes);
  const auto domain=xf::domain(data);const auto full=cf::full_score(uf::product_trees[0],domain);uint64_t weighted{},sites{};
  CHECK(m.baseline_total==full.total&&m.identity_total==full.total&&m.baseline_ua==full.ua);
  for(uint64_t i=0;i<context.row_count();++i){const auto* r=context.row(i);CHECK(r&&r->representative_site>0&&r->representative_site<=data.sites);
    const auto exact=cf::context(uf::product_trees[0],7,domain,r->representative_site-1);uint64_t best=cf::none;
    for(unsigned k=0;k<4;++k){CHECK(r->outside[k]==exact.outside[k]&&r->incoming[k]==exact.attachment[k]&&r->identity_inside[k]==exact.inside[k]);
      if(exact.attachment[k]!=cf::none&&exact.inside[k]!=cf::none){const auto v=exact.attachment[k]+exact.inside[k];if(v<best)best=v;}}
    weighted+=r->weight*best;sites+=r->weight;
  }
  CHECK(weighted==full.total&&sites==data.sites&&!context.row(context.row_count()));
}
void verify_envelope(const rs_context& context,const rs_fold& candidate,uint64_t p,uint64_t s,const ef::configuration& data,
                     const buffer<rs_context_envelope_row>& rows,const rs_context_envelope_metrics& m){
  CHECK(m.completed&&m.status==rs_status::complete&&m.rows_retained&&m.classes_completed==m.classes&&m.classes==rows.size()&&m.part_leaves==3);
  error e{};uf::language language{};CHECK(xf::slot_language(candidate,p,s,language,e)&&language.count==2);
  CHECK(m.listed_alternatives==2);uint64_t total{},inside{},sites{};
  for(size_t i=0;i<rows.size();++i){const auto& r=rows[i];const auto exact=xf::oracle(language,uf::product_trees[0],7,data,r.representative_site-1);uint64_t minimum=cf::none;
    for(unsigned k=0;k<4;++k){CHECK(r.inside[k]==exact.row.inside[k]&&r.message[k]==exact.row.message[k]);if(r.inside[k]<minimum)minimum=r.inside[k];}
    CHECK(r.contextual_cost==exact.contextual);total+=r.weight*r.contextual_cost;inside+=r.weight*minimum;sites+=r.weight;
    const auto* cls=context.carrier_view(e)->observations().class_info(r.class_id);CHECK(cls&&r.reference==cls->reference&&r.weight==cls->weight&&r.representative_site==cls->representative_site);
  }
  CHECK(sites==data.sites&&m.contextual_relaxation==total&&m.inside_relaxation==inside&&m.context_adjustment==total-inside);
  // This is genuinely a per-class relaxation, with repeated members across
  // distinct alternatives compacted locally, not duplicate biological leaves.
  CHECK(total==7&&xf::joint_splice_best(language,uf::product_trees[0],7,data)==9);
}
struct result {
  bool ok{},cancelled{};uint64_t work{},copies{},output_peak{},query_peak{};allocation_observer allocations{};
};
result context_attempt(const rs_fold& source,uint64_t cut,const ef::configuration& data,uint64_t work,uint64_t out_cap=large,uint64_t query_cap=large,
                       size_t deny=0,bool cancel=false){
  stage="complete fixed-context admission";++context_calls;
  memory_budget output{out_cap},query{query_cap};error e{};void* out_base=output.allocate(37,e);void* query_base=query.allocate(23,e);CHECK(out_base&&query_base);
  const auto oc=output.current(),qc=query.current();ogi::stop_source stop{};rs_context_limits limits{};limits.tile_classes=1;limits.work.max_work=work;
  if(cancel){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
  result r{};
  {
    rs_context c{};rs_context_metrics m{};observe(deny);r.ok=c.initialize(source,cut,output,query,limits,m,e);r.allocations=stop_observing();
    r.work=m.work;r.cancelled=m.cancelled;r.copies=output.tracked_copy_bytes()+query.tracked_copy_bytes();r.output_peak=output.peak();r.query_peak=query.peak();
    CHECK(m.work<=work&&query.scratch_current()==0&&query.current()==qc&&c.usable()==r.ok);
    if(r.ok){CHECK(e.code==errc::none);verify_context(c,data,m);}
    else {CHECK(m.status==rs_status::incomplete&&!m.prepared&&!m.baseline_total&&!m.baseline_ua&&!m.identity_total&&!c.row_count()&&e.code!=errc::none);}
    if(deny)CHECK(!r.ok&&r.allocations.denials==1);
    if(cancel)CHECK(!r.ok&&m.cancelled);
  }
  CHECK(output.current()==oc&&query.current()==qc&&!output.scratch_current()&&!query.scratch_current());
  output.deallocate(out_base);query.deallocate(query_base);CHECK(!output.current()&&!query.current());return r;
}
result envelope_attempt(const rs_context& context,const rs_fold& candidate,uint64_t p,uint64_t s,const ef::configuration& data,uint64_t work,
                        uint64_t query_cap=large,size_t deny=0,bool cancel=false){
  stage="complete candidate-slot envelope admission";++envelope_calls;
  memory_budget query{query_cap},previous{mib};error e{};void* base=query.allocate(23,e);CHECK(base);const auto qc=query.current();result r{};
  {
    buffer<rs_context_envelope_row> rows{previous};CHECK(rows.resize(1,e));rows[0].class_id=991;rows[0].weight=37;rows[0].inside[3]=713;const auto saved=rows[0];const auto pc=previous.current();
    ogi::stop_source stop{};rs_envelope_limits limits{};limits.work.max_work=work;limits.tile_classes=1;
    if(cancel){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
    rs_context_envelope_metrics m{};observe(deny);r.ok=context.envelopes_candidate_slot(candidate,p,s,query,limits,rows,m,e);r.allocations=stop_observing();
    r.work=m.work;r.cancelled=m.cancelled;r.copies=query.tracked_copy_bytes()+previous.tracked_copy_bytes();r.query_peak=query.peak();
    CHECK(m.work<=work&&!query.scratch_current());
    if(r.ok){CHECK(e.code==errc::none&&previous.current()==0);verify_envelope(context,candidate,p,s,data,rows,m);}
    else {CHECK(m.status==rs_status::incomplete&&!m.completed&&!m.contextual_relaxation&&!m.inside_relaxation&&!m.context_adjustment&&e.code!=errc::none);
      CHECK(rows.size()==1&&equal(rows[0],saved)&&previous.current()==pc&&query.current()==qc);}
    if(deny)CHECK(!r.ok&&r.allocations.denials==1);
    if(cancel)CHECK(!r.ok&&m.cancelled);
  }
  CHECK(!previous.current()&&query.current()==qc&&!query.scratch_current());query.deallocate(base);CHECK(!query.current());return r;
}
size_t distinct_requests(const allocation_observer& a,size_t (&at)[maximum_refusals]){
  size_t selected{};const auto n=a.calls<logged_requests?a.calls:logged_requests;
  for(size_t i=0;i<n&&selected<maximum_refusals;++i){bool seen{};for(size_t j=0;j<selected;++j)seen|=a.sizes[i]==a.sizes[at[j]-1];if(!seen)at[selected++]=i+1;}
  CHECK(selected>0);return selected;
}
void complete_workflows_and_budgets(){
  memory_budget am{large},bm{large},um{large},merge_query{large},context_memory{large},context_query{large};
  {
    ef::configuration data{},other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},u{};fixed(a,am,data);fixed(b,bm,other);
    error e{};rs_union_metrics merge{};CHECK(u.union_from(a,b,{.memory=&um,.force_hash_collisions=true},merge_query,{},merge,e));
    const auto ac=am.current(),bc=bm.current(),uc=um.current(),acopy=am.tracked_copy_bytes(),bcopy=bm.tracked_copy_bytes(),ucopy=um.tracked_copy_bytes();
    const auto cut=cf::form_for_clade(a,7);CHECK(cut!=cf::none);const auto full=context_attempt(a,cut,data,1000000);
    CHECK(full.ok&&full.work>1&&full.copies>0&&full.output_peak>53&&full.query_peak>39);
    const auto exact=context_attempt(a,cut,data,full.work,full.output_peak,full.query_peak);
    CHECK(exact.ok&&exact.work==full.work&&exact.copies==full.copies);
    CHECK(!context_attempt(a,cut,data,full.work,full.output_peak-1,full.query_peak).ok);
    CHECK(!context_attempt(a,cut,data,full.work,full.output_peak,full.query_peak-1).ok);
    const uint64_t cuts[]{0,1,full.work/4,full.work/2,full.work-1};uint64_t copied{};
    for(auto cap:cuts){const auto r=context_attempt(a,cut,data,cap);CHECK(!r.ok&&r.copies>=copied&&r.copies<=full.copies);copied=r.copies;}
    CHECK(!context_attempt(a,cut,data,full.work,large,large,0,true).ok);
    size_t requests[maximum_refusals]{};const auto selected=distinct_requests(full.allocations,requests);
    for(size_t i=0;i<selected;++i){const auto r=context_attempt(a,cut,data,full.work,large,large,requests[i]);CHECK(r.copies<=full.copies);++refused_context;}
    rs_context context{};rs_context_metrics prepared{};rs_context_limits cl{};cl.tile_classes=1;
    CHECK(context.initialize(a,cut,context_memory,context_query,cl,prepared,e));verify_context(context,data,prepared);
    uint64_t p{},s{};CHECK(xf::locate_clade_slot(u,7,p,s,e));const auto env=envelope_attempt(context,u,p,s,data,1000000);
    CHECK(env.ok&&env.work>1&&env.copies>0&&env.query_peak>39);
    const auto exact_env=envelope_attempt(context,u,p,s,data,env.work,env.query_peak);CHECK(exact_env.ok&&exact_env.work==env.work&&exact_env.copies==env.copies);
    CHECK(!envelope_attempt(context,u,p,s,data,env.work,env.query_peak-1).ok);
    const uint64_t ecuts[]{0,1,env.work/4,env.work/2,env.work-1};copied=0;
    for(auto cap:ecuts){const auto r=envelope_attempt(context,u,p,s,data,cap);CHECK(!r.ok&&r.copies>=copied&&r.copies<=env.copies);copied=r.copies;}
    CHECK(!envelope_attempt(context,u,p,s,data,env.work,large,0,true).ok);
    const auto eselected=distinct_requests(env.allocations,requests);
    for(size_t i=0;i<eselected;++i){const auto r=envelope_attempt(context,u,p,s,data,env.work,large,requests[i]);CHECK(r.copies<=env.copies);++refused_envelope;}
    // A grammar with alternatives is not an admissible FIXED carrier. This is
    // the public fixedness/overlap boundary, not a fabricated mutable backing.
    {rs_context refused{};rs_context_metrics m{};CHECK(!refused.initialize(u,u.root(),context_memory,context_query,{},m,e)&&!refused.usable()&&!m.prepared&&!m.identity_total);}
    CHECK(am.current()==ac&&bm.current()==bc&&um.current()==uc&&am.tracked_copy_bytes()==acopy&&bm.tracked_copy_bytes()==bcopy&&um.tracked_copy_bytes()==ucopy);
    printf("U340 consumer actual context work=%llu copies=%llu output_peak=%llu query_peak=%llu requests=%zu selected_refusals=%zu; envelope work=%llu copies=%llu query_peak=%llu requests=%zu selected_refusals=%zu\n",
      (unsigned long long)full.work,(unsigned long long)full.copies,(unsigned long long)full.output_peak,(unsigned long long)full.query_peak,full.allocations.calls,selected,
      (unsigned long long)env.work,(unsigned long long)env.copies,(unsigned long long)env.query_peak,env.allocations.calls,eselected);
  }
  CHECK(!am.current()&&!bm.current()&&!um.current()&&!merge_query.current()&&!context_memory.current()&&!context_query.current());
}
void retirement_and_rows(){
  stage="full source wrappers retire, complete context/envelope/owned rows";
  memory_budget am{large},bm{large},um{large},output{large},query{large},rows_budget{large};rs_context_envelope_row saved[2]{};
  {
    buffer<rs_context_envelope_row> rows{rows_budget};
    {
      rs_context context{};rs_fold candidate{};ef::configuration data{};error e{};uint64_t p{},s{};
      {
        rs_fold a{},b{},u{};fixed(a,am,data);auto other=data;other.topology.left=other.topology.right=1;fixed(b,bm,other);
        rs_union_metrics merged{};CHECK(u.union_from(a,b,{.memory=&um,.force_hash_collisions=true},query,{},merged,e));
        rs_context_metrics prepared{};CHECK(context.initialize(a,cf::form_for_clade(a,7),output,query,{},prepared,e)&&candidate.share_from(u,e));
        CHECK(xf::locate_clade_slot(candidate,7,p,s,e));verify_context(context,data,prepared);
      }
      CHECK(am.current()&&bm.current()&&um.current());rs_context_envelope_metrics m{};
      CHECK(context.envelopes_candidate_slot(candidate,p,s,rows_budget,{},rows,m,e));verify_envelope(context,candidate,p,s,data,rows,m);CHECK(rows.size()==2);
      saved[0]=rows[0];saved[1]=rows[1];
    }
    CHECK(!am.current()&&!bm.current()&&!um.current()&&!output.current()&&!query.current());
    CHECK(rows.size()==2&&equal(rows[0],saved[0])&&equal(rows[1],saved[1]));
  }
  CHECK(!rows_budget.current());
}
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t n){
  if(observation.active){const auto ordinal=++observation.calls;if(ordinal<=logged_requests)observation.sizes[ordinal-1]=n;
    if(ordinal==observation.deny){++observation.denials;return nullptr;}}
  return __real_malloc(n);
}
int main(){complete_workflows_and_budgets();retirement_and_rows();
  printf("PASS U340 public fixed-context and candidate-slot-envelope workflows: calls=%zu/%zu bounded selected malloc refusals=%zu/%zu, full independent rows, no partial publication, work/copy/byte prefixes and owner drain\n",context_calls,envelope_calls,refused_context,refused_envelope);}
