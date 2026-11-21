#include "chart_expectations.hpp"
#include <ogi_phylo/native_context_boundary.hpp>
#include <ogi_phylo/native_context_chart.hpp>
#include <ogi_phylo/native_context_response.hpp>

namespace {
using namespace propagated_response_original;

struct shape {
  size_t root{},slots{},edges{};
  bool active[64]{};
  int64_t leaf[64]{};
  size_t first[64]{},count[64]{},children[64]{};
};
shape owned_shape(const rooted_tree& tree){
  shape out{};out.root=tree.root;out.slots=tree.slots;
  for(size_t n=0;n<tree.slots;++n){
    out.active[n]=tree.active[n];out.leaf[n]=tree.leaf[n];out.first[n]=out.edges;
    if(!tree.active[n])continue;
    out.count[n]=tree.child_count[n];
    for(size_t k=0;k<tree.child_count[n];++k){
      PR_CHECK(out.edges<64);out.children[out.edges++]=tree.children[n][k];
    }
  }return out;
}
bool same_shape_at(const shape& a,size_t n,const shape& b,size_t m){
  if(a.leaf[n]!=b.leaf[m]||a.count[n]!=b.count[m])return false;
  bool used[64]{};
  for(size_t i=0;i<a.count[n];++i){
    bool found{};
    for(size_t j=0;j<b.count[m];++j)if(!used[j]&&
        same_shape_at(a,a.children[a.first[n]+i],b,b.children[b.first[m]+j])){
      used[j]=true;found=true;break;
    }
    if(!found)return false;
  }return true;
}
bool same_shape(const shape& a,const shape& b){return same_shape_at(a,a.root,b,b.root);}
size_t original_leaf(const fixture& f,const graph& witness,uint64_t runtime){
  PR_CHECK(runtime<witness.nodes.size());const auto& leaf=witness.nodes[runtime];
  PR_CHECK(leaf.kind==node_kind::leaf&&leaf.sample_count==1&&leaf.compat_sample_present);
  size_t original=f.node_count;
  for(size_t n=0;n<f.node_count;++n)if(f.leaf(n)&&witness.text_equal(leaf.compat_sample,
      {reinterpret_cast<const uint8_t*>(f.names[n]),strlen(f.names[n])})){
    PR_CHECK(original==f.node_count);original=n;
  }
  PR_CHECK(original<f.node_count&&witness.reference_sequence.size==f.sites());
  for(size_t s=0;s<f.sites();++s){
    PR_CHECK(witness.strings[witness.reference_sequence.offset+s]==uint8_t(f.reference[s]));
    bool present{};int32_t state{};error err{};
    require(witness.genome_storage.lookup(leaf.genome,int32_t(s+1),present,state,err),err);
    PR_CHECK((present?state:base(f.reference[s]))==base(f.sequence(original)[s]));
  }
  return original;
}
rooted_tree endpoint_tree(const fixture& f,const graph& witness,const native_context_local_topology& row){
  PR_CHECK(row.nodes&&row.node_count&&row.node_count<=64&&row.root<row.node_count);
  rooted_tree tree{};tree.root=size_t(row.root);tree.slots=row.node_count;
  for(size_t n=0;n<row.node_count;++n){
    const auto& source=row.nodes[n];tree.active[n]=source.active;
    if(!source.active)continue;
    if(source.witness_leaf!=native_context_none){
      tree.leaf[n]=int64_t(original_leaf(f,witness,source.witness_leaf));
    }
    uint64_t previous=native_context_none,child=source.first;
    while(child!=native_context_none){
      PR_CHECK(child<row.node_count&&row.nodes[child].active&&
               row.nodes[child].parent==n&&row.nodes[child].previous==previous);
      PR_CHECK(tree.child_count[n]<64);
      tree.children[n][tree.child_count[n]++]=size_t(child);
      previous=child;child=row.nodes[child].next;
    }
    PR_CHECK(tree.child_count[n]==source.children&&previous==source.last);
  }
  (void)score_tree(f,tree);return tree;
}
size_t carrier_of(const fixture& f){
  size_t carrier=f.node_count;
  for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==1&&f.edges[e].clade==0){
    PR_CHECK(carrier==f.node_count);carrier=f.edges[e].child;
  }PR_CHECK(carrier<f.node_count);return carrier;
}
uint64_t fixture_taxa(const fixture& f,size_t root){
  PR_CHECK(root<f.node_count&&f.node_count<=64);
  if(f.leaf(root))return uint64_t{1}<<root;
  uint64_t leaves{};
  for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==root)
    leaves|=fixture_taxa(f,f.edges[e].child);
  return leaves;
}
uint64_t witness_carrier(const fixture& f,const graph& witness){
  PR_CHECK(witness.nodes.size()<=64&&witness.topological.size()==witness.nodes.size());
  const auto wanted=fixture_taxa(f,carrier_of(f));uint64_t leaves[64]{};
  uint64_t carrier=native_context_none;
  for(uint64_t k=witness.topological.size();k;--k){
    const auto n=witness.topological[k-1];PR_CHECK(n<witness.nodes.size());
    if(witness.nodes[n].kind==node_kind::leaf)
      leaves[n]=uint64_t{1}<<original_leaf(f,witness,n);
    else{
      for(uint64_t e=0;e<witness.edges.size();++e)if(witness.edges[e].parent==n){
        PR_CHECK(witness.edges[e].child<witness.nodes.size());
        leaves[n]|=leaves[witness.edges[e].child];
      }
      if(leaves[n]==wanted){PR_CHECK(carrier==native_context_none);carrier=n;}
    }
  }
  PR_CHECK(carrier!=native_context_none);return carrier;
}
void no_whole(const native_context_local_report& r){
  PR_CHECK(!r.search.published&&!r.search.whole_verified&&!r.search.ua_score&&
           !r.search.publication_work&&!r.search.outcomes.published&&
           !r.search.outcomes.sink_calls&&!r.search.outcomes.publication_work&&
           !r.search.assignment.node_site_cells&&!r.search.verification.node_site_cells);
}
struct event_scalar {
  native_context_event_kind kind{};uint64_t start{},step{},seed{},score{},previous{},best{};
  bool root_changed{};
};
enum class reply {accept,resource_refusal,invalid_refusal};
struct bank {
  const fixture& f;uint64_t carrier{native_context_none};
  const native_context_boundary* scope{};const graph* witness{};
  shape local[16]{},response[16]{};
  signature expected[16]{};
  bool response_seen[16]{};
  size_t local_count{},local_calls{},response_count{},class_count{};
  event_scalar events[512]{};size_t event_count{};
  native_context_owned_response copies[16];
  native_context_owned_response tiny;
  bool copy_tiny{},tiny_failed{},tiny_recovered{};
  reply answer{reply::accept};

  explicit bank(const fixture& input):f{input}{}
};
void event(void* context,const native_context_event& row) noexcept{
  auto& b=*static_cast<bank*>(context);PR_CHECK(b.event_count<512);
  b.events[b.event_count++]={row.kind,row.start,row.step,row.generator_seed,row.score,
                            row.previous_score,row.best_score,row.root_changed};
}
bool local_sink(void* context,const native_context_local_batch& batch,error&) noexcept{
  auto& b=*static_cast<bank*>(context);
  PR_CHECK(!b.local_calls++&&batch.rows&&batch.count&&batch.count<=16);
  b.local_count=batch.count;
  for(size_t i=0;i<batch.count;++i){
    const auto& row=batch.rows[i];
    PR_CHECK(row.scope&&(!b.scope||row.scope==b.scope));
    if(!i)PR_CHECK(row.origin==native_context_local_origin::primary);
    PR_CHECK(b.witness);b.local[i]=owned_shape(endpoint_tree(b.f,*b.witness,row));
  }return true;
}
signature validate_response(const bank& b,const native_context_response_view& view){
  PR_CHECK(view.scope&&view.original_witness&&view.endpoint&&view.cells&&
           view.scope==view.endpoint->scope&&view.carrier==b.carrier);
  if(b.scope)PR_CHECK(view.scope==b.scope);
  if(b.witness)PR_CHECK(view.original_witness==b.witness);
  PR_CHECK(view.carrier==witness_carrier(b.f,*view.original_witness));
  PR_CHECK(view.original_columns==b.f.sites()&&view.site_count==b.f.sites()&&
           (!view.site_count||view.site_classes)&&view.endpoint_index<16);
  const auto tree=endpoint_tree(b.f,*view.original_witness,*view.endpoint);
  const auto exact=score_tree(b.f,tree);
  PR_CHECK(view.weighted_inside==exact.baseline&&view.class_count&&view.class_count<=320);
  bool seen_sites[320]{};uint64_t weight_sum{};
  for(size_t c=0;c<view.class_count;++c){
    const auto& cell=view.cells[c];
    PR_CHECK(cell.original_class==c&&cell.representative_site&&
             cell.representative_site<=b.f.sites()&&cell.mask&&cell.mask<16);
    const size_t representative=size_t(cell.representative_site-1);
    PR_CHECK(cell.reference==base(b.f.reference[representative]));
    size_t first=b.f.sites(),weight{};
    for(size_t s=0;s<b.f.sites();++s)if(same_column(b.f,s,representative)){
      if(first==b.f.sites())first=s;
      PR_CHECK(!seen_sites[s]&&view.site_classes[s]==c&&exact.masks[s]==cell.mask);
      seen_sites[s]=true;++weight;
    }
    PR_CHECK(first==representative&&weight==cell.weight&&weight);
    weight_sum+=weight;
    // All carrier-invariant raw sites retain their actual singleton response,
    // even when nonreference or omitted from a projected numerical search.
    for(size_t s=0;s<b.f.sites();++s)if(same_column(b.f,s,representative)){
      bool found{},invariant=true;uint8_t observed{};
      for(size_t n=0;n<tree.slots;++n)if(tree.active[n]&&tree.leaf[n]>=0){
        const auto current=base(b.f.sequence(size_t(tree.leaf[n]))[s]);
        if(!found){observed=current;found=true;}else invariant=invariant&&observed==current;
      }
      PR_CHECK(found);if(invariant)PR_CHECK(cell.mask==uint8_t(1u<<observed));
    }
  }
  PR_CHECK(weight_sum==b.f.sites());
  for(size_t s=0;s<b.f.sites();++s)PR_CHECK(seen_sites[s]&&view.site_classes[s]<view.class_count);
  return exact;
}
bool response_sink(void* context,const native_context_response_view& view,error& err) noexcept{
  auto& b=*static_cast<bank*>(context);const auto exact=validate_response(b,view);
  const size_t index=size_t(view.endpoint_index);
  PR_CHECK(!b.response_seen[index]);b.response_seen[index]=true;++b.response_count;
  if(b.class_count)PR_CHECK(b.class_count==view.class_count);else b.class_count=view.class_count;
  b.response[index]=owned_shape(endpoint_tree(b.f,*view.original_witness,*view.endpoint));b.expected[index]=exact;
  if(b.answer!=reply::accept){
    err={b.answer==reply::resource_refusal?errc::resource_limit:errc::invalid_graph,
         0,"independent response callback refusal"};
    return false;
  }
  native_context_response_copy_report copied{};
  require(b.copies[index].copy(view,1000000,1000000,copied,err),err);
  PR_CHECK(copied.attempted&&copied.completed&&b.copies[index].usable()&&
           copied.classes==view.class_count&&copied.original_columns==b.f.sites()&&
           copied.work==2*view.class_count+b.f.sites());
  if(b.copy_tiny&&!index){
    native_context_response_copy_report failed{};error problem{};
    PR_CHECK(!b.tiny.copy(view,1,1000000,failed,problem)&&failed.attempted&&
             !failed.completed&&!b.tiny.usable()&&!b.tiny.cells()&&!b.tiny.site_classes()&&
             !b.tiny.class_count()&&!b.tiny.original_columns());
    b.tiny_failed=true;b.tiny.reset();
    native_context_response_copy_report recovered{};
    require(b.tiny.copy(view,1000000,1000000,recovered,err),err);
    PR_CHECK(recovered.completed&&b.tiny.usable());b.tiny_recovered=true;
  }
  return true;
}
void check_copies(const bank& b){
  for(size_t i=0;i<b.response_count;++i){
    PR_CHECK(b.response_seen[i]&&b.copies[i].usable()&&
             b.copies[i].endpoint_index()==i&&b.copies[i].class_count()==b.class_count&&
             b.copies[i].original_columns()==b.f.sites()&&
             b.copies[i].weighted_inside()==b.expected[i].baseline);
    const auto* cells=b.copies[i].cells();const auto* mapping=b.copies[i].site_classes();
    PR_CHECK(cells&&mapping);
    for(size_t s=0;s<b.f.sites();++s){
      const auto c=mapping[s];PR_CHECK(c<b.class_count&&cells[c].original_class==c&&
          cells[c].mask==b.expected[i].masks[s]&&cells[c].reference==base(b.f.reference[size_t(cells[c].representative_site-1)]));
    }
  }
}
void check_local_responses(const bank& b,const native_context_local_report& r){
  no_whole(r);PR_CHECK(r.local_ready&&r.sink_succeeded&&b.local_calls==1&&
                       r.offered==b.local_count&&r.delivered==b.local_count);
  const auto& capture=r.response_capture;
  PR_CHECK(capture.enabled&&capture.completed&&!capture.refused&&!capture.invalid&&
           !capture.cancelled&&capture.requested==b.local_count&&
           capture.captured==b.local_count&&capture.sink_calls==b.local_count&&
           b.response_count==b.local_count&&capture.owners_retired&&
           !capture.owner_current_bytes&&!capture.scratch_current_bytes);
  for(size_t i=0;i<b.local_count;++i)PR_CHECK(same_shape(b.local[i],b.response[i]));
  check_copies(b);
}
void same_events(const bank& a,const bank& b){
  PR_CHECK(a.event_count==b.event_count);
  for(size_t i=0;i<a.event_count;++i){
    const auto& x=a.events[i];const auto& y=b.events[i];
    PR_CHECK(x.kind==y.kind&&x.start==y.start&&x.step==y.step&&x.seed==y.seed&&
             x.score==y.score&&x.previous==y.previous&&x.best==y.best&&x.root_changed==y.root_changed);
  }
}
void same_search(const native_context_report& a,const native_context_report& b){
#define SAME(x) PR_CHECK(a.x==b.x)
  SAME(engine);SAME(stop);SAME(stop_error.code);SAME(stop_error.offset);
  SAME(warm_candidates);SAME(warm_scored);SAME(warm_duplicates);SAME(warm_regret_rejected);SAME(warm_admitted);SAME(random_starts);
  SAME(target);SAME(target_leaves);SAME(target_nodes);SAME(classes);SAME(active_patterns);SAME(pattern_words);
  SAME(requested_starts);SAME(started);SAME(distinct_starts);SAME(completed_starts);SAME(initial_score);SAME(score);SAME(ua_score);
  SAME(trials);SAME(accepted);SAME(nni_accepted);SAME(spr_accepted);SAME(root_changes);SAME(work);SAME(preparation_work);SAME(search_work);
  SAME(baseline_constant);SAME(copy_bytes);SAME(cache_hits);SAME(publication_work);
  SAME(attempted);SAME(prepared);SAME(completed);SAME(published);SAME(improved);SAME(cancelled);SAME(whole_verified);SAME(reused_whole_observations);SAME(reused_outside);
  for(size_t i=0;i<native_context_max_starts;++i){
    const auto& x=a.starts[i];const auto& y=b.starts[i];
    PR_CHECK(x.kind==y.kind&&x.input==y.input&&x.seed==y.seed&&x.initial_score==y.initial_score&&x.final_score==y.final_score&&
             x.rounds==y.rounds&&x.trials==y.trials&&x.accepted==y.accepted&&x.nni_accepted==y.nni_accepted&&x.spr_accepted==y.spr_accepted&&
             x.stop==y.stop&&x.started==y.started&&x.duplicate==y.duplicate&&x.completed==y.completed&&x.complete_neighborhood==y.complete_neighborhood&&x.sampled_no_gain==y.sampled_no_gain);
  }
  for(size_t i=0;i<native_context_max_warm_candidates;++i){
    const auto& x=a.warm[i];const auto& y=b.warm[i];
    PR_CHECK(x.score==y.score&&x.start==y.start&&x.mapped==y.mapped&&x.scored==y.scored&&x.duplicate==y.duplicate&&x.regret_rejected==y.regret_rejected&&x.admitted==y.admitted);
  }
  SAME(outcomes.candidates);SAME(outcomes.admitted);SAME(outcomes.duplicates);SAME(outcomes.regret_rejected);SAME(outcomes.capacity_rejected);SAME(outcomes.retired);
  SAME(outcomes.retained);SAME(outcomes.published);SAME(outcomes.sink_calls);SAME(outcomes.work);SAME(outcomes.copy_bytes);SAME(outcomes.peak_bytes);SAME(outcomes.retired_bytes);
  SAME(outcomes.publication_work);SAME(outcomes.response_candidates);SAME(outcomes.response_distinct);SAME(outcomes.response_redundant);SAME(outcomes.response_selected_distinct);
  SAME(outcomes.response_work);SAME(outcomes.response_copy_bytes);SAME(outcomes.response_error.code);SAME(outcomes.response_error.offset);
  SAME(outcomes.response_enabled);SAME(outcomes.response_refused);SAME(outcomes.retention_error.code);SAME(outcomes.retention_error.offset);
  SAME(outcomes.publication_error.code);SAME(outcomes.publication_error.offset);SAME(outcomes.sink_error.code);SAME(outcomes.sink_error.offset);SAME(outcomes.enabled);SAME(outcomes.refused);
#undef SAME
}
void same_local_capture(const native_context_local_capture_report& a,const native_context_local_capture_report& b){
  PR_CHECK(a.examined==b.examined&&a.neutral==b.neutral&&a.regret_rejected==b.regret_rejected&&
           a.attempted==b.attempted&&a.admitted==b.admitted&&a.work==b.work&&a.problem.code==b.problem.code&&
           a.problem.offset==b.problem.offset&&a.enabled==b.enabled&&a.count_limited==b.count_limited&&
           a.work_limited==b.work_limited&&a.refused==b.refused);
}
native_context_limits limits(size_t outcomes=4){
  native_context_limits p{};
  p.engine=native_context_engine::full;p.starts=2;p.rounds=8;p.seed=7;
  p.max_target_leaves=8;p.max_nodes=128;p.max_classes=512;p.max_work=100000000;
  p.max_trials=100000;p.max_accepts=64;p.max_nni_steps=64;
  p.outcomes.max_count=outcomes;p.outcomes.max_regret=8;p.outcomes.max_bytes=8*mib;
  p.outcomes.max_work=1000000;p.outcomes.response_diversity=false;return p;
}
struct prepared {
  const fixture& f;
  memory_budget raw_memory{64*mib};graph raw;
  memory_budget witness_memory{64*mib};graph witness;
  memory_budget query{64*mib},shared_memory{64*mib};native_context_witness shared;
  memory_budget boundary_memory{64*mib};native_context_boundary boundary;
  memory_budget scratch{64*mib};error err{};uint64_t carrier{native_context_none};
  explicit prepared(const fixture& input):f{input}{
    build_fixture(f,raw_memory,raw,err);
    tree_fitch assignment;require(assignment.initialize(raw,options(query),err),err);
    fitch_metrics m{};require(assignment.reassign(witness,options(witness_memory),{},m,err),err);
    require(assignment.verify(witness,options(query),{},err),err);
    native_context_witness_report w{};require(shared.initialize(witness,shared_memory,scratch,{},w,err),err);
    carrier=witness_carrier(f,witness);
    native_context_boundary_report b{};require(boundary.initialize(shared,carrier,boundary_memory,scratch,{},b,err),err);
    PR_CHECK(boundary.usable()&&boundary.response_available()&&!query.current()&&!scratch.current());
  }
  bool run(bank& b,bool capture,native_context_local_report& r,size_t count=4,
           native_context_response_limits response_limits={}){
    b.scope=&boundary;b.witness=&witness;b.carrier=carrier;
    native_context_local_policy policy{};policy.sink=local_sink;policy.context=&b;
    if(capture){policy.response_capture.sink=response_sink;policy.response_capture.context=&b;policy.response_capture.limits=response_limits;}
    auto p=limits(count);p.observer=event;p.observer_context=&b;
    const auto before=fingerprint(witness);
    const bool ok=boundary.search_local(query,scratch,p,{},policy,r,err);
    b.scope=nullptr;b.witness=nullptr;
    PR_CHECK(fingerprint(witness)==before&&!query.current()&&!scratch.current());
    return ok;
  }
};
void paired_capture(const fixture& f,bool expect_wide=false){
  stage=expect_wide?"capture-65-original-classes":"capture-weighted-original-classes";
  bank off{f},on{f};on.copy_tiny=true;native_context_local_report a{},b{};
  {
    prepared p{f};require(p.run(off,false,a),p.err);require(p.run(on,true,b),p.err);
    no_whole(a);PR_CHECK(a.local_ready&&a.sink_succeeded&&!a.response_capture.enabled&&off.local_count>=2);
    check_local_responses(on,b);PR_CHECK(on.local_count==off.local_count);
    same_search(a.search,b.search);same_local_capture(a.capture,b.capture);same_events(off,on);
    for(size_t i=0;i<off.local_count;++i)PR_CHECK(same_shape(off.local[i],on.local[i]));
    if(expect_wide)PR_CHECK(on.class_count==65);
    else PR_CHECK(on.class_count==4&&f.sites()==6);
  }
  // Only independently owned payloads and test-owned shapes/signatures survive.
  check_copies(on);PR_CHECK(on.tiny_failed&&on.tiny_recovered&&on.tiny.usable());
}
void primary_only(){
  stage="capture-primary-with-outcome-count-one";
  const auto f=weighted_family(primary_a);bank b{f};native_context_local_report r{};
  {
    prepared p{f};require(p.run(b,true,r,1),p.err);check_local_responses(b,r);
    PR_CHECK(b.local_count==1&&b.response_count==1&&b.copies[0].endpoint_index()==0);
  }check_copies(b);
}
void resource_limits_and_callbacks(){
  stage="optional-response-refusals-preserve-off-ranking";
  const auto f=weighted_family(primary_a);bank reference{f};native_context_local_report baseline{};
  prepared p{f};require(p.run(reference,false,baseline),p.err);
  for(size_t mode=0;mode<6;++mode){
    bank refused{f};native_context_local_report report{};native_context_response_limits caps{};
    if(mode==0)caps.max_work=1;
    if(mode==1)caps.max_masks=1;
    if(mode==2)caps.max_classes=1;
    if(mode==3)caps.owner_bytes=1;
    if(mode==4)caps.scratch_bytes=1;
    if(mode==5)refused.answer=reply::resource_refusal;
    require(p.run(refused,true,report,4,caps),p.err);
    no_whole(report);PR_CHECK(report.local_ready&&report.sink_succeeded&&report.response_capture.enabled&&
        report.response_capture.refused&&!report.response_capture.completed&&!report.response_capture.invalid&&
        report.response_capture.owners_retired&&!report.response_capture.owner_current_bytes&&!report.response_capture.scratch_current_bytes);
    PR_CHECK(refused.local_count==reference.local_count);
    for(size_t i=0;i<reference.local_count;++i)PR_CHECK(same_shape(reference.local[i],refused.local[i]));
    same_search(baseline.search,report.search);same_local_capture(baseline.capture,report.capture);same_events(reference,refused);
    if(mode==5)PR_CHECK(refused.response_count==1&&report.response_capture.sink_calls==1);
  }
  stage="invalid-response-callback-withdraws-local-delivery";
  bank invalid{f};invalid.answer=reply::invalid_refusal;native_context_local_report bad{};
  PR_CHECK(!p.run(invalid,true,bad)&&!bad.local_ready&&!bad.sink_succeeded&&
           !invalid.local_calls&&bad.response_capture.invalid&&invalid.response_count==1&&
           bad.response_capture.owners_retired&&!bad.response_capture.owner_current_bytes&&
           !bad.response_capture.scratch_current_bytes);
  no_whole(bad);
}
void reservation_controls(){
  stage="response-reservation-sink-off-and-invalid-policies";
  native_context_response_capture c{};c.limits={0,0,0,0,0};uint64_t bytes=771;error err{};
  require(native_context_response_reservation(c,bytes,err),err);PR_CHECK(bytes==0);
  c={};c.sink=response_sink;bytes=771;require(native_context_response_reservation(c,bytes,err),err);PR_CHECK(bytes>0);
  for(size_t mode=0;mode<6;++mode){
    c={};c.sink=response_sink;bytes=771;
    if(mode==0)c.limits.owner_bytes=0;if(mode==1)c.limits.scratch_bytes=0;
    if(mode==2)c.limits.max_work=0;if(mode==3)c.limits.max_masks=0;
    if(mode==4)c.limits.max_classes=0;if(mode==5)c.limits.max_work=UINT64_MAX;
    PR_CHECK(!native_context_response_reservation(c,bytes,err)&&bytes==771);
  }
}
native_context_enrich_policy enrich_policy(native_context_preparation_mode mode,bank& b){
  native_context_enrich_policy p{};p.preparation_mode=mode;
  p.portfolio.region.enrich=true;p.portfolio.region.warm_starts=false;
  p.portfolio.region.max_source_variants=1;p.portfolio.region.enrichment=limits();
  p.local_family_bytes=64*mib;p.response_capture.sink=response_sink;p.response_capture.context=&b;
  return p;
}
void projected_correspondence(const fixture& f,bool wide=false){
  stage=wide?"public-active-full-65-class-response-correspondence":"public-active-full-original-response-correspondence";
  bank full{f},active{f};
  native_context_enrich_report reports[2]{};
  {
    prepared p{f};memory_budget fm{128*mib},am{128*mib};graph families[2];
    full.carrier=active.carrier=p.carrier;
    const uint64_t root=carrier_of(f);
    require(run_native_context_enrich(p.raw,p.witness,&root,1,families[0],options(fm),
        enrich_policy(native_context_preparation_mode::full_reference,full),reports[0],p.err),p.err);
    require(run_native_context_enrich(p.raw,p.witness,&root,1,families[1],options(am),
        enrich_policy(native_context_preparation_mode::active,active),reports[1],p.err),p.err);
    PR_CHECK(!reports[0].preparation.boundary_batch.projected&&reports[1].preparation.boundary_batch.projected&&
             reports[0].family_published&&reports[1].family_published&&
             reports[0].contains_checked_witness&&reports[1].contains_checked_witness&&
             reports[0].response_capture_admitted&&reports[1].response_capture_admitted);
    PR_CHECK(full.response_count&&full.response_count==active.response_count&&
             full.class_count==(wide?65u:4u)&&active.class_count==full.class_count);
    for(size_t i=0;i<full.response_count;++i){
      PR_CHECK(same_shape(full.response[i],active.response[i])&&
               same_masks(full.expected[i],active.expected[i])&&full.expected[i].baseline==active.expected[i].baseline);
      const auto& x=reports[0].local[0];const auto& y=reports[1].local[0];
      PR_CHECK(x.primary_q==y.primary_q&&x.search.initial_score==y.search.initial_score&&x.search.score==y.search.score&&
               x.search.trials==y.search.trials&&x.search.accepted==y.search.accepted&&
               x.response_capture.completed&&y.response_capture.completed&&
               x.response_capture.owners_retired&&y.response_capture.owners_retired);
    }
  }check_copies(full);check_copies(active);
}
}
int main(){
  paired_capture(weighted_family(primary_a));
  wide_family wide{primary_a};paired_capture(wide.f,true);
  primary_only();resource_limits_and_callbacks();reservation_controls();
  projected_correspondence(weighted_family(primary_a));projected_correspondence(wide.f,true);
  puts("independent final-endpoint full response capture passed");
}
