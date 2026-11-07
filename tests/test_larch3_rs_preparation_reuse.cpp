#include "rs_preparation_reuse_fixture.hpp"
#include <sys/stat.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace p=preparation356;
namespace f=rs_part_family_test;
namespace l=ogi_phylo::larch3;
namespace {
uint64_t publications{},reuses{},extensions{},rollbacks{},paused_checks{},full_checks{};
struct files {
  char input[7][768]{};
  explicit files(const char* directory) {
    const char* names[]{"carrier","same-primary","left","right","other-left","rotated","wrong-observation"};
    for(unsigned i=0;i<7;++i)REQUIRE356(snprintf(input[i],sizeof input[i],"%s/%s.pb",directory,names[i])>0);
  }
};
void emit(const files& paths) {
  const auto data=f::observations();
  p::write(paths.input[0],f::display(0,0),data);
  p::write(paths.input[1],f::display(0,0,true),data);
  p::write(paths.input[2],f::display(1,0,true),data);
  p::write(paths.input[3],f::display(0,1,true),data);
  p::write(paths.input[4],f::display(2,0,true),data);
  p::write(paths.input[5],f::display(1,0,true,true),data);
  auto wrong=data;wrong.masks[7][7]=1;
  p::write(paths.input[6],f::display(0,0,true),wrong);
}
l::rs_part_bank_stats bank(l::workspace& w,l::rs_part_bank_handle h) {
  error e{};l::rs_part_bank_stats r{};REQUIRE356(w.inspect_rs_part_bank(h,r,e));return r;
}
uint64_t cut(const rs_fold& fold,uint64_t bits) {
  uint64_t result=p::none;
  for(uint64_t id=0;id<fold.node_count();++id) {
    auto c=fold.begin_clade(id);uint64_t leaf{},set{};
    while(fold.next_clade(c,leaf)){REQUIRE356(leaf<8);set|=uint64_t{1}<<leaf;}
    if(set==bits){REQUIRE356(result==p::none);result=id;}
  }
  REQUIRE356(result!=p::none);return result;
}
l::rs_part_bank_handle begin(l::workspace& w,l::rs_fold_handle source,unsigned leaf=0,unsigned count=6) {
  error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_report r{};
  char name[64]{};REQUIRE356(snprintf(name,sizeof name,"family-complete-original-leaf-%c",'a'+int(leaf))>0);
  REQUIRE356(w.begin_rs_part_bank("bank",source,{p::text(name),count},
    {},l::rs_part_bank_mode::partitioned,h,r,e));
  REQUIRE356(r.completed&&r.published&&r.preparation.prepared&&r.preparation.seed_verified);
  REQUIRE356(!r.append.attempted&&r.preparation.context_work>0&&r.after.version==1&&!r.after.donor_count);
  return h;
}
void stage_contains_append(uint64_t stage,const rs_part_family_append_metrics& append) {
  fprintf(stderr,"preparation356 stage_work=%llu append_work=%llu other_stage_work=%llu valid_subset=%u\n",
    (unsigned long long)stage,(unsigned long long)append.work,
    (unsigned long long)(stage>=append.work?stage-append.work:0),unsigned(stage>=append.work));
  REQUIRE356(stage>=append.work);
}
l::resident_rs_part_bank_chart_add_report add(l::workspace& w,l::rs_part_bank_handle h,
                                             l::rs_fold_handle donor,bool family_reused,
                                             uint64_t options,uint64_t partitions=0) {
  error e{};l::resident_rs_part_bank_chart_add_report r{};
  REQUIRE356(w.add_rs_part_bank_chart(h,donor,6,6,{},r,e));
  REQUIRE356(r.completed&&r.published&&r.source_added&&!r.whole_duplicate);
  REQUIRE356(r.append.attempted&&r.append.completed&&r.append.family_reused==family_reused);
  REQUIRE356(r.append.context_reused&&r.append.seed_reused&&r.append.new_options==options&&r.append.new_partitions==partitions);
  REQUIRE356(r.primary_changed==!family_reused);stage_contains_append(r.stage_work,r.append);
  REQUIRE356(r.work==r.control_work+r.inspection_work+r.stage_work);
  REQUIRE356(r.after.version==r.before.version+1&&r.after.donor_count==r.before.donor_count+1);
  REQUIRE356(!r.query.current_bytes);++publications;
  if(family_reused)++reuses;else ++extensions;return r;
}
void same_progress(const l::resident_rs_chart_session_report& a,const l::resident_rs_chart_session_report& b) {
  REQUIRE356(a.progress.phase==b.progress.phase&&a.progress.work==b.progress.work);
  REQUIRE356(a.progress.advances==b.progress.advances&&a.progress.prefixes_completed==b.progress.prefixes_completed);
  REQUIRE356(a.progress.search.upper_bound==b.progress.search.upper_bound&&a.progress.search.lower_bound==b.progress.search.lower_bound);
  REQUIRE356(a.progress.search.initial.bounds.derivations==b.progress.search.initial.bounds.derivations);
  REQUIRE356(a.limits.family.kernel.work.max_work==b.limits.family.kernel.work.max_work);
}
void empty(l::workspace& w) {
  l::workspace_snapshot r{};error e{};REQUIRE356(w.list_objects(r,e));
  REQUIRE356(!w.object_count()&&!r.graph_count&&!r.fold_count&&!r.has_part_bank);
  REQUIRE356(!r.private_owned_bytes&&!r.private_reserved_bytes);
}
void lifecycle(const files& paths,storage_backend storage) {
  p::phase="manual and chart append accounting, immutable old paused history, source retirement";
  memory_budget memory{64*p::mib};
  {
    l::workspace w{memory,p::options(storage)};error e{};
    const auto carrier=p::load(w,"carrier",paths.input[0]);
    const auto same=p::load(w,"same",paths.input[1]);
    const auto left=p::load(w,"left",paths.input[2]);
    const auto right=p::load(w,"right",paths.input[3]);
    const auto other=p::load(w,"other",paths.input[4]);
    const auto rotated=p::load(w,"rotated",paths.input[5]);
    const auto wrong=p::load(w,"wrong",paths.input[6]);
    const auto h=begin(w,carrier);
    auto before=bank(w,h);l::resident_rs_part_bank_report nongrowing{};
    REQUIRE356(w.add_rs_part_bank(h,same,{},nongrowing,e));
    REQUIRE356(nongrowing.completed&&!nongrowing.changed&&!nongrowing.published);
    REQUIRE356(nongrowing.append.completed&&nongrowing.append.family_reused&&nongrowing.append.context_reused&&nongrowing.append.seed_reused);
    p::same_bank(before,bank(w,h));
    add(w,h,same,true,0);add(w,h,left,false,1);add(w,h,right,false,1);add(w,h,other,false,1);
    before=bank(w,h);REQUIRE356(before.family.derivations==6&&before.donor_count==4&&before.version==5);
    l::rs_chart_session_handle old{};l::resident_rs_chart_session_report initial{};
    REQUIRE356(w.begin_rs_chart_session("old",h,{6,6},{},old,initial,e));
    REQUIRE356(initial.progress.phase==rs_chart_session_phase::paused);
    REQUIRE356(initial.progress.search.initial.bounds.derivations==6&&initial.progress.search.upper_bound>initial.progress.search.initial.bounds.lower_bound);
    l::resident_rs_chart_session_report unchanged{};
    REQUIRE356(w.advance_rs_chart_session(old,0,unchanged,e));same_progress(initial,unchanged);++paused_checks;
    add(w,h,rotated,false,2,1);
    REQUIRE356(w.inspect_rs_chart_session(old,unchanged,e));same_progress(initial,unchanged);++paused_checks;
    before=bank(w,h);
    l::resident_rs_part_bank_chart_add_report duplicate{};
    REQUIRE356(w.add_rs_part_bank_chart(h,rotated,6,6,{},duplicate,e)&&duplicate.whole_duplicate&&!duplicate.published&&!duplicate.stage_work&&!duplicate.append.attempted);
    p::same_bank(before,bank(w,h));
    for(unsigned mode=0;mode<3;++mode) {
      l::resident_rs_part_bank_chart_add_report denied{};rs_context_limits limits{};
      const auto donor=mode?left:wrong;
      if(mode==1)limits.work.max_work=0;
      if(mode==2)limits.max_classes=1;
      REQUIRE356(!w.add_rs_part_bank_chart(h,donor,6,6,limits,denied,e)&&!denied.published&&!denied.source_added);
      p::same_bank(before,bank(w,h));++rollbacks;
    }
    REQUIRE356(w.drop_rs_fold(carrier,e)&&w.drop_rs_fold(same,e)&&w.drop_rs_fold(left,e)&&w.drop_rs_fold(right,e));
    REQUIRE356(w.drop_rs_fold(other,e)&&w.drop_rs_fold(rotated,e)&&w.drop_rs_fold(wrong,e));
    REQUIRE356(w.retire_rs_part_bank(h,e));
    REQUIRE356(w.inspect_rs_chart_session(old,unchanged,e)&&!unchanged.bank_current);same_progress(initial,unchanged);++paused_checks;
    REQUIRE356(w.advance_rs_chart_session(old,1,unchanged,e)&&unchanged.progress.work>=initial.progress.work);
    l::rs_fold_handle result{};l::resident_rs_chart_session_report finished{};
    REQUIRE356(w.finish_rs_chart_session("retained",old,result,finished,e));
    const auto* point=w.rs_fold_view(result,e);REQUIRE356(point);
    const auto actual=p::read_literal(*point);bool in_old_domain{};
    for(unsigned x=0;x<3;++x)for(unsigned y=0;y<2;++y) {
      const auto candidate=f::display(x,y);
      in_old_domain=in_old_domain||p::same_tree(actual,actual.root,candidate,candidate.root);
    }
    REQUIRE356(in_old_domain);const auto expected=f::exhaustive(actual,f::observations());
    p::verify(*point,actual,f::observations());++full_checks;
    REQUIRE356(finished.progress.search.upper_bound==expected.total);
    REQUIRE356(w.drop_rs_chart_session(old,e)&&w.drop_rs_fold(result,e));empty(w);
    // New carrier backing and a different cut construct independent preparation.
    const auto changed=p::load(w,"new_carrier",paths.input[1]);
    const auto fresh=begin(w,changed);REQUIRE356(w.retire_rs_part_bank(fresh,e));
    l::rs_part_bank_handle smaller{};l::resident_rs_part_bank_report cold{};
    REQUIRE356(w.begin_rs_part_bank("small",changed,{p::text("family-complete-original-leaf-a"),3},{},
      l::rs_part_bank_mode::partitioned,smaller,cold,e));
    REQUIRE356(!cold.append.attempted&&cold.preparation.context_work>0&&cold.after.family.part_leaves==3);
    REQUIRE356(w.retire_rs_part_bank(smaller,e)&&w.drop_rs_fold(changed,e));empty(w);
  }
  REQUIRE356(!memory.current());
}
void same_committed_stream(const l::rs_conditional_accumulation_info& a,const l::rs_conditional_accumulation_info& b) {
  REQUIRE356(a.current==b.current&&a.current_bank_version==b.current_bank_version&&a.current_builder_version==b.current_builder_version);
  REQUIRE356(a.stream.configured==b.stream.configured&&a.stream.initial_rng_state==b.stream.initial_rng_state&&a.stream.next_rng_state==b.stream.next_rng_state);
  REQUIRE356(a.stream.draws_per_locus==b.stream.draws_per_locus&&a.stream.min_leaves==b.stream.min_leaves&&a.stream.max_leaves==b.stream.max_leaves);
  REQUIRE356(a.stream.initial_bank_version==b.stream.initial_bank_version&&a.stream.initial_builder_version==b.stream.initial_builder_version);
  REQUIRE356(a.stream.basis_bank_version==b.stream.basis_bank_version&&a.stream.basis_builder_version==b.stream.basis_builder_version);
  REQUIRE356(a.stream.max_work==b.stream.max_work&&a.stream.max_classes==b.stream.max_classes&&a.stream.tile_classes==b.stream.tile_classes);
  REQUIRE356(a.stream.max_sources==b.stream.max_sources&&a.stream.max_options==b.stream.max_options&&a.stream.max_derivations==b.stream.max_derivations);
  REQUIRE356(a.stream.bank_controller_limit_bytes==b.stream.bank_controller_limit_bytes&&a.stream.domain_limit_bytes==b.stream.domain_limit_bytes);
  REQUIRE356(a.stream.query_limit_bytes==b.stream.query_limit_bytes&&a.stream.proposal_output_limit_bytes==b.stream.proposal_output_limit_bytes);
  REQUIRE356(a.stream.batches_committed==b.stream.batches_committed&&a.stream.loci_committed==b.stream.loci_committed);
  REQUIRE356(a.stream.proposals_committed==b.stream.proposals_committed&&a.stream.sources_committed==b.stream.sources_committed);
}
uint64_t phase_work(const l::rs_conditional_accumulation_state& s) {
  return s.control_work+s.plan_work+s.selection_work+s.protection_work+s.proposal_work+s.bank_work+s.builder_work+s.trace_work;
}
void debit(const l::rs_conditional_accumulation_info& before,
           const l::resident_rs_conditional_accumulation_report& r,
           const l::rs_conditional_accumulation_info& after) {
  same_committed_stream(before,after);
  const auto& a=before.stream;const auto& b=after.stream;
  REQUIRE356(a.work<=a.max_work&&r.work<=a.max_work-a.work);
  REQUIRE356(b.work==a.work+r.work&&b.work==phase_work(b)&&b.work<=b.max_work);
  REQUIRE356(b.control_work==a.control_work+r.control_work&&b.plan_work==a.plan_work+r.plan_work);
  REQUIRE356(b.selection_work==a.selection_work+r.selection_work&&b.protection_work==a.protection_work+r.protection_work);
  REQUIRE356(b.proposal_work==a.proposal_work+r.proposal_work&&b.bank_work==a.bank_work+r.bank_work);
  REQUIRE356(b.builder_work==a.builder_work+r.builder_work&&b.trace_work==a.trace_work+r.trace_work);
  same_committed_stream(r.after,after);
  REQUIRE356(r.after.stream.work==b.work&&phase_work(r.after.stream)==b.work);
}
uint64_t coupled(const files& paths,uint64_t work_limit,bool cancelled=false,bool trace_failure=false) {
  p::phase="coupled BANK/builder/RNG success and rollback under cumulative work, cancellation and trace allocation";
  memory_budget memory{64*p::mib};uint64_t observed{};
  {
    l::workspace w{memory,p::options()};error e{};
    const auto carrier=p::load(w,"carrier",paths.input[1]);const auto donor=p::load(w,"left",paths.input[2]);
    // The primary bank clade is disjoint from the sampled six-leaf locus.
    // Whole-new sampled donors therefore exercise the family-reuse path.
    const auto h=begin(w,carrier,6,2);l::resident_rs_part_bank_chart_add_report added{};
    REQUIRE356(w.add_rs_part_bank_chart(h,donor,6,6,{},added,e)&&added.source_added&&!added.primary_changed);
    REQUIRE356(added.append.context_reused&&added.append.family_reused);stage_contains_append(added.stage_work,added.append);
    const auto* view=w.rs_fold_view(carrier,e);REQUIRE356(view);
    const rs_conditional_port_spec plan[]{{cut(*view,63),rs_conditional_port_role::mandatory},
      {cut(*view,3),rs_conditional_port_role::optional},{cut(*view,24),rs_conditional_port_role::optional},
      {cut(*view,192),rs_conditional_port_role::mandatory}};
    l::rs_conditional_chart_builder_handle builder{};l::resident_rs_conditional_builder_report prepared{};
    REQUIRE356(w.begin_rs_conditional_chart_builder("builder",h,plan,4,{2,6},{},builder,prepared,e));
    REQUIRE356(w.drop_rs_fold(carrier,e)&&w.drop_rs_fold(donor,e));
    rs_context_limits limits{};limits.work.max_work=work_limit;limits.tile_classes=2;
    l::resident_rs_conditional_accumulation_report initialized{};
    REQUIRE356(w.begin_rs_conditional_chart_accumulation(builder,0,8,{6,6},limits,initialized,e));
    l::rs_conditional_accumulation_info before{},after{};
    REQUIRE356(w.inspect_rs_conditional_chart_accumulation(builder,before,e));
    const auto bank_before=bank(w,h);rs_conditional_chart_metrics builder_before{};
    REQUIRE356(w.inspect_rs_conditional_chart_builder(builder,builder_before,e));
    ogi::stop_source stop{};if(cancelled)REQUIRE356(stop.request_stop());
    memory_budget trace_memory{trace_failure?0u:16*p::mib};
    {l::rs_conditional_accumulation_trace trace{trace_memory};
    l::resident_rs_conditional_accumulation_report r{};
    const bool ok=w.continue_rs_conditional_chart_accumulation(builder,1,r,e,stop.get_token(),&trace);
    // Calibration includes initialization: it is one cumulative stream cap.
    observed=before.stream.work+r.work;
    REQUIRE356(r.work==r.control_work+r.plan_work+r.selection_work+r.protection_work+r.proposal_work+r.bank_work+r.builder_work+r.trace_work);
    REQUIRE356(w.inspect_rs_conditional_chart_accumulation(builder,after,e));
    if(cancelled||trace_failure||work_limit<1000000000) {
      REQUIRE356(!ok&&!r.published&&!r.stream_committed&&!r.sources_published);
      p::same_bank(bank_before,bank(w,h));debit(before,r,after);++rollbacks;
      rs_conditional_chart_metrics builder_after{};REQUIRE356(w.inspect_rs_conditional_chart_builder(builder,builder_after,e));
      REQUIRE356(builder_before.owner.version==builder_after.owner.version&&builder_before.active_words==builder_after.active_words);
      if(cancelled)REQUIRE356(r.cancelled);
      if(!cancelled&&!trace_failure) {
        const auto failed=after;
        const auto remaining=failed.stream.max_work-failed.stream.work;
        l::resident_rs_conditional_accumulation_report repeated{};
        REQUIRE356(!w.continue_rs_conditional_chart_accumulation(builder,1,repeated,e,stop.get_token(),&trace));
        REQUIRE356(!repeated.published&&!repeated.stream_committed&&repeated.work<=remaining);
        REQUIRE356(w.inspect_rs_conditional_chart_accumulation(builder,after,e));debit(failed,repeated,after);
        p::same_bank(bank_before,bank(w,h));
        REQUIRE356(w.inspect_rs_conditional_chart_builder(builder,builder_after,e));
        REQUIRE356(builder_before.owner.version==builder_after.owner.version&&builder_before.active_words==builder_after.active_words);
      }
    } else {
      REQUIRE356(ok&&r.completed&&r.published&&r.stream_committed&&r.loci_completed==1&&r.proposals_completed==8);
      REQUIRE356(r.sources_published>0&&after.current&&after.stream.work==before.stream.work+r.work);
      REQUIRE356(after.stream.next_rng_state==r.next_rng_state&&after.stream.sources_committed==r.sources_published);
      REQUIRE356(bank(w,h).donor_count==bank_before.donor_count+r.sources_published);
      REQUIRE356(trace.completed&&trace.proposals.size()==8);
      for(size_t i=0;i<trace.proposals.size();++i) {
        const auto& row=trace.proposals[i];REQUIRE356(row.completed);
        REQUIRE356(row.bank_candidate_version==row.bank_before_version+unsigned(row.staged));
        REQUIRE356(row.builder_candidate_version==row.builder_before_version+unsigned(row.staged));
      }
    }
    trace.reset();
    }
    REQUIRE356(!trace_memory.current()&&!trace_memory.scratch_current());
    REQUIRE356(w.drop_rs_conditional_chart_builder(builder,e)&&w.retire_rs_part_bank(h,e));empty(w);
  }
  REQUIRE356(!memory.current());return observed;
}
}
int main(int argc,char** argv) {
  if(argc==3&&!strcmp(argv[1],"--emit")){files paths{argv[2]};emit(paths);return 0;}
  REQUIRE356(argc==1);char directory[]="/tmp/preparation356-resident-XXXXXX";
  REQUIRE356(mkdtemp(directory));files paths{directory};emit(paths);
  lifecycle(paths,storage_backend::chain);lifecycle(paths,storage_backend::cdra);
  const auto good=coupled(paths,1000000000);REQUIRE356(good>1);
  coupled(paths,good-1);coupled(paths,1000000000,true);coupled(paths,1000000000,false,true);
  REQUIRE356(publications==10&&reuses==2&&extensions==8&&rollbacks>=9&&paused_checks==6&&full_checks==2);
  printf("preparation356 resident publications=%llu reuse=%llu extensions=%llu rollbacks=%llu paused=%llu whole=%llu work=%llu artifacts=%s PASS\n",
    (unsigned long long)publications,(unsigned long long)reuses,(unsigned long long)extensions,
    (unsigned long long)rollbacks,(unsigned long long)paused_checks,(unsigned long long)full_checks,
    (unsigned long long)good,directory);
}
