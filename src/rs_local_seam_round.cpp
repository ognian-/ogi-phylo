#include <ogi_phylo/rs_local_seam_round.hpp>
#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>
#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_contributor_staging.hpp"
#include "rs_local_scaffold_materialize.hpp"
#include "rs_local_endpoint_stage_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "rs_local_seam_factor_internal.hpp"
namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
using control=rs_conditional_chart_detail::configuration_access;
uint64_t minimum(uint64_t a,uint64_t b) noexcept{return a<b?a:b;}
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||fail(err,errc::overflow,0,"live seam counter overflows");
}
void clear_fold(rs_fold& value) noexcept {value.~rs_fold();::new(static_cast<void*>(&value)) rs_fold{};}
}
rs_scaffold_outcome rs_local_domain::sweep_seams(rs_local_query_basis expected,rs_scaffold_nni_spec spec,
    rs_local_seam_round_limits requested,rs_local_seam_round_metrics& report,error& err,ogi::stop_token caller) noexcept {
  report={};err={};report.rooted_spr=requested.rooted_spr;
  if(!data_||!generation_){fail(err,errc::invalid_graph,0,"live seam needs a ready owner");return rs_scaffold_outcome::unavailable;}
  auto& s=*data_;
  const auto expose=[&]() noexcept {rs_local_domain_access::refresh(s);report.domain=s.progress;report.retained=s.verification.completed;};expose();
  if(expected.owner!=this||expected.generation!=generation_||!expected.revision||expected.revision!=s.model.revision){
    report.stale=true;fail(err,errc::invalid_graph,expected.revision,"live seam basis is foreign or stale");return rs_scaffold_outcome::unavailable;}
  report.input_generation=expected.generation;report.input_revision=expected.revision;
  report.before_total=s.verification.score;report.before_ua=s.verification.ua_score;
  if(s.prepared||!s.verification.completed||!s.refinement.trials_known||!spec.atoms||spec.atom_count<2||
     (spec.required_count&&!spec.required)||!requested.search.kernel.work.max_work||!requested.search.max_candidates){
    fail(err,errc::invalid_graph,0,"live seam needs closed ownership, known trials and an explicit cover");return rs_scaffold_outcome::unavailable;}
  rs_local_enrichment_metrics retired{};if(!discard_ordinary_enrichment(retired,err))return rs_scaffold_outcome::unavailable;
  const auto target=1-s.active;auto* target_memory=target?s.budgets.alternate:s.budgets.primary;
  if(s.budgets.context->current()||s.budgets.local_owner->current()||control::uses_budget(s.language,target_memory)||
     control::uses_budget(s.language,s.budgets.local_owner)||control::uses_budget(s.language,s.budgets.scratch)){
    fail(err,errc::invalid_graph,0,"live seam private roles alias retained ownership");return rs_scaffold_outcome::unavailable;}
  auto kernel=requested.search.kernel;
  kernel.work.max_work=minimum(kernel.work.max_work,minimum(s.model.limits.kernel.work.max_work,s.cursor.policy.search.local.kernel.work.max_work));
  kernel.max_classes=minimum(kernel.max_classes,minimum(s.model.limits.kernel.max_classes,s.cursor.policy.search.local.kernel.max_classes));
  kernel.tile_classes=minimum(kernel.tile_classes,minimum(s.model.limits.kernel.tile_classes,s.cursor.policy.search.local.kernel.tile_classes));
  if(!kernel.tile_classes||kernel.tile_classes>64||s.model.classes>kernel.max_classes){fail(err,errc::resource_limit,0,"live seam policy does not cover all patterns");return rs_scaffold_outcome::unavailable;}
  rs_local_trial_accounting trials{};if(!inspect_trials(trials,err))return rs_scaffold_outcome::unavailable;
  const auto available=trials.joint_trials<=trials.joint_ceiling?trials.joint_ceiling-trials.joint_trials:0;
  const auto candidates=minimum(requested.search.max_candidates,available);
  const auto entry=s.cursor.acquisition.spent,operation=s.cursor.remaining(local::work_role::acquisition,kernel.work.max_work);
  constexpr uint64_t terminal=1;
  if(!candidates||operation<=terminal){report.stop=!candidates?rs_local_seam_round_stop::candidate_limit:rs_local_seam_round_stop::work_limit;
    fail(err,errc::resource_limit,0,"live seam has no objective/control allowance");return rs_scaffold_outcome::retained_incomplete;}
  ogi::stop_source linked;const auto stop=[&]() noexcept{(void)linked.request_stop();};
  ogi::stop_callback explicit_stop{caller,stop},policy_stop{requested.search.kernel.cancellation,stop};kernel.cancellation=linked.get_token();
  memory_budget* providers[]{s.budgets.controller,s.budgets.domain,s.budgets.observations,s.budgets.context,s.budgets.local_owner,s.budgets.scratch,s.budgets.primary,s.budgets.alternate};
  uint64_t before_copy[8]{};for(unsigned i=0;i<8;++i)before_copy[i]=providers[i]->tracked_copy_bytes();report.attempted=true;
  const auto remaining=[&](uint64_t reserve=0) noexcept {auto result=kernel;const auto spent=s.cursor.acquisition.spent-entry;
    const auto left=spent<=operation?operation-spent:0;result.work.max_work=terminal<=left&&reserve<=left-terminal?left-terminal-reserve:0;return result;};
  const auto absorb=[&](uint64_t amount,uint64_t& phase,bool cancelled=false) noexcept {
    report.cancelled|=cancelled;const auto used=s.cursor.acquisition.spent-entry;
    if(used>operation||terminal>operation-used||amount>operation-used-terminal)return fail(err,errc::overflow,amount,"live seam phase exceeded admitted WORK");
    return s.cursor.absorb(local::work_role::acquisition,amount,err)&&add(phase,amount,err);};
  const auto take=[&](uint64_t amount=1) noexcept {uint64_t paid{};bool cancelled{};auto limits=remaining();local::meter work{limits,paid,cancelled,err};
    const bool okay=work.take(amount);return absorb(paid,report.control_work,cancelled)&&okay;};
  const auto score=[&](const rs_fold& source,rs_score_metrics& measured) noexcept {const bool okay=source.score({remaining().work.max_work},measured,err,s.budgets.scratch);
    return absorb(measured.work,report.verification_work)&&okay&&take(0);};
  local::values staged{*s.budgets.domain};rs_conditional_chart_builder compiled;
  uint64_t backings=s.progress.whole_backings,after_retired_ports=s.progress.retired_ports,after_retired_contexts=s.progress.retired_contexts;
  bool adopted{},changed{},searched{};
  const bool done=[&]() noexcept {
    if(!score(s.carrier(),report.seed))return false;
    if(report.seed.score!=s.verification.score||report.seed.ua_score!=s.verification.ua_score)return fail(err,errc::invalid_graph,0,"live seam source whole objective changed");
    const auto* envelope=s.carrier().node(spec.envelope);
    if(!envelope||(spec.whole_envelope?(spec.envelope!=s.carrier().root()):spec.envelope==s.carrier().root()))
      return fail(err,errc::unsupported,spec.envelope,"live seam envelope does not match its explicit proper/whole route");
    uint64_t port=local::none;
    for(uint64_t p=0;p<s.model.ports.size();++p){if(!take())return false;const auto members=s.model.ports[size_t(p)].members;
      if(members.count!=envelope->clade.count)continue;
      auto cursor=s.carrier().begin_clade(spec.envelope);uint64_t leaf{};bool same=true;
      for(uint64_t m=0;m<members.count;++m){if(!take())return false;if(!s.carrier().next_clade(cursor,leaf)||leaf!=s.model.members[size_t(members.first+m)]){same=false;break;}}
      if(same){if(port!=local::none)return fail(err,errc::invalid_graph,p,"live seam envelope PLAN binding is ambiguous");port=p;}}
    if(port==local::none&&!spec.whole_envelope)return fail(err,errc::unsupported,spec.envelope,"live seam envelope is absent from retained PLAN");
    report.envelope=spec.envelope;report.envelope_leaves=envelope->clade.count;report.outside_leaves=s.model.leaves-envelope->clade.count;
    buffer<uint64_t> protection{*s.budgets.controller,true};
    const auto put=[&](uint64_t cut) noexcept {for(const auto old:protection){if(!take())return false;if(old==cut)return true;}
      if(!take()||!protection.push(cut,err))return false;
      s.budgets.controller->note_copy(sizeof(uint64_t));return true;};
    for(size_t i=0;i<spec.required_count;++i)if(!put(spec.required[i]))return false;
    const auto protect=[&](local::range members) noexcept {uint64_t found=local::none;
      if(!local::valid_range(members,s.model.members.size()))return fail(err,errc::invalid_graph,0,"live seam protected member span is invalid");
      for(uint64_t id=0;id<s.carrier().node_count();++id){if(!take())return false;const auto* node=s.carrier().node(id);if(node->clade.count!=members.count)continue;
        auto cursor=s.carrier().begin_clade(id);uint64_t leaf{};bool same=true;
        for(uint64_t m=0;m<members.count;++m){if(!take())return false;if(!s.carrier().next_clade(cursor,leaf)||leaf!=s.model.members[size_t(members.first+m)]){same=false;break;}}
        if(same){if(found!=local::none)return fail(err,errc::invalid_graph,id,"live seam required clade is ambiguous");found=id;}}
      if(found==local::none)return fail(err,errc::invalid_graph,0,"live seam required clade is absent");
      return put(found);};
    if(!protect(s.model.primary))return false;
    for(const auto members:s.model.protected_members)if(!protect(members))return false;
    for(const auto& row:s.model.ports)if(row.role==rs_conditional_port_role::mandatory&&!protect(row.members))return false;
    spec.required=protection.data();spec.required_count=protection.size();
    local::metrics copied{};bool cloned{};
    if(spec.whole_envelope){cloned=local::factor_whole_envelope(s.model,s.carrier(),staged,*s.budgets.scratch,remaining(),copied,err);
      changed=!local::has_whole_envelope(s.model);report.whole_envelope=true;}
    else cloned=local::copy(staged,s.model,remaining(),copied,err);
    if(!absorb(copied.work,report.staging_work,copied.cancelled)||!cloned)return false;
    uint64_t reserve{};local::metrics headroom{};
    const bool planned=local::staging_headroom(s.carrier(),staged,s.cursor,envelope->clade.count,protection.size(),*s.budgets.scratch,
      remaining(),reserve,headroom,err,requested.search.retain);
    if(!absorb(headroom.work,report.preparation_work,headroom.cancelled)||!planned)return false;
    auto numerical=requested.search;numerical.kernel=remaining(reserve);numerical.max_candidates=candidates;
    if(!numerical.kernel.work.max_work)return fail(err,errc::resource_limit,reserve,"live seam needs finite publication headroom");
    rs_scaffold_nni nni;rs_scaffold_spr spr;
    if(requested.rooted_spr){rs_scaffold_spr_metrics measured{};searched=spr.initialize(s.carrier(),spec,
      {s.budgets.local_owner,s.budgets.context,s.budgets.scratch},numerical,measured,err);report.scaffold=measured.search;report.spr=measured.spr;}
    else {const rs_scaffold_nni_limits policy{numerical.kernel,numerical.max_atoms,numerical.max_neighborhoods,numerical.max_candidates,numerical.retain};
      searched=nni.initialize(s.carrier(),spec,{s.budgets.local_owner,s.budgets.context,s.budgets.scratch},policy,report.scaffold,err);}
    if(!absorb(report.scaffold.work,report.search_work,report.scaffold.cancelled)||!searched)return false;
    // A retained bounded search prefix has its own stop_error; staging is a
    // separate transaction and does not treat a resource cap as invalidity.
    err={};
    struct binding {const decltype(remaining)& limits;const decltype(absorb)& charge;rs_local_seam_round_metrics& metrics;};
    binding bound{remaining,absorb,report};const local::endpoint_stage_control stage_control{&bound,
      [](void* p) noexcept{return static_cast<binding*>(p)->limits(0);},
      [](void* p,uint64_t cost,bool cancelled) noexcept {auto& b=*static_cast<binding*>(p);return b.charge(cost,b.metrics.staging_work,cancelled);},nullptr};
    uint64_t best=local::none,best_total=s.verification.score;
    const auto endpoint=[&](uint64_t index,rs_scaffold_nni_endpoint& out) noexcept {return requested.rooted_spr?spr.endpoint(index,out,err):nni.endpoint(index,out,err);};
    for(uint64_t i=0;i<report.scaffold.retained;++i){rs_scaffold_nni_endpoint view{};if(!endpoint(i,view))return false;
      if(view.total<best_total){best=i;best_total=view.total;}
      local::endpoint local_tree{*s.budgets.controller};uint64_t cost{};bool cancelled{};
      const bool assigned=local_tree.assign({view.words,view.word_count},{view.members,view.member_count},view.total,view.ua,remaining(),cost,cancelled,err);
      if(!absorb(cost,report.staging_work,cancelled)||!assigned)return false;
      local::values merged{*s.budgets.domain};buffer<uint64_t> changed_ports{*s.budgets.scratch,true};bool outside{};local::endpoint_stage_metrics measured{};
      if(!local::stage_endpoint(staged,s.carrier(),spec.envelope,local_tree,merged,*s.budgets.scratch,changed_ports,outside,stage_control,measured,err))return false;
      if(outside)return fail(err,errc::unsupported,spec.envelope,"live seam cannot replace the fixed outside grammar");
      if(!changed_ports.empty()){
        if(!add(report.new_contexts,measured.new_contexts,err)||!add(report.retired_ports,measured.retired_ports,err)||
           !add(report.retired_contexts,measured.retired_contexts,err))return false;
        rs_local_domain_access::exchange_values(staged,merged);changed=true;}
    }
    adopted=best!=local::none;
    if(adopted){rs_scaffold_nni_endpoint view{};if(!endpoint(best,view))return false;
      local::endpoint local_tree{*s.budgets.controller};uint64_t cost{};bool cancelled{};
      const bool assigned=local_tree.assign({view.words,view.word_count},{view.members,view.member_count},view.total,view.ua,remaining(),cost,cancelled,err);
      if(!absorb(cost,report.staging_work,cancelled)||!assigned)return false;
      auto output=s.output;output.memory=target_memory;rs_joint_metrics emitted{};cost=0;
      const bool materialized=rs_local_scaffold_access::materialize(s.carrier(),spec.envelope,local_tree,s.carriers[target],output,
        *s.budgets.scratch,remaining(),cost,cancelled,emitted,err);
      if(!absorb(cost,report.staging_work,cancelled)||!materialized||!score(s.carriers[target],report.winner))return false;
      if(report.winner.score!=view.total||report.winner.ua_score!=view.ua||view.total>=s.verification.score)return fail(err,errc::invalid_graph,0,"live seam whole winner differs from exact contextual objective");
      local::values identity{*s.budgets.domain},rebased{*s.budgets.domain};local::metrics extracted{},rebase{};
      const bool identified=local::identity_from_carrier(staged,s.carriers[target],identity,*s.budgets.scratch,remaining(),extracted,err);
      if(!absorb(extracted.work,report.staging_work,extracted.cancelled)||!identified)return false;
      uint64_t ports{},contexts{};
      const bool refreshed=local::rebase(staged,identity,rebased,*s.budgets.scratch,remaining(),rebase,ports,contexts,err);
      if(!absorb(rebase.work,report.staging_work,rebase.cancelled)||!refreshed||
         !add(report.retired_ports,ports,err)||!add(report.retired_contexts,contexts,err))return false;
      rs_local_domain_access::exchange_values(staged,rebased);changed=true;
    }
    if(!checked_add(after_retired_ports,report.retired_ports,after_retired_ports)||
       !checked_add(after_retired_contexts,report.retired_contexts,after_retired_contexts))
      return fail(err,errc::overflow,0,"live seam retired metadata overflows");
    if(changed){local::metrics compatible{};const bool valid=local::validate_epoch_model(staged,s.cursor,remaining(),compatible,err);
      if(!absorb(compatible.work,report.staging_work,compatible.cancelled)||!valid)return false;
      rs_conditional_chart_update_metrics measured{};const bool built=control::initialize_local(compiled,adopted?s.carriers[target]:s.carrier(),staged,
        *s.budgets.domain,*s.budgets.scratch,remaining(),measured,err,&s.language);
      if(!absorb(measured.update.work,report.staging_work,measured.update.cancelled)||!built)return false;}
    const auto& selected=adopted?s.carriers[target]:s.carrier();
    const auto total=adopted?report.winner.score:s.verification.score,ua=adopted?report.winner.ua_score:s.verification.ua_score;
    if(!score(selected,report.round)||report.round.score!=total||report.round.ua_score!=ua)return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"live seam round whole verification differs");
    const rs_fold* roots[]{&selected};buffer<local::backing_record> owners{*s.budgets.scratch,true};uint64_t cost{};bool cancelled{};
    const bool observed=rs_locus_trajectory_detail::access::observe_backings(roots,1,*s.budgets.scratch,owners,remaining(),cost,cancelled,err);
    if(!absorb(cost,report.staging_work,cancelled)||!observed)return false;
    backings=0;
    for(const auto& owner:owners){if(!take()||!add(backings,uint64_t(owner.topology_bearing),err))return false;}
    if(!score(selected,report.final)||report.final.score!=total||report.final.ua_score!=ua)return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"live seam final whole verification differs");
    return take(0);
  }();
  bool publish=done&&!linked.stop_requested();report.cancelled|=linked.stop_requested();
  uint64_t acquisition_trials{};
  const bool counted=checked_add(s.refinement.acquisition_trials,report.scaffold.candidates,acquisition_trials)&&report.scaffold.candidates<=available;
  if(!counted){
    publish=false;fail(err,errc::overflow,0,"live seam objective journal exceeds held joint ceiling");}
  if(!s.cursor.absorb(local::work_role::acquisition,terminal,err))publish=false;
  else {++report.control_work;if(counted){s.refinement.acquisition_trials=acquisition_trials;s.budgets.controller->note_copy(sizeof(uint64_t));}}
  for(unsigned i=0;i<8;++i){const auto now=providers[i]->tracked_copy_bytes();
    if(now<before_copy[i]||!add(report.copy_bytes,now-before_copy[i],err))publish=false;}
  if(report.copy_bytes>__UINT64_MAX__-s.progress.copy_bytes){publish=false;fail(err,errc::overflow,0,"live seam cumulative copies overflow");}
  if(publish){
    if(changed){control::exchange(s.language,compiled);rs_local_domain_access::exchange_values(s.model,staged);}
    if(adopted)s.active=target;
    s.verification=report.final;s.progress.whole_backings=backings;s.progress.retired_ports=after_retired_ports;s.progress.retired_contexts=after_retired_contexts;
    s.progress.copy_bytes+=report.copy_bytes;s.progress.published=changed;report.adopted=adopted;report.published=changed;
    // Retention and descent update slot0 only on strict lower TOTAL in the
    // same traversal order; equal alternatives cannot displace current0.
    // Thus its completed plateau also belongs to the published best key.
    report.completed=report.placement_terminal=report.scaffold.completed&&report.scaffold.plateau;
    report.stop=report.placement_terminal?rs_local_seam_round_stop::placement_terminal:
      report.scaffold.candidates>=candidates?rs_local_seam_round_stop::candidate_limit:
      report.scaffold.neighborhoods>=requested.search.max_neighborhoods?rs_local_seam_round_stop::neighborhood_limit:rs_local_seam_round_stop::work_limit;
  }else {report.stop=report.cancelled?rs_local_seam_round_stop::cancelled:err.code==errc::resource_limit?rs_local_seam_round_stop::work_limit:rs_local_seam_round_stop::invalid;}
  compiled.reset();clear_fold(s.carriers[1-s.active]);
  // Retire displaced values before exposing provider occupancy.
  staged.~values();::new(static_cast<void*>(&staged)) local::values{*s.budgets.domain};
  report.work=s.cursor.acquisition.spent-entry;expose();
  if(report.placement_terminal)return rs_scaffold_outcome::complete;
  if(publish||report.cancelled||err.code==errc::resource_limit)return rs_scaffold_outcome::retained_incomplete;
  return rs_scaffold_outcome::unavailable;
}
} // namespace ogi_phylo
