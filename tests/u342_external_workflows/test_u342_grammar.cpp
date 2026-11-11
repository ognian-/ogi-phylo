#include "u342_fixture.hpp"
#include "closed/rs_context_envelope_fixture.hpp"

namespace u342 {
namespace ef=rs_envelope_test;namespace uf=rs_union_test;namespace cf=rs_context_test;namespace xf=rs_context_envelope_test;
ef::configuration observations(){ef::configuration c{};c.sites=4;
  const uint8_t masks[6][4]{{2,2,2,3},{2,2,2,1},{1,1,1,4},{1,1,1,2},{1,1,1,6},{1,1,1,8}};
  c.reference[1]=1;c.reference[3]=2;for(unsigned i=0;i<6;++i)for(unsigned site=0;site<4;++site)c.masks[i][site]=masks[i][site];return c;
}
void fixed(rs_fold& f,memory_budget& owned,const ef::configuration& c,storage_backend backend=storage_backend::chain){memory_budget raw{32*mib};
  {graph g{};error err{};rs_fold_metrics m{};CHECK(ef::fixture(g,{.memory=&raw,.storage=backend},err,c)&&f.initialize(g,{.memory=&owned,.storage=backend,.force_hash_collisions=true},{},m,err));}drained(raw);
}
void unite(rs_fold& f,const rs_fold& a,const rs_fold& b,memory_budget& owned,memory_budget& query,rs_union_metrics& m){error err{};CHECK(f.union_from(a,b,{.memory=&owned,.force_hash_collisions=true},query,{},m,err)&&m.prepared);drained(query);}
uf::language language(const rs_fold& f){error err{};uf::language out{};CHECK(uf::enumerate(f,f.root_form(),out,err));return out;}
uint64_t reachable(const rs_fold& f){rs_form_ref seen[1024]{};uint64_t count{};error err{};
  const auto walk=[&](auto&& self,rs_form_ref form)->void{for(uint64_t i=0;i<count;++i)if(seen[i]==form)return;CHECK(count<1024);seen[count++]=form;rs_form_view v{};CHECK(f.form_view(form,v,err));
    for(uint64_t pi=0;pi<v.partition_count;++pi){rs_partition_ref p{};rs_partition_view pv{};CHECK(f.partition_at(form,pi,p,err)&&f.partition_view(p,pv,err));
      for(uint64_t si=0;si<pv.slot_count;++si){rs_slot_ref s{};rs_slot_view sv{};CHECK(f.slot_at(p,si,s,err)&&f.slot_view(s,sv,err));
        for(uint64_t ai=0;ai<sv.alternative_count;++ai){rs_form_ref a{};CHECK(f.alternative_at(s,ai,a,err));self(self,a);}}}};walk(walk,f.root_form());return count;
}
bool equal(const rs_envelope_row& a,const rs_envelope_row& b){if(a.class_id!=b.class_id||a.representative_site!=b.representative_site||a.weight!=b.weight||a.reference!=b.reference)return false;
  for(unsigned i=0;i<4;++i)if(a.inside[i]!=b.inside[i]||a.message[i]!=b.message[i])return false;return true;}
bool equal(const rs_context_envelope_row& a,const rs_context_envelope_row& b){if(a.class_id!=b.class_id||a.representative_site!=b.representative_site||a.weight!=b.weight||a.reference!=b.reference||a.contextual_cost!=b.contextual_cost)return false;
  for(unsigned i=0;i<4;++i)if(a.inside[i]!=b.inside[i]||a.message[i]!=b.message[i])return false;return true;}
void verify_envelopes(const rs_fold& f,const ef::configuration& c,const buffer<rs_envelope_row>& rows,const rs_envelope_metrics& m,const uf::language& expected){
  CHECK(m.completed&&m.rows_retained&&m.classes==rows.size()&&m.classes_completed==rows.size()&&m.reachable_forms==reachable(f)&&m.node_class_cells==m.reachable_forms*m.classes);
  uint64_t total{},inside{},weights{};
  for(size_t i=0;i<rows.size();++i){const auto& r=rows[i];CHECK(r.representative_site&&r.representative_site<=c.sites);const auto exact=ef::envelope(expected,c,r.representative_site-1);uint64_t minimum=none;
    const auto* cls=f.observations().class_info(r.class_id);CHECK(cls&&r.weight==cls->weight&&r.representative_site==cls->representative_site&&r.reference==cls->reference);
    for(unsigned state=0;state<4;++state){CHECK(r.inside[state]==exact.inside[state]&&r.message[state]==exact.message[state]);if(r.inside[state]<minimum)minimum=r.inside[state];}
    total+=r.weight*exact.message[r.reference];inside+=r.weight*minimum;weights+=r.weight;}
  CHECK(weights==c.sites&&m.relaxed_total==total&&m.inside_relaxation==inside&&m.reference_closure_adjustment==total-inside);++cases;
}
void verify_context(const rs_context& context,const char* shape,uint64_t bits,const ef::configuration& c,const rs_context_metrics& m){const auto d=xf::domain(c);const auto exact_total=cf::full_score(shape,d);error err{};
  CHECK(context.usable()&&m.prepared&&m.baseline_total==exact_total.total&&m.baseline_ua==exact_total.ua&&m.identity_total==exact_total.total&&context.row_count()==m.classes&&m.classes_completed==m.classes);
  uint64_t weights{},identity{};
  for(uint64_t i=0;i<context.row_count();++i){const auto* r=context.row(i);CHECK(r&&r->representative_site&&r->representative_site<=c.sites);const auto exact=cf::context(shape,bits,d,r->representative_site-1);uint64_t cost=none;
    for(unsigned state=0;state<4;++state){CHECK(r->outside[state]==exact.outside[state]&&r->incoming[state]==exact.attachment[state]&&r->identity_inside[state]==exact.inside[state]);
      if(exact.inside[state]!=none&&exact.attachment[state]!=none&&exact.inside[state]+exact.attachment[state]<cost)cost=exact.inside[state]+exact.attachment[state];}
    weights+=r->weight;identity+=r->weight*cost;}
  CHECK(weights==c.sites&&identity==exact_total.total&&!context.row(context.row_count())&&context.carrier_view(err));++cases;
}
void verify_slot(const rs_context& context,const rs_fold& f,uint64_t p,uint64_t s,const ef::configuration& c,const buffer<rs_context_envelope_row>& rows,const rs_context_envelope_metrics& m,const uf::language& expected){
  CHECK(m.completed&&m.rows_retained&&m.compatibility.completed&&m.compatibility.compatible&&rows.size()==m.classes&&m.classes_completed==m.classes);uint64_t total{},inside{},weights{};
  for(size_t i=0;i<rows.size();++i){const auto& r=rows[i];CHECK(r.representative_site&&r.representative_site<=c.sites);const auto exact=xf::oracle(expected,uf::product_trees[0],7,c,r.representative_site-1);uint64_t minimum=none;
    for(unsigned state=0;state<4;++state){CHECK(r.inside[state]==exact.row.inside[state]&&r.message[state]==exact.row.message[state]);if(r.inside[state]<minimum)minimum=r.inside[state];}
    CHECK(r.contextual_cost==exact.contextual);total+=r.weight*exact.contextual;inside+=r.weight*minimum;weights+=r.weight;}
  error err{};CHECK(weights==c.sites&&m.contextual_relaxation==total&&m.inside_relaxation==inside&&m.context_adjustment==total-inside&&m.reachable_forms==xf::reachable(f,p,s,err));CHECK(context.usable());++cases;
}
void mixed_language(storage_backend backend){phase="qualified-root-union-full-language-and-envelope";
  memory_budget am{32*mib},bm{32*mib},cm{32*mib},um{8*mib},vm{8*mib},wm{8*mib},context_mem{8*mib},query{32*mib};
  {const auto c=observations();rs_fold grammar{},retained{};rs_context context{};rs_context_metrics prepared{};rs_form_ref source_root{};
    {rs_fold a{},b{},cross{},u{},alias{};fixed(a,am,c,backend);auto other=c;other.topology.left=other.topology.right=1;fixed(b,bm,other,backend);other=c;other.topology.crossing=true;fixed(cross,cm,other,backend);
      error err{};const auto a_frozen=observe(am),b_frozen=observe(bm);rs_union_metrics m{};unite(u,a,b,um,query,m);CHECK(m.root_partitions==1&&m.root_slots==2&&m.root_alternatives==4);
      unite(grammar,u,cross,vm,query,m);CHECK(m.root_partitions==2&&m.root_slots==4&&m.root_alternatives==6);CHECK(alias.share_from(a,err));unite(retained,grammar,alias,wm,query,m);
      CHECK(m.root_partitions==2&&m.root_slots==4&&m.root_alternatives==6&&same(a_frozen,observe(am))&&same(b_frozen,observe(bm)));
      const auto cut=cf::form_for_clade(a,7);CHECK(cut!=none&&context.initialize(a,cut,context_mem,query,{},prepared,err));source_root=a.root_form();
      for(uint64_t id=0;id<a.node_count();++id){memory_budget out{8*mib};{rs_context all_cuts{};rs_context_metrics r{};CHECK(all_cuts.initialize(a,id,out,query,{},r,err));verify_context(all_cuts,uf::product_trees[0],rs_fold_test::members(a,id),c,r);}drained(out);drained(query);}
    }
    CHECK(am.current()&&bm.current()&&cm.current());verify_context(context,uf::product_trees[0],7,c,prepared);error err{};rs_form_view root{};CHECK(grammar.form_view(source_root,root,err));
    uf::language expected{};for(const auto* shape:uf::product_trees)CHECK(expected.add(shape));CHECK(expected.add(uf::crossing_tree));CHECK(uf::same(language(grammar),expected)&&uf::same(language(retained),expected));
    uint64_t p{},s{};CHECK(xf::locate_clade_slot(grammar,7,p,s,err));uf::language expected_slot{};CHECK(expected_slot.add("((a,b),c)")&&expected_slot.add("(a,(b,c))"));
    for(uint64_t tile=1;tile<=3;++tile){buffer<rs_envelope_row> rows{query};rs_envelope_metrics m{};rs_envelope_limits limits{};limits.tile_classes=tile;
      CHECK(grammar.envelopes(query,limits,rows,m,err));verify_envelopes(grammar,c,rows,m,expected);observed_work+=m.work;
      buffer<rs_context_envelope_row> part{query};rs_context_envelope_metrics q{};CHECK(context.envelopes_candidate_slot(grammar,p,s,query,limits,part,q,err));verify_slot(context,grammar,p,s,c,part,q,expected_slot);}
    // Exact splice totals use literal full trees, never the consumer's own score.
    rs_context_score_metrics score{};CHECK(context.score_fixed_candidate(*context.carrier_view(err),cf::form_for_clade(*context.carrier_view(err),7),query,{},score,err)&&score.contextual_total==cf::full_score(uf::product_trees[0],xf::domain(c)).total);
  }drained(am);drained(bm);drained(cm);drained(um);drained(vm);drained(wm);drained(context_mem);drained(query);
}

// Forty-nine independent owners have equal local numeric IDs and equal tree
// values, but different qualified FORM identities. The 48 union layers stay
// below the public depth64 cap. Aliasing one old owner adds no new identity.
void wide_identity_and_memo(){phase="wide-qualified-identity-growth-and-owned-memo";
  constexpr unsigned width=49;struct quota{memory_budget memory{64*mib};};quota source_memory[width]{},layer_memory[width]{};memory_budget final_memory{8*mib},query{32*mib};
  {rs_fold final{};ef::configuration c{};rs_form_ref expected[2][width]{};
    {rs_fold sources[width]{},layers[width]{},alias{};error err{};
      for(unsigned i=0;i<width;++i){fixed(sources[i],source_memory[i].memory,c);rs_partition_ref p{};CHECK(sources[i].partition_at(sources[i].root_form(),0,p,err));
        for(unsigned slot=0;slot<2;++slot){rs_slot_ref s{};CHECK(sources[i].slot_at(p,slot,s,err)&&sources[i].alternative_at(s,0,expected[slot][i],err));}
        if(i){rs_union_metrics m{};unite(layers[i],i==1?sources[0]:layers[i-1],sources[i],layer_memory[i].memory,query,m);CHECK(m.root_partitions==1&&m.root_slots==2&&m.root_alternatives==2*(i+1));}}
      CHECK(alias.share_from(sources[17],err));rs_union_metrics m{};unite(final,layers[width-1],alias,final_memory,query,m);CHECK(m.root_alternatives==2*width);
    }
    error err{};rs_partition_ref p{};CHECK(final.partition_at(final.root_form(),0,p,err));
    for(unsigned slot=0;slot<2;++slot){rs_slot_ref s{};rs_slot_view sv{};CHECK(final.slot_at(p,slot,s,err)&&final.slot_view(s,sv,err)&&sv.alternative_count==width);
      for(unsigned i=0;i<width;++i){uint64_t hits{};for(uint64_t at=0;at<sv.alternative_count;++at){rs_form_ref actual{};CHECK(final.alternative_at(s,at,actual,err));if(actual==expected[slot][i])++hits;}CHECK(hits==1);}}
    uf::language expected_language{};CHECK(expected_language.add(uf::product_trees[0]));CHECK(uf::same(language(final),expected_language));CHECK(reachable(final)==1+width*10);
    buffer<rs_envelope_row> rows{query};rs_envelope_metrics m{};CHECK(final.envelopes(query,{},rows,m,err));verify_envelopes(final,c,rows,m,expected_language);CHECK(m.reachable_forms==491);observed_work+=m.work;observed_copy_bytes+=query.tracked_copy_bytes();
    for(unsigned i=0;i<width;++i)CHECK(source_memory[i].memory.current());
  }
  for(unsigned i=0;i<width;++i){drained(source_memory[i].memory);drained(layer_memory[i].memory);}drained(final_memory);drained(query);
}

void retained_rows_after_provider_retirement(){phase="numeric-envelope-rows-after-all-source-providers-retire";
  memory_budget am{32*mib},bm{32*mib},um{8*mib},query{32*mib};const auto c=observations();uf::language expected{};for(const auto* shape:uf::product_trees)CHECK(expected.add(shape));
  {buffer<rs_envelope_row> rows{query};
    {rs_fold a{},b{},u{};fixed(a,am,c);auto other=c;other.topology.left=other.topology.right=1;fixed(b,bm,other);rs_union_metrics united{};unite(u,a,b,um,query,united);rs_envelope_metrics m{};error err{};
      CHECK(u.envelopes(query,{},rows,m,err));verify_envelopes(u,c,rows,m,expected);}
    drained(am);drained(bm);drained(um);CHECK(rows.size());uint64_t weight{};
    for(size_t i=0;i<rows.size();++i){const auto& r=rows[i];CHECK(r.representative_site&&r.representative_site<=c.sites);const auto exact=ef::envelope(expected,c,r.representative_site-1);for(unsigned a=0;a<4;++a)CHECK(r.inside[a]==exact.inside[a]&&r.message[a]==exact.message[a]);weight+=r.weight;}
    CHECK(weight==c.sites);++cases;
  }drained(query);
}

void large_fixed_context_and_envelope(){phase="large-source-ID-index-and-root-conditional-values";
  memory_budget raw{64*mib},fold_memory{64*mib},output{16*mib},query{32*mib};star s{};s.uniform=true;s.condensed=false;error err{};
  {rs_fold fixed{};{graph g{};rs_fold_metrics m{};CHECK(make_star(g,raw,storage_backend::cdra,s,err)&&fixed.initialize(g,{.memory=&fold_memory,.force_hash_collisions=true},{},m,err));}drained(raw);
    CHECK(fixed.node_count()==2*s.leaves-1&&fixed.observations().payload_count()==1);const auto source_frozen=observe(fold_memory);uint64_t work{},calls{};
    {rs_context context{};rs_context_metrics m{};fault::begin();const bool okay=context.initialize(fixed,fixed.root(),output,query,{},m,err);CHECK(!fault::end());calls=fault::calls();CHECK(okay&&m.prepared&&calls&&calls<=512&&m.baseline_total==sites&&m.baseline_ua==sites&&m.identity_total==sites&&m.root_cut);work=m.work;
      for(uint64_t i=0;i<context.row_count();++i){const auto* r=context.row(i);CHECK(r&&r->reference==reference(unsigned(r->representative_site-1)));for(unsigned a=0;a<4;++a){CHECK(r->outside[a]==(a==r->reference?0:none)&&r->incoming[a]==uint64_t(a!=r->reference)&&r->identity_inside[a]==(a==1?0:2));}}
      rs_context_score_metrics score{};CHECK(context.score_fixed_candidate(fixed,fixed.root(),query,{},score,err)&&score.completed&&score.contextual_total==sites);++cases;}
    drained(output);drained(query);CHECK(same(source_frozen,observe(fold_memory))&&work>1);
    for(uint64_t at=1;at<=calls;++at){{rs_context context{};rs_context_metrics m{};fault::begin(at);const bool okay=context.initialize(fixed,fixed.root(),output,query,{},m,err);CHECK(fault::end()==1&&!okay&&!context.usable()&&!context.row_count()&&!m.prepared&&!m.identity_total&&!m.baseline_total&&!m.baseline_ua&&err.code==errc::resource_limit);if(m.work)++positive_failure_prefixes;++faults;}drained(output);drained(query);CHECK(same(source_frozen,observe(fold_memory)));}
    const uint64_t caps[]{0,work/2,work-1,work};for(auto cap:caps){{rs_context context{};rs_context_metrics m{};rs_context_limits limits{};limits.work.max_work=cap;const bool okay=context.initialize(fixed,fixed.root(),output,query,limits,m,err);CHECK(okay==(cap==work));if(!okay)CHECK(err.code==errc::resource_limit&&!context.usable()&&!m.prepared&&!m.identity_total&&m.work<=cap);++work_boundaries;}drained(output);drained(query);}
    {buffer<rs_envelope_row> rows{query};rs_envelope_metrics m{};CHECK(fixed.envelopes(query,{},rows,m,err)&&m.completed&&m.relaxed_total==sites&&m.reachable_forms==fixed.node_count()&&m.node_class_cells==fixed.node_count()*expected_classes(s));
      uint64_t weight{};for(size_t i=0;i<rows.size();++i){const auto& r=rows[i];weight+=r.weight;for(unsigned a=0;a<4;++a)CHECK(r.inside[a]==(a==1?0:2)&&r.message[a]==uint64_t(a!=1));}CHECK(weight==sites);++cases;}
    drained(query);CHECK(same(source_frozen,observe(fold_memory)));
  }drained(raw);drained(fold_memory);drained(output);drained(query);
}

void atomic_query_and_union_refusals(){phase="grammar-allocation-prefixes-row-preservation-and-work";
  memory_budget am{32*mib},bm{32*mib},um{8*mib},context_memory{8*mib},query{32*mib};
  {auto c=observations();rs_fold a{},b{},u{};fixed(a,am,c);auto other=c;other.topology.left=other.topology.right=1;fixed(b,bm,other);error err{};rs_union_metrics united{};unite(u,a,b,um,query,united);const auto af=observe(am),bf=observe(bm);uf::language expected{};for(const auto* shape:uf::product_trees)CHECK(expected.add(shape));
    rs_context context{};rs_context_metrics prepared{};CHECK(context.initialize(a,cf::form_for_clade(a,7),context_memory,query,{},prepared,err));drained(query);uint64_t envelope_calls{},slot_calls{},envelope_work{},slot_work{},union_calls{},union_work{};
    // Baselines and refusal worlds own identical sentinel capacity and values
    // BEFORE arming: public implementations may reuse existing output capacity.
    {buffer<rs_envelope_row> rows{query};CHECK(rows.resize(1,err));rows[0].class_id=991;rows[0].weight=993;rows[0].inside[2]=997;rs_envelope_metrics m{};fault::begin();const bool okay=u.envelopes(query,{},rows,m,err);CHECK(!fault::end());envelope_calls=fault::calls();CHECK(okay&&envelope_calls&&envelope_calls<=512);envelope_work=m.work;verify_envelopes(u,c,rows,m,expected);}
    {buffer<rs_context_envelope_row> rows{query};CHECK(rows.resize(1,err));rows[0].class_id=881;rows[0].contextual_cost=883;rows[0].message[3]=887;rs_context_envelope_metrics m{};fault::begin();const bool okay=context.envelopes_candidate_slot(u,0,0,query,{},rows,m,err);CHECK(!fault::end());slot_calls=fault::calls();CHECK(okay&&slot_calls&&slot_calls<=512);slot_work=m.work;}
    {memory_budget m{8*mib};{rs_fold joined{};rs_union_metrics r{};fault::begin();const bool okay=joined.union_from(a,b,{.memory=&m,.force_hash_collisions=true},query,{},r,err);CHECK(!fault::end());union_calls=fault::calls();CHECK(okay&&union_calls&&union_calls<=512);union_work=r.work;CHECK(uf::same(language(joined),expected));}drained(m);}
    for(uint64_t at=1;at<=envelope_calls;++at){buffer<rs_envelope_row> rows{query};CHECK(rows.resize(1,err));rows[0].class_id=991;rows[0].weight=993;rows[0].inside[2]=997;const auto sentinel=rows[0];const auto live=query.current();rs_envelope_metrics m{};
      fault::begin(at);const bool okay=u.envelopes(query,{},rows,m,err);CHECK(fault::end()==1&&!okay&&err.code==errc::resource_limit&&!m.completed&&!m.relaxed_total&&!m.inside_relaxation&&!m.reference_closure_adjustment&&rows.size()==1&&equal(rows[0],sentinel)&&query.current()==live&&!query.scratch_current());if(m.work)++positive_failure_prefixes;++faults;}
    for(uint64_t at=1;at<=slot_calls;++at){buffer<rs_context_envelope_row> rows{query};CHECK(rows.resize(1,err));rows[0].class_id=881;rows[0].contextual_cost=883;rows[0].message[3]=887;const auto sentinel=rows[0];const auto live=query.current();rs_context_envelope_metrics m{};
      fault::begin(at);const bool okay=context.envelopes_candidate_slot(u,0,0,query,{},rows,m,err);CHECK(fault::end()==1&&!okay&&err.code==errc::resource_limit&&!m.completed&&!m.contextual_relaxation&&!m.inside_relaxation&&!m.context_adjustment&&rows.size()==1&&equal(rows[0],sentinel)&&query.current()==live&&!query.scratch_current());if(m.work)++positive_failure_prefixes;++faults;}
    for(uint64_t at=1;at<=union_calls;++at){memory_budget m{8*mib};{rs_fold joined{};rs_union_metrics r{};fault::begin(at);const bool okay=joined.union_from(a,b,{.memory=&m,.force_hash_collisions=true},query,{},r,err);CHECK(fault::end()==1&&!okay&&!joined.usable()&&!r.prepared&&err.code==errc::resource_limit);if(r.work)++positive_failure_prefixes;++faults;}drained(m);drained(query);}
    for(unsigned shortfall=0;shortfall<2;++shortfall){buffer<rs_envelope_row> rows{query};CHECK(rows.resize(1,err));rows[0].class_id=443;const auto sentinel=rows[0];rs_envelope_limits limits{};limits.work.max_work=envelope_work-shortfall;rs_envelope_metrics m{};
      const bool okay=u.envelopes(query,limits,rows,m,err);CHECK(okay==!shortfall);if(okay)verify_envelopes(u,c,rows,m,expected);else CHECK(!m.completed&&!m.relaxed_total&&rows.size()==1&&equal(rows[0],sentinel)&&err.code==errc::resource_limit);++work_boundaries;}
    for(unsigned shortfall=0;shortfall<2;++shortfall){buffer<rs_context_envelope_row> rows{query};CHECK(rows.resize(1,err));rows[0].class_id=661;const auto sentinel=rows[0];rs_envelope_limits limits{};limits.work.max_work=slot_work-shortfall;rs_context_envelope_metrics m{};
      const bool okay=context.envelopes_candidate_slot(u,0,0,query,limits,rows,m,err);CHECK(okay==!shortfall);if(!okay)CHECK(!m.completed&&!m.contextual_relaxation&&rows.size()==1&&equal(rows[0],sentinel)&&err.code==errc::resource_limit);++work_boundaries;}
    for(unsigned shortfall=0;shortfall<2;++shortfall){memory_budget memory{8*mib};{rs_fold joined{};rs_union_limits limits{};limits.work.max_work=union_work-shortfall;rs_union_metrics m{};const bool okay=joined.union_from(a,b,{.memory=&memory,.force_hash_collisions=true},query,limits,m,err);CHECK(okay==!shortfall);if(okay)CHECK(uf::same(language(joined),expected));else CHECK(!joined.usable()&&!m.prepared&&err.code==errc::resource_limit);++work_boundaries;}drained(memory);}
    {memory_budget tiny{1};buffer<rs_envelope_row> rows{query};CHECK(rows.resize(1,err));rows[0].class_id=227;const auto sentinel=rows[0];rs_envelope_metrics m{};CHECK(!u.envelopes(tiny,{},rows,m,err)&&!m.completed&&!m.relaxed_total&&equal(rows[0],sentinel));drained(tiny);}
    CHECK(same(af,observe(am))&&same(bf,observe(bm))&&context.usable());
  }drained(am);drained(bm);drained(um);drained(context_memory);drained(query);
}
} // namespace u342
int main(){using namespace u342;const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};for(auto backend:backends)mixed_language(backend);wide_identity_and_memo();retained_rows_after_provider_retirement();large_fixed_context_and_envelope();atomic_query_and_union_refusals();report("grammar");}
