#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
namespace {
static_assert(uint8_t(parse_status::ready)==0&&uint8_t(parse_status::need_input)==1&&uint8_t(parse_status::invalid)==2&&uint8_t(parse_status::pending)==3);
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"refine_slice assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct charges {uint64_t live,peak,allocations,copies,scratch,scratch_peak;};
charges observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(charges a,charges b){return a.live==b.live&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
struct api_counts {uint64_t begins{},appends{},slices{},unbounded{},dispatches{},reported_calls{},reported_rounds{},pending{},blocked{},final_pauses{};} calls;
struct released {
  const memory_budget& main;const memory_budget& arena;
  ~released(){CHECK(!main.current()&&!main.scratch_current()&&!arena.current()&&!arena.scratch_current());}
};
struct host {
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20};
  released cleanup{main,arena}; // Destroyed after both workspace and frontend.
  workspace work;
  command_frontend front;
  FILE* output{tmpfile()};
  const char* withheld_file{};
  error err{};
  dispatch_result result{};
  host(storage_backend b,uint32_t w,frontend_options o={}):work{main,{.storage=b,.workers=w}},front{arena,o}{CHECK(output);}
  ~host(){if(output)CHECK(!fclose(output));}
  bool begin(const char* s){++calls.begins;err={};return front.begin(text(s),err);}
  bool append(const char* s){++calls.appends;err={};return front.append(text(s),err);}
  parse_status unbounded(uint32_t w){++calls.unbounded;err={};return front.refine(w,err);}
  frontend_refinement slice(uint32_t w,uint32_t n){
    ++calls.slices;err={};
    const auto before=front.metrics().rule_runs;
    const auto p=front.refine_slice(w,n,err);
    CHECK(front.metrics().rule_runs-before==p.calls);
    calls.reported_calls+=p.calls;calls.reported_rounds+=p.rounds;
    if(p.status==parse_status::pending){++calls.pending;if(p.blocked_regions)++calls.blocked;if(!p.pending_regions&&!p.blocked_regions)++calls.final_pauses;}
    return p;
  }
  bool dispatch(){++calls.dispatches;return front.dispatch(work,output,result,err);}
};
void denied(host& h){
  const auto before=observe(h.main);
  const auto objects=h.work.object_count(),loads=h.work.load_count(),owned=h.work.owned_bytes();
  const auto reserved=h.work.reserved_bytes();
  const auto inspections=h.work.inspection_count();
  const auto bytes=h.output?ftell(h.output):0;
  CHECK(!h.dispatch()&&!h.result.committed_commands&&!h.result.quit);
  CHECK(h.work.object_count()==objects&&h.work.load_count()==loads&&h.work.owned_bytes()==owned&&h.work.reserved_bytes()==reserved&&h.work.inspection_count()==inspections);
  CHECK(same(before,observe(h.main))&&(!h.output||ftell(h.output)==bytes));
  CHECK(!h.withheld_file||access(h.withheld_file,F_OK)!=0);
}
struct drained {frontend_refinement last{};uint64_t invocations{},calls{},rounds{};bool blocked{},final_pause{};};
drained drain(host& h,uint32_t workers,bool vary=false){
  drained d{};
  for(unsigned i=0;i<2048;++i){const uint32_t limit=vary?(i%3+1):1;const auto p=h.slice(vary&&i%2?(workers==1?4:1):workers,limit);
    d.last=p;++d.invocations;d.calls+=p.calls;d.rounds+=p.rounds;
    CHECK(p.rounds<=limit);
    if(p.status!=parse_status::pending){CHECK(!p.paused);return d;}
    CHECK(p.paused&&h.err.code==errc::none&&p.pending_regions+p.blocked_regions<=h.front.metrics().regions);d.blocked|=p.blocked_regions!=0;
    d.final_pause|=!p.pending_regions&&!p.blocked_regions;denied(h);
  }CHECK(false);return d;
}
bool contains(FILE* f,const char* expected){char line[4096]{};if(!f||fflush(f)||fseek(f,0,SEEK_SET))return false;
  while(fgets(line,sizeof(line),f))if(strstr(line,expected))return true;return false;}
bool absent(const char* p){return access(p,F_OK)!=0;}
struct temporary {
  char path[64]{};
  temporary(){strcpy(path,"/tmp/ogi-slice-XXXXXX");const auto fd=mkstemp(path);CHECK(fd>=0);if(fd>=0){CHECK(!close(fd));CHECK(!unlink(path));}}
  ~temporary(){if(!absent(path))CHECK(!unlink(path));}
};

// A genuine two-tree DAG: root chooses node1 or node2 in clade0; either
// internal node has leaves3(a),4(b), one in each of its two child clades.
bool fixture(const char* path){
  memory_budget memory{uint64_t{16}<<20};error err{};
  graph g{};load_options o{.memory=&memory};
  if(!g.initialize({.nodes=5,.edges=6,.strings=6,.samples=2},o,err))return false;
  for(unsigned i=0;i<6;++i)g.strings[i]=uint8_t("ACGTab"[i]);
  g.reference_sequence={0,4};
  g.samples[0]={4,1};g.samples[1]={5,1};
  for(unsigned n=0;n<5;++n)g.nodes[n].source_id=100+n;
  for(unsigned i=0;i<2;++i){auto& n=g.nodes[3+i];n.samples_begin=i;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[i];}
  constexpr uint64_t parents[]{0,0,1,1,2,2},children[]{1,2,3,4,3,4};
  for(unsigned e=0;e<6;++e)g.edges[e]={.source_id=int64_t(200+e),.parent=parents[e],.child=children[e],.clade=e<2?0u:uint64_t(e%2),.weight=float(e+1)};
  return finalize_graph(g,o,err)&&save_native(g,path,memory,err);
}
constexpr uint64_t mix(uint64_t x){x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
bool sample_oracle(const graph& g,uint64_t seed=1979,bool native_ids=false){
  // Expand the single binary choice of this literal DAG. Two divides 2^64,
  // so the first draw is accepted; all remaining clades have one edge.
  const uint64_t choice=mix((seed^mix(12+0x9e3779b97f4a7c15ULL))+0x9e3779b97f4a7c15ULL)&1;
  const uint64_t nodes[]{0,1+choice,3,4},edges[]{choice,2+2*choice,3+2*choice};
  if(!g.finalized||g.root!=0||g.nodes.size()!=4||g.edges.size()!=3||g.mutations.size()||g.alleles.size()||g.samples.size()!=2)return false;
  if(g.reference_sequence.size!=4)return false;
  for(unsigned i=0;i<4;++i)if(g.strings[g.reference_sequence.offset+i]!=uint8_t("ACGT"[i]))return false;
  // Native save writes output-local record IDs; the resident sample instead
  // exposes original input indices. Neither representation changes payloads.
  for(unsigned i=0;i<4;++i)if(g.nodes[i].source_id!=int64_t(native_ids?i:nodes[i]))return false;
  constexpr uint64_t parents[]{0,1,1},children[]{1,2,3},clades[]{0,0,1};
  for(unsigned i=0;i<3;++i)if(g.edges[i].source_id!=int64_t(native_ids?i:edges[i])||g.edges[i].parent!=parents[i]||g.edges[i].child!=children[i]||g.edges[i].clade!=clades[i]||g.edges[i].weight!=float(edges[i]+1)||g.edges[i].mutation_count)return false;
  for(unsigned i=0;i<2;++i){const auto& n=g.nodes[2+i];if(n.sample_count!=1||!n.compat_sample_present)return false;
    const auto s=g.samples[n.samples_begin];if(s.size!=1||g.strings[s.offset]!=uint8_t('a'+i)||n.compat_sample.size!=1||g.strings[n.compat_sample.offset]!=uint8_t('a'+i))return false;}
  return true;
}
bool named_sample(host& h,const char* name,uint64_t seed=1979){object_handle id{};if(!h.work.lookup(name,id,h.err))return false;const auto* g=h.work.graph_view(id,h.err);return g&&sample_oracle(*g,seed);}

void real_commands(const char* path,storage_backend backing,uint32_t workers){
  temporary saved;char source[2048]{};snprintf(source,sizeof(source),"const base=2000; const seed=base-21; const id=3*4; load(dag,\"%s\"); sample(tree,dag,seed,id); save(tree,\"%s\");",path,saved.path);
  host h{backing,workers};
  h.withheld_file=saved.path;
  REQUIRE(h.begin(source));
  const auto before=observe(h.main);const auto d=drain(h,workers);
  CHECK(d.last.status==parse_status::ready&&d.blocked&&d.final_pause&&d.invocations>1&&d.calls&&same(before,observe(h.main)));
  CHECK(absent(saved.path)&&!h.work.load_count()&&!h.work.object_count()&&ftell(h.output)==0);
  h.withheld_file=nullptr;
  REQUIRE(h.dispatch());
  CHECK(h.result.committed_commands==3&&!h.result.quit&&h.work.load_count()==1&&h.work.object_count()==2&&named_sample(h,"tree"));
  CHECK(contains(h.output,"seed=1979")&&contains(h.output,"id=12")&&!absent(saved.path));
  const auto charged=observe(h.main);
  const auto runs=h.front.metrics().rule_runs;const auto bytes=ftell(h.output);
  auto p=h.slice(workers,1);
  CHECK(p.status==parse_status::ready&&!p.calls&&!p.rounds&&!p.paused);
  CHECK(h.unbounded(workers)==parse_status::ready&&h.front.metrics().rule_runs==runs&&h.dispatch()&&h.result.committed_commands==3);
  CHECK(ftell(h.output)==bytes&&h.work.load_count()==1&&same(charged,observe(h.main)));
  CHECK(!h.append("help;"));p=h.slice(workers,1);CHECK(p.status==parse_status::ready&&!p.calls&&h.dispatch()&&h.result.committed_commands==3);
  host fresh{backing,workers};char control[1536]{};snprintf(control,sizeof(control),"const base=2000; const seed=base-21; const id=3*4; load(dag,\"%s\"); sample(tree,dag,seed,id);",path);
  REQUIRE(fresh.begin(control));
  CHECK(fresh.unbounded(workers)==parse_status::ready);
  REQUIRE(fresh.dispatch());
  CHECK(fresh.result.committed_commands==2&&named_sample(fresh,"tree"));
  object_handle reloaded{};REQUIRE(fresh.work.load("saved",saved.path,reloaded,fresh.err));const auto* g=fresh.work.graph_view(reloaded,fresh.err);CHECK(g&&sample_oracle(*g,1979,true));
  REQUIRE(h.begin("const zero=0; sample(zero,dag,zero,12);"));
  CHECK(drain(h,workers,true).last.status==parse_status::ready);
  REQUIRE(h.dispatch());
  CHECK(h.result.committed_commands==1&&named_sample(h,"zero",0));
}
void boundaries_and_parameters(uint32_t workers){
  host h{storage_backend::chain,workers};auto p=h.slice(workers,1);CHECK(p.status==parse_status::invalid&&h.err.code==errc::malformed&&!p.calls&&!p.rounds);denied(h);
  REQUIRE(h.begin("help;"));
  p=h.slice(workers,1);REQUIRE(p.status==parse_status::pending);denied(h);
  const uint32_t bad_workers[]{0,2,3};for(auto w:bad_workers){p=h.slice(w,1);CHECK(p.status==parse_status::invalid&&h.err.code==errc::resource_limit&&!p.calls&&!p.rounds);denied(h);}
  p=h.slice(workers,0);CHECK(p.status==parse_status::invalid&&h.err.code==errc::resource_limit&&!p.calls&&!p.rounds);denied(h);
  const auto d=drain(h,workers);
  CHECK(d.last.status==parse_status::ready&&d.final_pause&&!d.last.calls&&!d.last.rounds);
  p=h.slice(workers,0);CHECK(p.status==parse_status::invalid&&h.err.code==errc::resource_limit&&!p.calls);denied(h);
  p=h.slice(workers,2);CHECK(p.status==parse_status::ready&&!p.calls&&!p.rounds);REQUIRE(h.dispatch());CHECK(h.result.committed_commands==1);
  const auto bytes=ftell(h.output);const auto before=observe(h.main);p=h.slice(2,1);CHECK(p.status==parse_status::invalid&&h.err.code==errc::resource_limit&&!p.calls);denied(h);
  CHECK(h.unbounded(workers)==parse_status::ready&&h.dispatch()&&h.result.committed_commands==1&&ftell(h.output)==bytes&&same(before,observe(h.main)));
  REQUIRE(h.begin("const a=2; const b=a+1; help;"));
  p=h.slice(workers,1);REQUIRE(p.status==parse_status::pending);
  CHECK(h.unbounded(workers)==parse_status::ready);
  p=h.slice(workers,3);
  CHECK(p.status==parse_status::ready&&!p.calls&&!p.rounds&&!p.paused);
  REQUIRE(h.dispatch());CHECK(h.result.committed_commands==1);
}
void mutations(const char* path,storage_backend backing,uint32_t workers){
  host h{backing,workers};char old[1024]{},complete[1536]{};snprintf(old,sizeof(old),"load(obsolete,\"%s\");",path);
  REQUIRE(h.begin(old));
  REQUIRE(h.slice(workers,1).status==parse_status::pending);
  snprintf(complete,sizeof(complete),"load(dag,\"%s\");",path);REQUIRE(h.begin(complete));CHECK(drain(h,workers).last.status==parse_status::ready);REQUIRE(h.dispatch());
  object_handle ignored{};
  CHECK(h.result.committed_commands==1&&h.work.load_count()==1&&!h.work.lookup("obsolete",ignored,h.err));
  REQUIRE(h.begin("const base=2000; const seed=(base-\n"));REQUIRE(h.slice(workers,1).status==parse_status::pending);
  REQUIRE(h.append("21); const id=3*4; sample(edited,dag,seed,id);"));CHECK(drain(h,workers,true).last.status==parse_status::ready);REQUIRE(h.dispatch());CHECK(h.result.committed_commands==1&&named_sample(h,"edited"));
  host fresh{backing,workers};object_handle reference{};
  REQUIRE(fresh.work.load("dag",path,reference,fresh.err));
  REQUIRE(fresh.begin("const base=2000; const seed=(base-\n21); const id=3*4; sample(edited,dag,seed,id);"));
  CHECK(fresh.unbounded(workers)==parse_status::ready);
  REQUIRE(fresh.dispatch());
  CHECK(fresh.result.committed_commands==1&&named_sample(fresh,"edited"));
  REQUIRE(h.begin("const base=2000; const seed=(base-\n"));CHECK(drain(h,workers).last.status==parse_status::need_input);denied(h);
  REQUIRE(h.append("21); const id=3*4; help;"));CHECK(drain(h,workers).last.status==parse_status::ready);REQUIRE(h.dispatch());CHECK(h.result.committed_commands==1);
  snprintf(old,sizeof(old),"help; load(quoted,\"%s",path);REQUIRE(h.begin(old));CHECK(drain(h,workers).last.status==parse_status::need_input);denied(h);
  REQUIRE(h.append("\");"));CHECK(drain(h,workers).last.status==parse_status::ready);REQUIRE(h.dispatch());CHECK(h.result.committed_commands==2&&h.work.load_count()==2);
  snprintf(complete,sizeof(complete),"help; load(quoted,\"%s\");",path);REQUIRE(fresh.begin(complete));
  CHECK(fresh.unbounded(workers)==parse_status::ready);
  REQUIRE(fresh.dispatch());
  CHECK(fresh.result.committed_commands==2&&fresh.work.load_count()==2);
  for(unsigned append=0;append<2;++append){REQUIRE(h.begin("help; help;"));REQUIRE(h.slice(workers,1).status==parse_status::pending);
    h.err={};if(append){++calls.appends;CHECK(!h.front.append({nullptr,1},h.err)&&h.err.code==errc::malformed);}
    else{++calls.begins;CHECK(!h.front.begin({nullptr,1},h.err)&&h.err.code==errc::resource_limit);}
    const auto p=h.slice(workers,1);CHECK(p.status==parse_status::invalid&&h.err.code==errc::malformed&&!p.calls&&!p.rounds);denied(h);}
  REQUIRE(h.begin("quit;"));
  CHECK(drain(h,workers).last.status==parse_status::ready);
  REQUIRE(h.dispatch());
  CHECK(h.result.committed_commands==1&&h.result.quit);
}
void diagnostics(const char* path,uint32_t workers){
  host h{storage_backend::chain,workers},legacy{storage_backend::chain,workers};
  struct bad {const char* source;const char* at;const char* message;bool last{};};
  const bad cases[]{
    {"const self=self;","self","unknown constant name",true},
    {"const a=later; const later=1;","later","unknown constant name"},
    {"const a=missing; help;","missing","unknown constant name"},
    {"const a=1; const a=2;","a","duplicate constant name",true},
    {"const a=18446744073709551615+1; help;","+","addition overflow"},
    {"const a=missing; load(x,];","missing","unknown constant name"},
    {"load(x,];",nullptr,nullptr}
  };
  for(const auto& c:cases){REQUIRE(h.begin(c.source)&&legacy.begin(c.source));CHECK(legacy.unbounded(workers)==parse_status::invalid&&legacy.err.code==errc::malformed);
    const auto d=drain(h,workers);CHECK(d.last.status==parse_status::invalid&&h.err.code==errc::malformed&&h.err.offset==legacy.err.offset&&!strcmp(h.err.message,legacy.err.message));
    if(c.at){const auto* at=strstr(c.source,c.at);if(c.last){for(const auto* next=at;(next=strstr(next+1,c.at));)at=next;}CHECK(h.err.offset==uint64_t(at-c.source)&&strstr(h.err.message,c.message));}denied(h);}
  char source[1536]{};snprintf(source,sizeof(source),"load(hidden,\"%s\"); quit; const unused=unknown;",path);REQUIRE(h.begin(source));
  CHECK(drain(h,workers).last.status==parse_status::invalid&&h.err.code==errc::malformed&&h.err.offset==uint64_t(strstr(source,"unknown")-source)&&strstr(h.err.message,"unknown constant name"));
  denied(h);
  CHECK(!h.work.object_count()&&!h.work.load_count()&&ftell(h.output)==0);
}
void failed_prefix(const char* path,storage_backend backing,uint32_t workers){
  host h{backing,workers};temporary saved;char source[1536]{};snprintf(source,sizeof(source),"load(dag,\"%s\"); help; stats(missing); save(dag,\"%s\");",path,saved.path);
  REQUIRE(h.begin(source));CHECK(drain(h,workers).last.status==parse_status::ready);CHECK(!h.dispatch()&&h.result.committed_commands==2&&h.work.load_count()==1&&h.work.object_count()==1&&absent(saved.path));
  const auto failure=h.err;char message[256]{};snprintf(message,sizeof(message),"%s",failure.message);const auto before=observe(h.main);const auto bytes=ftell(h.output);
  CHECK(h.slice(workers,1).status==parse_status::ready&&h.unbounded(workers)==parse_status::ready);
  CHECK(!h.dispatch()&&h.result.committed_commands==2&&h.err.code==failure.code&&h.err.offset==failure.offset&&!strcmp(h.err.message,message));
  CHECK(same(before,observe(h.main))&&ftell(h.output)==bytes&&h.work.load_count()==1&&!h.work.inspection_count()&&absent(saved.path));
  REQUIRE(h.begin("stats(dag);"));
  CHECK(drain(h,workers).last.status==parse_status::ready);
  REQUIRE(h.dispatch());
  CHECK(h.result.committed_commands==1&&h.work.inspection_count()==1);
}
void accounting_and_caps(uint32_t workers){
  // Immediate predecessor reads wake one successor, not every later owner.
  // 512 help owners fit held caps; this is positive accounting equivalence,
  // not a fabricated claim that they exceed the 100000 callback allowance.
  char source[2561]{};for(unsigned i=0;i<512;++i)memcpy(source+i*5,"help;",5);
  host sliced{storage_backend::chain,workers,{.max_commands=512}},whole{storage_backend::chain,workers,{.max_commands=512}};
  REQUIRE(sliced.begin(source)&&whole.begin(source));
  const auto d=drain(sliced,workers);
  CHECK(d.last.status==parse_status::ready&&d.blocked&&d.final_pause);
  CHECK(whole.unbounded(workers)==parse_status::ready&&d.calls==whole.front.metrics().rule_runs&&d.calls==sliced.front.metrics().rule_runs&&d.calls<100000);
  CHECK(!sliced.work.object_count()&&!whole.work.object_count()&&ftell(sliced.output)==0&&ftell(whole.output)==0);
  const frontend_options caps[]{ {.max_source_bytes=4}, {.memory_bytes=1}, {.max_commands=1} };
  for(unsigned i=0;i<3;++i){host h{storage_backend::chain,workers,caps[i]};CHECK(!h.begin(i==2?"help;help;":"help;")&&h.err.code==errc::resource_limit);
    const auto p=h.slice(workers,1);CHECK(p.status==parse_status::invalid&&!p.calls&&!p.rounds);denied(h);CHECK(!h.work.object_count()&&!h.work.load_count());}
}
} // namespace
int main(){
  temporary source;
  if(!fixture(source.path)){fprintf(stderr,"refine_slice fixture construction failed\n");return 1;}
  constexpr uint32_t workers[]{1,4};
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto w:workers){boundaries_and_parameters(w);diagnostics(source.path,w);accounting_and_caps(w);}
  for(auto b:backings)for(auto w:workers){real_commands(source.path,b,w);mutations(source.path,b,w);failed_prefix(source.path,b,w);}
  printf("refine_slice public_calls begin=%llu append=%llu slice=%llu unbounded=%llu dispatch=%llu reported_rule_calls=%llu reported_rounds=%llu pending_returns=%llu blocked_returns=%llu final_pauses=%llu\n",
    (unsigned long long)calls.begins,(unsigned long long)calls.appends,(unsigned long long)calls.slices,(unsigned long long)calls.unbounded,(unsigned long long)calls.dispatches,
    (unsigned long long)calls.reported_calls,(unsigned long long)calls.reported_rounds,(unsigned long long)calls.pending,(unsigned long long)calls.blocked,(unsigned long long)calls.final_pauses);
  return failures?1:0;
}
