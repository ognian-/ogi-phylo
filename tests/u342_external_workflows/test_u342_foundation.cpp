#include "u342_fixture.hpp"
#include <ogi/external_id_index.hpp>

namespace u342 {
using action=ogi::external_id_index_action;using index_error=ogi::external_id_index_errc;
struct trace {uint64_t ids[32]{},count{},wanted{},reject{},invalid{};bool match_zero{};};
action visit(void* p,uint64_t id) noexcept {auto& t=*static_cast<trace*>(p);const auto at=++t.count;if(at<=32)t.ids[at-1]=id;
  if(at==t.reject)return action::reject;if(at==t.invalid)return static_cast<action>(99);
  return (id&&id==t.wanted)||(!id&&t.match_zero)?action::match:action::next;}
auto probe(ogi::span<const uint64_t> slots,uint64_t hash,trace* t=nullptr){fault::begin(0,true);auto result=ogi::probe_external_ids(slots,hash,t?ogi::external_id_index_visitor{t,visit}:ogi::external_id_index_visitor{});
  CHECK(!fault::end()&&!fault::calls());++cases;return result;}
void trace_is(const trace& t,const uint64_t* ids,size_t count){CHECK(t.count==count);for(size_t i=0;i<count;++i)CHECK(t.ids[i]==ids[i]);}
void rejected(ogi::span<const uint64_t> slots,uint64_t hash,trace& t,index_error error){ogi::external_id_index_position published{177,199};auto result=probe(slots,hash,&t);if(result)published=*result;
  CHECK(!result&&result.error()==error&&published.slot==177&&published.id==199);}
struct hashes {uint64_t ids[32]{},count{};};
uint64_t hash_row(const void* p,uint64_t id) noexcept {auto& h=*const_cast<hashes*>(static_cast<const hashes*>(p));if(h.count<32)h.ids[h.count]=id;++h.count;return 14;}
auto rebuild(ogi::span<uint64_t> slots,uint64_t rows,hashes* h){fault::begin(0,true);auto result=ogi::rebuild_external_ids(slots,rows,{h,h?hash_row:nullptr});CHECK(!fault::end()&&!fault::calls());++cases;return result;}
void primitive(){phase="primitive-collision-wrap-refusal";
  uint64_t slots[8]{101,202,0,0,0,0,909,707},before[8]{};memcpy(before,slots,sizeof slots);
  const uint64_t all[]{909,707,101,202,0},prefix[]{909,707,101};trace found{};found.wanted=101;auto match=probe({slots,8},14,&found);
  CHECK(match&&match->id==101&&match->slot==0);trace_is(found,prefix,3);
  trace missing{};auto vacant=probe({slots,8},14,&missing);CHECK(vacant&&!vacant->id&&vacant->slot==2);trace_is(missing,all,5);
  trace refuse_vacant{};refuse_vacant.reject=5;rejected({slots,8},14,refuse_vacant,index_error::visitor_rejected);trace_is(refuse_vacant,all,5);
  trace refuse_occupied{};refuse_occupied.reject=2;rejected({slots,8},14,refuse_occupied,index_error::visitor_rejected);trace_is(refuse_occupied,all,2);
  trace invalid_vacant{};invalid_vacant.invalid=5;rejected({slots,8},14,invalid_vacant,index_error::invalid_callback);
  trace match_zero{};match_zero.match_zero=true;rejected({slots,8},14,match_zero,index_error::invalid_callback);
  CHECK(!memcmp(before,slots,sizeof slots));auto implicit=probe({slots,8},14);CHECK(implicit&&implicit->slot==2&&!implicit->id);
  uint64_t full[]{1,2,3,4,5,6,7,none};trace exhausted{};const uint64_t wrap[]{none,1,2,3,4,5,6,7};rejected({full,8},15,exhausted,index_error::exhausted);trace_is(exhausted,wrap,8);
  trace maximum{};maximum.wanted=none;auto max=probe({full,8},15,&maximum);CHECK(max&&max->slot==7&&max->id==none&&maximum.count==1);
  alignas(uint64_t) unsigned char raw[80]{};
  const ogi::span<const uint64_t> invalid_shapes[]{{slots,0},{slots,3},{nullptr,8},{reinterpret_cast<const uint64_t*>(raw+1),8}};
  for(auto invalid:invalid_shapes){trace t{};rejected(invalid,0,t,index_error::invalid_geometry);CHECK(!t.count);}
  const size_t overflow_count=size_t{1}<<(sizeof(size_t)*8-1);trace extent{};rejected({slots,overflow_count},0,extent,index_error::extent_overflow);CHECK(!extent.count);
  phase="primitive-ascending-private-rebuild";uint64_t destination[16]{};hashes h{};CHECK(rebuild({destination,16},9,&h)&&h.count==9);
  const uint64_t expected[]{3,4,5,6,7,8,9,0,0,0,0,0,0,0,1,2};CHECK(!memcmp(destination,expected,sizeof destination));for(uint64_t i=0;i<h.count;++i)CHECK(h.ids[i]==i+1);
  uint64_t separate_old[8]{};memcpy(separate_old,slots,sizeof slots);uint64_t untouched[16]{};hashes not_called{};
  auto capacity=rebuild({untouched,16},16,&not_called);CHECK(!capacity&&capacity.error()==index_error::exhausted&&!not_called.count);
  auto no_callback=rebuild({untouched,16},1,nullptr);CHECK(!no_callback&&no_callback.error()==index_error::invalid_callback);CHECK(rebuild({untouched,16},0,nullptr));
  hashes bad{};auto shape=rebuild({untouched,3},1,&bad);CHECK(!shape&&shape.error()==index_error::invalid_geometry&&!bad.count);for(auto id:untouched)CHECK(!id);
  // Broken already-zeroed precondition is only a private destination control.
  uint64_t partial[16]{};for(unsigned i=0;i<15;++i)partial[i]=77;hashes stopped{};auto incomplete=rebuild({partial,16},3,&stopped);
  CHECK(!incomplete&&incomplete.error()==index_error::exhausted&&partial[15]==1&&stopped.count>=1&&stopped.count<=3);
  for(unsigned i=0;i<15;++i)CHECK(partial[i]==77);for(uint64_t i=0;i<stopped.count;++i)CHECK(stopped.ids[i]==i+1);CHECK(!memcmp(slots,separate_old,sizeof slots));
}

void observation_owners(storage_backend backend,bool collisions){phase="observation-growth-owned-names-payloads";
  memory_budget raw{64*mib},owned{64*mib};const star s{};error err{};
  {rs_tree t{};rs_score_metrics setup{};{graph source{};CHECK(make_star(source,raw,backend,s,err,collisions));const auto frozen=observe(raw);
      CHECK(t.initialize(source,{.memory=&owned,.force_hash_collisions=collisions},{},setup,err)&&setup.prepared);CHECK(same(frozen,observe(raw)));}
    drained(raw);verify_tree(t,s);observed_allocations+=owned.allocation_count();observed_copy_bytes+=owned.tracked_copy_bytes();observed_work+=setup.work;
    const auto before=observe(owned);rs_score_metrics score{};const auto exact=star_objective(s);CHECK(t.score({},score,err)&&score.score==exact.total&&score.ua_score==exact.ua);CHECK(owned.current()==before.current&&owned.scratch_current()==before.scratch&&owned.allocation_count()>=before.allocations&&owned.tracked_copy_bytes()>=before.copies);}
  drained(raw);drained(owned);
}
void observation_refusals(){phase="observation-allocation-prefixes-and-work-boundary";
  memory_budget raw{64*mib};graph source{};star s{};error err{};CHECK(make_star(source,raw,storage_backend::chain,s,err));const auto frozen=observe(raw);uint64_t calls{},work{},peak{};
  {memory_budget memory{64*mib};{rs_tree t{};rs_score_metrics m{};fault::begin();const bool okay=t.initialize(source,{.memory=&memory,.force_hash_collisions=true},{},m,err);CHECK(!fault::end());calls=fault::calls();CHECK(okay&&calls&&calls<=512);work=m.work;peak=memory.peak();verify_tree(t,s);}drained(memory);}
  CHECK(work>1&&peak>1);
  for(uint64_t at=1;at<=calls;++at){memory_budget memory{64*mib};{rs_tree denied{};rs_score_metrics m{};fault::begin(at);const bool okay=denied.initialize(source,{.memory=&memory,.force_hash_collisions=true},{},m,err);const auto hits=fault::end();
      CHECK(!okay&&hits==1&&!denied.usable()&&!m.prepared&&!m.completed&&!m.score&&!m.ua_score&&err.code==errc::resource_limit);if(m.work)++positive_failure_prefixes;++faults;}drained(memory);CHECK(same(frozen,observe(raw)));}
  for(unsigned kind=0;kind<4;++kind){memory_budget memory{kind>=2?peak-uint64_t(kind==3):64*mib};{rs_tree t{};rs_score_metrics m{};
      const bool okay=t.initialize(source,{.memory=&memory,.force_hash_collisions=true},{kind<2?work-uint64_t(kind==1):100000000},m,err);
      CHECK(okay==(kind==0||kind==2));if(okay){CHECK(t.usable()&&t.leaf_count()==logical_count(s));if(kind<2)verify_tree(t,s);}else CHECK(!t.usable()&&!m.prepared&&!m.completed&&err.code==errc::resource_limit);if(kind<2)++work_boundaries;else ++budget_boundaries;}drained(memory);}
  CHECK(same(frozen,observe(raw)));
  phase="observation-complete-name-duplicates";
  const names invalid_names[]{names::duplicate_first,names::compat_override,names::secondary_duplicate};
  for(auto mode:invalid_names){memory_budget rm{32*mib},om{32*mib};{graph g{};star duplicate{};duplicate.leaves=7;duplicate.all_condensed=true;duplicate.naming=mode;
      CHECK(make_star(g,rm,storage_backend::chain,duplicate,err));rs_tree t{};rs_score_metrics m{};CHECK(!t.initialize(g,{.memory=&om,.force_hash_collisions=true},{},m,err)&&!t.usable()&&!m.prepared&&err.code==errc::invalid_graph);++cases;}drained(rm);drained(om);}
}

// Initial working records are exact public graph/view mappings, checked before
// edits. This does not assume table/append_table/chain contiguity.
void verify_initial(const working_tree& t,const graph& g,const sampled_tree_view* view,error& err){
  CHECK(t.usable()&&t.source()==&g&&t.node_slots()==(view?view->node_count():g.nodes.size())&&t.edge_slots()==(view?view->edge_count():g.edges.size())&&t.validate(err));
  for(uint64_t i=0;i<t.node_slots();++i){const auto source=view?view->source_node_id(i):i;const auto& n=t.node_at(i);CHECK(n.active&&n.source_node==source&&n.kind==g.nodes[source].kind&&n.genome.id==g.nodes[source].genome.id&&n.genome.count==g.nodes[source].genome.count);
    CHECK(n.child_count==(view?view->outgoing_count(i):g.nodes[source].outgoing_count));}
  for(uint64_t i=0;i<t.edge_slots();++i){const auto source=view?view->source_edge_id(i):i;const auto& e=t.edge_at(i);CHECK(e.active&&e.parent==(view?view->edge_parent(i):g.edges[source].parent)&&e.child==(view?view->edge_child(i):g.edges[source].child)&&e.weight==g.edges[source].weight);}
}
void verify_saved(const graph& g,const star& s){error err{};CHECK(g.finalized&&validate_semantics(g,{.memory=g.memory},err));uint64_t leaves{},samples{},leaf_ids[max_leaves]{};
  for(uint64_t n=0;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::leaf){++leaves;samples+=g.nodes[n].sample_count;}
  CHECK(leaves==s.leaves&&samples==logical_count(s));
  for(unsigned physical=0;physical<s.leaves;++physical)for(unsigned ordinal=0;ordinal<name_count(s,physical);++ordinal){char expected[64]{};const auto size=name_text(expected,physical,ordinal);uint64_t matches{};
    for(uint64_t n=0;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::leaf)for(uint64_t j=0;j<g.nodes[n].sample_count;++j){const auto ref=g.samples[g.nodes[n].samples_begin+j];bool equal=ref.size==size;
      for(size_t k=0;equal&&k<size;++k)equal=g.strings[ref.offset+k]==uint8_t(expected[k]);if(equal){++matches;leaf_ids[physical]=n;}}CHECK(matches==1);}
  CHECK(g.reference_sequence.size==sites);for(unsigned site=0;site<sites;++site)CHECK(g.strings[g.reference_sequence.offset+site]==uint8_t("ACGT"[reference(site)]));
  const auto parent=[&](uint64_t id){CHECK(g.nodes[id].incoming_count==1);return g.edges[g.incoming[g.nodes[id].incoming_begin]].parent;};
  CHECK(g.nodes[g.root].outgoing_count==1);const auto real=g.edges[g.outgoing[g.nodes[g.root].outgoing_begin]].child;
  const auto graft=parent(leaf_ids[0]);CHECK(graft==parent(leaf_ids[1])&&g.nodes[graft].outgoing_count==2&&parent(graft)==real&&g.nodes[real].outgoing_count==s.leaves-1);
  for(unsigned physical=0;physical<s.leaves;++physical){const auto leaf=leaf_ids[physical];if(physical>=2)CHECK(parent(leaf)==real);
    const auto edge=g.incoming[g.nodes[leaf].incoming_begin];CHECK(g.edges[edge].weight==(physical<2?1.0f:float(physical+5)));
    // This snapshot fixture uses singleton C at all six sites. Decode the
    // complete sparse genome against the literal AAAAA G reference instead
    // of asking another production scorer to manufacture an expectation.
    int32_t actual[sites]{};for(unsigned site=0;site<sites;++site)actual[site]=int32_t(reference(site));auto cursor=g.genome_storage.begin(g.nodes[leaf].genome);genome_entry entry{};
    while(g.genome_storage.next(cursor,entry)){CHECK(entry.position>=1&&entry.position<=int32_t(sites)&&entry.base>=0&&entry.base<4);actual[entry.position-1]=entry.base;}
    for(unsigned site=0;site<sites;++site)CHECK(s.uniform&&actual[site]==1);
  }++cases;
}
void spr_complete(storage_backend backend,bool from_view){phase=from_view?"sampled-SPR-growth-view-retirement-owned-snapshot":"ordinary-SPR-growth-owned-snapshot";
  memory_budget snapshot_memory{64*mib};star s{};s.leaves=73;s.condensed=false;s.uniform=true;
  {graph saved{};{memory_budget raw{64*mib},work{64*mib},selection{64*mib};graph source{};error err{};CHECK(make_star(source,raw,backend,s,err));resources frozen{};
      {working_tree t{};if(from_view){{tree_sampler sampler{};sampled_tree_view view{};sampling_metrics selected{};CHECK(sampler.initialize(source,{.memory=&raw},err)&&sampler.sample_view(713,29,view,{.memory=&selection,.storage=backend},selected,err)&&sampler.verify_view(view,{.memory=&selection,.storage=backend},err));
            frozen=observe(raw);const auto before=observe(selection);const auto copies=work.tracked_copy_bytes();CHECK(t.initialize(view,{.memory=&work,.storage=backend,.force_hash_collisions=true},err,{.additional_node_slots=1}));verify_initial(t,source,&view,err);CHECK(same(before,observe(selection))&&work.tracked_copy_bytes()==copies);}
          drained(selection);
        }else{frozen=observe(raw);CHECK(t.initialize(source,{.memory=&work,.storage=backend,.force_hash_collisions=true},err,{.additional_node_slots=1}));verify_initial(t,source,nullptr,err);}
        CHECK(same(frozen,observe(raw)));const auto work_frozen=observe(work);const auto* original_address=&t.node_at(1);
        CHECK(!t.initialize(source,{.memory=&work,.storage=backend},err)&&t.usable()&&same(work_frozen,observe(work))&&original_address==&t.node_at(1));
        uint64_t a=none,b=none;for(uint64_t i=0;i<t.node_slots();++i){if(t.node_at(i).source_node==2)a=i;if(t.node_at(i).source_node==3)b=i;}CHECK(a!=none&&b!=none);
        spr_result refused{};refused.src=177;refused.dst=199;refused.new_parent=211;const auto before_invalid=t.live_node_count();
        CHECK(!t.apply(t.root(),b,refused,err)&&refused.src==177&&refused.dst==199&&refused.new_parent==211&&t.live_node_count()==before_invalid&&t.validate(err));
        const auto original_nodes=t.live_node_count();spr_result move{};CHECK(t.apply(a,b,move,err)&&move.src==a&&move.dst==b&&!move.suppressed&&t.live_node_count()==original_nodes+1&&t.validate(err));
        CHECK(t.node_at(move.new_parent).child_count==2&&t.node_at(t.tree_root()).child_count==s.leaves-1);
        CHECK(t.snapshot(saved,{.memory=&snapshot_memory,.storage=backend},err)&&t.verify_snapshot(saved,err));const auto snapshot_frozen=observe(snapshot_memory);
        CHECK(!t.snapshot(saved,{.memory=&snapshot_memory,.storage=backend},err)&&t.verify_snapshot(saved,err)&&same(snapshot_frozen,observe(snapshot_memory)));
        CHECK(same(frozen,observe(raw)));observed_allocations+=work.allocation_count();observed_copy_bytes+=work.tracked_copy_bytes();}
      drained(work);drained(selection);}
    verify_saved(saved,s);}
  drained(snapshot_memory);
}
bool accept(names mode){return mode==names::valid||mode==names::compat_override||mode==names::secondary_duplicate;}
void spr_name_policy(storage_backend backend,bool from_view){phase=from_view?"sampled-SPR-explicit-name-policy":"ordinary-SPR-explicit-name-policy";
  const names modes[]{names::valid,names::duplicate_first,names::missing,names::compat_override,names::compat_duplicate,names::compat_empty,names::secondary_duplicate};
  for(auto mode:modes){
    memory_budget raw{32*mib},work{32*mib},selection{32*mib};{graph source{};star s{};s.leaves=9;s.all_condensed=true;s.naming=mode;error err{};CHECK(make_star(source,raw,backend,s,err));resources frozen{};
      {working_tree t{};bool okay{};if(from_view){tree_sampler sampler{};sampled_tree_view view{};sampling_metrics m{};CHECK(sampler.initialize(source,{.memory=&raw},err)&&sampler.sample_view(91,17,view,{.memory=&selection,.storage=backend},m,err)&&sampler.verify_view(view,{.memory=&selection,.storage=backend},err));
          frozen=observe(raw);okay=t.initialize(view,{.memory=&work,.storage=backend,.force_hash_collisions=true},err);if(okay)verify_initial(t,source,&view,err);
        }else{frozen=observe(raw);okay=t.initialize(source,{.memory=&work,.storage=backend,.force_hash_collisions=true},err);if(okay)verify_initial(t,source,nullptr,err);}
        CHECK(okay==accept(mode));if(!okay)CHECK(!t.usable()&&(err.code==errc::invalid_graph||err.code==errc::unsupported));CHECK(same(frozen,observe(raw)));++cases;}
      drained(work);drained(selection);}drained(raw);
  }
}
void spr_refusals(bool from_view){constexpr auto backend=storage_backend::chain;phase=from_view?"sampled-SPR-allocation-prefixes":"ordinary-SPR-allocation-prefixes";
  memory_budget raw{64*mib},selection{64*mib};graph source{};star s{};s.leaves=73;s.condensed=false;error err{};CHECK(make_star(source,raw,storage_backend::chain,s,err));tree_sampler sampler{};sampled_tree_view view{};sampling_metrics selected{};
  if(from_view)CHECK(sampler.initialize(source,{.memory=&raw},err)&&sampler.sample_view(22,91,view,{.memory=&selection},selected,err)&&sampler.verify_view(view,{.memory=&selection,.storage=backend},err));const auto frozen=observe(raw),frozen_selection=observe(selection);uint64_t calls{},peak{};
  const auto initialize=[&](working_tree& t,memory_budget& m){load_options o{.memory=&m,.force_hash_collisions=true};return from_view?t.initialize(view,o,err):t.initialize(source,o,err);};
  {memory_budget m{64*mib};{working_tree t{};fault::begin();const bool okay=initialize(t,m);CHECK(!fault::end());calls=fault::calls();CHECK(okay&&calls&&calls<=512);peak=m.peak();verify_initial(t,source,from_view?&view:nullptr,err);}drained(m);}
  for(uint64_t at=1;at<=calls;++at){memory_budget m{64*mib};{working_tree t{};fault::begin(at);const bool okay=initialize(t,m);CHECK(fault::end()==1&&!okay&&!t.usable()&&err.code==errc::resource_limit);++faults;}drained(m);CHECK(same(frozen,observe(raw))&&same(frozen_selection,observe(selection)));}
  CHECK(peak>1);for(unsigned shortfall=0;shortfall<2;++shortfall){memory_budget m{peak-shortfall};{working_tree t{};const bool okay=initialize(t,m);CHECK(okay==!shortfall);if(okay)CHECK(t.usable()&&t.node_slots()==(from_view?view.node_count():source.nodes.size()));else CHECK(!t.usable()&&err.code==errc::resource_limit);++cases;++budget_boundaries;}drained(m);}
  CHECK(same(frozen,observe(raw))&&same(frozen_selection,observe(selection)));
}
} // namespace u342
int main(){using namespace u342;primitive();const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};for(auto backend:backends){observation_owners(backend,false);observation_owners(backend,true);spr_complete(backend,false);spr_complete(backend,true);spr_name_policy(backend,false);spr_name_policy(backend,true);}observation_refusals();spr_refusals(false);spr_refusals(true);report("foundation");}
