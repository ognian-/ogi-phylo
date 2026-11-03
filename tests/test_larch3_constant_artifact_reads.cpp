#include "locus_selection_index_fixture.hpp"
#include "rs_part_bank_preserving_fixture.hpp"
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <unistd.h>

// Independent App320 original, frozen against held0df0b29 interfaces/fixtures.
// Expected laws come from literal zero/path values and held whole-tree math;
// no producer fact decoder or new private implementation is an oracle.
using namespace ogi_phylo;
namespace {
namespace t=rs_sampled_round_test;
namespace q=locus_selection_index_test;
namespace a=rs_part_bank_accumulate_test;
namespace g=rs_part_bank_preserving_test;
namespace l=ogi_phylo::larch3;
#define CHECK(x) INDEX_CHECK(x)
constexpr uint64_t final_rng=13064056694810536062ULL;
uint64_t submissions{},slices{},pauses{},dispatches{},rejections{},matrices{},sticky_failures{};
struct charges{uint64_t live,peak,allocations,copies,scratch,scratch_peak;};
charges charge(memory_budget const& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool equal(charges a,charges b){return a.live==b.live&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
void quoted(char const* path,char* out,size_t capacity){size_t used{};CHECK(capacity>=3);out[used++]='"';
  for(auto p=path;*p;++p){if(*p=='"'||*p=='\\'){CHECK(used+2<capacity);out[used++]='\\';}else CHECK(used+1<capacity);out[used++]=*p;}
  CHECK(used+1<capacity);out[used++]='"';out[used]=0;
}
void same_file(char const* a,char const* b){FILE* x=fopen(a,"rb"),*z=fopen(b,"rb");CHECK(x&&z);int c{},d{};
  do{c=fgetc(x);d=fgetc(z);CHECK(c==d);}while(c!=EOF);CHECK(!ferror(x)&&!ferror(z)&&!fclose(x)&&!fclose(z));}
struct status_row{uint64_t version{},configured{},current{},rng{},draws{},low{},high{},basis{},metadata{};};
status_row output_status(FILE* output){CHECK(!fflush(output)&&!fseek(output,0,SEEK_SET));char line[16384]{};unsigned rows{};status_row result{};
  auto field=[](char const* row,char const* name){char key[64]{};CHECK(snprintf(key,sizeof key," %s=",name)>0);const auto* at=strstr(row,key);CHECK(at);
    unsigned long long value{};CHECK(sscanf(at+strlen(key),"%llu",&value)==1);return uint64_t(value);};
  while(fgets(line,sizeof line,output))if(!strncmp(line,"rs_part_bank_accumulation_status bank ",38)){++rows;
    result={field(line,"bank_version"),field(line,"configured"),field(line,"current"),field(line,"rng"),field(line,"draws"),
      field(line,"min_leaves"),field(line,"max_leaves"),field(line,"basis_version"),field(line,"metadata_only")};}
  CHECK(rows==1&&!ferror(output)&&!fseek(output,0,SEEK_END));return result;
}
void save(l::workspace& w,l::rs_part_bank_handle bank,char const* path){error e{};l::resident_rs_part_bank_checkpoint_report r{};
  CHECK(w.checkpoint_rs_part_bank(bank,path,l::rs_part_bank_checkpoint_policy::accumulation,{},r,e)&&r.completed&&r.published&&r.accumulation_saved);}
uint64_t literal_control(char const* input,char const* output,storage_backend storage,uint64_t seed=0){memory_budget memory{64*q::mib};uint64_t version{};{
  l::workspace w{memory,t::options(storage)};error e{};const auto c=t::load(w,"carrier",input);const auto* source=w.rs_fold_view(c,e);CHECK(source);
  a::bank literal{};literal.carrier=t::read(*source);literal.anchor=3;literal.strict=true;
  const auto expected=g::predict(literal,seed,2,2,6,6);CHECK(expected.base.completed&&expected.base.rng==6&&expected.base.attempted==final_rng+seed);
  char name[48]{};t::leaf_name(0,name);l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report prepared{};
  // Match the command's request; the workspace applies its same finite ceiling.
  rs_part_family_limits family_limits{};family_limits.kernel.work.max_work=__UINT64_MAX__;
  CHECK(w.begin_rs_part_bank("bank",c,{t::text(name),2},family_limits,bank,prepared,e)&&w.drop_rs_fold(c,e));
  l::resident_rs_part_bank_accumulation_stream_report begin{},next{};
  CHECK(w.begin_rs_part_bank_accumulation_stream(bank,seed,2,6,6,{},begin,e)&&begin.after.next_rng_state==seed);
  CHECK(w.continue_rs_part_bank_accumulation_stream(bank,2,{},next,e)&&next.completed&&next.stream_committed&&next.after_current&&
    next.after.next_rng_state==final_rng+seed&&next.accumulation.accumulation.rng_draws==6&&
    next.accumulation.accumulation.sources_published==expected.base.staged);
  version=expected.base.after.count+1;CHECK(next.after.basis_version==version);save(w,bank,output);
  CHECK(w.retire_rs_part_bank(bank,e));t::empty(w);
}CHECK(!memory.current());return version;}
void denied(l::command_frontend& front,l::workspace& w,FILE* output,memory_budget& memory){
  const auto before=charge(memory);const auto objects=w.object_count(),loads=w.load_count();const auto bytes=ftell(output);error e{};l::dispatch_result result{};++dispatches;
  CHECK(!front.dispatch(w,output,result,e)&&!result.committed_commands&&ftell(output)==bytes&&
    objects==w.object_count()&&loads==w.load_count()&&equal(before,charge(memory)));
}
l::parse_status refine(l::command_frontend& front,l::workspace& w,FILE* output,memory_budget& memory,uint32_t workers){
  for(unsigned i=0;i<2048;++i){error e{};++slices;const auto progress=front.refine_slice(workers,1,e);CHECK(progress.rounds<=1);
    if(progress.status!=l::parse_status::pending){CHECK(!progress.paused);return progress.status;}
    CHECK(progress.paused&&e.code==errc::none);++pauses;denied(front,w,output,memory);
  }CHECK(false);return l::parse_status::invalid;
}
void invalid(l::command_frontend& front,l::workspace& w,FILE* output,memory_budget& memory,uint32_t workers,char const* text,char const* message,char const* mark,unsigned shift=0){
  error e{};const auto before=charge(memory);const auto bytes=ftell(output);++submissions;++rejections;CHECK(front.begin(t::text(text),e));
  const auto* at=strstr(text,mark);CHECK(at);
  CHECK(front.refine(workers,e)==l::parse_status::invalid&&e.code==errc::malformed&&strstr(e.message,message)&&e.offset==uint64_t(at-text)+shift);
  denied(front,w,output,memory);CHECK(equal(before,charge(memory))&&ftell(output)==bytes);
}
void program(char* out,size_t capacity,char const* input,char const* output,uint64_t seed=0){char in[768]{},sink[768]{};quoted(input,in,sizeof in);quoted(output,sink,sizeof sink);
  const auto size=snprintf(out,capacity,
    "const zero=0;const seed=zero+%llu;const seed_alias=seed;const one=1;const draws=one+one;const low=draws*3;const high=low;const steps=draws;"
    "const origin=%s;const first=origin;const input=first;const destination=%s;const sink=destination;const sink_alias=sink;"
    "const c00=zero;const c01=c00;const c02=c01;const c03=c02;const c04=c03;const c05=c04;const c06=c05;const c07=c06;"
    "help;load(raw,input);rs_fold_input(carrier,raw);drop(raw);rs_part_bank_begin(bank,carrier,clade(\"sampled-leaf-00\",2));rs_drop(carrier);"
    "rs_part_bank_accumulation_begin(bank,zero+seed_alias+c07,draws,low,high);rs_part_bank_accumulation_next(bank,steps+zero);"
    "rs_part_bank_accumulation_status(bank);rs_part_bank_checkpoint(bank,sink_alias,accumulation);rs_part_bank_retire(bank);",(unsigned long long)seed,in,sink);
  CHECK(size>0&&size_t(size)<capacity);unsigned declarations{};for(auto p=out;(p=strstr(p,"const "));p+=6)++declarations;CHECK(declarations==22);
}
void matrix(char const* input,char const* actual,char const* control,storage_backend storage,uint32_t workers,bool split){
  ++matrices;const auto version=literal_control(input,control,storage);uint64_t restore_version=version,restore_rng=final_rng;
  char edited_actual[320]{},edited_control[320]{};char const* restore_path=actual;
  memory_budget memory{64*q::mib},arena{16*q::mib};{
    auto options=t::options(storage);options.workers=workers;l::workspace w{memory,options};l::command_frontend front{arena};FILE* output=tmpfile();CHECK(output);
    char source[4096]{};program(source,sizeof source,input,actual);error e{};const auto before=charge(memory);++submissions;
    if(split){const auto* literal=strstr(source,"const origin=");CHECK(literal);const auto at=size_t(literal-source)+strlen("const origin=")+1;
      CHECK(source[at-1]=='"'&&front.begin({reinterpret_cast<uint8_t const*>(source),at},e));
      CHECK(refine(front,w,output,memory,workers)==l::parse_status::need_input&&ftell(output)==0&&equal(before,charge(memory))&&access(actual,F_OK));denied(front,w,output,memory);
      CHECK(front.append({reinterpret_cast<uint8_t const*>(source+at),strlen(source)-at},e));
    }else CHECK(front.begin(t::text(source),e));
    CHECK(refine(front,w,output,memory,workers)==l::parse_status::ready&&ftell(output)==0&&equal(before,charge(memory))&&access(actual,F_OK));
    l::dispatch_result result{};++dispatches;CHECK(front.dispatch(w,output,result,e)&&result.committed_commands==11&&!result.quit);
    const auto row=output_status(output);CHECK(row.version==version&&row.configured==1&&row.current==1&&row.rng==final_rng&&row.draws==2&&
      row.low==6&&row.high==6&&row.basis==version&&row.metadata==1);same_file(actual,control);t::empty(w);
    const auto bytes=ftell(output);const auto loads=w.load_count();const auto held=charge(memory);const auto runs=front.metrics().rule_runs;
    CHECK(front.refine(workers,e)==l::parse_status::ready&&front.metrics().rule_runs==runs);++dispatches;
    CHECK(front.dispatch(w,output,result,e)&&result.committed_commands==11&&ftell(output)==bytes&&loads==w.load_count()&&equal(held,charge(memory)));
    // New source submissions retire all constant/path bindings; surviving
    // metadata/file ownership does not make an old binding available again.
    invalid(front,w,output,memory,workers,"const fresh=zero;help;","unknown constant name","=zero",1);
    invalid(front,w,output,memory,workers,"rs_part_bank_restore(bank,input);","unknown constant name",",input)",1);
    invalid(front,w,output,memory,workers,"const self=self;help;","unknown constant name","=self",1);
    invalid(front,w,output,memory,workers,"const zero=0;const zero=1;help;","duplicate constant name","const zero=1",6);
    invalid(front,w,output,memory,workers,"const p=\"x\";const alias=p;rs_part_bank_accumulation_begin(bank,alias,2,6,6);","numeric expression requires a uint64 constant",",alias,",1);
    invalid(front,w,output,memory,workers,"const n=0;const alias=n;load(raw,alias);","path argument requires a path constant",",alias)",1);
    invalid(front,w,output,memory,workers,"const p=later;const later=\"x\";load(raw,p);","unknown constant name","=later",1);
    invalid(front,w,output,memory,workers,R"(const p="bad\q";help;)","path escape must be backslash","\"bad");
    invalid(front,w,output,memory,workers,"const max=18446744073709551615;const bad=max+1;const unknown=absent;help;","addition overflow","+1");
    char too_many[1024]{};size_t used{};for(unsigned i=0;i<23;++i){const auto n=i?snprintf(too_many+used,sizeof too_many-used,"const c%02u=c%02u;",i,i-1):snprintf(too_many,sizeof too_many,"const c00=0;");
      CHECK(n>0&&size_t(n)<sizeof too_many-used);used+=size_t(n);}
    invalid(front,w,output,memory,workers,too_many,"exceeds 22 constant declarations","c22");
    // Accepted but undispatched source is retired by begin() before a rejected
    // replacement. It cannot recreate the already-owned checkpoint or bank.
    ++submissions;CHECK(front.begin(t::text(source),e)&&refine(front,w,output,memory,workers)==l::parse_status::ready);
    invalid(front,w,output,memory,workers,"const missing=gone;help;","unknown constant name","=gone",1);
    CHECK(w.load_count()==loads&&ftell(output)==bytes);same_file(actual,control);
    if(split){
      // A changed numeric origin and a changed quoted output origin belong to
      // the new submission, even though all alias spellings remain identical.
      CHECK(snprintf(edited_actual,sizeof edited_actual,"%s.edited",actual)>0&&snprintf(edited_control,sizeof edited_control,"%s.edited",control)>0);
      restore_version=literal_control(input,edited_control,storage,7);restore_rng=final_rng+7;restore_path=edited_actual;
      CHECK(!fclose(output));output=tmpfile();CHECK(output);program(source,sizeof source,input,edited_actual,7);e={};++submissions;
      const auto unchanged=charge(memory);CHECK(front.begin(t::text(source),e)&&refine(front,w,output,memory,workers)==l::parse_status::ready&&
        equal(unchanged,charge(memory))&&ftell(output)==0&&access(edited_actual,F_OK));
      ++dispatches;CHECK(front.dispatch(w,output,result,e)&&result.committed_commands==11&&w.load_count()==loads+1);
      const auto changed=output_status(output);CHECK(changed.current==1&&changed.rng==restore_rng&&changed.version==restore_version&&changed.basis==restore_version);
      same_file(edited_actual,edited_control);t::empty(w);const auto once=ftell(output);++dispatches;
      CHECK(front.dispatch(w,output,result,e)&&result.committed_commands==11&&ftell(output)==once);
    }else{
      char missing[320]{},literal[768]{},failed_source[1024]{};CHECK(snprintf(missing,sizeof missing,"%s.absent",actual)>0&&access(missing,F_OK));quoted(missing,literal,sizeof literal);
      CHECK(snprintf(failed_source,sizeof failed_source,"const p=%s;const alias=p;help;load(raw,alias);",literal)>0);e={};++submissions;
      CHECK(front.begin(t::text(failed_source),e)&&refine(front,w,output,memory,workers)==l::parse_status::ready);
      l::dispatch_result failed{};++dispatches;CHECK(!front.dispatch(w,output,failed,e)&&failed.committed_commands==1&&e.code==errc::io);
      const auto stopped=ftell(output);e={};CHECK(front.refine(workers,e)==l::parse_status::ready);++dispatches;
      CHECK(!front.dispatch(w,output,failed,e)&&failed.committed_commands==1&&e.code==errc::io&&ftell(output)==stopped&&w.load_count()==loads);++sticky_failures;t::empty(w);
    }
    CHECK(!fclose(output));
  }CHECK(!memory.current()&&!arena.current());
  // The checkpoint remains usable after its command source and bank retire.
  {l::workspace fresh{memory,t::options(storage)};error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_restore_report restored{};
    CHECK(fresh.restore_rs_part_bank("bank",restore_path,{},h,restored,e)&&restored.accumulation_restored&&restored.accumulation_current);
    l::rs_part_bank_accumulation_info info{};CHECK(fresh.inspect_rs_part_bank_accumulation_stream(h,info,e)&&info.current&&
      info.bank_version==restore_version&&info.stream.next_rng_state==restore_rng&&info.stream.draws==2&&info.stream.basis_version==restore_version);
    CHECK(fresh.retire_rs_part_bank(h,e));t::empty(fresh);
  }CHECK(!memory.current()&&!unlink(actual)&&!unlink(control));if(split)CHECK(!unlink(edited_actual)&&!unlink(edited_control));
}
}
int main(){char directory[]="/tmp/ogi-constant-artifact-original-XXXXXX";CHECK(mkdtemp(directory));char input[256]{},actual[256]{},control[256]{};
  CHECK(snprintf(input,sizeof input,"%s/input \"q\" \\ tree.pb",directory)>0&&snprintf(actual,sizeof actual,"%s/output \"r\" \\ stream.bank",directory)>0&&
    snprintf(control,sizeof control,"%s/control.bank",directory)>0);t::write_fixture(input,q::several(),t::weighted_data());
  matrix(input,actual,control,storage_backend::chain,1,false);matrix(input,actual,control,storage_backend::cdra,4,true);
  CHECK(!unlink(input)&&!rmdir(directory));CHECK(matrices==2&&rejections==22&&sticky_failures==1&&pauses>0&&slices>pauses);
  printf("PASS constant artifact reads matrices=%llu submissions=%llu slices=%llu pauses=%llu dispatches=%llu rejected=%llu sticky_failures=%llu\n",
    (unsigned long long)matrices,(unsigned long long)submissions,(unsigned long long)slices,(unsigned long long)pauses,
    (unsigned long long)dispatches,(unsigned long long)rejections,(unsigned long long)sticky_failures);
}
