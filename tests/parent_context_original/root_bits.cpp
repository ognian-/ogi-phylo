#include "fixture.hpp"
#include <ogi_phylo/native_enrichment_response.hpp>
#include <ogi_phylo/dag_fitch_chart_extension.hpp>

namespace {
using namespace parent_context_original;

struct pair_input {
  coupling_input before{coupling(7)},after{coupling(15)};
};
void check_literal_functions(const coupling_input& old,const coupling_input& now,
                             charted& before,charted& after){
  const auto a=literal_slot(old.f,old.parent,0),b=literal_slot(now.f,now.parent,0);
  PR_CHECK(a.count==3&&b.count==3&&one_site_cost(a,1)==1&&one_site_cost(a,2)==1&&
           one_site_cost(a,3)==2&&one_site_cost(b,1)==1&&one_site_cost(b,2)==1&&one_site_cost(b,3)==1);
  same_dictionary(a,chart_slot(old.f,before.source,before.chart,old.parent,0,before.err));
  same_dictionary(b,chart_slot(now.f,after.source,after.chart,now.parent,0,after.err));
  // Selected XA and XC themselves do not change. The shared port envelope
  // improves because it contains ALL child-group alternatives, including new XB.
  same_dictionary(literal_dictionary(old.f,old.xa),literal_dictionary(now.f,now.xa));
  same_dictionary(literal_dictionary(old.f,old.xc),literal_dictionary(now.f,now.xc));
  same_dictionary(literal_dictionary(old.f,old.parent),literal_dictionary(now.f,now.parent));
}
const native_enrichment_response_slot_delta& find_slot(const native_enrichment_response_report& r,
                                                      uint64_t root,uint64_t parent){
  uint64_t found=r.slots;
  for(uint64_t i=0;i<r.slots;++i)if(r.slot[i].source_root==root&&r.slot[i].parent==parent&&r.slot[i].clade==0){
    PR_CHECK(found==r.slots);found=i;
  }
  PR_CHECK(found<r.slots);return r.slot[found];
}
void port_change(const native_enrichment_response_slot_delta& s){
  PR_CHECK(s.complete&&s.slot.available&&s.slot.changed&&
           s.slot.before_rows==3&&s.slot.after_rows==3&&!s.slot.new_profiles&&
           s.slot.cheaper_profiles==1&&s.slot.maximum_decrease==1&&
           s.parent_function.available&&!s.parent_function.changed&&!s.propagated);
}
void check_bits(const native_enrichment_response_report& r,charted& after,
                const coupling_input& now,uint64_t a_bits,uint64_t c_bits,uint64_t requested=3){
  PR_CHECK(r.available&&r.complete&&!r.capped&&r.baseline_available&&r.source_bound&&r.pattern_bound&&
           r.source_binding==&after.source&&r.requested_roots==requested&&r.slots==2);
  const auto& a=find_slot(r,now.xa,now.parent);const auto& c=find_slot(r,now.xc,now.parent);
  PR_CHECK(a.request_root_bits==a_bits&&c.request_root_bits==c_bits&&
           a.source_root!=c.source_root&&a.parent==c.parent&&a.clade==c.clade);
  port_change(a);port_change(c);
  for(uint64_t i=0;i<r.slots;++i)PR_CHECK(r.slot[i].request_root_bits&&
      !(r.slot[i].request_root_bits&~((uint64_t{1}<<requested)-1)));
}
native_enrichment_response_report compare(charted& before,charted& after,
                                          const native_enrichment_response_request& request){
  memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
  {
    native_enrichment_response_comparison c;
    require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,
                      response_limits(),{},41,r,err),err);
    PR_CHECK(r.baseline_available&&r.source_bound&&r.pattern_bound&&!query.current());
    require(c.finish(after.source,after.chart,query,r,err),err);
    PR_CHECK(!query.current()&&r.owner_revision==41);
  }
  PR_CHECK(!memory.current()&&!query.current());return r;
}
void implicit_and_explicit_order(){
  stage="implicit-selected-root-bits-coalesce-only-equal-images";
  pair_input input;charted before{input.before.f},after{input.after.f};before.exact();after.exact();
  check_literal_functions(input.before,input.after,before,after);
  uint64_t roots[]{input.before.xa,input.before.xa,input.before.xc};
  native_enrichment_response_request request{};
  request.source=&before.source;request.roots=roots;request.count=3;
  const auto implicit=compare(before,after,request);
  check_bits(implicit,after,input.after,3,4);

  stage="request-order-not-source-ids-defines-bit-positions";
  roots[0]=input.before.xc;roots[1]=roots[2]=input.before.xa;
  const auto reordered=compare(before,after,request);
  check_bits(reordered,after,input.after,6,1);

  stage="explicit-duplicate-slots-share-selected-root-image-bits";
  native_enrichment_response_slot slots[]{
    {input.before.xa,input.before.parent,0},
    {input.before.xc,input.before.parent,0},
    {input.before.xa,input.before.parent,0}};
  request.slots=slots;request.slot_count=3;
  const auto explicit_reordered=compare(before,after,request);
  check_bits(explicit_reordered,after,input.after,6,1);
  roots[0]=roots[1]=input.before.xa;roots[2]=input.before.xc;
  const auto explicit_original=compare(before,after,request);
  check_bits(explicit_original,after,input.after,3,4);

  stage="root-order-and-slot-arrays-are-owned-after-prepare";
  memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
  {
    native_enrichment_response_comparison c;
    require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,
                      response_limits(),{},42,r,err),err);
    for(auto& root:roots)root=none;
    for(auto& slot:slots)slot={};
    request={};
    require(c.finish(after.source,after.chart,query,r,err),err);
    check_bits(r,after,input.after,3,4);PR_CHECK(!query.current());
  }
  PR_CHECK(!memory.current()&&!query.current());
}
void explicit_roots_are_required(){
  stage="explicit-port-must-name-selected-root-image";
  pair_input input;charted before{input.before.f},after{input.after.f};before.exact();after.exact();
  const uint64_t selected=input.before.xa;
  for(size_t mode=0;mode<3;++mode){
    native_enrichment_response_slot slot{mode==0?input.before.xc:input.before.xa,input.before.parent,0};
    native_enrichment_response_request request{};
    request.source=&before.source;request.roots=&selected;request.count=1;
    request.slots=&slot;request.slot_count=1;
    if(mode==1){request.roots=nullptr;request.count=0;}
    if(mode==2)request.roots=nullptr;
    memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
    {
      native_enrichment_response_comparison c;
      const bool prepared=c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,
                                    response_limits(),{},43,r,err);
      if(mode==1){
        // An empty selected-root request may be a supported unavailable result
        // or an explicit refusal; neither grants a baseline or usable bit map.
        PR_CHECK(!r.available&&!r.baseline_available&&!r.complete&&!query.current()&&
                 r.slots<=native_enrichment_response_slot_capacity);
        for(uint64_t i=0;i<r.slots;++i)PR_CHECK(!r.slot[i].request_root_bits);
        if(!prepared)PR_CHECK(err.code!=error{}.code||r.problem.code!=error{}.code);
      }else{
        PR_CHECK(!prepared&&!r.available&&!r.complete&&!query.current());
      }
      // No zero-bit slot or unavailable numeric payload is treated as equality.
    }
    PR_CHECK(!memory.current()&&!query.current());
  }
}
uint64_t duplicate_xa(coupling_input& input){
  auto& f=input.f;const uint64_t duplicate=f.node_count++;
  PR_CHECK(f.node_count<=32);
  const auto original_edges=f.edge_count;add(f,input.parent,duplicate,0);
  for(size_t e=0;e<original_edges;++e)if(f.edges[e].parent==input.xa){
    const auto edge=f.edges[e];add(f,duplicate,edge.child,edge.clade);
  }
  return duplicate;
}
void folded_root_images(){
  stage="genuine-many-to-one-root-image-relation";
  pair_input input;const auto duplicate=duplicate_xa(input.before);
  // These equal numeric IDs deliberately name DIFFERENT Source keys. The old
  // duplicate XA must map to new XA, not to the new balanced XB at this ID.
  PR_CHECK(duplicate==input.after.xb&&duplicate!=input.after.xa);
  charted before{input.before.f},after{input.after.f};before.exact();after.exact();
  check_literal_functions(input.before,input.after,before,after);
  same_dictionary(literal_dictionary(input.before.f,input.before.xa),
                  literal_dictionary(input.before.f,duplicate));
  {
    memory_budget memory{64*mib},query{64*mib};error err{};
    {
      dag_fitch_chart_extension map;dag_fitch_chart_extension_report report{};
      require(map.initialize(before.source,after.source,memory,query,{},report,err),err);
      PR_CHECK(report.completed&&report.many_to_one&&report.folded_nodes>=1&&
               report.observations_preserved&&report.productions_preserved&&
               map.usable()&&map.is_for(before.source,after.source)&&!query.current());
      const auto view=map.view();
      PR_CHECK(view.nodes[input.before.xa]==input.after.xa&&view.nodes[duplicate]==input.after.xa&&
               view.nodes[input.before.xc]==input.after.xc&&view.new_node_preimages[input.after.xa]>=2);
    }
    PR_CHECK(!memory.current()&&!query.current());
  }
  const uint64_t roots[]{input.before.xa,duplicate,input.before.xc};
  native_enrichment_response_request request{};
  request.source=&before.source;request.roots=roots;request.count=3;
  const auto implicit=compare(before,after,request);
  check_bits(implicit,after,input.after,3,4);
  const native_enrichment_response_slot slots[]{
    {input.before.xa,input.before.parent,0},
    {duplicate,input.before.parent,0},
    {input.before.xc,input.before.parent,0}};
  request.slots=slots;request.slot_count=3;
  const auto explicit_result=compare(before,after,request);
  check_bits(explicit_result,after,input.after,3,4);
}
void bounded_unavailability(){
  stage="root-relation-caps-do-not-mean-zero-change";
  pair_input input;charted before{input.before.f},after{input.after.f};before.exact();after.exact();
  const uint64_t roots[]{input.before.xa,input.before.xa,input.before.xc};
  native_enrichment_response_request request{};
  request.source=&before.source;request.roots=roots;request.count=3;
  for(size_t cap=0;cap<2;++cap){
    auto limits=response_limits();if(cap==0)limits.max_work=1;else limits.max_slots=1;
    memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
    {
      native_enrichment_response_comparison c;
      const bool prepared=c.prepare(before.source,before.chart,after.source,after.source,request,
                                    memory,query,limits,{},44,r,err);
      if(prepared&&r.baseline_available&&!r.capped)c.finish(after.source,after.chart,query,r,err);
      PR_CHECK(!r.available&&!r.complete&&r.capped&&r.work<=limits.max_work&&!query.current());
    }
    PR_CHECK(!memory.current()&&!query.current());
  }
}
void graph_and_chart_binding(){
  stage="old-chart-is-bound-to-actual-old-source";
  pair_input input;charted before{input.before.f},after{input.after.f},old_clone{input.before.f},new_clone{input.after.f};
  before.exact();after.exact();old_clone.exact();new_clone.exact();
  const uint64_t roots[]{input.before.xa,input.before.xa,input.before.xc};
  native_enrichment_response_request request{};
  request.source=&before.source;request.roots=roots;request.count=3;
  {
    memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
    {
      native_enrichment_response_comparison c;
      c.prepare(before.source,old_clone.chart,after.source,after.source,request,memory,query,
                response_limits(),{},45,r,err);
      PR_CHECK(!r.available&&!r.baseline_available&&!query.current());
    }
    PR_CHECK(!memory.current()&&!query.current());
  }
  for(size_t wrong=0;wrong<2;++wrong){
    stage=wrong?"finish-chart-must-match-owned-source":"finish-owned-source-must-match-prepare";
    memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
    {
      native_enrichment_response_comparison c;
      require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,
                        response_limits(),{},46,r,err),err);
      if(wrong)c.finish(after.source,new_clone.chart,query,r,err);
      else c.finish(new_clone.source,new_clone.chart,query,r,err);
      PR_CHECK(!r.available&&!r.complete&&!query.current());
    }
    PR_CHECK(!memory.current()&&!query.current());
  }
}
void cancellation(){
  stage="cancelled-selected-root-relation-is-unavailable";
  pair_input input;charted before{input.before.f},after{input.after.f};before.exact();after.exact();
  const uint64_t roots[]{input.before.xa,input.before.xa,input.before.xc};
  native_enrichment_response_request request{};
  request.source=&before.source;request.roots=roots;request.count=3;
  for(size_t at_finish=0;at_finish<2;++at_finish){
    memory_budget memory{64*mib},query{64*mib};native_enrichment_response_report r{};error err{};
    ogi::stop_source stop;PR_CHECK(stop.request_stop());
    {
      native_enrichment_response_comparison c;
      if(at_finish){
        require(c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,
                          response_limits(),{},47,r,err),err);
        c.finish(after.source,after.chart,query,r,err,stop.get_token());
      }else{
        c.prepare(before.source,before.chart,after.source,after.source,request,memory,query,
                  response_limits(),{},47,r,err,stop.get_token());
      }
      PR_CHECK(!r.available&&!r.complete&&r.cancelled&&!query.current());
    }
    PR_CHECK(!memory.current()&&!query.current());
  }
}
}
int main(){
  implicit_and_explicit_order();explicit_roots_are_required();folded_root_images();
  bounded_unavailability();graph_and_chart_binding();cancellation();
  puts("independent joined selected-root bit relations passed");
}
