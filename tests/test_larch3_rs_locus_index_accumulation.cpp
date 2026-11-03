#include "locus_selection_index_fixture.hpp"
#include "rs_part_bank_preserving_fixture.hpp"
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <unistd.h>

// Independent resident adoption controls. Held literal whole-transform models
// remain reference laws; no indexed-selector implementation supplies an oracle.
using namespace ogi_phylo;
namespace {
namespace q=locus_selection_index_test;
namespace t=rs_sampled_round_test;
namespace a=rs_part_bank_accumulate_test;
namespace g=rs_part_bank_preserving_test;
namespace l=ogi_phylo::larch3;
#define CHECK(x) INDEX_CHECK(x)
uint64_t matrices{},batches{},requests{},slices{},pauses{},dispatches{},payloads{},rollbacks{};
bool equal(l::rs_part_bank_accumulation_stream x,l::rs_part_bank_accumulation_stream z){return x.configured==z.configured&&
  x.next_rng_state==z.next_rng_state&&x.draws==z.draws&&x.min_leaves==z.min_leaves&&x.max_leaves==z.max_leaves&&x.basis_version==z.basis_version;}
l::rs_part_bank_stats stats(l::workspace& w,l::rs_part_bank_handle h){error e{};l::rs_part_bank_stats s{};CHECK(w.inspect_rs_part_bank(h,s,e));return s;}
l::rs_part_bank_accumulation_info status(l::workspace& w,l::rs_part_bank_handle h){error e{};l::rs_part_bank_accumulation_info s{};CHECK(w.inspect_rs_part_bank_accumulation_stream(h,s,e));return s;}
void cursor(l::rs_part_bank_stats x,l::rs_part_bank_stats z){CHECK(x.cursor_available==z.cursor_available&&x.next_rng_state==z.next_rng_state&&x.lineage_rounds==z.lineage_rounds);}
void stable(l::rs_part_bank_stats x,l::rs_part_bank_stats z){cursor(x,z);CHECK(x.version==z.version&&x.donor_count==z.donor_count&&
  x.family.derivations==z.family.derivations&&x.family.pinned_sources==z.family.pinned_sources&&x.owned_bytes==z.owned_bytes&&
  x.reserved_bytes==z.reserved_bytes&&x.controller.current_bytes==z.controller.current_bytes);}
l::rs_part_bank_handle bank(l::workspace& w,l::rs_fold_handle c,bool strict){char name[48]{};t::leaf_name(0,name);error e{};
  l::rs_part_bank_handle h{};l::resident_rs_part_bank_report r{};
  CHECK(w.begin_rs_part_bank("bank",c,{t::text(name),2},{},strict?l::rs_part_bank_mode::strict:l::rs_part_bank_mode::partitioned,h,r,e)&&r.completed&&r.published);return h;
}
a::bank model(l::workspace& w,l::rs_fold_handle c,bool strict){error e{};const auto* f=w.rs_fold_view(c,e);CHECK(f);a::bank b{};
  b.carrier=t::read(*f);b.anchor=3;b.strict=strict;t::observations(*f,t::weighted_data(),14);return b;
}
void state(l::rs_part_bank_stats const& s,a::bank const& b){CHECK(s.version==b.count+1&&s.donor_count==b.count&&
  s.family.derivations==1&&s.family.pinned_sources==1);}
void primary(l::workspace& w,l::rs_part_bank_handle h){error e{};l::rs_fold_handle p{};l::resident_rs_part_bank_round_report r{};
  CHECK(w.create_rs_part_bank_round("primary",h,1979,1,{},p,r,e)&&r.completed&&r.no_eligible&&w.drop_rs_fold(p,e));}
void begin(l::workspace& w,l::rs_part_bank_handle h,uint64_t seed){error e{};l::resident_rs_part_bank_accumulation_stream_report r{};
  CHECK(w.begin_rs_part_bank_accumulation_stream(h,seed,2,6,6,{},r,e)&&r.completed&&r.stream_committed&&r.after_current);}
void save(l::workspace& w,l::rs_part_bank_handle h,char const* path){error e{};l::resident_rs_part_bank_checkpoint_report r{};
  CHECK(w.checkpoint_rs_part_bank(h,path,l::rs_part_bank_checkpoint_policy::accumulation,{},r,e)&&r.completed&&r.published&&r.accumulation_saved&&r.wire_version==4);}
void same_file(char const* a,char const* b){FILE* x=fopen(a,"rb"),*z=fopen(b,"rb");CHECK(x&&z);int c{},d{};
  do{c=fgetc(x);d=fgetc(z);CHECK(c==d);}while(c!=EOF);CHECK(!ferror(x)&&!ferror(z)&&!fclose(x)&&!fclose(z));}
void compare(l::resident_rs_part_bank_accumulate_report const& r,l::rs_part_bank_accumulate_trace const& tr,a::model const& m){
  CHECK(r.completed&&m.completed&&r.next_rng_available&&r.initial_rng_state==m.initial&&r.next_rng_state==m.attempted&&
    r.attempted_rng_state==m.attempted&&r.rng_draws==m.rng&&r.loci_attempted==m.locus_count&&r.loci_completed==m.loci_completed&&
    r.draws_attempted==m.proposal_count&&r.proposals_completed==m.proposals_completed&&r.materialized==m.materialized&&
    r.admissible==m.admissible&&r.rejected==m.rejected&&r.duplicates==m.duplicates&&r.sources_staged==m.staged&&
    r.sources_published==m.staged&&r.primary_changes==m.primary_changes&&tr.completed&&tr.loci.size()==m.locus_count&&tr.proposals.size()==m.proposal_count);
  CHECK(r.work==r.control_work+r.selection_work+r.proposal_work+r.inspection_work+r.stage_work&&!r.query.current_bytes);
  state(r.before,m.before);state(r.after,m.after);cursor(r.before,r.after);uint64_t selection_work{},rng{};
  for(unsigned i=0;i<m.locus_count;++i){const auto& x=tr.loci[i];const auto& z=m.loci[i];selection_work+=x.selection_work;rng+=x.rng_draws;
    CHECK(x.ordinal==z.ordinal&&x.eligible_loci==z.eligible&&x.selected_ordinal==z.selected_ordinal&&x.cut==z.cut&&
      x.initial_rng_state==z.initial&&x.final_rng_state==z.final&&x.rng_draws==z.rng&&x.first_proposal==z.first&&
      x.proposals_attempted==z.attempted&&x.proposals_completed==z.completed_proposals&&x.completed==z.completed&&x.selected==z.selected&&x.no_eligible==z.no_eligible);
    if(x.selected)CHECK(x.part_leaves==6&&x.child_leaves[0]==3&&x.child_leaves[1]==3);
  }
  CHECK(selection_work==r.selection_work&&rng==r.rng_draws);
  for(unsigned i=0;i<m.proposal_count;++i){const auto& x=tr.proposals[i];const auto& z=m.proposals[i];CHECK(x.locus==z.locus&&x.draw==z.draw&&
    x.slot==z.slot&&x.ordinal==z.ordinal&&x.cut==z.selected.cut&&x.target==z.selected.target&&x.initial_rng_state==z.initial&&
    x.final_rng_state==z.final&&x.rng_draws==z.rng&&x.materialized&&x.inspection_completed&&x.observations_compatible&&x.admissible&&!x.rejected&&!z.rejected&&
    x.whole_duplicate==z.duplicate&&x.staged==z.staged&&x.primary_changed==z.primary_changed&&x.completed==z.completed);}
  if(m.locus_count>=2){CHECK(!r.selection.scan_work&&tr.loci[0].selection_work>tr.loci[m.locus_count-1].selection_work);}
  if(m.locus_count==1&&m.loci[0].selected)CHECK(r.selection.scan_work>0);
}
a::model truth(a::bank const& before,uint64_t seed,unsigned loci,bool preserving){
  const auto plain=a::predict(before,seed,loci,2,6,6);const auto safe=g::predict(before,seed,loci,2,6,6);
  // All selected triple moves stay outside PRIMARY and retain both six-leaf
  // band clades, so this literal workload has equal unrestricted/safe laws.
  CHECK(plain.completed&&safe.base.completed&&plain.attempted==safe.base.attempted);
  CHECK(plain.after.count==safe.base.after.count);for(unsigned i=0;i<=plain.after.count;++i)CHECK(a::same(a::source(plain.after,i),a::source(safe.base.after,i)));
  return preserving?safe.base:plain;
}
l::resident_rs_part_bank_accumulate_report direct(l::workspace& w,l::rs_part_bank_handle h,a::model const& expected,bool preserving,uint64_t requested=q::none){
  memory_budget trace_owner{16*q::mib};l::resident_rs_part_bank_accumulate_report result{};{
    l::rs_part_bank_preserving_trace tr{trace_owner};l::resident_rs_part_bank_preserving_report safe{};error e{};++batches;
    const auto loci=requested==q::none?expected.locus_count:requested;
    if(preserving){CHECK(w.accumulate_rs_part_bank_chart_preserving(h,expected.initial,loci,2,6,6,{},safe,e,&tr));result=safe.accumulation;
      CHECK(safe.work==safe.collection_work+safe.protection_work+result.work&&tr.preserving.size()==expected.proposal_count);}
    else CHECK(w.accumulate_rs_part_bank_chart(h,expected.initial,loci,2,6,6,{},result,e,&tr.accumulation));
    compare(result,tr.accumulation,expected);state(stats(w,h),expected.after);
  }CHECK(!trace_owner.current());return result;
}
struct blob{uint8_t* bytes{};size_t size{};explicit blob(char const* path){FILE* f=fopen(path,"rb");CHECK(f&&!fseek(f,0,SEEK_END));const auto n=ftell(f);
  CHECK(n>0&&n<8*int64_t(q::mib)&&!fseek(f,0,SEEK_SET));size=size_t(n);bytes=static_cast<uint8_t*>(malloc(size));CHECK(bytes&&fread(bytes,1,size,f)==size&&!fclose(f));}
  ~blob(){free(bytes);}blob(blob const&)=delete;};
uint64_t word(blob const& b,size_t at){CHECK(at<=b.size&&b.size-at>=8);uint64_t x{};for(unsigned i=0;i<8;++i)x|=uint64_t(b.bytes[at+i])<<(8*i);return x;}
void roster(char const* path,char const* payload,a::bank const& expected){
  // Parse the held wire4 frame envelope, then reload each real owned payload
  // AFTER its bank/source retirement. No score or witness authority is inferred.
  blob b{path};CHECK(b.size>=216&&!memcmp(b.bytes,"L3PBANK\0",8)&&word(b,8)==4&&word(b,24)==expected.count+1&&word(b,32)==expected.count);
  size_t at=216;CHECK(word(b,at)==uint64_t(!expected.strict)&&word(b,at+8)==1&&word(b,at+16)==1);at+=24+48;
  constexpr unsigned sizes[]{2,1,1};for(unsigned group=0;group<3;++group){CHECK(word(b,at)==sizes[group]);at+=8;
    for(unsigned i=0;i<sizes[group];++i){const auto n=word(b,at);at+=8;char name[48]{};t::leaf_name(group==2?1:group==1?0:i,name);
      CHECK(n==strlen(name)&&n<=b.size-at&&!memcmp(b.bytes+at,name,size_t(n)));at+=size_t(n);}}
  memory_budget memory{64*q::mib};for(unsigned i=0;i<=expected.count;++i){CHECK(word(b,at)==i&&word(b,at+8)==uint64_t(i?rs_normalization::explicit_binary:rs_normalization::input_order_left_comb)&&word(b,at+16)==1);
    const auto n=word(b,at+24);at+=32;CHECK(n&&n<=b.size-at);FILE* f=fopen(payload,"wb");CHECK(f&&fwrite(b.bytes+at,1,size_t(n),f)==n&&!fclose(f));at+=size_t(n);
    {l::workspace fresh{memory,t::options()};error e{};const auto h=t::load(fresh,"payload",payload);const auto* source=fresh.rs_fold_view(h,e);CHECK(source);
      CHECK(a::same(t::read(*source),a::source(expected,i)));t::observations(*source,t::weighted_data(),14);CHECK(fresh.drop_rs_fold(h,e));t::empty(fresh);++payloads;
    }CHECK(!memory.current()&&!unlink(payload));
  }CHECK(at+8==b.size&&!memcmp(b.bytes+at,"L3PBEND\0",8));
}
void direct_matrix(char const* input,char const* whole,char const* split,char const* payload,storage_backend storage,bool strict,bool preserving){
  ++matrices;memory_budget memory{64*q::mib};a::bank initial{},final{};uint64_t final_rng{};
  {l::workspace w{memory,t::options(storage)};error e{};const auto c=t::load(w,"carrier",input);initial=model(w,c,strict);const auto h=bank(w,c,strict);primary(w,h);
    const auto cursor_before=stats(w,h);direct(w,h,truth(initial,7,0,preserving),preserving);stable(cursor_before,stats(w,h));
    const auto expected=truth(initial,7,3,preserving);const auto report=direct(w,h,expected,preserving);
    CHECK(report.sources_published>0&&report.query.peak_bytes>0);cursor(cursor_before,stats(w,h));final=expected.after;final_rng=expected.attempted;
    begin(w,h,final_rng);save(w,h,whole);CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!memory.current());
  {l::workspace w{memory,t::options(storage)};error e{};const auto c=t::load(w,"carrier",input);const auto h=bank(w,c,strict);primary(w,h);
    auto current=initial;uint64_t rng=7;for(unsigned i=0;i<3;++i){const auto expected=truth(current,rng,1,preserving);direct(w,h,expected,preserving);current=expected.after;rng=expected.attempted;}
    CHECK(rng==final_rng&&current.count==final.count);for(unsigned i=0;i<=final.count;++i)CHECK(a::same(a::source(current,i),a::source(final,i)));
    begin(w,h,rng);save(w,h,split);CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!memory.current());same_file(whole,split);roster(whole,payload,final);CHECK(!unlink(whole)&&!unlink(split));
}
l::resident_rs_part_bank_accumulation_stream_report request(l::workspace& w,l::rs_part_bank_handle h,uint64_t loci,rs_context_limits limits,bool success){
  error e{};l::resident_rs_part_bank_accumulation_stream_report r{};++requests;
  CHECK(w.continue_rs_part_bank_accumulation_stream(h,loci,limits,r,e)==success);
  CHECK(r.work==r.control_work+r.accumulation.work&&r.completed==success&&r.stream_committed==success);
  if(!success)CHECK(e.code!=errc::none&&!r.accumulation.accumulation.sources_published&&equal(r.before,r.after));return r;
}
void rollback(char const* input,char const* before_path,char const* after_path){memory_budget memory{64*q::mib};{
  l::workspace w{memory,t::options()};error e{};const auto c=t::load(w,"carrier",input);auto h=bank(w,c,true);primary(w,h);begin(w,h,7);
  const auto full=request(w,h,3,{},true);CHECK(full.work>1);CHECK(w.retire_rs_part_bank(h,e));h=bank(w,c,true);primary(w,h);begin(w,h,7);
  const auto before=status(w,h);const auto bank_before=stats(w,h);save(w,h,before_path);
  for(unsigned why=0;why<4;++why){rs_context_limits limits{};ogi::stop_source stop{};
    if(why==0)limits.work.max_work=0;if(why==1)limits.work.max_work=full.work-1;
    if(why==2){const auto* source=w.rs_fold_view(c,e);CHECK(source);limits.max_classes=source->observations().class_count()-1;}
    if(why==3){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
    const auto denied=request(w,h,3,limits,false);if(why==1)CHECK(denied.accumulation.accumulation.sources_staged>0);
    if(why==3)CHECK(denied.cancelled);const auto after=status(w,h);CHECK(after.current&&after.bank_version==before.bank_version&&equal(after.stream,before.stream));stable(bank_before,stats(w,h));++rollbacks;
  }
  // An external trace allocation failure is another real transaction boundary.
  {memory_budget trace_owner{0};l::rs_part_bank_preserving_trace trace{trace_owner};l::resident_rs_part_bank_accumulation_stream_report denied{};
    CHECK(!w.continue_rs_part_bank_accumulation_stream(h,3,{},denied,e,&trace)&&!denied.stream_committed&&!denied.accumulation.accumulation.sources_published);
    CHECK(equal(status(w,h).stream,before.stream));stable(bank_before,stats(w,h));++rollbacks;}
  save(w,h,after_path);same_file(before_path,after_path);CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
}CHECK(!memory.current()&&!unlink(before_path)&&!unlink(after_path));}
void empty_domain(char const* input){memory_budget memory{64*q::mib};{
  l::workspace w{memory,t::options()};error e{};const auto c=t::load(w,"carrier",input);const auto h=bank(w,c,true);const auto initial=model(w,c,true);
  for(unsigned safe=0;safe<2;++safe){const auto expected=truth(initial,23,3,bool(safe));CHECK(expected.no_eligible&&expected.locus_count==1&&!expected.proposal_count);
    const auto actual=direct(w,h,expected,bool(safe),3);CHECK(actual.no_eligible_loci&&!actual.rng_draws&&!actual.sources_published&&actual.next_rng_state==23);}
  CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
}CHECK(!memory.current());}
void authored(char const* input,char const* direct_path,char const* mid_path,char const* full_path,char const* resumed_path,char const* payload,storage_backend storage,uint32_t workers){
  memory_budget memory{64*q::mib},arena{16*q::mib};a::bank initial{},final{};uint64_t midpoint_rng{},final_rng{};
  // Freeze the literal model before any authored command is dispatched.
  {memory_budget owner{64*q::mib};rs_fold source{};q::initialize(source,owner,q::several(),storage);initial.carrier=t::read(source);initial.anchor=3;initial.strict=true;
    const auto first=truth(initial,7,1,true),whole=truth(initial,7,3,true);const auto tail=truth(first.after,first.attempted,2,true);
    CHECK(tail.attempted==whole.attempted&&tail.after.count==whole.after.count);final=whole.after;midpoint_rng=first.attempted;final_rng=whole.attempted;
  }
  {auto options=t::options(storage);options.workers=workers;l::workspace w{memory,options};l::command_frontend front{arena};error e{};FILE* output=tmpfile();CHECK(output);
    char prefix[1024]{};CHECK(snprintf(prefix,sizeof prefix,"load(raw,\"%s\");rs_fold_input(carrier,raw);drop(raw);rs_part_bank_begin(bank,carrier,clade(\"sampled-leaf-00\",2));rs_drop(carrier);",input)>0);
    char program[4096]{};CHECK(snprintf(program,sizeof program,
      "%srs_part_bank_accumulate_preserving(bank,7,3,2,6,6);rs_part_bank_accumulation_begin(bank,%llu,2,6,6);rs_part_bank_checkpoint(bank,\"%s\",accumulation);rs_part_bank_retire(bank);"
      "%srs_part_bank_accumulation_begin(bank,7,2,6,6);rs_part_bank_accumulation_next(bank,1);rs_part_bank_checkpoint(bank,\"%s\",accumulation);rs_part_bank_accumulation_next(bank,2);rs_part_bank_checkpoint(bank,\"%s\",accumulation);rs_part_bank_retire(bank);",
      prefix,(unsigned long long)final_rng,direct_path,prefix,mid_path,full_path)>0);
    const auto main_before=memory.current(),allocations_before=memory.allocation_count(),copies_before=memory.tracked_copy_bytes();
    CHECK(front.begin(t::text(program),e));bool ready{};unsigned local_pauses{};
    for(unsigned i=0;i<2048;++i){++slices;e={};const auto progress=front.refine_slice(workers,1,e);CHECK(progress.rounds<=1);
      if(progress.status==l::parse_status::ready){CHECK(!progress.paused);ready=true;break;}
      CHECK(progress.status==l::parse_status::pending&&progress.paused);++pauses;++local_pauses;l::dispatch_result denied{};++dispatches;
      CHECK(!front.dispatch(w,output,denied,e)&&!denied.committed_commands&&ftell(output)==0&&!w.object_count()&&!w.load_count()&&
        memory.current()==main_before&&memory.allocation_count()==allocations_before&&memory.tracked_copy_bytes()==copies_before);
      CHECK(access(direct_path,F_OK)&&access(mid_path,F_OK)&&access(full_path,F_OK));
    }
    CHECK(ready&&local_pauses&&ftell(output)==0&&memory.current()==main_before&&memory.allocation_count()==allocations_before&&
      memory.tracked_copy_bytes()==copies_before);l::dispatch_result result{};e={};++dispatches;
    CHECK(front.dispatch(w,output,result,e)&&result.committed_commands==20&&!result.quit);CHECK(ftell(output)>0);t::empty(w);
    const auto bytes=ftell(output);const auto loads=w.load_count();const auto settled=front.refine_slice(workers,1,e);CHECK(settled.status==l::parse_status::ready&&!settled.calls&&!settled.rounds);
    ++dispatches;CHECK(front.dispatch(w,output,result,e)&&result.committed_commands==20&&ftell(output)==bytes&&w.load_count()==loads);CHECK(!fclose(output));
    same_file(direct_path,full_path);
  }CHECK(!memory.current()&&!arena.current());roster(full_path,payload,final);
  {l::workspace w{memory,t::options(storage)};error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_restore_report restored{};
    CHECK(w.restore_rs_part_bank("bank",mid_path,{},h,restored,e)&&restored.accumulation_restored&&restored.accumulation_current);
    const auto observed=status(w,h);CHECK(observed.current&&observed.stream.next_rng_state==midpoint_rng);
    const auto tail=request(w,h,2,{},true);CHECK(tail.after.next_rng_state==final_rng);state(stats(w,h),final);save(w,h,resumed_path);
    CHECK(w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!memory.current());same_file(full_path,resumed_path);roster(resumed_path,payload,final);
  CHECK(!unlink(direct_path)&&!unlink(mid_path)&&!unlink(full_path)&&!unlink(resumed_path));
}
}
int main(){char directory[]="/tmp/ogi-locus-index-resident-original-XXXXXX";CHECK(mkdtemp(directory));char names[7][256]{};
  for(unsigned i=0;i<7;++i)CHECK(snprintf(names[i],sizeof names[i],"%s/%u.pb",directory,i)>0);
  t::write_fixture(names[0],q::several(),t::weighted_data());t::write_fixture(names[5],q::empty(),t::weighted_data());
  constexpr storage_backend stores[]{storage_backend::chain,storage_backend::cdra};
  for(auto storage:stores)for(unsigned strict=0;strict<2;++strict)for(unsigned safe=0;safe<2;++safe)
    direct_matrix(names[0],names[1],names[2],names[6],storage,bool(strict),bool(safe));
  empty_domain(names[5]);rollback(names[0],names[1],names[2]);
  authored(names[0],names[1],names[2],names[3],names[4],names[6],storage_backend::chain,1);
  authored(names[0],names[1],names[2],names[3],names[4],names[6],storage_backend::cdra,4);
  CHECK(!unlink(names[0])&&!unlink(names[5])&&!rmdir(directory));CHECK(matrices==8&&batches==42&&rollbacks==5&&slices>pauses&&pauses>0);
  printf("PASS resident locus index matrices=%llu batches=%llu stream_requests=%llu rollbacks=%llu slices=%llu pauses=%llu dispatches=%llu retired_payloads=%llu\n",
    (unsigned long long)matrices,(unsigned long long)batches,(unsigned long long)requests,(unsigned long long)rollbacks,
    (unsigned long long)slices,(unsigned long long)pauses,(unsigned long long)dispatches,(unsigned long long)payloads);
}
