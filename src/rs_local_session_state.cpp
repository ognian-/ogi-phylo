#include "rs_local_session_internal.hpp"
#include "rs_local_contributor_epoch.hpp"
#include "rs_local_experiment_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
bool finite(uint64_t n) noexcept {return n&&n!=none;}
bool kernel_valid(const rs_context_limits& k) noexcept {
  return finite(k.work.max_work)&&k.work.max_work<=600000000000ULL&&finite(k.max_classes)&&k.tile_classes&&k.tile_classes<=64;
}
void clear_stops(rs_local_session_limits& p) noexcept {
  p.kernel.cancellation={};p.local.kernel.cancellation={};p.ordinary.kernel.cancellation={};
  p.repartition.kernel.cancellation={};p.repartition.enrichment.kernel.cancellation={};
  p.repartition.rich_child.kernel.cancellation={};
  p.seam.search.kernel.cancellation={};p.tuples.kernel.cancellation={};p.family.family.kernel.cancellation={};
  p.rich.kernel.cancellation={};
}
template<class T> void exchange(T& a,T& b) noexcept {auto old=a;a=b;b=old;}
struct stream {
  codec io;meter& work;error& err;
  bool number(uint64_t& n) noexcept {
    auto encoded=n;
    if(!work.take()||!io.number(io.context,encoded))return err.code!=errc::none?false:
      fail(err,io.reading?errc::malformed:errc::io,0,"local session transport failed");
    if(io.reading)n=encoded;
    return true;
  }
  bool flag(bool& b) noexcept {
    uint64_t n=b;if(!number(n))return false;
    if(n>1)return fail(err,errc::malformed,n,"local session flag is invalid");
    b=n!=0;return true;
  }
  template<class T> bool tag(T& value,T last) noexcept {
    auto n=uint64_t(value);if(!number(n))return false;
    if(n>uint64_t(last))return fail(err,errc::malformed,n,"local session enum is invalid");
    value=T(n);return true;
  }
  bool kernel(rs_context_limits& k) noexcept {
    return number(k.work.max_work)&&number(k.max_classes)&&number(k.tile_classes);
  }
  bool prepared(rs_local_prepared_limits& p) noexcept {
    return kernel(p.kernel)&&number(p.max_neighborhoods)&&number(p.max_spr_escapes)&&number(p.retain)&&
      tag(p.spr_policy,rs_local_prepared_spr_policy::first_improving_cut);
  }
  bool ordinary(rs_local_enrichment_limits& p) noexcept {
    auto& f=p.ordinary;auto& c=p.cumulative;
    return kernel(p.kernel)&&number(f.tile_sites)&&number(f.max_active_sites)&&number(f.max_node_site_work)&&
      tag(f.genome_access,fitch_genome_access::stream_bulk)&&tag(f.emission,fitch_emission::transition_journal)&&
      number(f.max_journal_entries)&&number(f.support_cache_rows)&&tag(f.trial_scoring,fitch_trial_scoring::dense_control)&&
      flag(f.source_removal_reuse)&&flag(f.direct_sparse_build)&&flag(f.numeric_source_removal)&&
      number(f.numeric_source_records)&&number(f.numeric_source_bytes)&&number(f.numeric_source_work)&&
      number(c.max_rounds)&&number(c.max_objectives)&&number(c.max_cells)&&number(c.max_retained)&&
      number(p.radius)&&number(p.pair_cap)&&number(p.neutral)&&number(p.improving)&&
      tag(p.proposal_policy,rs_local_enrichment_proposal_policy::source_best);
  }
  bool policy(rs_local_session_limits& p,bool with_quota) noexcept {
    auto& r=p.repartition;auto& s=p.seam.search;auto& t=p.tuples;auto& f=p.family;
    if(!with_quota)r.max_trials=0;
    return kernel(p.kernel)&&prepared(p.local)&&ordinary(p.ordinary)&&kernel(r.kernel)&&prepared(r.enrichment)&&
      number(r.minimum_child_residual)&&number(r.max_enrichment_rounds)&&number(r.starts)&&number(r.perturbation_depth)&&
      number(r.max_quanta)&&number(r.spr_cuts)&&(!with_quota||number(r.max_trials))&&kernel(s.kernel)&&number(s.max_atoms)&&number(s.max_neighborhoods)&&
      number(s.max_candidates)&&number(s.retain)&&flag(p.seam.rooted_spr)&&kernel(t.kernel)&&number(t.pool_per_port)&&
      number(t.max_sweeps)&&number(t.max_candidates)&&flag(t.optimal_pools)&&number(t.pool.max_words_per_port)&&
      number(t.pool.retain_per_port)&&number(t.pool.max_displays)&&kernel(f.family.kernel)&&number(f.family.max_sources)&&
      number(f.family.max_options)&&number(f.family.max_derivations)&&number(f.max_prefixes)&&number(f.max_extra_witnesses)&&
      number(p.max_trials)&&number(p.starts)&&number(p.perturbation_depth)&&number(p.max_enrichment_passes)&&
      number(p.max_part_rounds)&&number(p.max_quanta)&&number(p.spr_cuts)&&number(p.seed)&&
      flag(p.repartition_enabled)&&flag(p.seams_enabled)&&flag(p.joint_search);
  }
  bool rich_policy(rs_local_session_limits& p) noexcept {
    auto& r=p.rich;
    return tag(p.full_line_language,rs_local_full_line_language::induced_rich)&&kernel(r.kernel)&&
      number(r.max_nodes)&&number(r.max_edges)&&number(r.max_prefixes)&&number(r.max_objectives);
  }
  bool split_policy(rs_local_session_limits& p) noexcept {
    auto& r=p.repartition;auto& c=r.rich_child;
    return tag(r.family,rs_local_repartition_family::rich_children)&&kernel(c.kernel)&&
      number(c.max_nodes)&&number(c.max_edges)&&number(c.max_prefixes)&&number(c.max_objectives);
  }
  bool rich_progress(rs_local_session_metrics& p) noexcept {
    auto& r=p.rich;
    uint64_t* fields[]{&p.rich_queries,&p.rich_completed,&p.rich_censors,&p.rich_publications,&p.rich_adoptions,
      &p.rich_work,&p.rich_objectives,&r.part_key,&r.input_revision,&r.result_revision,&r.work,&r.objectives,
      &r.prefixes,&r.new_contexts,&r.before_total,&r.candidate_total,&r.after_total};
    for(auto* n:fields)if(!number(*n))return false;
    return tag(r.stop,rs_local_session_rich_stop::round_limit)&&flag(r.attempted)&&flag(r.finished)&&
      flag(r.completed)&&flag(r.optimal)&&flag(r.candidate_available)&&flag(r.published)&&flag(r.adopted)&&
      flag(r.refuted)&&flag(r.censored);
  }
  bool split_progress(rs_local_session_metrics& p) noexcept {
    auto& r=p.split;
    if(!tag(r.family,rs_local_repartition_family::rich_children))return false;
    uint64_t* fields[]{&p.split_queries,&p.split_completed,&p.split_censors,&p.split_publications,
      &p.split_work,&p.split_trials,&p.split_copy_bytes,&r.parent_key,&r.input_revision,&r.result_revision,
      &r.work,&r.trials,&r.copy_bytes,&r.rich_child_work,&r.rich_child_objectives};
    for(auto* n:fields)if(!number(*n))return false;
    for(unsigned i=0;i<2;++i)
      if(!number(r.child_members[i])||!number(r.child_restriction_nodes[i])||!number(r.child_restriction_edges[i])||
         !number(r.child_import_nodes[i])||!number(r.child_import_edges[i])||!number(r.child_import_work[i])||
         !number(r.child_import_copy_bytes[i]))return false;
    if(!tag(r.stop,rs_local_repartition_stop::invalid)||!flag(r.attempted)||!flag(r.completed)||
       !flag(r.published)||!flag(r.censored))return false;
    for(unsigned i=0;i<2;++i)
      if(!flag(r.child_closed[i])||!flag(r.child_restriction_completed[i])||!flag(r.child_import_completed[i]))return false;
    return true;
  }
  bool whole_progress(rs_local_session_metrics& p) noexcept {
    auto& r=p.whole;
    uint64_t* fields[]{&p.whole_queries,&p.whole_completed,&p.whole_censors,&p.whole_adoptions,&p.whole_work,&p.whole_objectives,
      &r.input_revision,&r.result_revision,&r.members,&r.nodes,&r.edges,&r.work,&r.objectives,&r.prefixes,
      &r.before_total,&r.candidate_total,&r.after_total};
    for(auto* n:fields)if(!number(*n))return false;
    return tag(r.stop,rs_local_session_rich_stop::round_limit)&&flag(r.attempted)&&flag(r.finished)&&flag(r.completed)&&
      flag(r.optimal)&&flag(r.candidate_available)&&flag(r.adopted)&&flag(r.censored);
  }
  bool progress(rs_local_session_metrics& p) noexcept {
    if(!tag(p.phase,rs_local_session_phase::stopped)||!tag(p.stop,rs_local_session_stop::invalid))return false;
    uint64_t* fields[]{&p.input_revision,&p.revision,&p.next_part,&p.next_start,&p.parts,&p.steps,
      &p.work_limit,&p.work,&p.trial_limit,&p.trials,&p.control_work,&p.copy_bytes,&p.enrichment_passes,
      &p.part_rounds,&p.attempts,&p.parts_visited,&p.retired_parts,&p.new_contexts,&p.adoptions,&p.splits,
      &p.seam_rounds,&p.pool_sweeps,&p.family_queries};
    for(auto* n:fields)if(!number(*n))return false;
    return flag(p.active)&&flag(p.completed)&&flag(p.retained)&&flag(p.enriched)&&flag(p.repartition_complete)&&
      flag(p.placement_terminal)&&flag(p.pool_one_away_terminal)&&flag(p.parts_terminal)&&flag(p.identity_verified);
  }
  bool finish() noexcept {
    return work.take(0)&&(io.complete(io.context)||
      (err.code!=errc::none?false:fail(err,io.reading?errc::malformed:errc::io,0,"local session payload did not end exactly")));
  }
};
bool add(uint64_t& n,uint64_t v,error& err) noexcept {
  return checked_add(n,v,n)||fail(err,errc::overflow,0,"local session accounting overflows");
}
bool no_rich_summary(const rs_local_session_rich_metrics& r) noexcept {
  return r.part_key==none&&!r.input_revision&&!r.result_revision&&!r.work&&!r.objectives&&!r.prefixes&&!r.new_contexts&&
    !r.before_total&&!r.candidate_total&&!r.after_total&&r.stop==rs_local_session_rich_stop::none&&
    !r.attempted&&!r.finished&&!r.completed&&!r.optimal&&!r.candidate_available&&!r.published&&!r.adopted&&!r.refuted&&!r.censored;
}
bool no_rich_progress(const rs_local_session_metrics& p) noexcept {
  return !p.rich_queries&&!p.rich_completed&&!p.rich_censors&&!p.rich_publications&&!p.rich_adoptions&&
    !p.rich_work&&!p.rich_objectives&&no_rich_summary(p.rich);
}
bool no_split_summary(const rs_local_session_split_metrics& r) noexcept {
  if(r.family!=rs_local_repartition_family::current_tree||r.parent_key!=none||r.input_revision||r.result_revision||
     r.work||r.trials||r.copy_bytes||r.rich_child_work||r.rich_child_objectives||
     r.stop!=rs_local_repartition_stop::none||r.attempted||r.completed||r.published||r.censored)return false;
  for(unsigned i=0;i<2;++i)
    if(r.child_members[i]||r.child_restriction_nodes[i]||r.child_restriction_edges[i]||r.child_import_nodes[i]||
       r.child_import_edges[i]||r.child_import_work[i]||r.child_import_copy_bytes[i]||r.child_closed[i]||
       r.child_restriction_completed[i]||r.child_import_completed[i])return false;
  return true;
}
bool no_split_progress(const rs_local_session_metrics& p) noexcept {
  return !p.split_queries&&!p.split_completed&&!p.split_censors&&!p.split_publications&&
    !p.split_work&&!p.split_trials&&!p.split_copy_bytes&&no_split_summary(p.split);
}
bool no_whole_summary(const rs_local_session_whole_metrics& r) noexcept {
  return !r.input_revision&&!r.result_revision&&!r.members&&!r.nodes&&!r.edges&&!r.work&&!r.objectives&&!r.prefixes&&
    !r.before_total&&!r.candidate_total&&!r.after_total&&r.stop==rs_local_session_rich_stop::none&&
    !r.attempted&&!r.finished&&!r.completed&&!r.optimal&&!r.candidate_available&&!r.adopted&&!r.censored;
}
bool no_whole_progress(const rs_local_session_metrics& p) noexcept {
  return !p.whole_queries&&!p.whole_completed&&!p.whole_censors&&!p.whole_adoptions&&
    !p.whole_work&&!p.whole_objectives&&no_whole_summary(p.whole);
}
bool refutation_stop(rs_local_session_rich_stop stop) noexcept {
  return stop==rs_local_session_rich_stop::complete||stop==rs_local_session_rich_stop::no_endpoint;
}
bool rich_enabled(const rs_local_session_limits& o) noexcept {
  return o.profile==rs_local_session_profile::full_line&&o.full_line_language==rs_local_full_line_language::induced_rich;
}
bool present_key(const values& model,const epoch& e,uint64_t key,meter& work,bool& present) noexcept {
  present=false;const auto wanted=e.part_keys[size_t(key)];
  if(!valid_range(wanted,e.part_members.size()))return fail(work.err,errc::invalid_graph,key,"session rich epoch members are invalid");
  for(const auto& port:model.ports){
    if(!work.take())return false;
    if(port.members.count!=wanted.count)continue;
    if(!valid_range(port.members,model.members.size()))return fail(work.err,errc::invalid_graph,key,"session rich PLAN members are invalid");
    bool same=true;
    for(uint64_t i=0;i<wanted.count;++i){
      if(!work.take())return false;
      if(model.members[size_t(port.members.first+i)]!=e.part_members[size_t(wanted.first+i)]){same=false;break;}
    }
    if(same){
      if(present||uint8_t(port.role)!=e.part_roles[size_t(key)])
        return fail(work.err,errc::invalid_graph,key,"session rich live epoch identity is ambiguous");
      present=true;
    }
  }
  return true;
}
}

bool valid_session_policy(const rs_local_session_limits& p,error& err) noexcept {
  const auto prep=[](const rs_local_prepared_limits& x) noexcept {
    return kernel_valid(x.kernel)&&x.max_neighborhoods&&x.max_neighborhoods<=512&&x.max_spr_escapes<=128&&x.retain&&x.retain<=16&&
      uint64_t(x.spr_policy)<=uint64_t(rs_local_prepared_spr_policy::first_improving_cut);
  };
  const auto& o=p.ordinary;const auto& f=o.ordinary;const auto& r=p.repartition;
  const auto& s=p.seam.search;const auto& t=p.tuples;const auto& a=p.family;
  uint64_t chain_bound{};
  const bool bounded=checked_mul(p.max_enrichment_passes,p.starts,chain_bound)&&
    checked_mul(chain_bound,p.max_part_rounds,chain_bound);
  const bool good=kernel_valid(p.kernel)&&prep(p.local)&&kernel_valid(o.kernel)&&
    finite(f.tile_sites)&&finite(f.max_active_sites)&&finite(f.max_node_site_work)&&
    uint64_t(f.genome_access)<=uint64_t(fitch_genome_access::stream_bulk)&&
    uint64_t(f.emission)<=uint64_t(fitch_emission::transition_journal)&&finite(f.max_journal_entries)&&f.support_cache_rows<=16&&
    uint64_t(f.trial_scoring)<=uint64_t(fitch_trial_scoring::dense_control)&&
    finite(f.numeric_source_records)&&finite(f.numeric_source_bytes)&&finite(f.numeric_source_work)&&
    finite(o.cumulative.max_rounds)&&finite(o.cumulative.max_objectives)&&finite(o.cumulative.max_cells)&&
    finite(o.cumulative.max_retained)&&finite(o.radius)&&finite(o.pair_cap)&&o.neutral!=none&&o.improving!=none&&
    uint64_t(o.proposal_policy)<=uint64_t(rs_local_enrichment_proposal_policy::source_best)&&
    kernel_valid(r.kernel)&&prep(r.enrichment)&&finite(r.minimum_child_residual)&&finite(r.max_enrichment_rounds)&&
    r.starts&&r.starts<=8&&((r.starts==1&&!r.perturbation_depth)||(r.starts>1&&r.perturbation_depth&&r.perturbation_depth<=64))&&
    r.max_quanta&&r.max_quanta<=4096&&r.spr_cuts&&r.spr_cuts<=100000&&r.max_trials!=none&&
    uint64_t(r.family)<=uint64_t(rs_local_repartition_family::rich_children)&&kernel_valid(r.rich_child.kernel)&&
    finite(r.rich_child.max_nodes)&&finite(r.rich_child.max_edges)&&finite(r.rich_child.max_prefixes)&&finite(r.rich_child.max_objectives)&&
    kernel_valid(s.kernel)&&s.max_atoms>=2&&s.max_atoms!=none&&s.max_neighborhoods&&s.max_neighborhoods<=64&&
    s.max_candidates&&s.max_candidates<=1000000&&s.retain&&s.retain<=8&&
    kernel_valid(t.kernel)&&((t.optimal_pools&&!t.pool_per_port)||finite(t.pool_per_port))&&finite(t.max_sweeps)&&finite(t.max_candidates)&&
    finite(t.pool.max_words_per_port)&&finite(t.pool.retain_per_port)&&finite(t.pool.max_displays)&&
    kernel_valid(a.family.kernel)&&a.family.max_sources&&a.family.max_sources<=64&&a.family.max_options&&a.family.max_options<=64&&
    a.family.max_derivations&&a.family.max_derivations<=100000&&finite(a.max_prefixes)&&finite(a.max_extra_witnesses)&&
    finite(p.max_trials)&&p.starts&&p.starts<=8&&
    ((p.starts==1&&!p.perturbation_depth)||(p.starts>1&&p.perturbation_depth&&p.perturbation_depth<=64))&&
    uint64_t(p.profile)<=uint64_t(rs_local_session_profile::full_line)&&
    uint64_t(p.full_line_language)<=uint64_t(rs_local_full_line_language::induced_rich)&&
    kernel_valid(p.rich.kernel)&&finite(p.rich.max_nodes)&&finite(p.rich.max_edges)&&
    finite(p.rich.max_prefixes)&&finite(p.rich.max_objectives)&&
    p.loci_per_round&&p.loci_per_round<=8&&p.locus_min_leaves>=3&&p.locus_min_leaves<=p.locus_max_leaves&&
    p.locus_max_leaves<=1300&&finite(p.max_enrichment_passes)&&p.max_part_rounds&&p.max_part_rounds<=4&&p.max_quanta&&p.max_quanta<=4096&&
    p.spr_cuts&&p.spr_cuts<=100000;
  return (good&&bounded)||fail(err,errc::invalid_graph,0,"local session fixed policy is invalid");
}

void clear_session(session_cursor& s) noexcept {
  s.progress={};s.tasks=buffer<session_task>{s.memory,true};
  s.used_loci=buffer<session_locus>{s.memory,true};s.used_members=buffer<uint64_t>{s.memory,true};s.line_rng=0;
  s.work_entry=s.trial_entry=s.pass_revision=s.pass_visits=s.split_end=s.enrichment_pass=s.cycle=0;
  s.task_work_entry=s.task_trial_entry=0;
  s.initialized=s.pass_growth=s.pass_gain=s.pass_incomplete=s.cycle_changed=s.censored=false;
}
void exchange_session(session_cursor& a,session_cursor& b) noexcept {
  if(!a.initialized&&!b.initialized&&a.tasks.empty()&&b.tasks.empty()&&a.used_loci.empty()&&b.used_loci.empty()&&a.used_members.empty()&&b.used_members.empty())return;
  exchange(a.progress,b.progress);exchange(a.line_rng,b.line_rng);
  auto loci=static_cast<buffer<session_locus>&&>(a.used_loci);a.used_loci=static_cast<buffer<session_locus>&&>(b.used_loci);b.used_loci=static_cast<buffer<session_locus>&&>(loci);
  auto members=static_cast<buffer<uint64_t>&&>(a.used_members);a.used_members=static_cast<buffer<uint64_t>&&>(b.used_members);b.used_members=static_cast<buffer<uint64_t>&&>(members);exchange(a.work_entry,b.work_entry);exchange(a.trial_entry,b.trial_entry);
  exchange(a.pass_revision,b.pass_revision);exchange(a.pass_visits,b.pass_visits);exchange(a.split_end,b.split_end);
  exchange(a.enrichment_pass,b.enrichment_pass);exchange(a.cycle,b.cycle);
  exchange(a.task_work_entry,b.task_work_entry);exchange(a.task_trial_entry,b.task_trial_entry);
  exchange(a.initialized,b.initialized);exchange(a.pass_growth,b.pass_growth);exchange(a.pass_gain,b.pass_gain);
  exchange(a.pass_incomplete,b.pass_incomplete);exchange(a.cycle_changed,b.cycle_changed);exchange(a.censored,b.censored);
  auto tasks=static_cast<buffer<session_task>&&>(a.tasks);a.tasks=static_cast<buffer<session_task>&&>(b.tasks);
  b.tasks=static_cast<buffer<session_task>&&>(tasks);
}
bool copy_session(session_cursor& out,const session_cursor& source,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};
  if(&out==&source||out.initialized||!out.tasks.empty()||!out.used_loci.empty()||!out.used_members.empty()||out.line_rng)return fail(err,errc::invalid_graph,0,"local session copy needs a fresh destination");
  meter work{limits,report.work,report.cancelled,err};if(!work.take(0))return false;
  if(!source.initialized){
    if(!source.tasks.empty()||!source.used_loci.empty()||!source.used_members.empty()||source.line_rng)return fail(err,errc::invalid_graph,0,"inactive local session has tasks");
    report.completed=true;return true;
  }
  session_cursor staged{out.memory};
  if(!work.take()||!staged.tasks.resize(source.tasks.size(),err))return false;
  if(!work.take())return false;
  staged.progress=source.progress;staged.progress.domain={};clear_stops(staged.progress.operation);
  staged.work_entry=source.work_entry;staged.trial_entry=source.trial_entry;staged.pass_revision=source.pass_revision;
  staged.pass_visits=source.pass_visits;staged.split_end=source.split_end;staged.enrichment_pass=source.enrichment_pass;
  staged.cycle=source.cycle;staged.task_work_entry=source.task_work_entry;staged.task_trial_entry=source.task_trial_entry;
  staged.line_rng=source.line_rng;
  staged.initialized=source.initialized;staged.pass_growth=source.pass_growth;staged.pass_gain=source.pass_gain;
  staged.pass_incomplete=source.pass_incomplete;staged.cycle_changed=source.cycle_changed;staged.censored=source.censored;
  constexpr uint64_t scalar_bytes=sizeof(rs_local_session_metrics)+10*sizeof(uint64_t)+6*sizeof(bool);
  out.memory.note_copy(scalar_bytes);
  if(!add(report.copy_bytes,scalar_bytes,err))return false;
  if(!work.take(2)||!staged.used_loci.reserve(source.used_loci.size(),err)||!staged.used_members.reserve(source.used_members.size(),err))return false;
  for(const auto& row:source.used_loci){if(!work.take()||!staged.used_loci.push(row,err))return false;out.memory.note_copy(sizeof(row));if(!add(report.copy_bytes,sizeof(row),err))return false;}
  for(const auto member:source.used_members){if(!work.take()||!staged.used_members.push(member,err))return false;out.memory.note_copy(sizeof(member));if(!add(report.copy_bytes,sizeof(member),err))return false;}
  for(size_t i=0;i<source.tasks.size();++i){
    if(!work.take())return false;
    staged.tasks[i]=source.tasks[i];out.memory.note_copy(sizeof(session_task));
    if(!add(report.copy_bytes,sizeof(session_task),err))return false;
  }
  if(!work.take(0))return false;
  exchange_session(out,staged);report.completed=true;return true;
}
bool validate_session(const session_cursor& s,const epoch& e,const values* model,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};if(!work.take(0))return false;
  const auto& p=s.progress;const auto& o=p.operation;
  if(!s.initialized){
    if(!s.tasks.empty()||!s.used_loci.empty()||!s.used_members.empty()||s.line_rng||s.work_entry||s.trial_entry||s.pass_revision||s.pass_visits||s.split_end||s.enrichment_pass||s.cycle||
       s.task_work_entry||s.task_trial_entry||s.pass_growth||s.pass_gain||s.pass_incomplete||s.cycle_changed||s.censored||
       p.input_revision||p.revision||p.parts||p.steps||p.work_limit||p.work||p.trial_limit||p.trials||p.active||p.completed)
      return fail(err,errc::invalid_graph,0,"inactive local session has hidden scheduling state");
    if(!no_rich_progress(p))return fail(err,errc::invalid_graph,0,"inactive local session has rich evidence");
    if(!no_split_progress(p))return fail(err,errc::invalid_graph,0,"inactive local session has split evidence");
    if(!no_whole_progress(p))return fail(err,errc::invalid_graph,0,"inactive local session has whole-language evidence");
    report.completed=true;return true;
  }
  if(!work.take()||!valid_session_policy(o,err))return false;
  const auto ceiling=experiment_joint_ceiling(e.policy);uint64_t visits{},end{},passes{},chains{};
  if(!p.input_revision||p.revision<p.input_revision||s.tasks.size()>e.part_keys.size()||p.parts!=s.tasks.size()||
     p.next_part>s.tasks.size()||p.next_start>o.starts||!checked_mul(s.tasks.size(),o.starts,visits)||s.pass_visits>visits||
     s.split_end>e.part_keys.size()||s.enrichment_pass>o.max_enrichment_passes||s.cycle>o.max_part_rounds||
     !checked_mul(o.max_enrichment_passes,o.max_part_rounds,passes)||p.enrichment_passes>passes||
     !checked_mul(passes,o.starts,chains)||
     !p.work_limit||p.work_limit>o.kernel.work.max_work||!p.trial_limit||p.trial_limit>o.max_trials||
     s.work_entry>e.acquisition.spent||p.work>e.acquisition.spent-s.work_entry||p.work>p.work_limit||
     !checked_add(s.work_entry,p.work_limit,end)||end>e.acquisition.limit||
     !checked_add(s.trial_entry,p.trial_limit,end)||end>ceiling||p.trials>p.trial_limit||
     s.task_work_entry>e.acquisition.spent||s.task_trial_entry>ceiling||
     p.control_work>e.acquisition.spent-s.work_entry||
     uint64_t(p.phase)>uint64_t(rs_local_session_phase::stopped)||p.phase==rs_local_session_phase::none||
     uint64_t(p.stop)>uint64_t(rs_local_session_stop::invalid)||
     (p.completed&&(p.phase!=rs_local_session_phase::complete||s.censored))||
     (model&&(p.revision>model->revision||s.pass_revision>model->revision)))
    return fail(err,errc::invalid_graph,0,"local session scheduling boundary is inconsistent");
  uint64_t rich_queries{},rich_completed{},rich_censors{};
  for(size_t i=0;i<s.tasks.size();++i){
    if(!work.take())return false;
    const auto& t=s.tasks[i];
    if(t.key!=i||t.key>=e.part_roles.size()||t.attempts>p.attempts||(t.attempts&&!t.last_attempt)||t.last_attempt>p.attempts||
       t.enrichment_chains>chains||t.part_rounds>o.max_part_rounds||t.line_rounds>o.max_part_rounds||
       t.line_revision>p.revision||uint64_t(t.line_stop)>uint64_t(rs_local_line_part_stop::invalid)||
       (t.retired&&e.part_roles[i]!=uint8_t(rs_conditional_port_role::optional)))
      return fail(err,errc::invalid_graph,i,"local session task key or paid ordinal is inconsistent");
    uint64_t closed{};
    if(t.rich_queries>o.max_part_rounds||t.rich_completed>t.rich_queries||t.rich_censors>t.rich_queries||
       !checked_add(t.rich_completed,t.rich_censors,closed)||closed>t.rich_queries||
       t.rich_attempt_revision>t.rich_result_revision||t.rich_result_revision>p.revision||
       t.rich_refuted_revision>t.rich_result_revision||uint64_t(t.rich_stop)>uint64_t(rs_local_session_rich_stop::round_limit)||
       (t.rich_queries&&!t.rich_attempt_revision)||(t.rich_refuted_revision&&!t.rich_completed)||
       (t.rich_refuted_revision==p.revision&&(!t.rich_queries||t.rich_attempt_revision!=p.revision||
         t.rich_result_revision!=p.revision||!refutation_stop(t.rich_stop))))
      return fail(err,errc::invalid_graph,i,"session rich task evidence is inconsistent");
    if(!rich_enabled(o)&&(t.rich_queries||t.rich_completed||t.rich_censors||t.rich_attempt_revision||
        t.rich_result_revision||t.rich_refuted_revision||t.rich_stop!=rs_local_session_rich_stop::none))
      return fail(err,errc::invalid_graph,i,"frozen session has rich task evidence");
    if(!add(rich_queries,t.rich_queries,err)||!add(rich_completed,t.rich_completed,err)||!add(rich_censors,t.rich_censors,err))return false;
    if(rich_enabled(o)){
      bool present=!t.retired;
      // Active retirement may lag publication until the next exact rebind. A
      // staged newer model also leaves this old certificate historical until
      // its coordinator withdraws it. Only an equal-revision completion is live.
      const bool current_completion=p.completed&&model&&model->revision==p.revision;
      if(current_completion&&!present_key(*model,e,t.key,work,present))return false;
      if(current_completion&&present==t.retired)
        return fail(err,errc::invalid_graph,i,"session rich task retirement differs from current PLAN");
      const auto count=e.part_keys[i].count;
      if(p.completed&&present&&count>=2&&count<e.original_leaves&&t.rich_refuted_revision!=p.revision)
        return fail(err,errc::invalid_graph,i,"session rich completion lacks a current part refutation");
      if(p.completed&&present&&count>=2&&count<e.original_leaves&&
         (!t.terminal||t.line_revision!=p.revision||
          (p.completion==rs_local_session_completion::full_line_rich_neighborhood&&
           t.line_stop!=rs_local_line_part_stop::neighborhood_terminal)))
        return fail(err,errc::invalid_graph,i,"session rich completion lacks its line schedule proof");
    }
  }
  if((o.profile==rs_local_session_profile::scoped_controller&&(!s.used_loci.empty()||!s.used_members.empty()))||
     (p.completed&&p.completion==rs_local_session_completion::none)||
     (p.completed&&o.profile==rs_local_session_profile::scoped_controller&&p.completion!=rs_local_session_completion::scoped_schedule)||
     (p.completed&&o.profile==rs_local_session_profile::full_line&&p.completion==rs_local_session_completion::scoped_schedule)||
     p.line.fallback_completed>p.line.fallback_probes||p.fallback_completed>p.fallback_probes||
     p.collective_refutations>p.collective_probes||p.collective_censors>p.collective_probes||
     p.line.loci>o.loci_per_round||p.line.grafts>p.line.loci||p.line.strict_grafts>p.line.grafts)
    return fail(err,errc::invalid_graph,0,"session line completion or counters are inconsistent");
  uint64_t next_member{};
  if(uint64_t(p.completion)>uint64_t(rs_local_session_completion::full_line_rich_neighborhood))
    return fail(err,errc::invalid_graph,0,"session completion kind is invalid");
  const bool rich_completion=p.completion==rs_local_session_completion::full_line_rich_schedule||
    p.completion==rs_local_session_completion::full_line_rich_neighborhood;
  if((p.completed&&o.profile==rs_local_session_profile::full_line&&rich_completion!=rich_enabled(o))||
     (p.completed&&rich_enabled(o)&&(!model||model->revision==p.revision)&&s.tasks.size()!=e.part_keys.size())||
     rich_queries!=p.rich_queries||rich_completed!=p.rich_completed||rich_censors!=p.rich_censors||
     p.rich_completed>p.rich_queries||p.rich_censors>p.rich_queries||
     p.rich_publications>p.rich_queries||p.rich_adoptions>p.rich_publications||p.rich_work>p.work||p.rich_objectives>p.trials)
    return fail(err,errc::invalid_graph,0,"session rich policy, completion or paid counters are inconsistent");
  uint64_t rich_closed{};
  if(!checked_add(p.rich_completed,p.rich_censors,rich_closed)||rich_closed>p.rich_queries)
    return fail(err,errc::invalid_graph,0,"session rich completed/censored counts overlap");
  if(!rich_enabled(o)&&!no_rich_progress(p))return fail(err,errc::invalid_graph,0,"frozen session has rich progress");
  const auto& rich=p.rich;
  if(!no_rich_summary(rich)){
    if(rich.part_key>=s.tasks.size()||!rich.input_revision||rich.input_revision>rich.result_revision||
       rich.result_revision>p.revision||rich.work>p.rich_work||rich.objectives>p.rich_objectives||
       uint64_t(rich.stop)>uint64_t(rs_local_session_rich_stop::round_limit)||
       (rich.attempted&&!p.rich_queries)||(rich.finished&&!rich.attempted)||
       (rich.completed&&(!rich.finished||!rich.optimal||rich.censored))||
       (rich.published&&(!rich.finished||!rich.candidate_available))||(rich.adopted&&!rich.published)||
       (rich.refuted&&(!rich.attempted||!rich.finished||!rich.completed||!rich.optimal||rich.published||
         rich.adopted||rich.censored||rich.input_revision!=rich.result_revision||rich.before_total!=rich.after_total||
         (rich.candidate_available&&rich.candidate_total<rich.before_total)||!refutation_stop(rich.stop))))
      return fail(err,errc::invalid_graph,0,"session last rich attempt is inconsistent");
  }
  uint64_t split_closed{};
  if(!checked_add(p.split_completed,p.split_censors,split_closed)||split_closed>p.split_queries||
     p.split_publications>p.split_completed||p.split_work>p.work||p.split_trials>p.trials||p.split_copy_bytes>p.copy_bytes)
    return fail(err,errc::invalid_graph,0,"session split paid counters are inconsistent");
  const auto& split=p.split;
  if(!no_split_summary(split)){
    if(uint64_t(split.family)>uint64_t(rs_local_repartition_family::rich_children)||split.family!=o.repartition.family||
       split.parent_key>=e.part_keys.size()||!split.input_revision||split.input_revision>split.result_revision||
       split.result_revision>p.revision||split.work>p.split_work||split.trials>p.split_trials||split.copy_bytes>p.split_copy_bytes||
       split.rich_child_work>split.work||split.rich_child_objectives>split.trials||
       uint64_t(split.stop)>uint64_t(rs_local_repartition_stop::invalid)||(split.attempted&&!p.split_queries)||
       (split.completed&&(!split.attempted||split.censored))||
       (split.published&&(!split.completed||!split.child_closed[0]||!split.child_closed[1])))
      return fail(err,errc::invalid_graph,0,"session last split attempt is inconsistent");
    if(split.published&&split.family==rs_local_repartition_family::rich_children)
      for(unsigned i=0;i<2;++i)
        if(!split.child_members[i]||!split.child_restriction_completed[i]||!split.child_import_completed[i])
          return fail(err,errc::invalid_graph,i,"session completed rich child construction is inconsistent");
  }
  uint64_t whole_closed{};
  if(!checked_add(p.whole_completed,p.whole_censors,whole_closed)||whole_closed>p.whole_queries||
     p.whole_adoptions>p.whole_queries||p.whole_work>p.work||p.whole_objectives>p.trials)
    return fail(err,errc::invalid_graph,0,"session whole-language paid counters are inconsistent");
  const auto& whole=p.whole;
  if(!no_whole_summary(whole)){
    if(!whole.input_revision||whole.input_revision>whole.result_revision||whole.result_revision>p.revision||
       whole.work>p.whole_work||whole.objectives>p.whole_objectives||
       uint64_t(whole.stop)>uint64_t(rs_local_session_rich_stop::round_limit)||(whole.attempted&&!p.whole_queries)||
       (whole.finished&&!whole.attempted)||(whole.completed&&(!whole.finished||!whole.optimal||whole.censored))||
       (whole.adopted&&(!whole.finished||!whole.candidate_available||whole.after_total>=whole.before_total)))
      return fail(err,errc::invalid_graph,0,"session last whole-language attempt is inconsistent");
  }
  for(const auto& row:s.used_loci){
    if(!work.take()||row.part_key>=s.tasks.size()||!row.revision||row.revision>p.revision||row.first!=next_member||!row.count||row.count>o.locus_max_leaves||row.count<o.locus_min_leaves||row.count>=e.part_keys[size_t(row.part_key)].count||next_member>s.used_members.size()||row.count>s.used_members.size()-next_member)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"session used-locus row is invalid");
    for(uint64_t i=0;i<row.count;++i){if(!work.take())return false;const auto member=s.used_members[size_t(row.first+i)];
      if(member>=e.original_leaves||(i&&s.used_members[size_t(row.first+i-1)]>=member))return fail(err,errc::invalid_graph,i,"session used-locus members are invalid");
      const auto key=e.part_keys[size_t(row.part_key)];bool contained{};
      for(uint64_t j=0;j<key.count;++j){if(!work.take())return false;if(e.part_members[size_t(key.first+j)]==member){contained=true;break;}}
      if(!contained)return fail(err,errc::invalid_graph,i,"session used-locus member escapes its part");}
    next_member+=row.count;
  }
  if(next_member!=s.used_members.size())return fail(err,errc::invalid_graph,0,"session used-locus member tail is unused");
  report.contexts=s.tasks.size();report.completed=work.take(0);return report.completed;
}
bool session_payload(codec io,session_cursor& value,const epoch& e,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};
  if(!io.number||!io.complete||(io.reading&&!io.remaining)||
      (io.reading&&(value.initialized||!value.tasks.empty()||!value.used_loci.empty()||!value.used_members.empty()||value.line_rng)))
    return fail(err,errc::invalid_graph,0,"local session codec or private destination is invalid");
  meter work{limits,report.work,report.cancelled,err};stream wire{io,work,err};
  session_cursor staged{value.memory};auto* s=io.reading?&staged:&value;
  uint64_t version=5;if(!wire.number(version)||(version<1||version>5)||!wire.flag(s->initialized))
    return err.code!=errc::none?false:fail(err,errc::malformed,0,"local session payload version is unsupported");
  if(io.reading&&version<4)s->progress.operation.full_line_language=rs_local_full_line_language::frozen_plan;
  if(io.reading&&version<=4)s->progress.operation.repartition.family=rs_local_repartition_family::current_tree;
  if(s->initialized){
    if(!wire.policy(s->progress.operation,version>=2)||!wire.progress(s->progress))return false;
    uint64_t* fields[]{&s->work_entry,&s->trial_entry,&s->pass_revision,&s->pass_visits,&s->split_end,
      &s->enrichment_pass,&s->cycle,&s->task_work_entry,&s->task_trial_entry};
    for(auto* n:fields)if(!wire.number(*n))return false;
    if(!wire.flag(s->pass_growth)||!wire.flag(s->pass_gain)||!wire.flag(s->pass_incomplete)||
       !wire.flag(s->cycle_changed)||!wire.flag(s->censored))return false;
    uint64_t count=s->tasks.size(),bytes{};
    if(!wire.number(count)||count>e.part_keys.size()||count>__SIZE_MAX__||!checked_mul(count,8*sizeof(uint64_t),bytes))
      return err.code!=errc::none?false:fail(err,errc::malformed,count,"local session task extent is invalid");
    if(io.reading){
      if(bytes>io.remaining(io.context))return fail(err,errc::malformed,count,"local session task bank is truncated");
      if(!work.take()||!s->tasks.resize(size_t(count),err))return false;
    }
    for(size_t i=0;i<s->tasks.size();++i){auto t=s->tasks[i];
      if(!wire.number(t.key)||!wire.number(t.attempts)||!wire.number(t.last_attempt)||!wire.number(t.enrichment_chains)||
         !wire.number(t.part_rounds)||!wire.flag(t.retired)||!wire.flag(t.enriched)||!wire.flag(t.terminal))return false;
      if(io.reading){s->tasks[i]=t;value.memory.note_copy(sizeof(t));if(!add(report.copy_bytes,sizeof(t),err))return false;}
    }
  }
  if(s->initialized&&version>=3){
    auto& p=s->progress;auto& o=p.operation;auto& l=p.line;
    if(!wire.tag(o.profile,rs_local_session_profile::full_line)||!wire.number(o.loci_per_round)||
       !wire.number(o.locus_min_leaves)||!wire.number(o.locus_max_leaves)||
       !wire.tag(p.completion,version>=4?rs_local_session_completion::full_line_rich_neighborhood:
         rs_local_session_completion::full_line_neighborhood)||!wire.number(s->line_rng))return false;
    if(!valid_session_policy(o,err))return false;
    uint64_t* counters[]{&p.loci_drawn,&p.grafts,&p.collective_probes,&p.collective_refutations,&p.collective_censors,
      &p.fallback_probes,&p.fallback_completed,&l.part_key,&l.ordinal,&l.input_revision,&l.result_revision,
      &l.initial_rng,&l.next_rng,&l.before_total,&l.before_ua,&l.after_total,&l.after_ua,&l.restart0_baseline,
      &l.loci,&l.grafts,&l.strict_grafts,&l.collective_prefixes,&l.fallback_probes,&l.fallback_completed,&l.temporary_copy_bytes,&l.new_contexts};
    for(auto* n:counters)if(!wire.number(*n))return false;
    if(!wire.tag(l.collective,rs_local_line_probe_result::censored)||!wire.tag(l.stop,rs_local_line_part_stop::invalid)||
       !wire.flag(l.attempted)||!wire.flag(l.closed)||!wire.flag(l.cash_verified)||!wire.flag(l.search_censored)||
       !wire.flag(l.collective_unresolved)||!wire.flag(l.adopted))return false;
    for(auto& task:s->tasks)if(!wire.number(task.line_rounds)||!wire.number(task.line_revision)||!wire.tag(task.line_stop,rs_local_line_part_stop::invalid))return false;
    uint64_t count=s->used_loci.size(),members=s->used_members.size(),maximum{},maximum_members{};
    if(!checked_mul(s->tasks.size(),o.max_part_rounds,maximum)||!checked_mul(maximum,o.loci_per_round,maximum)||
       !checked_mul(maximum,o.locus_max_leaves,maximum_members)||!wire.number(count)||!wire.number(members)||
       count>maximum||members>maximum_members||count>__SIZE_MAX__||members>__SIZE_MAX__)
      return err.code!=errc::none?false:fail(err,errc::malformed,0,"session used-locus extent is invalid");
    if(io.reading){uint64_t bytes{},member_bytes{};
      if(!checked_mul(count,4*sizeof(uint64_t),bytes)||!checked_mul(members,sizeof(uint64_t),member_bytes)||
         !checked_add(bytes,member_bytes,bytes)||bytes>io.remaining(io.context))
        return fail(err,errc::malformed,0,"session used-locus bank is truncated");
      if(!work.take(2)||!s->used_loci.resize(size_t(count),err)||!s->used_members.resize(size_t(members),err))return false;
    }
    for(auto& row:s->used_loci){
      if(!wire.number(row.part_key)||!wire.number(row.revision)||!wire.number(row.first)||!wire.number(row.count))return false;
      if(io.reading){value.memory.note_copy(sizeof(row));if(!add(report.copy_bytes,sizeof(row),err))return false;}
    }
    for(auto& member:s->used_members){if(!wire.number(member))return false;
      if(io.reading){value.memory.note_copy(sizeof(member));if(!add(report.copy_bytes,sizeof(member),err))return false;}}
  }
  if(s->initialized&&version>=4){
    uint64_t words{},bytes{};
    if(!checked_mul(s->tasks.size(),7,words)||!checked_add(words,35,words)||!checked_mul(words,sizeof(uint64_t),bytes))
      return fail(err,errc::overflow,0,"session rich extension extent overflows");
    if(io.reading&&bytes>io.remaining(io.context))return fail(err,errc::malformed,0,"session rich extension is truncated");
    if(!wire.rich_policy(s->progress.operation)||!wire.rich_progress(s->progress))return false;
    for(auto& task:s->tasks){
      if(!wire.number(task.rich_queries)||!wire.number(task.rich_completed)||!wire.number(task.rich_censors)||
         !wire.number(task.rich_attempt_revision)||!wire.number(task.rich_result_revision)||!wire.number(task.rich_refuted_revision)||
         !wire.tag(task.rich_stop,rs_local_session_rich_stop::round_limit))return false;
      if(io.reading){value.memory.note_copy(6*sizeof(uint64_t)+sizeof(rs_local_session_rich_stop));
        if(!add(report.copy_bytes,6*sizeof(uint64_t)+sizeof(rs_local_session_rich_stop),err))return false;}
    }
  }
  if(s->initialized&&version>=5){
    constexpr uint64_t bytes=74*sizeof(uint64_t);
    if(io.reading&&bytes>io.remaining(io.context))return fail(err,errc::malformed,0,"session split policy extension is truncated");
    if(!wire.split_policy(s->progress.operation)||!wire.split_progress(s->progress)||!wire.whole_progress(s->progress))return false;
  }
  if(io.reading&&s->initialized&&version<3&&s->progress.completed)
    s->progress.completion=rs_local_session_completion::scoped_schedule;
  if(!wire.finish())return false;
  if(io.reading){
    clear_stops(staged.progress.operation);staged.progress.domain={};staged.progress.grammar={};staged.progress.pool={};
    staged.progress.attempted=staged.progress.cancelled=staged.progress.stale=false;
  }
  auto remaining=limits;remaining.work.max_work-=report.work;metrics checked{};
  const bool valid=validate_session(*s,e,nullptr,remaining,checked,err);
  if(!add(report.work,checked.work,err)||!valid)return false;
  report.cancelled|=checked.cancelled;
  if(io.reading){value.memory.note_copy(sizeof(rs_local_session_metrics)+10*sizeof(uint64_t)+6*sizeof(bool));
    if(!add(report.copy_bytes,sizeof(rs_local_session_metrics)+10*sizeof(uint64_t)+6*sizeof(bool),err))return false;
    exchange_session(value,staged);}
  report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail
