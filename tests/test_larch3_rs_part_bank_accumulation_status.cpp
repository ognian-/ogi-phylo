#include "rs_part_bank_accumulate_fixture.hpp"
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <unistd.h>

// Authored before App318 production, against held d7cd944 interfaces and the
// selected passive-observation contract. No preserving predictor is called.
using namespace ogi_phylo;
namespace {
namespace l=ogi_phylo::larch3;
namespace t=rs_sampled_round_test;
namespace a=rs_part_bank_accumulate_test;
using info=l::rs_part_bank_accumulation_info;
using stream=l::rs_part_bank_accumulation_stream;
using report=l::resident_rs_part_bank_accumulation_stream_report;
constexpr uint64_t first_rng=4354685564936845354ULL,second_rng=8709371129873690708ULL;
uint64_t inspections{},denials{},slices{},pauses{},dispatches{},grammar_cases{},matrices{};
[[noreturn]] void die(char const* x,int line){fprintf(stderr,"accumulation status:%d %s\n",line,x);abort();}
#define CHECK(x) do{if(!(x))die(#x,__LINE__);}while(false)
bool equal(stream x,stream z){return x.next_rng_state==z.next_rng_state&&x.draws==z.draws&&
  x.min_leaves==z.min_leaves&&x.max_leaves==z.max_leaves&&x.basis_version==z.basis_version&&x.configured==z.configured;}
bool equal(info x,info z){return x.bank.owner==z.bank.owner&&x.bank.generation==z.bank.generation&&
  x.bank_version==z.bank_version&&equal(x.stream,z.stream)&&x.current==z.current;}
struct charges{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
charges charge(memory_budget const& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool equal(charges x,charges z){return x.current==z.current&&x.peak==z.peak&&x.allocations==z.allocations&&
  x.copies==z.copies&&x.scratch==z.scratch&&x.scratch_peak==z.scratch_peak;}
bool equal(l::resident_sample_budget x,l::resident_sample_budget z){return x.limit_bytes==z.limit_bytes&&
  x.current_bytes==z.current_bytes&&x.peak_bytes==z.peak_bytes&&x.scratch_peak_bytes==z.scratch_peak_bytes&&
  x.allocations==z.allocations&&x.tracked_copy_bytes==z.tracked_copy_bytes;}
l::rs_part_bank_stats stats(l::workspace& w,l::rs_part_bank_handle h){error e{};l::rs_part_bank_stats out{};CHECK(w.inspect_rs_part_bank(h,out,e));return out;}
void same_primary(l::rs_part_bank_stats x,l::rs_part_bank_stats z){CHECK(x.cursor_available==z.cursor_available&&
  x.next_rng_state==z.next_rng_state&&x.lineage_rounds==z.lineage_rounds);}
void stable(l::rs_part_bank_stats x,l::rs_part_bank_stats z){same_primary(x,z);CHECK(x.handle.owner==z.handle.owner&&
  x.handle.generation==z.handle.generation&&x.mode==z.mode&&x.version==z.version&&x.anchor_cut==z.anchor_cut&&
  x.donor_count==z.donor_count&&x.family.derivations==z.family.derivations&&
  x.family.pinned_sources==z.family.pinned_sources&&x.family.seed_score==z.family.seed_score&&
  x.family.seed_ua_score==z.family.seed_ua_score&&x.owned_bytes==z.owned_bytes&&
  x.reserved_bytes==z.reserved_bytes&&equal(x.controller,z.controller));}
info observe(l::workspace& w,l::rs_part_bank_handle h,memory_budget const& memory){
  const auto before=stats(w,h);const auto inventory=t::snapshot(w);const auto held=charge(memory);
  const auto owned=w.owned_bytes(),reserved=w.reserved_bytes(),count=w.inspection_count();
  l::workspace const& passive=w;info out{};error e{};++inspections;CHECK(passive.inspect_rs_part_bank_accumulation_stream(h,out,e));
  CHECK(out.bank.owner==h.owner&&out.bank.generation==h.generation&&out.bank_version==before.version&&
    out.current==(out.stream.configured&&out.stream.basis_version==out.bank_version));
  stable(before,stats(w,h));CHECK(equal(held,charge(memory))&&owned==w.owned_bytes()&&
    reserved==w.reserved_bytes()&&count==w.inspection_count());
  const auto after=t::snapshot(w);CHECK(inventory.fold_count==after.fold_count&&inventory.graph_count==after.graph_count&&
    inventory.has_part_bank==after.has_part_bank&&inventory.main_owned_bytes==after.main_owned_bytes&&
    inventory.main_reserved_bytes==after.main_reserved_bytes&&inventory.private_owned_bytes==after.private_owned_bytes&&
    inventory.private_reserved_bytes==after.private_reserved_bytes&&inventory.load_count==after.load_count&&
    inventory.inspection_count==after.inspection_count);
  return out;
}
void rejected(l::workspace& w,l::rs_part_bank_handle h){
  info out{{991,&w},337,{123,17,9,19,41,true},true};unsigned char bytes[sizeof out]{};
  memcpy(bytes,&out,sizeof out);error e{};++denials;
  CHECK(!w.inspect_rs_part_bank_accumulation_stream(h,out,e)&&e.code==errc::invalid_graph&&
    !memcmp(bytes,&out,sizeof out));
}
l::rs_part_bank_handle bank(l::workspace& w,l::rs_fold_handle c,l::rs_part_bank_mode mode){
  char name[48]{};t::leaf_name(0,name);error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_report r{};
  CHECK(w.begin_rs_part_bank("bank",c,{t::text(name),2},{},mode,h,r,e)&&r.completed&&r.published);
  CHECK(stats(w,h).version==1&&stats(w,h).donor_count==0);return h;
}
stream begin(l::workspace& w,l::rs_part_bank_handle h,uint64_t seed=0,uint64_t lo=6,uint64_t hi=6){
  error e{};report r{};const auto before=stats(w,h);
  CHECK(w.begin_rs_part_bank_accumulation_stream(h,seed,2,lo,hi,{},r,e)&&r.completed&&r.stream_committed&&r.after_current);
  const stream expected{seed,2,lo,hi,before.version,true};CHECK(equal(r.after,expected));stable(before,stats(w,h));return r.after;
}
report next(l::workspace& w,l::rs_part_bank_handle h,uint64_t loci){error e{};report r{};
  CHECK(w.continue_rs_part_bank_accumulation_stream(h,loci,{},r,e)&&r.completed&&r.stream_committed&&r.after_current);
  CHECK(r.after.basis_version==stats(w,h).version&&r.after.next_rng_state==r.accumulation.accumulation.next_rng_state);return r;
}
void primary(l::workspace& w,l::rs_part_bank_handle h){error e{};l::rs_fold_handle p{};l::resident_rs_part_bank_round_report r{};
  CHECK(w.create_rs_part_bank_round("primary",h,1979,1,{},p,r,e)&&r.completed&&r.no_eligible&&w.drop_rs_fold(p,e));
  const auto s=stats(w,h);CHECK(s.cursor_available&&s.next_rng_state==1979&&s.lineage_rounds==1);
}
unsigned status_rows(FILE* f){CHECK(!fflush(f)&&!fseek(f,0,SEEK_SET));char line[2048]{};unsigned n{};
  while(fgets(line,sizeof line,f))n+=!strncmp(line,"rs_part_bank_accumulation_status bank ",38);
  CHECK(!ferror(f)&&!fseek(f,0,SEEK_END));return n;
}
void sliced_status(l::workspace& w,l::rs_part_bank_handle h,memory_budget& main,uint32_t workers,info expected){
  memory_budget arena{16*t::mib};{
    l::command_frontend front{arena};error e{};FILE* output=tmpfile();CHECK(output);
    CHECK(front.begin(t::text("const before=1+2;rs_part_bank_accumulation_status(bank);"),e));
    const auto held=charge(main);const auto before=stats(w,h);bool ready{};unsigned local_pauses{};
    for(unsigned i=0;i<256;++i){++slices;e={};const auto p=front.refine_slice(workers,1,e);CHECK(p.rounds<=1);
      if(p.status==l::parse_status::ready){CHECK(!p.paused);ready=true;break;}
      CHECK(p.status==l::parse_status::pending&&p.paused&&e.code==errc::none);++pauses;++local_pauses;
      l::dispatch_result denied{};++dispatches;CHECK(!front.dispatch(w,output,denied,e)&&!denied.committed_commands&&ftell(output)==0);
      CHECK(equal(held,charge(main)));stable(before,stats(w,h));CHECK(equal(observe(w,h,main),expected));
    }
    CHECK(ready&&local_pauses&&ftell(output)==0&&equal(held,charge(main)));stable(before,stats(w,h));
    l::dispatch_result result{};e={};++dispatches;CHECK(front.dispatch(w,output,result,e)&&result.committed_commands==1&&!result.quit);
    CHECK(status_rows(output)==1&&equal(observe(w,h,main),expected));const auto bytes=ftell(output);
    const auto settled=front.refine_slice(workers,1,e);CHECK(settled.status==l::parse_status::ready&&!settled.calls&&!settled.rounds&&!settled.paused);
    ++dispatches;CHECK(front.dispatch(w,output,result,e)&&result.committed_commands==1&&ftell(output)==bytes&&status_rows(output)==1);
    CHECK(equal(held,charge(main)));stable(before,stats(w,h));CHECK(!fclose(output));
  }CHECK(!arena.current()&&!arena.scratch_current());
}
t::tree outside_donor(){
  // A different whole with the SAME {0,1} PRIMARY and {2..7} band clade.
  // Alter only ((2,3),4) -> ((2,4),3); no private state is injected.
  auto x=t::start(8);const auto anchor=t::join(x,0,1),ce=t::join(x,2,4),left=t::join(x,ce,3),right=t::triple(x,5);
  const auto six=t::join(x,left,right);x.root=t::join(x,anchor,six);return x;
}
void lifecycle(char const* input,char const* donor,storage_backend storage,l::rs_part_bank_mode mode,uint32_t workers){
  ++matrices;memory_budget memory{64*t::mib};{
    auto options=t::options(storage);options.workers=workers;l::workspace w{memory,options};error e{};
    const auto c=t::load(w,"carrier",input),d=t::load(w,"donor",donor);const auto h=bank(w,c,mode);
    const auto fresh=observe(w,h,memory);CHECK(!fresh.stream.configured&&!fresh.current&&equal(fresh.stream,{}));
    CHECK(equal(fresh,observe(w,h,memory)));sliced_status(w,h,memory,workers,fresh);
    rejected(w,{});rejected(w,{h.generation+1,&w});
    memory_budget foreign_memory{64*t::mib};{l::workspace foreign{foreign_memory,t::options()};rejected(foreign,h);}CHECK(!foreign_memory.current());
    primary(w,h);const auto cursor=stats(w,h);const auto saved=begin(w,h);
    const auto configured=observe(w,h,memory);CHECK(configured.current&&equal(configured.stream,saved));
    const auto zero=next(w,h,0);CHECK(equal(zero.before,zero.after)&&equal(zero.after,saved));
    CHECK(equal(configured,observe(w,h,memory)));same_primary(cursor,stats(w,h));
    rs_context_limits limits{};limits.work.max_work=0;report failed{};
    CHECK(!w.continue_rs_part_bank_accumulation_stream(h,1,limits,failed,e)&&e.code==errc::resource_limit&&!failed.stream_committed);
    CHECK(equal(failed.before,saved)&&equal(failed.after,saved)&&equal(configured,observe(w,h,memory)));
    ogi::stop_source stop{};CHECK(stop.request_stop());limits={};limits.cancellation=stop.get_token();
    CHECK(!w.continue_rs_part_bank_accumulation_stream(h,1,limits,failed,e)&&failed.cancelled&&!failed.stream_committed);
    CHECK(equal(configured,observe(w,h,memory))&&stop.stop_requested());
    l::resident_rs_part_bank_chart_add_report duplicate{};
    CHECK(w.add_rs_part_bank_chart(h,c,6,6,{},duplicate,e)&&duplicate.whole_duplicate&&!duplicate.published);
    CHECK(equal(configured,observe(w,h,memory)));
    l::resident_rs_part_bank_chart_add_report added{};
    CHECK(w.add_rs_part_bank_chart(h,d,6,6,{},added,e)&&added.completed&&added.published&&added.source_added&&!added.primary_changed);
    CHECK(stats(w,h).version==2&&stats(w,h).donor_count==1);same_primary(cursor,stats(w,h));
    const auto stale=observe(w,h,memory);CHECK(stale.stream.configured&&!stale.current&&stale.bank_version==2&&
      stale.stream.basis_version==1&&equal(stale.stream,saved));
    CHECK(configured.current&&configured.bank_version==1); // An earlier copied value remains historical.
    sliced_status(w,h,memory,workers,stale);CHECK(equal(stale,observe(w,h,memory)));
    CHECK(!w.continue_rs_part_bank_accumulation_stream(h,0,{},failed,e)&&failed.stop==l::rs_part_bank_stream_stop::stale&&!failed.stream_committed);
    CHECK(equal(stale,observe(w,h,memory)));const auto reset=begin(w,h,23,100,100);
    const auto empty=next(w,h,3);CHECK(empty.stop==l::rs_part_bank_stream_stop::no_eligible&&equal(empty.after,reset)&&
      !empty.accumulation.accumulation.sources_published);CHECK(equal(observe(w,h,memory).stream,reset));
    const auto historical=observe(w,h,memory);CHECK(w.retire_rs_part_bank(h,e));rejected(w,h);
    const auto replacement=bank(w,c,mode);CHECK(replacement.generation!=h.generation);rejected(w,h);
    CHECK(!observe(w,replacement,memory).stream.configured);CHECK(w.drop_rs_fold(c,e)&&w.drop_rs_fold(d,e));
    CHECK(!observe(w,replacement,memory).current);CHECK(w.retire_rs_part_bank(replacement,e));rejected(w,replacement);
    CHECK(historical.current&&equal(historical.stream,reset));t::empty(w);
  }CHECK(!memory.current()&&!memory.scratch_current());
}
void same_file(char const* a,char const* b){FILE* x=fopen(a,"rb"),*z=fopen(b,"rb");CHECK(x&&z);int c{},d{};
  do{c=fgetc(x);d=fgetc(z);CHECK(c==d);}while(c!=EOF);CHECK(!ferror(x)&&!ferror(z)&&!fclose(x)&&!fclose(z));
}
void save(l::workspace& w,l::rs_part_bank_handle h,char const* path,l::rs_part_bank_checkpoint_policy policy){
  l::resident_rs_part_bank_checkpoint_report r{};error e{};CHECK(w.checkpoint_rs_part_bank(h,path,policy,{},r,e)&&r.completed&&r.published);
  if(policy==l::rs_part_bank_checkpoint_policy::accumulation)CHECK(r.wire_version==4&&r.accumulation_saved&&r.accumulation_current);
}
void persistence(char const* input,char const* const* paths,storage_backend storage){
  memory_budget memory{64*t::mib};stream midpoint{},final{};l::rs_part_bank_stats final_stats{};
  {l::workspace w{memory,t::options(storage)};error e{};const auto c=t::load(w,"carrier",input);const auto h=bank(w,c,l::rs_part_bank_mode::strict);
    primary(w,h);const auto cursor=stats(w,h);begin(w,h);const auto first=next(w,h,1);
    // Exactly one six-leaf locus, with six legal moves in each triple child.
    // Locus bound1 draws nothing; seed0's two accepted bound6 draws advance
    // SplitMix state by exactly2*0x9e3779b97f4a7c15 modulo2^64.
    CHECK(first.after.next_rng_state==first_rng&&first.accumulation.accumulation.rng_draws==2&&
      first.accumulation.accumulation.sources_published==2&&stats(w,h).version==3);
    midpoint=first.after;CHECK(equal(observe(w,h,memory).stream,midpoint));same_primary(cursor,stats(w,h));
    save(w,h,paths[0],l::rs_part_bank_checkpoint_policy::accumulation);
    CHECK(equal(observe(w,h,memory).stream,midpoint)&&equal(observe(w,h,memory).stream,midpoint));
    save(w,h,paths[1],l::rs_part_bank_checkpoint_policy::accumulation);same_file(paths[0],paths[1]);
    save(w,h,paths[2],l::rs_part_bank_checkpoint_policy::family);save(w,h,paths[3],l::rs_part_bank_checkpoint_policy::continuation);
    begin(w,h,0);const auto duplicate=next(w,h,1);CHECK(duplicate.accumulation.accumulation.duplicates==2&&
      !duplicate.accumulation.accumulation.sources_published&&duplicate.after.next_rng_state==first_rng&&duplicate.after.basis_version==3);
    const auto second=next(w,h,1);CHECK(second.after.next_rng_state==second_rng&&second.accumulation.accumulation.rng_draws==2);
    final=second.after;final_stats=stats(w,h);CHECK(equal(observe(w,h,memory).stream,final));same_primary(cursor,final_stats);
    save(w,h,paths[4],l::rs_part_bank_checkpoint_policy::accumulation);CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!memory.current());
  {l::workspace w{memory,t::options(storage)};error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_restore_report r{};
    CHECK(w.restore_rs_part_bank("bank",paths[0],{},h,r,e)&&r.completed&&r.published&&r.accumulation_restored&&r.accumulation_current&&r.continuation_restored);
    const auto restored=observe(w,h,memory);CHECK(restored.current&&equal(restored.stream,midpoint));
    const auto cursor=stats(w,h);CHECK(cursor.cursor_available&&cursor.next_rng_state==1979&&cursor.lineage_rounds==1);
    const auto second=next(w,h,1);CHECK(equal(second.after,final)&&equal(observe(w,h,memory).stream,final));
    CHECK(stats(w,h).version==final_stats.version&&stats(w,h).donor_count==final_stats.donor_count);same_primary(cursor,stats(w,h));
    save(w,h,paths[5],l::rs_part_bank_checkpoint_policy::accumulation);same_file(paths[4],paths[5]);
    CHECK(w.retire_rs_part_bank(h,e));rejected(w,h);CHECK(restored.current&&equal(restored.stream,midpoint));t::empty(w);
  }CHECK(!memory.current());
  for(unsigned i=2;i<4;++i){l::workspace w{memory,t::options(storage)};error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_restore_report r{};
    CHECK(w.restore_rs_part_bank("bank",paths[i],{},h,r,e)&&r.completed&&r.published&&!r.accumulation_restored);
    const auto old=observe(w,h,memory);CHECK(!old.current&&!old.stream.configured&&equal(old.stream,{}));
    CHECK(stats(w,h).cursor_available==(i==3));report denied{};
    CHECK(!w.continue_rs_part_bank_accumulation_stream(h,0,{},denied,e)&&denied.stop==l::rs_part_bank_stream_stop::unconfigured);
    CHECK(equal(old,observe(w,h,memory))&&w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!memory.current());for(unsigned i=0;i<6;++i)CHECK(!unlink(paths[i]));
}
void grammar(){memory_budget memory{16*t::mib};
  char const* good[]{"rs_part_bank_accumulation_status(bank);","const earlier=1+2;rs_part_bank_accumulation_status(bank);const later=earlier+1;"};
  char const* bad[]{"rs_part_bank_accumulation_status();","rs_part_bank_accumulation_status(bank,1);",
    "rs_part_bank_accumulation_status(1);","rs_part_bank_accumulation_status(\"bank\");","rs_part_bank_accumulation_status(bank+0);"};
  constexpr uint32_t worker_counts[]{1,4};
  for(auto workers:worker_counts){for(auto source:good){l::command_frontend f{memory};error e{};++grammar_cases;
      CHECK(f.begin(t::text(source),e)&&f.refine(workers,e)==l::parse_status::ready);}
    for(auto source:bad){l::command_frontend f{memory};error e{};++grammar_cases;
      CHECK(f.begin(t::text(source),e)&&f.refine(workers,e)==l::parse_status::invalid&&e.code==errc::malformed);}}
  CHECK(!memory.current());
}
}
int main(){
  char directory[]="/tmp/ogi-accumulation-status-original-XXXXXX";CHECK(mkdtemp(directory));char names[8][256]{};char const* paths[6]{};
  for(unsigned i=0;i<8;++i)CHECK(snprintf(names[i],sizeof names[i],"%s/%u.pb",directory,i)>0);
  for(unsigned i=0;i<6;++i)paths[i]=names[i+2];t::write_fixture(names[0],a::singleton(),a::observations(8));
  t::write_fixture(names[1],outside_donor(),a::observations(8));
  lifecycle(names[0],names[1],storage_backend::chain,l::rs_part_bank_mode::strict,1);
  lifecycle(names[0],names[1],storage_backend::chain,l::rs_part_bank_mode::partitioned,4);
  lifecycle(names[0],names[1],storage_backend::cdra,l::rs_part_bank_mode::strict,4);
  lifecycle(names[0],names[1],storage_backend::cdra,l::rs_part_bank_mode::partitioned,1);
  persistence(names[0],paths,storage_backend::chain);persistence(names[0],paths,storage_backend::cdra);grammar();
  CHECK(!unlink(names[0])&&!unlink(names[1])&&!rmdir(directory));
  CHECK(matrices==4&&grammar_cases==14&&slices>pauses&&pauses>0);
  printf("PASS accumulation status inspections=%llu invalid=%llu slices=%llu pauses=%llu dispatches=%llu grammar=%llu matrices=%llu\n",
    (unsigned long long)inspections,(unsigned long long)denials,(unsigned long long)slices,(unsigned long long)pauses,
    (unsigned long long)dispatches,(unsigned long long)grammar_cases,(unsigned long long)matrices);
}
