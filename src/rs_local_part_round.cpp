#include <ogi_phylo/rs_local_part_round.hpp>
#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_experiment_internal.hpp"
#include "rs_local_selected_context_internal.hpp"
#include "rs_selected_contexts_internal.hpp"
#include "rs_local_seam_factor_internal.hpp"

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
namespace context=rs_context_detail;
constexpr uint64_t none=__UINT64_MAX__;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
bool add(uint64_t& total,uint64_t delta,error& err) noexcept {
  return checked_add(total,delta,total)||fail(err,errc::overflow,delta,"part round counter overflows");
}
template<class S> rs_context_limits bounded(const S& s,rs_context_limits limits) noexcept {
  limits.work.max_work=minimum(limits.work.max_work,minimum(s.model.limits.kernel.work.max_work,s.cursor.policy.search.local.kernel.work.max_work));
  limits.max_classes=minimum(limits.max_classes,minimum(s.model.limits.kernel.max_classes,s.cursor.policy.search.local.kernel.max_classes));
  limits.tile_classes=minimum(limits.tile_classes,minimum(s.model.limits.kernel.tile_classes,s.cursor.policy.search.local.kernel.tile_classes));
  return limits;
}
rs_context_limits intersect(rs_context_limits a,rs_context_limits b) noexcept {
  a.work.max_work=minimum(a.work.max_work,b.work.max_work);
  a.max_classes=minimum(a.max_classes,b.max_classes);a.tile_classes=minimum(a.tile_classes,b.tile_classes);
  return a;
}
template<class S> struct operation {
  S& state;rs_context_limits kernel;uint64_t entry{},limit{};bool& cancelled;error& err;
  operation(S& s,rs_context_limits k,bool& c,error& e) noexcept
    :state{s},kernel{bounded(s,k)},entry{s.cursor.acquisition.spent},
     limit{s.cursor.remaining(local::work_role::acquisition,kernel.work.max_work)},cancelled{c},err{e}{}
  rs_context_limits remaining() const noexcept {
    auto out=kernel;const auto used=state.cursor.acquisition.spent-entry;
    out.work.max_work=used<=limit?limit-used:0;return out;
  }
  bool absorb(uint64_t cost,uint64_t& phase,bool stopped=false) noexcept {
    cancelled|=stopped;
    if(cost>remaining().work.max_work)return fail(err,errc::overflow,cost,"part round phase exceeds its admitted WORK");
    return state.cursor.absorb(local::work_role::acquisition,cost,err)&&add(phase,cost,err);
  }
  bool take(uint64_t& phase,uint64_t count=1) noexcept {
    uint64_t work{};bool stopped{};local::meter meter{remaining(),work,stopped,err};
    const bool okay=meter.take(count);return absorb(work,phase,stopped)&&okay;
  }
};
struct selected_cache {
  memory_budget& memory;rs_fold carrier;
  buffer<uint64_t> cuts;buffer<rs_context_row> rows;buffer<context::cost_row> free_parent;
  buffer<uint16_t> palettes;
  uint64_t port_cut[16]{},child[16][2]{};bool reached[16]{};bool ready{};
  explicit selected_cache(memory_budget& m) noexcept:memory{m},cuts{m,true},rows{m},free_parent{m},palettes{m,true}{}
  void clear() noexcept {
    ready=false;rows=buffer<rs_context_row>{memory};free_parent=buffer<context::cost_row>{memory};
    palettes=buffer<uint16_t>{memory,true};cuts=buffer<uint64_t>{memory,true};
    carrier.~rs_fold();::new(static_cast<void*>(&carrier)) rs_fold{};
  }
  context::selected_context_view view() const noexcept {
    return {&carrier,cuts.data(),cuts.size(),rows.data(),free_parent.data(),carrier.observations().class_count()};
  }
};
template<class S,class O> bool exact_cut(S& s,ogi::span<const uint64_t> members,uint64_t& cut,O& op,uint64_t& phase) noexcept {
  cut=none;
  for(uint64_t id=0;id<s.carrier().node_count();++id){if(!op.take(phase))return false;
    const auto* node=s.carrier().node(id);if(!node||node->clade.count!=members.size())continue;
    auto cursor=s.carrier().begin_clade(id);uint64_t leaf{};bool equal=true;
    for(const auto member:members){if(!op.take(phase))return false;
      if(!s.carrier().next_clade(cursor,leaf)||leaf!=member){equal=false;break;}}
    if(equal){if(cut!=none)return fail(op.err,errc::invalid_graph,id,"part round clade is ambiguous");cut=id;}
  }
  return true;
}
template<class O> bool append_cut(selected_cache& cache,uint64_t cut,O& op,uint64_t& phase) noexcept {
  for(const auto old:cache.cuts){if(!op.take(phase))return false;if(old==cut)return true;}
  if(!op.take(phase)||!cache.cuts.push(cut,op.err))return false;
  cache.memory.note_copy(sizeof(uint64_t));return true;
}
template<class S,class O> bool prepare_cache(S& s,selected_cache& cache,O& op,uint64_t& phase,
    context::selected_context_metrics& metrics) noexcept {
  cache.clear();metrics={};
  if(s.model.ports.empty()||s.model.ports.size()>16)
    return fail(op.err,errc::resource_limit,s.model.ports.size(),"part response preparation exceeds the selected PLAN prefix");
  for(size_t p=0;p<s.model.ports.size();++p){
    if(!op.take(phase))return false;
    cache.reached[p]=false;cache.port_cut[p]=cache.child[p][0]=cache.child[p][1]=none;
    if(p==0&&local::has_whole_envelope(s.model))continue;
    const auto& port=s.model.ports[p];ogi::span<const uint64_t> members{};
    if(!local::member_view(s.model,port.members,members,op.err)||!exact_cut(s,members,cache.port_cut[p],op,phase))return false;
    const auto cut=cache.port_cut[p];
    if(cut==none){
      if(port.role==rs_conditional_port_role::mandatory)
        return fail(op.err,errc::invalid_graph,p,"part round mandatory clade is absent");
      continue;
    }
    if(cut==s.carrier().root())return fail(op.err,errc::unsupported,cut,"part diagnostics require proper PLAN cuts");
    const auto* node=s.carrier().node(cut);const auto* partition=node&&node->partition_count==1?s.carrier().partition(node->partitions_begin):nullptr;
    if(!partition||partition->slot_count!=2)return fail(op.err,errc::unsupported,cut,"part diagnostics need a fixed binary cut");
    if(!append_cut(cache,cut,op,phase))return false;
    for(unsigned side=0;side<2;++side){if(!op.take(phase))return false;
      const auto* slot=s.carrier().slot(partition->slots_begin+side);
      if(!slot||slot->alternative_count!=1)return fail(op.err,errc::unsupported,cut,"part diagnostics need fixed child slots");
      cache.child[p][side]=s.carrier().alternative(slot->alternatives_begin);
      if(!append_cut(cache,cache.child[p][side],op,phase))return false;
    }
    cache.reached[p]=true;
  }
  if(cache.cuts.empty())return fail(op.err,errc::unsupported,0,"part round has no reached proper PLAN parts");
  if(!op.take(phase)||!cache.carrier.share_from(s.carrier(),op.err))return false;
  cache.memory.note_copy(sizeof(rs_fold));
  const bool prepared=context::prepare_selected_contexts(cache.carrier,cache.cuts.data(),cache.cuts.size(),
    *s.budgets.scratch,op.remaining(),cache.rows,cache.free_parent,cache.palettes,metrics,op.err);
  // The helper sees only SCRATCH and borrowed output buffers. Their completed
  // explicit captures belong to this actual controller provider, even on stop.
  cache.memory.note_copy(metrics.copy_bytes);
  if(!op.absorb(metrics.work,phase,metrics.cancelled)||!prepared||!metrics.prepared)return false;
  cache.ready=true;return true;
}
template<class O> bool cut_diagnostic(const selected_cache& cache,uint64_t cut,O& op,uint64_t& phase,
    uint64_t& inside,uint64_t& floor,uint64_t& residual) noexcept {
  size_t ordinal=cache.cuts.size();
  for(size_t i=0;i<cache.cuts.size();++i){if(!op.take(phase))return false;if(cache.cuts[i]==cut)ordinal=i;}
  if(ordinal==cache.cuts.size())return fail(op.err,errc::invalid_graph,cut,"Split diagnostic cut is absent from preparation");
  const auto classes=cache.carrier.observations().class_count();
  for(uint64_t c=0;c<classes;++c){if(!op.take(phase))return false;
    const auto at=ordinal*size_t(classes)+size_t(c);const auto& row=cache.rows[at];const auto palette=cache.palettes[at];
    if(!palette||palette&uint16_t(0x8000))return fail(op.err,errc::invalid_graph,c,"Split diagnostic mask palette is invalid");
    uint64_t raw=rs_envelope_infinity;
    for(unsigned a=0;a<4;++a){if(!op.take(phase))return false;if(row.identity_inside[a]<raw)raw=row.identity_inside[a];}
    unsigned required=5;
    // Enumerate the actual 15 nonempty four-state hitting sets. A set must
    // intersect EVERY observed mask type; ambiguous masks are never expanded
    // into mandatory individual states. The inside-tree floor is |H|-1.
    for(unsigned hit=1;hit<16;++hit){if(!op.take(phase))return false;
      unsigned size{};for(unsigned a=0;a<4;++a){if(!op.take(phase))return false;size+=bool(hit&(1u<<a));}
      bool covers=true;
      for(unsigned mask=1;mask<16;++mask){if(!op.take(phase))return false;
        if((palette&(1u<<(mask-1)))&&!(mask&hit))covers=false;}
      if(covers&&size<required)required=size;
    }
    if(required>4||raw==rs_envelope_infinity||raw<required-1)
      return fail(op.err,errc::invalid_graph,c,"Split diagnostic inside response is below its hitting-set floor");
    uint64_t weighted_inside{},weighted_floor{};
    if(!checked_mul(raw,row.weight,weighted_inside)||!checked_mul(required-1,row.weight,weighted_floor)||
       !add(inside,weighted_inside,op.err)||!add(floor,weighted_floor,op.err))return false;
  }
  residual=inside-floor;return true;
}
template<class S,class O> bool diagnostics(S& s,const selected_cache& cache,O& op,rs_local_split_metrics& out) noexcept {
  for(size_t p=0;p<s.model.ports.size();++p){if(!op.take(out.diagnostic_work))return false;
    auto& part=out.part[p];part.port=p;part.cut=cache.port_cut[p];part.members=s.model.ports[p].members.count;
    part.reached=cache.reached[p];
    if(!part.reached)continue;
    if(!cut_diagnostic(cache,part.cut,op,out.diagnostic_work,part.inside,part.floor,part.residual))return false;
    for(unsigned side=0;side<2;++side){part.child_cut[side]=cache.child[p][side];
      const auto* child=cache.carrier.node(part.child_cut[side]);if(!child)return fail(op.err,errc::invalid_graph,p,"Split child is absent");
      part.child_members[side]=child->clade.count;
      if(!cut_diagnostic(cache,part.child_cut[side],op,out.diagnostic_work,part.child_inside[side],part.child_floor[side],part.child_residual[side]))return false;
    }
    part.completed=true;++out.parts_completed;
  }
  out.completed=true;return true;
}
void selected_metrics(const context::selected_context_metrics& in,const selected_cache& cache,rs_local_split_metrics& out) noexcept {
  out.selected_cuts=cache.cuts.size();out.rows=in.rows_completed;out.tiles=in.tiles;
  out.node_class_cells=in.node_class_cells;out.edge_class_cells=in.edge_class_cells;out.cancelled|=in.cancelled;
}
bool valid_kernel(rs_context_limits k) noexcept {
  return k.work.max_work&&k.max_classes&&k.tile_classes&&k.tile_classes<=64;
}
bool capped(rs_local_refinement_stop stop) noexcept {
  return stop==rs_local_refinement_stop::neighborhood_limit||stop==rs_local_refinement_stop::spr_limit||
    stop==rs_local_refinement_stop::key_limit||stop==rs_local_refinement_stop::work_limit||stop==rs_local_refinement_stop::trial_limit;
}
struct copy_observer {
  memory_budget* roles[8]{};uint64_t before[8]{};
  template<class S> explicit copy_observer(S& s) noexcept {
    memory_budget* selected[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,
      s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
    for(unsigned i=0;i<8;++i){roles[i]=selected[i];before[i]=roles[i]->tracked_copy_bytes();}
  }
  bool finish(uint64_t& total,error& err) const noexcept {
    for(unsigned i=0;i<8;++i){const auto now=roles[i]->tracked_copy_bytes();
      if(now<before[i]||!add(total,now-before[i],err))return false;}
    return true;
  }
};
}

bool rs_local_domain::diagnose_parts(rs_local_query_basis expected,rs_context_limits requested,
    rs_local_split_metrics& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};if(!data_||!generation_)return fail(err,errc::invalid_graph,0,"Split diagnostics need a current owner");
  auto& s=*data_;rs_local_domain_access::refresh(s);report.domain=s.progress;
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=s.model.revision){report.stale=true;
    return fail(err,errc::invalid_graph,expected.revision,"Split diagnostic basis is stale");}
  report.input_generation=generation_;report.input_revision=s.model.revision;report.ports=s.model.ports.size();
  if(s.prepared||s.ordinary||!s.verification.completed||!valid_kernel(requested))
    return fail(err,errc::invalid_graph,0,"Split diagnostics need closed ownership and finite limits");
  if(report.ports>16){report.part_limited=true;return fail(err,errc::resource_limit,report.ports,"Split diagnostic PLAN exceeds 16 parts");}
  ogi::stop_source linked;const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback a{caller,stop},b{requested.cancellation,stop};requested.cancellation=linked.get_token();
  operation op{s,requested,report.cancelled,err};copy_observer copies{s};report.attempted=true;
  bool okay{};
  {
    selected_cache cache{*s.budgets.controller};context::selected_context_metrics measured{};
    okay=prepare_cache(s,cache,op,report.preparation_work,measured);
    selected_metrics(measured,cache,report);
    if(okay)okay=diagnostics(s,cache,op,report);
  }
  report.work=s.cursor.acquisition.spent-op.entry;
  if(!copies.finish(report.copy_bytes,err))okay=false;
  report.cancelled|=linked.stop_requested();report.completed&=okay&&!report.cancelled;
  rs_local_domain_access::refresh(s);report.domain=s.progress;return report.completed;
}

rs_scaffold_outcome rs_local_domain::optimize_parts(rs_local_query_basis expected,rs_local_part_round_limits requested,
    rs_local_part_round_metrics& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};if(!data_||!generation_){fail(err,errc::invalid_graph,0,"part round needs a current owner");return rs_scaffold_outcome::unavailable;}
  auto& s=*data_;
  const auto expose=[&]() noexcept {rs_local_domain_access::refresh(s);report.domain=s.progress;
    report.retained=s.verification.completed;report.prepared_attempt_after=s.refinement.prepared.attempts;};
  expose();
  if(expected.owner!=this||expected.generation!=generation_||expected.revision!=s.model.revision){report.stale=true;
    fail(err,errc::invalid_graph,expected.revision,"part round basis is stale");return rs_scaffold_outcome::unavailable;}
  report.input_generation=generation_;report.input_revision=s.model.revision;report.ports=s.model.ports.size();
  report.sampler_rng=s.cursor.next_rng;report.prepared_attempt_before=s.refinement.prepared.attempts;
  if(s.prepared||s.ordinary||!s.verification.completed||!s.refinement.trials_known||
     s.budgets.context->current()||s.budgets.local_owner->current()||!valid_kernel(requested.kernel)||
     !valid_kernel(requested.part.kernel)||!valid_kernel(requested.sweep.kernel)||
     !requested.part.max_neighborhoods||requested.part.max_neighborhoods>512||requested.part.max_spr_escapes>128||
     !requested.part.retain||requested.part.retain>16||!requested.sweep.max_sweeps||!requested.sweep.max_candidates||
     !requested.max_parts||requested.max_parts>16||!requested.starts||requested.starts>8||
     (requested.starts>1?(!requested.perturbation_depth||requested.perturbation_depth>64):bool(requested.perturbation_depth))||
     !requested.max_quanta||requested.max_quanta>4096||!requested.spr_cuts||requested.spr_cuts>100000||!requested.pool_per_port){
    fail(err,errc::invalid_graph,0,"part round needs explicit bounded starts, cut quanta and closed ownership");return rs_scaffold_outcome::unavailable;}
  if(report.ports>requested.max_parts){report.part_limited=true;report.stop=rs_local_part_round_stop::part_limit;
    fail(err,errc::resource_limit,report.ports,"part round PLAN exceeds its declared part prefix");return rs_scaffold_outcome::retained_incomplete;}
  ogi::stop_source linked;const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback a{caller,stop},b{requested.kernel.cancellation,stop},
    c{requested.part.kernel.cancellation,stop},d{requested.sweep.kernel.cancellation,stop};
  requested.kernel.cancellation=linked.get_token();
  operation op{s,requested.kernel,report.cancelled,err};copy_observer copies{s};report.attempted=true;
  bool complete=true,okay{};
  {
    selected_cache cache{*s.budgets.controller};buffer<uint64_t> members{*s.budgets.controller,true};
    local::range keys[16]{};rs_conditional_port_role roles[16]{};
    okay=[&]() noexcept {
      // Freeze exact input PLAN identity before any publication can rebase its
      // ordinal coordinates. Members and role, not input order, authorize reuse.
      for(size_t p=0;p<report.ports;++p){if(!op.take(report.control_work))return false;
        const auto& port=s.model.ports[p];keys[p]={members.size(),port.members.count};roles[p]=port.role;
        for(uint64_t i=0;i<port.members.count;++i){if(!op.take(report.control_work)||
            !members.push(s.model.members[size_t(port.members.first+i)],err))return false;
          s.budgets.controller->note_copy(sizeof(uint64_t));}
      }
      report.split.input_generation=generation_;report.split.input_revision=s.model.revision;
      report.split.ports=report.ports;report.split.attempted=true;
      {
        copy_observer diagnostic_copies{s};context::selected_context_metrics measured{};
        bool ready=prepare_cache(s,cache,op,report.preparation_work,measured);
        selected_metrics(measured,cache,report.split);report.split.preparation_work=report.preparation_work;
        ++report.context_builds;
        if(ready)ready=diagnostics(s,cache,op,report.split);
        report.diagnostic_work=report.split.diagnostic_work;
        report.split.work=report.split.preparation_work+report.split.diagnostic_work;
        rs_local_domain_access::refresh(s);report.split.domain=s.progress;
        if(!diagnostic_copies.finish(report.split.copy_bytes,err)||!ready)return false;
      }
      for(size_t input=0;input<report.ports;++input){
        auto& part=report.part[input];part.input_port=input;part.members=keys[input].count;
        part.input_revision=s.model.revision;part.before_total=s.verification.score;part.before_ua=s.verification.ua_score;
        if(!op.take(report.control_work))return false;
        if(input==0&&local::has_whole_envelope(s.model))continue;
        const ogi::span<const uint64_t> exact{members.data()+size_t(keys[input].first),size_t(keys[input].count)};
        uint64_t port=none;
        for(size_t p=0;p<s.model.ports.size();++p){if(!op.take(report.control_work))return false;
          const auto& current=s.model.ports[p];if(current.members.count!=exact.size())continue;
          bool equal=true;for(size_t j=0;j<exact.size();++j){if(!op.take(report.control_work))return false;
            if(s.model.members[size_t(current.members.first+j)]!=exact[j]){equal=false;break;}}
          if(equal){
            if(current.role!=roles[input])return fail(err,errc::invalid_graph,input,"part round surviving PLAN role changed");
            if(port!=none)return fail(err,errc::invalid_graph,input,"part round member/role binding is ambiguous");
            port=p;
          }
        }
        if(port==none){
          if(roles[input]!=rs_conditional_port_role::optional)
            return fail(err,errc::unsupported,input,"part round mandatory input PLAN definition disappeared");
          // Earlier successful adoption can inline an optional definition.
          // Discharge its fixed input slot without claiming a prepared visit.
          if(!op.take(report.control_work,0))return false;
          part.current_port=none;part.result_revision=s.model.revision;
          part.after_total=s.verification.score;part.after_ua=s.verification.ua_score;
          part.stop=rs_local_refinement_stop::no_eligible;part.retired=true;
          if(!add(report.parts_retired,1,err))return false;
          continue;
        }
        part.current_port=port;uint64_t cut{};
        if(!exact_cut(s,exact,cut,op,report.control_work))return false;
        if(cut==none){
          if(roles[input]==rs_conditional_port_role::mandatory)
            return fail(err,errc::invalid_graph,input,"part round mandatory clade disappeared");
          part.result_revision=s.model.revision;part.after_total=s.verification.score;part.after_ua=s.verification.ua_score;
          part.stop=rs_local_refinement_stop::no_eligible;part.completed=true;++report.parts_completed;continue;}
        part.reached=true;++report.parts_attempted;
        if(!cache.ready||!cache.carrier.shares_backing(s.carrier())){
          context::selected_context_metrics rebuilt{};++report.context_builds;++report.context_rebuilds;
          if(!prepare_cache(s,cache,op,report.preparation_work,rebuilt))return false;
        }
        // The durable completed-attempt ordinal gives repeated/cold rounds
        // distinct explicit declarations without rewriting sampler history.
        uint64_t ordinal{};if(!checked_add(s.refinement.prepared.attempts,1,ordinal))
          return fail(err,errc::overflow,0,"part round prepared attempt is exhausted");
        part.prepared_attempt=ordinal;
        rs_local_prepared_start starts[8]{};
        for(uint64_t i=1;i<requested.starts;++i){if(!op.take(report.control_work))return false;
          starts[i].kind=rs_local_refinement_seed_kind::perturbed;
          // Unsigned wrap is the declared deterministic generator schedule,
          // not a topology hash or equality test. Actual starts are deduped.
          starts[i].generator_seed=report.sampler_rng+ordinal*uint64_t{0x9e3779b97f4a7c15ULL}+i*uint64_t{0xd1b54a32d192ed03ULL};
          starts[i].generator_depth=requested.perturbation_depth;
          if(i==1)part.first_perturbed_seed=starts[i].generator_seed;
        }
        auto policy=requested.part;policy.kernel=intersect(op.remaining(),requested.part.kernel);
        if(!policy.kernel.work.max_work)return fail(err,errc::resource_limit,0,"part round has no WORK for the next prepared part");
        const auto before=s.cursor.acquisition.spent;const auto view=cache.view();
        bool began=begin_prepared_refinement_selected({this,generation_,s.model.revision},port,starts,size_t(requested.starts),
          policy,report.last,err,linked.get_token(),&view);
        if(began){
          for(uint64_t q=0;q<requested.max_quanta&&!report.last.completed;++q){
            const auto outcome=advance_prepared_refinement({this,generation_,s.model.revision},
              rs_local_prepared_quantum{1,requested.spr_cuts},op.remaining(),report.last,err,linked.get_token());
            ++part.quanta;
            if(outcome==rs_local_refinement_outcome::unavailable||!report.last.open)break;
            const auto active=report.last.active_start;
            if(active<8&&(report.last.start[active].stop==rs_local_refinement_stop::trial_limit||
                report.last.start[active].stop==rs_local_refinement_stop::work_limit||
                report.last.start[active].stop==rs_local_refinement_stop::key_limit))break;
          }
          part.quantum_limited=report.last.open&&!report.last.completed&&part.quanta==requested.max_quanta;
          if(report.last.open){
            const auto published=publish_prepared_refinement({this,generation_,s.model.revision},op.remaining(),report.last,err,linked.get_token());
            began=published!=rs_local_refinement_outcome::unavailable;
          }else began=false;
        }
        // No hidden process-local prepared session escapes this operation,
        // including a publication allowance failure. Its existing close pays
        // the same reserved scalar journal/retirement cost.
        if(s.prepared){const auto original=err;error cleanup{};rs_local_prepared_metrics retired{};
          if(!discard_prepared_refinement(retired,cleanup)){err=cleanup;return false;}
          report.last=retired;err=original;began=false;}
        const auto& last=report.last;part.work=s.cursor.acquisition.spent-before;
        if(!add(report.part_work,part.work,err))return false;
        part.published=last.published;part.adopted=last.adopted;part.cancelled=last.cancelled;
        part.candidates_scored=last.candidates_scored;part.seed_evaluations=last.seed_evaluations;
        part.starts_started=last.starts_started;part.starts_completed=last.starts_completed;
        part.cuts_completed=last.spr.cuts_completed;part.accepted_nni=last.accepted_nni;part.accepted_spr=last.accepted_spr;
        part.retained=last.retained;part.new_contexts=last.summary.last.ordinal==ordinal?last.summary.last.new_contexts:0;
        part.result_revision=s.model.revision;part.after_total=s.verification.score;part.after_ua=s.verification.ua_score;
        bool local_complete=began&&last.completed;
        for(uint64_t i=0;i<requested.starts;++i){const auto& start=last.start[i];
          part.start[i]=start;s.budgets.controller->note_copy(sizeof(start));
          part.duplicate_starts+=start.duplicate_starts;part.generator_draws+=start.generator_draws;part.generator_edits+=start.generator_edits;
          if(start.stop!=rs_local_refinement_stop::none&&(part.stop==rs_local_refinement_stop::none||capped(start.stop)||!capped(part.stop)))part.stop=start.stop;
          if(!start.duplicate_starts&&(!start.finished||start.outcome!=rs_local_refinement_outcome::complete))local_complete=false;
        }
        part.completed=local_complete;complete&=local_complete;
        report.parts_published+=part.published;report.parts_completed+=part.completed;
        report.candidates_scored+=part.candidates_scored;report.seed_evaluations+=part.seed_evaluations;
        report.quanta+=part.quanta;report.cuts_completed+=part.cuts_completed;
        report.starts_started+=part.starts_started;report.starts_completed+=part.starts_completed;report.duplicate_starts+=part.duplicate_starts;
        report.accepted_nni+=part.accepted_nni;report.accepted_spr+=part.accepted_spr;
        report.new_contexts+=part.new_contexts;report.adoptions+=part.adopted;report.cancelled|=part.cancelled;
        if(part.adopted)cache.clear();
        if(!began)return false;
        if(!local_complete&&report.stop==rs_local_part_round_stop::none)report.stop=part.quantum_limited?
          rs_local_part_round_stop::quantum_limit:part.stop==rs_local_refinement_stop::trial_limit?
          rs_local_part_round_stop::trial_limit:part.stop==rs_local_refinement_stop::work_limit?
          rs_local_part_round_stop::work_limit:part.stop==rs_local_refinement_stop::key_limit?
          rs_local_part_round_stop::key_limit:part.stop==rs_local_refinement_stop::neighborhood_limit?
          rs_local_part_round_stop::neighborhood_limit:part.stop==rs_local_refinement_stop::spr_limit?
          rs_local_part_round_stop::spr_limit:rs_local_part_round_stop::quantum_limit;
      }
      // Retire selected numeric rows before joined-family preparation/adoption.
      cache.clear();
      auto sweep=requested.sweep;sweep.kernel=intersect(op.remaining(),requested.sweep.kernel);sweep.pool_per_port=requested.pool_per_port;
      if(!sweep.kernel.work.max_work)return fail(err,errc::resource_limit,0,"part round has no WORK for joined closure");
      const auto closure=sweep_one_away({this,generation_,s.model.revision},sweep,report.closure,err,linked.get_token());
      report.closure_work=report.closure.work;report.adoptions+=report.closure.adopted;
      if(!add(report.candidates_scored,report.closure.candidates_scored,err))return false;
      if(closure==rs_scaffold_outcome::unavailable)return false;
      complete&=report.closure.completed;
      if(!report.closure.completed&&report.stop==rs_local_part_round_stop::none)report.stop=rs_local_part_round_stop::closure_limit;
      return true;
    }();
  }
  report.work=s.cursor.acquisition.spent-op.entry;report.cancelled|=linked.stop_requested();
  if(!copies.finish(report.copy_bytes,err))okay=false;
  expose();report.completed=okay&&complete&&!report.cancelled;
  if(report.completed)report.stop=rs_local_part_round_stop::complete;
  else if(report.cancelled)report.stop=rs_local_part_round_stop::cancelled;
  else if(err.code==errc::unsupported)report.stop=rs_local_part_round_stop::unsupported;
  else if(err.code==errc::resource_limit){
    rs_local_trial_accounting trials{};error inspected{};
    report.stop=inspect_trials(trials,inspected)&&trials.joint_trials>=trials.joint_ceiling?
      rs_local_part_round_stop::trial_limit:!op.remaining().work.max_work?
      rs_local_part_round_stop::work_limit:rs_local_part_round_stop::resource_limit;
  }else if(!okay)report.stop=rs_local_part_round_stop::invalid;
  else if(report.stop==rs_local_part_round_stop::none)report.stop=rs_local_part_round_stop::quantum_limit;
  if(report.completed)return rs_scaffold_outcome::complete;
  return report.retained&&(okay||report.cancelled||err.code==errc::resource_limit)?
    rs_scaffold_outcome::retained_incomplete:rs_scaffold_outcome::unavailable;
}
} // namespace ogi_phylo
