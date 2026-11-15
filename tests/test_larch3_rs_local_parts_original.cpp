#include "app387_original/fixture.hpp"
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/larch3_rs_refinement.hpp>
#include <ogi_phylo/rs_local_part_round.hpp>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

namespace t=app386;
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr uint64_t work=4000000000ULL;
struct history {
  rs_local_domain_metrics domain{};
  rs_local_trial_accounting trials{};
  rs_local_prepared_metrics prepared{};
};
history observe(workspace& w,rs_local_domain_handle owner) {
  history out;
  error e;
  resident_rs_local_domain_report domain;
  resident_rs_local_prepared_report prepared;
  A387(w.inspect_rs_local_domain(owner,domain,e));
  A387(w.inspect_rs_local_domain_trials(owner,out.trials,e));
  A387(w.inspect_rs_local_prepared_refinement(owner,prepared,e));
  out.domain=domain.domain;out.prepared=prepared.prepared;
  return out;
}
struct numbers {uint64_t value[96]{};size_t size{};};
numbers cells(const history& h) {
  const auto& d=h.domain;const auto& j=h.trials;const auto& p=h.prepared.summary;const auto& last=p.last;
  const uint64_t data[]{
    d.revision,d.leaves,d.sites,d.classes,d.ports,d.partitions,d.contexts,d.logical_local_entries,
    d.loci,d.moves,d.starts,d.adoptions,d.next_rng,d.score,d.ua,d.changed_parts,d.new_contexts,d.no_change,
    d.outside_projections,d.retired_ports,d.retired_contexts,
    d.allowances.work_limit,d.allowances.work_spent,d.allowances.persistence_limit,d.allowances.persistence_spent,
    j.acquisition_trials,j.refinement_candidates,j.refinement_seed_evaluations,j.joint_trials,j.joint_ceiling,
    p.attempts,p.finished,p.failures,p.discards,p.adoptions,p.work,p.candidates_scored,p.seed_evaluations,
    p.starts_started,p.starts_completed,p.accepted_nni,p.accepted_spr,p.retained,p.spr_improving_prefixes,
    last.ordinal,last.input_revision,last.result_revision,last.part,last.before_work,last.after_work,last.work,
    last.before_total,last.before_ua,last.after_total,last.after_ua,last.starts,last.starts_started,last.starts_completed,
    last.candidates_scored,last.seed_evaluations,last.accepted_nni,last.accepted_spr,last.retained,last.new_contexts,
    last.retired_ports,last.retired_contexts,last.max_neighborhoods,last.max_spr_escapes,last.retain_limit,
    last.spr_improving_prefixes,uint64_t(last.spr_policy),last.published,last.adopted,last.cancelled,last.discarded,
    uint64_t(last.error_code),h.prepared.open
  };
  numbers out;out.size=sizeof data/sizeof data[0];A387(out.size<=96);
  for(size_t n=0;n<out.size;++n)out.value[n]=data[n];
  return out;
}
void same(const history& a,const history& b) {
  const auto x=cells(a),y=cells(b);
  A387(x.size==y.size&&!::memcmp(x.value,y.value,x.size*sizeof(uint64_t)));
}
void same_language(const t::catalog& a,const t::catalog& b) {
  t::subset(a,b);t::subset(b,a);
  A387(a.words_available==b.words_available&&(!a.words_available||a.words==b.words));
}
void paid(const history& before,const history& after,uint64_t measured_work,uint64_t candidates,uint64_t seeds) {
  A387(after.domain.allowances.work_limit==before.domain.allowances.work_limit);
  A387(after.domain.allowances.persistence_limit==before.domain.allowances.persistence_limit);
  A387(after.domain.allowances.work_spent>=before.domain.allowances.work_spent);
  A387(after.domain.allowances.work_spent-before.domain.allowances.work_spent==measured_work);
  A387(after.domain.allowances.work_spent<=after.domain.allowances.work_limit);
  A387(after.domain.allowances.persistence_spent==before.domain.allowances.persistence_spent);
  uint64_t increment{};A387(checked_add(candidates,seeds,increment));
  A387(after.trials.joint_trials>=before.trials.joint_trials&&after.trials.joint_trials-before.trials.joint_trials==increment);
  A387(after.trials.joint_ceiling==before.trials.joint_ceiling&&after.trials.joint_trials<=after.trials.joint_ceiling);
  A387(after.domain.next_rng==before.domain.next_rng&&after.domain.loci==before.domain.loci&&after.domain.moves==before.domain.moves&&after.domain.starts==before.domain.starts);
  A387(after.prepared.summary.attempts>=before.prepared.summary.attempts);
}
void report_trials(const resident_rs_local_part_round_report& r,const history& before,const history& after) {
  A387(r.before_trials_available&&r.after_trials_available);
  A387(r.before_trials.joint_trials==before.trials.joint_trials&&r.before_trials.joint_ceiling==before.trials.joint_ceiling);
  A387(r.after_trials.joint_trials==after.trials.joint_trials&&r.after_trials.joint_ceiling==after.trials.joint_ceiling);
  A387(r.round.prepared_attempt_before==before.prepared.summary.attempts);
  A387(r.round.prepared_attempt_after==after.prepared.summary.attempts);
  A387(r.round.sampler_rng==before.domain.next_rng);
}
struct transcript {char bytes[131072]{};size_t size{};};
struct submission {transcript output{};errc code{errc::none};uint64_t commits{};bool ready{},accepted{};};
submission script(workspace& w,rs_local_domain_handle owner,const char* text) {
  submission out;
  memory_budget parse{16*mib};
  {
    command_frontend frontend{parse};error e;
    const byte_view input{reinterpret_cast<const uint8_t*>(text),::strlen(text),0};
    if(!frontend.begin(input,e)||frontend.refine(1,e)!=parse_status::ready){out.code=e.code;return out;}
    out.ready=true;A387(frontend.refine(1,e)==parse_status::ready);
    FILE* output=::tmpfile();A387(output);dispatch_result result;
    out.accepted=frontend.dispatch(w,output,result,e);out.code=e.code;out.commits=result.committed_commands;
    A387(!::fflush(output)&&!::fseeko(output,0,SEEK_END));const auto bytes=::ftello(output);
    A387(bytes>=0&&size_t(bytes)<sizeof out.output.bytes&&!::fseeko(output,0,SEEK_SET));
    out.output.size=size_t(bytes);A387(::fread(out.output.bytes,1,out.output.size,output)==out.output.size);
    out.output.bytes[out.output.size]=0;
    const auto before_replay=observe(w,owner);const auto language=t::capture(w,owner);
    A387(!::fseeko(output,0,SEEK_END));const auto position=::ftello(output);dispatch_result replay;
    if(out.accepted)A387(frontend.refine(1,e)==parse_status::ready);
    const bool replayed=frontend.dispatch(w,output,replay,e);
    A387(replayed==out.accepted&&replay.committed_commands==out.commits&&::ftello(output)==position);
    same(before_replay,observe(w,owner));same_language(language,t::capture(w,owner));
    A387(!::fclose(output));
  }
  A387(!parse.current());return out;
}
void describe(const char* label,rs_scaffold_outcome outcome,const error& e,const rs_local_part_round_metrics& r) {
  ::printf("App387 workspace %s outcome=%u diagnostic=%u stop=%u attempted=%u completed=%u stale=%u cancelled=%u W=%llu Jcandidates=%llu Jseeds=%llu parts=%llu/%llu\n",
    label,unsigned(outcome),unsigned(e.code),unsigned(r.stop),unsigned(r.attempted),unsigned(r.completed),unsigned(r.stale),unsigned(r.cancelled),
    (unsigned long long)r.work,(unsigned long long)r.candidates_scored,(unsigned long long)r.seed_evaluations,
    (unsigned long long)r.parts_completed,(unsigned long long)r.ports);
}
void malformed(workspace& w,rs_local_domain_handle owner) {
  const auto before=observe(w,owner);const auto language=t::capture(w,owner);
  const char* tails[]{
    "0,0,64,64,2,4000000000","9,1,64,64,2,4000000000",
    "1,1,64,64,2,4000000000","2,0,64,64,2,4000000000","2,65,64,64,2,4000000000",
    "1,0,0,64,2,4000000000","1,0,4097,64,2,4000000000",
    "1,0,64,0,2,4000000000","1,0,64,100001,2,4000000000",
    "1,0,64,64,0,4000000000","1,0,64,64,2,0",
    "1,0,64,64,2,600000000001","1,0,64,64,2,18446744073709551615+1"
  };
  char command[2048];
  for(const char* tail:tails){
    const auto count=::snprintf(command,sizeof command,"rs_local_domain_optimize(owner387,%llu,%s);",(unsigned long long)before.domain.revision,tail);
    A387(count>0&&size_t(count)<sizeof command);const auto result=script(w,owner,command);
    A387(!result.accepted&&!result.commits);same(before,observe(w,owner));same_language(language,t::capture(w,owner));
  }
  const char* invalid[]{"rs_local_domain_optimize(owner387,0,1,0,64,64,2,4000000000);",
    "rs_local_domain_optimize(owner387,1,1,0,64,64,2);","rs_local_domain_split(owner387,1,0);"};
  for(const char* command_text:invalid){const auto result=script(w,owner,command_text);A387(!result.accepted&&!result.commits);same(before,observe(w,owner));same_language(language,t::capture(w,owner));}
}
void split_positive(workspace& w,rs_local_domain_handle owner,const t::literal& source) {
  const auto before=observe(w,owner);const auto language=t::capture(w,owner);
  error e;resident_rs_local_split_report report;
  A387(w.diagnose_rs_local_domain_parts(owner,before.domain.revision,t::calls(),report,e));
  const auto after=observe(w,owner);
  A387(report.split.attempted&&report.split.completed&&!report.split.stale&&!report.split.cancelled);
  A387(report.split.input_revision==before.domain.revision&&report.split.input_generation);
  A387(report.split.parts_completed==before.domain.ports&&report.split.ports==before.domain.ports);
  A387(report.split.selected_cuts&&report.split.rows&&report.split.tiles&&report.split.node_class_cells);
  A387(report.before_trials_available&&report.after_trials_available);
  paid(before,after,report.split.work,0,0);same_language(language,t::capture(w,owner));
  A387(before.domain.revision==after.domain.revision&&before.domain.score==after.domain.score&&before.domain.ua==after.domain.ua);
  A387(before.prepared.summary.attempts==after.prepared.summary.attempts);
  for(uint64_t p=0;p<report.split.ports;++p){const auto& row=report.split.part[p];A387(row.reached&&row.completed);
    A387(row.inside>=row.floor&&row.residual==row.inside-row.floor);
    for(unsigned side=0;side<2;++side)A387(row.child_inside[side]>=row.child_floor[side]&&row.child_residual[side]==row.child_inside[side]-row.child_floor[side]);
    if(source.neutral){A387(!row.inside&&!row.floor&&!row.residual);for(unsigned side=0;side<2;++side)A387(!row.child_inside[side]&&!row.child_floor[side]&&!row.child_residual[side]);}
  }
}
void typed_guards(workspace& w,rs_local_domain_handle owner) {
  error e;
  {
    e={};
    const auto before=observe(w,owner);const auto language=t::capture(w,owner);resident_rs_local_part_round_report report;
    const auto outcome=w.optimize_rs_local_domain_parts(owner,before.domain.revision+1,app387::round_limits(work,1,0),report,e);
    describe("stale",outcome,e,report.round);A387(outcome!=rs_scaffold_outcome::complete&&!report.round.completed&&report.round.stale);
    same(before,observe(w,owner));same_language(language,t::capture(w,owner));
  }
  {
    e={};
    const auto before=observe(w,owner);const auto language=t::capture(w,owner);resident_rs_local_part_round_report report;
    auto limits=app387::round_limits(work,1,0);limits.starts=1;limits.perturbation_depth=1;
    const auto outcome=w.optimize_rs_local_domain_parts(owner,before.domain.revision,limits,report,e);
    describe("invalid-start-depth",outcome,e,report.round);A387(outcome!=rs_scaffold_outcome::complete&&!report.round.completed&&!report.round.parts_published);
    same(before,observe(w,owner));same_language(language,t::capture(w,owner));
  }
  {
    e={};
    const auto before=observe(w,owner);const auto language=t::capture(w,owner);resident_rs_local_part_round_report report;
    const auto outcome=w.optimize_rs_local_domain_parts(owner,before.domain.revision,app387::round_limits(1,1,0),report,e);
    describe("work-one",outcome,e,report.round);const auto after=observe(w,owner);
    A387(outcome!=rs_scaffold_outcome::complete&&!report.round.completed&&!report.round.parts_published);
    A387(report.round.work<=1&&!report.round.candidates_scored&&!report.round.seed_evaluations);
    paid(before,after,report.round.work,0,0);same_language(language,t::capture(w,owner));
  }
  {
    e={};
    const auto before=observe(w,owner);const auto language=t::capture(w,owner);resident_rs_local_part_round_report report;
    ogi::stop_source stop;stop.request_stop();
    const auto outcome=w.optimize_rs_local_domain_parts(owner,before.domain.revision,app387::round_limits(work,1,0),report,e,stop.get_token());
    describe("pre-cancel",outcome,e,report.round);const auto after=observe(w,owner);
    A387(outcome!=rs_scaffold_outcome::complete&&!report.round.completed&&report.round.cancelled&&!report.round.parts_published);
    paid(before,after,report.round.work,report.round.candidates_scored,report.round.seed_evaluations);same_language(language,t::capture(w,owner));
  }
}
void typed_positive(workspace& w,rs_local_domain_handle owner) {
  const auto before=observe(w,owner);const auto language=t::capture(w,owner);error e;resident_rs_local_part_round_report report;
  const auto outcome=w.optimize_rs_local_domain_parts(owner,before.domain.revision,app387::round_limits(work,2,1),report,e);
  describe("positive-multi",outcome,e,report.round);const auto after=observe(w,owner);
  A387(outcome==rs_scaffold_outcome::complete&&report.round.completed&&report.round.stop==rs_local_part_round_stop::complete);
  A387(report.round.input_generation&&report.round.input_revision==before.domain.revision&&report.round.ports==before.domain.ports);
  A387(report.round.parts_attempted==report.round.ports&&report.round.parts_completed==report.round.ports);
  A387(report.round.context_builds&&report.round.preparation_work&&report.round.split.completed);
  A387(report.round.closure.completed&&report.round.closure.one_away_optimal);
  A387(report.round.closure.candidates_scored<=t::add(report.round.candidates_scored,report.round.seed_evaluations));
  paid(before,after,report.round.work,report.round.candidates_scored,report.round.seed_evaluations);
  report_trials(report,before,after);t::subset(language,t::capture(w,owner));
  for(uint64_t p=0;p<report.round.ports;++p){const auto& row=report.round.part[p];
    A387(row.reached&&row.completed&&row.input_revision);
    A387(row.prepared_attempt>=report.round.prepared_attempt_before&&row.prepared_attempt<=report.round.prepared_attempt_after);
    if(row.published)A387(row.result_revision>=row.input_revision&&row.result_revision<=after.domain.revision);
    A387(row.starts_started>=1&&row.starts_started<=2&&row.starts_completed<=row.starts_started&&row.starts_completed+row.duplicate_starts<=2);
    for(size_t start=0;start<2;++start){const auto& measured=row.start[start];
      if(measured.seed_ready){A387(measured.seed_kind==(start?rs_local_refinement_seed_kind::perturbed:rs_local_refinement_seed_kind::current));
        if(start)A387(measured.generator_depth==1&&measured.generator_draws>=measured.generator_edits);
      }
    }
  }
}
void closure_prefix(workspace& w,rs_local_domain_handle owner) {
  const auto before=observe(w,owner);const auto language=t::capture(w,owner);error e;resident_rs_local_part_round_report report;
  auto limits=app387::round_limits(work,1,0);limits.sweep.max_candidates=1;
  const auto outcome=w.optimize_rs_local_domain_parts(owner,before.domain.revision,limits,report,e);
  describe("closure-candidate-prefix",outcome,e,report.round);const auto after=observe(w,owner);
  A387(outcome!=rs_scaffold_outcome::complete&&!report.round.completed);
  A387(report.round.stop==rs_local_part_round_stop::closure_limit&&!report.round.closure.one_away_optimal);
  A387(report.round.closure.stop==rs_local_rich_sweep_stop::candidate_limit&&report.round.closure.candidates_scored<=1);
  paid(before,after,report.round.work,report.round.candidates_scored,report.round.seed_evaluations);
  report_trials(report,before,after);t::subset(language,t::capture(w,owner));
}
void authored_positive(workspace& w,rs_local_domain_handle owner) {
  char command[4096];auto before=observe(w,owner);const auto old=t::capture(w,owner);
  auto count=::snprintf(command,sizeof command,"const owner387=99;const work387=2000000000+2000000000;rs_local_domain_split(owner387,%llu,work387);",(unsigned long long)before.domain.revision);
  A387(count>0&&size_t(count)<sizeof command);const auto split=script(w,owner,command);
  A387(split.ready&&split.accepted&&split.commits==1&&split.output.size);
  auto after=observe(w,owner);A387(after.domain.allowances.work_spent>before.domain.allowances.work_spent);
  A387(after.trials.joint_trials==before.trials.joint_trials&&after.prepared.summary.attempts==before.prepared.summary.attempts);
  A387(after.domain.next_rng==before.domain.next_rng&&after.domain.allowances.persistence_spent==before.domain.allowances.persistence_spent);
  same_language(old,t::capture(w,owner));before=after;
  count=::snprintf(command,sizeof command,"const owner387=123;const starts387=1;const depth387=0;const quanta387=32+32;const cuts387=32+32;const pool387=1+1;rs_local_domain_optimize(owner387,%llu,starts387,depth387,quanta387,cuts387,pool387,2000000000+2000000000);",(unsigned long long)before.domain.revision);
  A387(count>0&&size_t(count)<sizeof command);const auto optimized=script(w,owner,command);
  A387(optimized.ready&&optimized.accepted&&optimized.commits==1&&optimized.output.size);
  after=observe(w,owner);
  A387(after.domain.allowances.work_spent>before.domain.allowances.work_spent&&after.domain.allowances.work_spent<=before.domain.allowances.work_limit);
  A387(after.domain.allowances.work_limit==before.domain.allowances.work_limit&&after.domain.allowances.persistence_limit==before.domain.allowances.persistence_limit);
  A387(after.domain.allowances.persistence_spent==before.domain.allowances.persistence_spent);
  A387(after.trials.joint_ceiling==before.trials.joint_ceiling&&after.trials.joint_trials>=before.trials.joint_trials&&after.trials.joint_trials<=after.trials.joint_ceiling);
  A387(after.prepared.summary.attempts>before.prepared.summary.attempts&&after.domain.next_rng==before.domain.next_rng&&after.domain.loci==before.domain.loci&&after.domain.moves==before.domain.moves&&after.domain.starts==before.domain.starts);
  t::subset(old,t::capture(w,owner));
  // A paid successful Split prefix survives a later literal-name refusal.
  before=after;const auto prior=t::capture(w,owner);
  count=::snprintf(command,sizeof command,"rs_local_domain_split(owner387,%llu,4000000000);rs_local_domain_optimize(missing387,%llu,1,0,64,64,2,4000000000);",(unsigned long long)before.domain.revision,(unsigned long long)before.domain.revision);
  A387(count>0&&size_t(count)<sizeof command);const auto prefix=script(w,owner,command);
  A387(prefix.ready&&!prefix.accepted&&prefix.commits==1&&prefix.output.size);
  after=observe(w,owner);A387(after.domain.allowances.work_spent>before.domain.allowances.work_spent);
  A387(after.trials.joint_trials==before.trials.joint_trials&&after.prepared.summary.attempts==before.prepared.summary.attempts);
  A387(after.domain.next_rng==before.domain.next_rng);same_language(prior,t::capture(w,owner));
}

// A tiny fixture-owned receipt carries observations between two separately
// registered normal test processes. The owned archive remains the restore API.
void put(FILE* file,uint64_t value){A387(::fprintf(file,"%llu ",(unsigned long long)value)>0);}
uint64_t get(FILE* file){unsigned long long value{};A387(::fscanf(file,"%llu",&value)==1);return uint64_t(value);}
size_t count(FILE* file,size_t maximum){const auto value=get(file);A387(value<=maximum);return size_t(value);}
void put_catalog(FILE* file,const t::catalog& catalog) {
  put(file,catalog.words);put(file,catalog.words_available);put(file,catalog.ports.size());
  for(const auto& port:catalog.ports){put(file,port.mask);put(file,port.parent);put(file,uint64_t(port.role));put(file,port.partitions.size());
    for(const auto& partition:port.partitions){put(file,partition.mask[0]);put(file,partition.mask[1]);
      for(unsigned side=0;side<2;++side){put(file,partition.side[side].size());
        for(const auto& context:partition.side[side]){put(file,context.mask);put(file,context.nodes.size());
          for(const auto& node:context.nodes){put(file,uint64_t(node.kind));put(file,node.value);put(file,node.left);put(file,node.right);}
        }
      }
    }
  }
}
t::catalog get_catalog(FILE* file) {
  t::catalog out;out.words=get(file);const auto available=get(file);A387(available<=1);out.words_available=bool(available);
  const auto ports=count(file,rs_local_part_round_capacity);
  for(size_t p=0;p<ports;++p){t::port port;port.mask=get(file);port.parent=get(file);const auto role=get(file);
    A387(role==uint64_t(rs_conditional_port_role::mandatory)||role==uint64_t(rs_conditional_port_role::optional));port.role=rs_conditional_port_role(role);
    const auto partitions=count(file,4096);
    for(size_t n=0;n<partitions;++n){t::partition partition;partition.mask[0]=get(file);partition.mask[1]=get(file);
      for(unsigned side=0;side<2;++side){const auto contexts=count(file,4096);
        for(size_t c=0;c<contexts;++c){t::context context;context.mask=get(file);const auto nodes=count(file,63);A387(nodes);
          for(size_t k=0;k<nodes;++k){t::annotation node;const auto kind=get(file);
            A387(kind==uint64_t(rs_conditional_annotation_kind::logical_leaf)||kind==uint64_t(rs_conditional_annotation_kind::selected_reference)||kind==uint64_t(rs_conditional_annotation_kind::binary));
            node.kind=rs_conditional_annotation_kind(kind);node.value=get(file);node.left=get(file);node.right=get(file);context.nodes.push_back(node);
          }
          partition.side[side].push_back(static_cast<t::context&&>(context));
        }
      }
      port.partitions.push_back(static_cast<t::partition&&>(partition));
    }
    out.ports.push_back(static_cast<t::port&&>(port));
  }
  return out;
}
struct receipt {numbers history_cells{};t::catalog language{};t::key whole{};};
void write_receipt(const char* filename,const history& saved,const t::catalog& language,const t::key& whole) {
  FILE* file=::fopen(filename,"wb");A387(file);
  A387(::fprintf(file,"App387OriginalOwnedReceipt1\n")>0);const auto data=cells(saved);put(file,data.size);
  for(size_t n=0;n<data.size;++n)put(file,data.value[n]);
  put_catalog(file,language);put(file,whole.count);for(size_t n=0;n<whole.count;++n)put(file,whole.words[n]);
  A387(::fputc('\n',file)!=EOF&&!::fflush(file)&&!::fclose(file));
}
receipt read_receipt(const char* filename) {
  FILE* file=::fopen(filename,"rb");A387(file);char magic[64]{};A387(::fscanf(file,"%63s",magic)==1&&!::strcmp(magic,"App387OriginalOwnedReceipt1"));
  receipt out;out.history_cells.size=count(file,96);for(size_t n=0;n<out.history_cells.size;++n)out.history_cells.value[n]=get(file);
  out.language=get_catalog(file);out.whole.count=count(file,126);for(size_t n=0;n<out.whole.count;++n)out.whole.words[n]=get(file);
  char extra{};A387(::fscanf(file," %c",&extra)==EOF&&!::ferror(file));A387(!::fclose(file));return out;
}
void verify_owned(workspace& w,rs_local_domain_handle owner,const t::literal& source,t::key* identity=nullptr) {
  const auto before=observe(w,owner);error e;rs_fold_handle output;resident_rs_local_domain_report finished;
  A387(w.finish_rs_local_domain("owned387",owner,output,finished,e));const auto* fold=w.rs_fold_view(output,e);A387(fold);
  const auto truth=t::verify(*fold,source);A387(truth.total==before.domain.score&&truth.ua==before.domain.ua);
  const auto tree=t::snapshot(*fold);if(identity)*identity=t::canonical(tree,tree.root);
  A387(w.drop_rs_fold(output,e));
}
void optional_split(const char* archive,const t::literal& source,memory_budget& memory) {
  {workspace w{memory,t::options()};error e;uint64_t extra{};rs_local_domain_handle owner;resident_rs_local_persistence_report loaded;
    A387(w.restore_rs_local_domain("owner387",archive,t::persistence(),extra,owner,loaded,e)&&loaded.persistence.restored);
    const auto language=t::capture(w,owner);A387(language.ports.size()==4&&language.words_available&&language.words>=8);
    size_t optional{};for(const auto& port:language.ports)optional+=port.role==rs_conditional_port_role::optional;A387(optional==1);
    split_positive(w,owner,source);verify_owned(w,owner,source);A387(w.drop_rs_local_domain(owner,e));
  }A387(!memory.current());
}
void prepare(const char* directory) {
  char bootstrap[1024],optional_archive[1024],archive[1024],expected[1024];
  t::path(bootstrap,directory,"App387-workspace-bootstrap.l3");t::path(optional_archive,directory,"App387-workspace-optional-bootstrap.l3");
  t::path(archive,directory,"App387-workspace-owned.l3");t::path(expected,directory,"App387-workspace-receipt.txt");
  const t::literal source{true};
  {t::fixture inputs{true};app387::bootstrap_round(bootstrap,inputs,true,false);app387::bootstrap_round(optional_archive,inputs,true,true);}
  // The caller's carrier, all donors, graphs and backing providers have retired.
  memory_budget memory{512*mib};optional_split(optional_archive,source,memory);
  {
    workspace w{memory,t::options()};error e;uint64_t extra{};rs_local_domain_handle owner;resident_rs_local_persistence_report loaded;
    A387(w.restore_rs_local_domain("owner387",bootstrap,t::persistence(),extra,owner,loaded,e)&&loaded.persistence.restored);
    const auto initial=t::capture(w,owner);A387(initial.ports.size()==3&&initial.words_available&&initial.words>=8);
    malformed(w,owner);typed_guards(w,owner);split_positive(w,owner,source);typed_positive(w,owner);closure_prefix(w,owner);authored_positive(w,owner);
    t::subset(initial,t::capture(w,owner));A387(!observe(w,owner).prepared.open);
    t::key identity;verify_owned(w,owner,source,&identity);
    resident_rs_local_persistence_report written;A387(w.checkpoint_rs_local_domain(owner,archive,t::persistence(),written,e)&&written.persistence.completed&&written.persistence.published);
    write_receipt(expected,observe(w,owner),t::capture(w,owner),identity);
    A387(w.drop_rs_local_domain(owner,e));workspace_snapshot empty;A387(w.list_objects(empty,e)&&!empty.has_local_domain&&!empty.graph_count&&!empty.fold_count&&!empty.private_owned_bytes&&!empty.private_reserved_bytes);
  }
  A387(!memory.current()&&!::unlink(bootstrap)&&!::unlink(optional_archive));
}
void fresh(const char* directory) {
  char archive[1024],expected[1024];t::path(archive,directory,"App387-workspace-owned.l3");t::path(expected,directory,"App387-workspace-receipt.txt");
  const auto saved=read_receipt(expected);const t::literal source{true};memory_budget memory{512*mib};
  {
    workspace w{memory,t::options()};error e;uint64_t extra{};rs_local_domain_handle owner;resident_rs_local_persistence_report restored;
    A387(w.restore_rs_local_domain("owner387",archive,t::persistence(),extra,owner,restored,e)&&restored.persistence.restored);
    const auto current=observe(w,owner);A387(!current.prepared.open&&current.domain.allowances.persistence_spent>=extra);
    auto comparable=current;comparable.domain.allowances.persistence_spent-=extra;const auto actual=cells(comparable);
    A387(actual.size==saved.history_cells.size&&!::memcmp(actual.value,saved.history_cells.value,actual.size*sizeof(uint64_t)));
    same_language(saved.language,t::capture(w,owner));t::key identity;verify_owned(w,owner,source,&identity);A387(t::equal(identity,saved.whole));
    // This actual new call must prepare numerical rows in this fresh process.
    split_positive(w,owner,source);typed_positive(w,owner);
    const auto final=observe(w,owner);rs_fold_handle output;resident_rs_local_domain_report finished;
    A387(w.finish_rs_local_domain("fresh_owned387",owner,output,finished,e));const auto* fold=w.rs_fold_view(output,e);A387(fold);
    const auto truth=t::verify(*fold,source);A387(truth.total==final.domain.score&&truth.ua==final.domain.ua);
    A387(w.drop_rs_local_domain(owner,e));fold=w.rs_fold_view(output,e);A387(fold);const auto owned_truth=t::verify(*fold,source);
    A387(owned_truth.total==truth.total&&owned_truth.ua==truth.ua&&w.drop_rs_fold(output,e));
    workspace_snapshot empty;A387(w.list_objects(empty,e)&&!empty.has_local_domain&&!empty.graph_count&&!empty.fold_count&&!empty.private_owned_bytes&&!empty.private_reserved_bytes);
  }
  A387(!memory.current()&&!::unlink(archive)&&!::unlink(expected));
}
} // namespace

int main(int argc,char** argv) {
  A387(argc==2||(argc==3&&!::strcmp(argv[2],"fresh")));
  if(argc==3)fresh(argv[1]);else prepare(argv[1]);
  ::puts("App387 Original workspace/authored PASS actual_frontend typed_split_parts retained_language paid_history sampler_unchanged owned_checkpoint fresh_cold_numeric");
}
