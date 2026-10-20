#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include "larch3_science_fixture.hpp"
#include <stdio.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay, int line) { if (!okay) { fprintf(stderr, "larch3 assertion failed at %d\n", line); ++failures; } }
#define CHECK(x) check(bool(x), __LINE__)
byte_view text(const char* source) { return {reinterpret_cast<const uint8_t*>(source), strlen(source), 0}; }
bool make_native(const char* path) {
  memory_budget memory{uint64_t{16} << 20}; error err{};
  graph source; load_options options{.memory=&memory};
  if (!source.initialize({.nodes=3, .edges=2, .strings=5, .samples=1}, options, err)) return false;
  for (uint64_t i=0; i<5; ++i) source.strings[i]=uint8_t("ACGTa"[i]);
  source.reference_sequence = {0,4}; source.samples[0] = {4,1};
  for (uint64_t i=0; i<3; ++i) source.nodes[i].source_id = int64_t(i);
  source.nodes[2].samples_begin=0; source.nodes[2].sample_count=1;
  source.nodes[2].compat_sample_present=true; source.nodes[2].compat_sample={4,1};
  source.edges[0] = {.parent=0,.child=1}; source.edges[1] = {.parent=1,.child=2};
  return finalize_graph(source, options, err) && save_native(source, path, memory, err);
}
bool make_science_native(const char* path) {
  memory_budget memory{uint64_t{64} << 20}; error err{};
  graph source; load_options options{.memory=&memory};
  return larch3_test::fixture(source,options,err) && save_native(source,path,memory,err);
}
bool make_merge_native(const char* path,bool alternate,bool reference_c=false) {
  memory_budget memory{uint64_t{16}<<20};error err{};graph source;load_options options{.memory=&memory};
  const uint64_t parents[5]{0,1,1,2,2};
  const uint64_t children[5]{1,2,alternate?4u:5u,3,alternate?5u:4u};
  const int32_t states[6]{reference_c?1:0,1,2,0,0,0};
  uint64_t changes{};for(unsigned e=0;e<5;++e)changes+=states[parents[e]]!=states[children[e]];
  if(!source.initialize({.nodes=6,.edges=5,.mutations=changes,.alleles=changes,.strings=4,.samples=3},options,err))return false;
  source.strings[0]=reference_c?'C':'A';source.reference_sequence={0,1};
  for(unsigned i=0;i<3;++i){source.strings[i+1]=uint8_t('a'+i);source.samples[i]={i+1,1};
    source.nodes[i+3].samples_begin=i;source.nodes[i+3].sample_count=1;
    source.nodes[i+3].compat_sample_present=true;source.nodes[i+3].compat_sample={i+1,1};}
  for(unsigned n=0;n<6;++n)source.nodes[n].source_id=n;
  uint64_t at{};
  for(unsigned e=0;e<5;++e){auto& edge=source.edges[e];edge={.source_id=int64_t(e),.parent=parents[e],.child=children[e],
      .clade=e==2||e==4?uint64_t{1}:uint64_t{0},.mutation_begin=at,.weight=e?float(e):-0.0f};
    if(states[parents[e]]!=states[children[e]]){edge.mutation_count=1;
      source.mutations[at]={.position=1,.parent=states[parents[e]],.reference=states[0],.has_reference=true,.alleles_begin=at,.allele_count=1};
      source.alleles[at++]=states[children[e]];}}
  return finalize_graph(source,options,err)&&save_native(source,path,memory,err);
}
bool make_merge_choice_native(const char* path,const char* first,const char* second) {
  memory_budget memory{uint64_t{64}<<20},writer{uint64_t{128}<<10};error err{};
  larch3::workspace workspace{memory,larch3_test::options(storage_backend::chain,1)};
  larch3::object_handle sources[2]{},output{};larch3::resident_merge_report report{};native_save_metrics saved{};
  return workspace.load("first",first,sources[0],err)&&workspace.load("second",second,sources[1],err)&&
    workspace.merge_graphs("choice",sources,2,output,report,err)&&workspace.save_graph(output,path,writer,err,saved);
}
bool captured_contains(FILE* stream, const char* expected) {
  char content[16384]{};
  if (fflush(stream) || fseek(stream,0,SEEK_SET)) return false;
  while(fgets(content,sizeof(content),stream))if(strstr(content,expected))return true;
  return false;
}
uint64_t captured_occurrences(FILE* stream,const char* expected) {
  char content[16384]{};
  if (fflush(stream) || fseek(stream,0,SEEK_SET)) return 0;
  uint64_t count{};const auto step=strlen(expected);
  while(fgets(content,sizeof(content),stream)){const char* at=content;while(step&&(at=strstr(at,expected))){++count;at+=step;}}
  return count;
}
bool captured_number(FILE* stream,const char* row,const char* key,uint64_t& value) {
  char line[16384]{},field[128]{};snprintf(field,sizeof(field)," %s=",key);
  if(fflush(stream)||fseek(stream,0,SEEK_SET))return false;
  while(fgets(line,sizeof(line),stream))if(!strncmp(line,row,strlen(row))){
    const auto* at=strstr(line,field);unsigned long long parsed{};
    if(!at||sscanf(at+strlen(field),"%llu",&parsed)!=1)return false;value=uint64_t(parsed);return true;
  }return false;
}
FILE* input_script(const char* source) {
  auto* stream=tmpfile(); if (!stream) return nullptr;
  if (fwrite(source,1,strlen(source),stream)!=strlen(source) || fseek(stream,0,SEEK_SET)) { fclose(stream); return nullptr; }
  return stream;
}
bool quote_path(const char* path,char* destination,size_t capacity) {
  size_t used{}; if(capacity<3)return false; destination[used++]='"';
  for(;*path;++path){if(used+3>=capacity)return false;if(*path=='"'||*path=='\\')destination[used++]='\\';destination[used++]=*path;}
  destination[used++]='"';destination[used]=0;return true;
}
bool file_bytes(const char* path,uint8_t* output,size_t capacity,size_t& count) {
  auto* file=fopen(path,"rb");if(!file)return false;
  count=fread(output,1,capacity,file);const auto extra=fgetc(file);
  const auto okay=extra==EOF&&!ferror(file);return fclose(file)==0&&okay;
}
struct limited_file_write {
  struct rlimit prior{}; struct sigaction prior_signal{}; bool limited{},ignored{};
  bool enter() {
    if(getrlimit(RLIMIT_FSIZE,&prior)||sigaction(SIGXFSZ,nullptr,&prior_signal))return false;
    struct sigaction ignore{};ignore.sa_handler=SIG_IGN;sigemptyset(&ignore.sa_mask);
    if(sigaction(SIGXFSZ,&ignore,nullptr))return false;
    ignored=true;auto one=prior;one.rlim_cur=1;
    if(setrlimit(RLIMIT_FSIZE,&one))return false;
    limited=true;return true;
  }
  bool restore() {
    bool okay=true;
    if(limited){const auto restored=setrlimit(RLIMIT_FSIZE,&prior)==0;limited=!restored;okay=restored;}
    if(ignored){const auto restored=sigaction(SIGXFSZ,&prior_signal,nullptr)==0;ignored=!restored;okay=restored&&okay;}
    return okay;
  }
  ~limited_file_write(){(void)restore();}
};
void roundtrip(const char* path, storage_backend backend, uint32_t workers) {
  memory_budget memory{uint64_t{64} << 20}; error err{};
  {
    larch3::workspace workspace{memory,{.storage=backend,.workers=workers}};
    larch3::command_frontend frontend{memory}; larch3::dispatch_result dispatched{};
    char command[8192]{}; snprintf(command,sizeof(command),"load(alpha, \"%s\");\n",path);
    CHECK(frontend.begin(text(command),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(workspace.load_count()==0 && workspace.object_count()==0); // Refiners have no graph effects.
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err)); CHECK(dispatched.committed_commands==1);
    CHECK(workspace.load_count()==1 && workspace.object_count()==1);
    const auto after_first=frontend.metrics().rule_runs;
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.metrics().rule_runs==after_first);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err));
    CHECK(dispatched.committed_commands==1 && workspace.load_count()==1); // Re-refinement/replay is not resubmission.
    CHECK(!frontend.append(text("stats(alpha);\n"),err));
    larch3::object_handle handle{}; CHECK(workspace.lookup("alpha",handle,err));
    larch3::object_stats stats{}; CHECK(workspace.inspect(handle,stats,err));
    CHECK(stats.nodes==3 && stats.edges==2 && stats.mutations==0 && stats.load_number==1);

    // Retire the complete previous parse source; the native DAG stays owned.
    CHECK(frontend.begin(text("stats(alpha); stats(alpha);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    auto* output=tmpfile(); CHECK(output);
    CHECK(frontend.dispatch(workspace,output,dispatched,err)); CHECK(dispatched.committed_commands==2);
    CHECK(workspace.load_count()==1 && workspace.inspection_count()==3);
    if (output) { CHECK(captured_contains(output,"nodes=3 edges=2 mutations=0")); fclose(output); }
    // Identical deliberate new submission really executes again.
    CHECK(frontend.begin(text("stats(alpha); stats(alpha);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err)); CHECK(workspace.inspection_count()==5);

    CHECK(frontend.begin(text("help; load(beta,\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err)); CHECK(workspace.load_count()==1);
    const auto before_append=frontend.metrics();
    snprintf(command,sizeof(command),"\"%s\");\n",path);
    CHECK(frontend.append(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    const auto after_append=frontend.metrics(); CHECK(after_append.reused_regions>before_append.reused_regions);
    {
      larch3::command_frontend fresh{memory};
      snprintf(command,sizeof(command),"help; load(beta,\n\"%s\");\n",path);
      CHECK(fresh.begin(text(command),err)); CHECK(fresh.refine(workers,err)==larch3::parse_status::ready);
      CHECK(after_append.rule_runs-before_append.rule_runs<fresh.metrics().rule_runs);
      printf("larch3 backing=%s workers=%u append_rule_runs=%llu fresh_rule_runs=%llu reused_regions=%llu parser_live_bytes=%llu parser_peak_bytes=%llu\n",
        backend==storage_backend::chain?"chain":"cdra",workers,
        (unsigned long long)(after_append.rule_runs-before_append.rule_runs),
        (unsigned long long)fresh.metrics().rule_runs,
        (unsigned long long)(after_append.reused_regions-before_append.reused_regions),
        (unsigned long long)after_append.live_bytes,(unsigned long long)after_append.peak_bytes);
    }
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err)); CHECK(workspace.load_count()==2);

    // Admission rejection precedes file work, retaining prior owners.
    snprintf(command,sizeof(command),"load(alpha, \"%s\");\n",path);
    CHECK(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    const auto before_rejection=memory.current(), before_allocations=memory.allocation_count();
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err));
    CHECK(dispatched.committed_commands==0 && memory.current()==before_rejection && memory.allocation_count()==before_allocations);
    CHECK(workspace.inspect(handle,stats,err) && stats.nodes==3 && workspace.load_count()==2);

    CHECK(frontend.begin(text("load(missing, \"/not/a/larch3/file.pb\");\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    const auto before_failure=memory.current();
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err)); CHECK(memory.current()==before_failure && workspace.object_count()==2);

    // A runtime failure leaves an honest prefix and is sticky on replay.
    CHECK(frontend.begin(text("stats(alpha); stats(missing); stats(beta);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    const auto inspections=workspace.inspection_count();
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err)); CHECK(dispatched.committed_commands==1);
    CHECK(workspace.inspection_count()==inspections+1);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err)); CHECK(dispatched.committed_commands==1);
    CHECK(workspace.inspection_count()==inspections+1);

    const char* invalid[]{"load(alpha, \"bad\\qpath\");\n", "stats();\n", "bogus(alpha);\n", "load(x, \"\");\n", "help(3);\n", "load(3, \"x\");\n", "load(a, \"x\"]\n"};
    for (auto source:invalid) {
      const auto loads=workspace.load_count();
      CHECK(frontend.begin(text(source),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
      CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err)); CHECK(workspace.load_count()==loads);
    }
    CHECK(frontend.begin(text("load(gamma, \"unfinished"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err)); CHECK(workspace.object_count()==2);
    CHECK(frontend.begin(text("help; /*"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==0);
    CHECK(frontend.append(text("*/\n"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1);

    auto stale=handle; ++stale.generation; CHECK(!workspace.inspect(stale,stats,err));
    stale=handle; stale.slot=16; CHECK(!workspace.inspect(stale,stats,err));
    workspace.clear(); CHECK(workspace.object_count()==0 && !workspace.inspect(handle,stats,err));
    larch3::object_handle replacement{}; CHECK(workspace.load("alpha",path,replacement,err));
    CHECK(replacement.slot==handle.slot && replacement.generation!=handle.generation);
    CHECK(!workspace.inspect(handle,stats,err));
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
void streams(const char* path) {
  memory_budget memory{uint64_t{64} << 20}; error err{};
  {
    larch3::workspace workspace{memory}; larch3::command_frontend frontend{memory};
    char script[8192]{};
    snprintf(script,sizeof(script),"load(alpha,\n\"%s\");\nstats(alpha);\nload(beta, \"/missing/larch3.pb\");\nstats(alpha);\n",path);
    auto* input=input_script(script); auto* output=tmpfile(); auto* diagnostics=tmpfile(); CHECK(input&&output&&diagnostics);
    CHECK(!larch3::run_stream(input,output,diagnostics,false,workspace,frontend,1,err));
    CHECK(workspace.load_count()==1 && workspace.inspection_count()==1);
    CHECK(captured_contains(diagnostics,"committed_commands=2"));
    fclose(input); fclose(output); fclose(diagnostics);
    input=input_script("stats(alpha)"); CHECK(input);
    CHECK(larch3::run_stream(input,nullptr,nullptr,false,workspace,frontend,1,err)); fclose(input);
    CHECK(workspace.load_count()==1 && workspace.inspection_count()==2);
    input=input_script("load(beta,\n"); CHECK(input);
    CHECK(!larch3::run_stream(input,nullptr,nullptr,false,workspace,frontend,1,err)); fclose(input);
    CHECK(strstr(err.message,"EOF") && workspace.object_count()==1);
    input=input_script("help;\nload(beta,\n"); diagnostics=tmpfile(); CHECK(input&&diagnostics);
    CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,frontend,1,err));
    CHECK(captured_contains(diagnostics,"committed_commands=1") && captured_contains(diagnostics,"EOF in incomplete command"));
    CHECK(workspace.object_count()==1 && workspace.load_count()==1);
    fclose(input); fclose(diagnostics);
    {
      larch3::command_frontend capped{memory,{.max_source_bytes=16}};
      input=input_script("help;\nload(oversized, \"too long for this cap\");\n"); diagnostics=tmpfile(); CHECK(input&&diagnostics);
      CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,capped,1,err));
      CHECK(captured_contains(diagnostics,"committed_commands=1") && captured_contains(diagnostics,"submission cap"));
      CHECK(workspace.object_count()==1 && workspace.load_count()==1);
      fclose(input); fclose(diagnostics);
    }
    input=input_script("quit;\nstats(alpha);\n"); CHECK(input);
    CHECK(larch3::run_stream(input,nullptr,nullptr,false,workspace,frontend,1,err)); fclose(input);
    CHECK(workspace.inspection_count()==2);
    input=input_script("\n;\nhelp;\n"); CHECK(input);
    CHECK(larch3::run_stream(input,nullptr,nullptr,false,workspace,frontend,1,err)); fclose(input);
    input=input_script("not_a_command;\nstats(alpha);\nquit;\n"); output=tmpfile(); diagnostics=tmpfile(); CHECK(input&&output&&diagnostics);
    CHECK(larch3::run_stream(input,output,diagnostics,true,workspace,frontend,1,err));
    CHECK(workspace.inspection_count()==3 && workspace.load_count()==1);
    CHECK(captured_contains(output,"larch3> ") && captured_contains(output,"stats alpha"));
    fclose(input); fclose(output); fclose(diagnostics);
  }
  CHECK(memory.current()==0);
}
void limits_and_failure(const char* path, const char* directory) {
  error err{}; memory_budget memory{uint64_t{64} << 20};
  {
    larch3::command_frontend small{memory,{.max_source_bytes=16}};
    larch3::workspace admission{memory}; larch3::dispatch_result dispatched{};
    CHECK(small.begin(text("help;\n"),err)); CHECK(small.refine(1,err)==larch3::parse_status::ready);
    CHECK(!small.begin(text("help; help; help; help;\n"),err));
    CHECK(!small.dispatch(admission,nullptr,dispatched,err) && dispatched.committed_commands==0);
    CHECK(small.begin(text("help;\n"),err)); CHECK(small.refine(1,err)==larch3::parse_status::ready);
    CHECK(!small.append(text("help; help; help; help;\n"),err));
    CHECK(!small.dispatch(admission,nullptr,dispatched,err) && dispatched.committed_commands==0);
    CHECK(small.refine(1,err)==larch3::parse_status::invalid);
    CHECK(!small.dispatch(admission,nullptr,dispatched,err) && dispatched.committed_commands==0);
    CHECK(small.begin(text("load(a,"),err));
    CHECK(!small.append(text("\"this cannot fit\");\n"),err));
    larch3::command_frontend starved{memory,{.memory_bytes=64}};
    CHECK(!starved.begin(text("help;\n"),err));
    char invalid_path[4096]{}; snprintf(invalid_path,sizeof(invalid_path),"%s/bad.pb",directory);
    auto* invalid=fopen(invalid_path,"wb"); CHECK(invalid);
    if (invalid) { CHECK(fwrite("not protobuf",1,12,invalid)==12); fclose(invalid); }
    larch3::workspace workspace{memory}; larch3::object_handle handle{};
    CHECK(workspace.load("good",path,handle,err));
    const auto before=memory.current(); larch3::object_handle untouched{42,42};
    CHECK(!workspace.load("bad",invalid_path,untouched,err));
    CHECK(memory.current()==before && workspace.object_count()==1 && untouched.slot==42 && untouched.generation==42);
    CHECK(unlink(invalid_path)==0);
    larch3::workspace capped{memory,{.input={.max_input_bytes=1}}};
    CHECK(!capped.load("large",path,untouched,err) && capped.object_count()==0);
    CHECK(!workspace.load("stdin","-",untouched,err));
  }
  CHECK(memory.current()==0);
  memory_budget tiny{32};
  { larch3::workspace workspace{tiny}; larch3::object_handle handle{}; CHECK(!workspace.load("a",path,handle,err)); }
  CHECK(tiny.current()==0);
}
void grammar_validation(uint32_t workers) {
  memory_budget memory{uint64_t{64} << 20}; error err{};
  {
    larch3::workspace workspace{memory}; larch3::command_frontend frontend{memory};
    larch3::dispatch_result dispatched{};
    const char* valid[]{
      "sample(tree,dag,0,0);\n",
      "sample(tree,dag,18446744073709551615,18446744073709551615);\n",
      "begin(run,tree,18446744073709551615,0,1,2,4,8,18446744073709551615);\n",
      "begin(run,tree,\n1,\n2,3,1,2,4,0); advance(run); inspect(run); finish(result,run);\n",
      "clades(tree,0,2,8,1,64); retire(run); drop(tree); objects; objects();\n",
      "clades(tree,18446744073709551615,2,18446744073709551615,18446744073709551615,1);\n",
      "save(tree,\"/new/output.pb\");\n",
      "fitch(one,tree);\n", "fitch(pair,first,second);\n",
      "help; fitch(all,first,second,third,fourth);\n",
      "merge(one,first); merge(four,first,second,third,fourth);\n",
      "sample_batch(out,dag,1979,12,4);\n", "sample_batch(out,dag,0001979,00012,0004);\n",
      "sample_batch(out,dag,18446744073709551615,18446744073709551615,1);\n",
      "sample_batch(out,dag,0,18446744073709551612,4);\n",
      "spr(out,2718,12,1,tree);\n", "spr(out,0002718,00012,08,first,second,third,fourth);\n",
      "spr(out,18446744073709551615,18446744073709551615,8,tree);\n",
      "help; spr(out,0,18446744073709551612,1,first,second,third,fourth);\n"
    };
    for (auto source:valid) {
      CHECK(frontend.begin(text(source),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
      CHECK(workspace.object_count()==0 && workspace.load_count()==0); // No semantic rule has application effects.
    }
    const char* invalid[]{
      "sample(tree,dag,1);\n", "sample(tree,\"dag\",1,2);\n", "sample(tree,dag,1,2,3);\n",
      "sample(tree,dag,-1,2);\n", "sample(tree,dag,+1,2);\n", "sample(tree,dag,1.0,2);\n",
      "sample(tree,dag,0x10,2);\n", "sample(tree,dag,1e2,2);\n", "sample(tree,dag,1_0,2);\n",
      "sample(tree,dag,1;,2);\n", "sample(tree,dag,1,2;);\n", "help(;);\n",
      "sample(tree,dag,18446744073709551616,2);\n", "sample(tree,dag,1,99999999999999999999999999);\n",
      "begin(run,tree,1,2,3,1,0,4,1);\n", "begin(run,tree,1,2,3,1,5,4,1);\n",
      "begin(run,tree,1,2,3,1,2,0,1);\n", "begin(run,tree,1,2,3,1,2,9,1);\n",
      "begin(run,tree,1,2,3,1,2,4);\n", "begin(run,tree,1,2,\"3\",1,2,4,1);\n",
      "advance();\n", "advance(run,run);\n", "inspect(3);\n", "finish(result);\n", "finish(result,\"run\");\n",
      "clades(tree,0,2,8,1);\n", "clades(tree,0,2,8,1,1,1);\n", "clades(\"tree\",0,2,8,1,1);\n",
      "clades(tree,-1,2,8,1,1);\n", "clades(tree,0,2,8,0x10,1);\n", "clades(tree,0,2,8,1.0,1);\n",
      "clades(tree,0,0,8,1,1);\n", "clades(tree,0,1,8,1,1);\n", "clades(tree,0,3,2,1,1);\n",
      "clades(tree,0,2,8,0,1);\n", "clades(tree,0,2,8,1,0);\n", "clades(tree,0,2,8,1,65);\n",
      "clades(tree,0,2,8,1,18446744073709551616);\n", "clades(tree,0,2,8,1;,1);\n",
      "retire();\n", "retire(run,other);\n", "retire(\"run\");\n", "retire(run;);\n",
      "drop();\n", "drop(first,second);\n", "drop(1);\n", "drop(\"name\");\n", "drop(name;);\n",
      "objects(name);\n", "objects(1);\n", "objects(\"name\");\n", "objects(;);\n", "objects(name,other);\n",
      "save();\n", "save(tree);\n", "save(1,\"x\");\n", "save(\"tree\",\"x\");\n", "save(tree,path);\n",
      "save(tree,\"x\",1);\n", "save(tree;,\"x\");\n", "save(tree,\"\");\n", "save(tree,\"-\");\n", "save(tree,\"bad\\q\");\n",
      "fitch;\n", "fitch();\n", "fitch(out);\n", "fitch(out,a,b,c,d,e);\n",
      "fitch(1,tree);\n", "fitch(out,1);\n", "fitch(\"out\",tree);\n", "fitch(out,\"tree\");\n",
      "fitch(out,tree;);\n", "fitch(out,first;,second);\n", "fitch(out,first,,second);\n",
      "merge;\n", "merge();\n", "merge(out);\n", "merge(out,a,b,c,d,e);\n",
      "merge(1,first);\n", "merge(out,1);\n", "merge(\"out\",first);\n", "merge(out,\"first\");\n",
      "merge(out,first;);\n", "merge(out,first;,second);\n", "merge(out,first,,second);\n",
      "sample_batch();\n", "sample_batch(out,dag,1,2);\n", "sample_batch(out,dag,1,2,3,4);\n",
      "sample_batch(1,dag,1,2,3);\n", "sample_batch(out,\"dag\",1,2,3);\n", "sample_batch(out,dag,seed,2,3);\n",
      "sample_batch(out,dag,1,-2,3);\n", "sample_batch(out,dag,1,2,+3);\n", "sample_batch(out,dag,1,0x10,3);\n",
      "sample_batch(out,dag,1,2,0);\n", "sample_batch(out,dag,1,2,5);\n", "sample_batch(out,dag,1,2,18446744073709551615);\n",
      "sample_batch(out,dag,18446744073709551616,2,3);\n", "sample_batch(out,dag,1,18446744073709551616,3);\n",
      "sample_batch(out,dag,1,18446744073709551615,2);\n", "sample_batch(out,dag,1,18446744073709551613,4);\n",
      "sample_batch(out,dag,1;,2,3);\n", "sample_batch(out,dag,1,2,3;);\n",
      "spr;\n", "spr();\n", "spr(out,1,2,3);\n", "spr(out,1,2,3,a,b,c,d,e);\n",
      "spr(1,1,2,3,a);\n", "spr(out,seed,2,3,a);\n", "spr(out,1,start,3,a);\n", "spr(out,1,2,trials,a);\n",
      "spr(out,1,2,3,\"tree\");\n", "spr(out,1,2,3,tree,4);\n", "spr(out,-1,2,3,tree);\n", "spr(out,1,+2,3,tree);\n",
      "spr(out,1,2,0,tree);\n", "spr(out,1,2,9,tree);\n", "spr(out,1,2,18446744073709551616,tree);\n",
      "spr(out,1,18446744073709551615,1,a,b);\n", "spr(out,1,18446744073709551613,1,a,b,c,d);\n",
      "spr(out,1;,2,3,a);\n", "spr(out,1,2,3,a;);\n", "spr(out,1,2,3,a,,b);\n"
    };
    for (auto source:invalid) {
      CHECK(frontend.begin(text(source),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
      CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==0);
      CHECK(workspace.object_count()==0 && workspace.load_count()==0);
    }
    constexpr const char* overflow="help; sample(tree,dag,18446744073709551616,2);\n";
    CHECK(frontend.begin(text(overflow),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
    CHECK(err.offset==uint64_t(strstr(overflow,"184467")-overflow));
    CHECK(strstr(err.message,"uint64"));
    constexpr const char* bad_limit="help; clades(tree,0,2,8,1,65);\n";
    CHECK(frontend.begin(text(bad_limit),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
    CHECK(err.offset==uint64_t(strstr(bad_limit,"65")-bad_limit) && strstr(err.message,"LIMIT"));
    constexpr const char* bad_range="help; sample_batch(out,dag,0,18446744073709551615,2);\n";
    CHECK(frontend.begin(text(bad_range),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
    CHECK(err.offset==uint64_t(strstr(bad_range,",2)")-bad_range+1)&&strstr(err.message,"START"));
    constexpr const char* spr_range="help; spr(out,0,18446744073709551615,1,a,b);\n";
    CHECK(frontend.begin(text(spr_range),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
    CHECK(err.offset==uint64_t(strstr(spr_range,"184467")-spr_range)&&strstr(err.message,"START"));
    constexpr const char* spr_trials="help; spr(out,0,12,9,a,b);\n";
    CHECK(frontend.begin(text(spr_trials),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
    CHECK(err.offset==uint64_t(strstr(spr_trials,",9,")-spr_trials+1)&&strstr(err.message,"TRIALS"));
    char name[65]{}; for (unsigned i=0;i<63;++i) name[i]='a';
    char command[256]{}; snprintf(command,sizeof(command),"sample(%s,dag,1,2);\n",name);
    CHECK(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    name[63]='a'; snprintf(command,sizeof(command),"sample(tree,%s,1,2);\n",name);
    CHECK(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
    CHECK(strstr(err.message,"63"));
    snprintf(command,sizeof(command),"drop(%s);\n",name);
    CHECK(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
    CHECK(strstr(err.message,"63")); name[63]=0;
    snprintf(command,sizeof(command),"drop(%s);\n",name);
    CHECK(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    // Fitch's private span layout keeps all five names region-relative, with
    // no integer/path fields. The generated suffix needs two reserved bytes.
    snprintf(command,sizeof(command),"help; fitch(out,a,b,c,%s);\n",name);
    CHECK(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    name[61]=0; snprintf(command,sizeof(command),"help; fitch(%s,tree);\n",name);
    CHECK(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    name[61]='a'; name[62]=0; snprintf(command,sizeof(command),"help; fitch(%s,tree);\n",name);
    CHECK(frontend.begin(text(command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
    CHECK(strstr(err.message,"61") && err.offset==12);
    name[62]='a';name[63]=0;snprintf(command,sizeof(command),"help; merge(%s,a,b,c,d);\n",name);
    CHECK(frontend.begin(text(command),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    name[63]='a';snprintf(command,sizeof(command),"help; merge(%s,a,b,c,d);\n",name);
    CHECK(frontend.begin(text(command),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&strstr(err.message,"63"));
    name[61]=0;snprintf(command,sizeof(command),"help; sample_batch(%s,dag,1,2,3);\n",name);
    CHECK(frontend.begin(text(command),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    name[61]='a';name[62]=0;snprintf(command,sizeof(command),"help; sample_batch(%s,dag,1,2,3);\n",name);
    CHECK(frontend.begin(text(command),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&strstr(err.message,"61"));
    name[62]='a';name[63]=0;snprintf(command,sizeof(command),"help; sample_batch(out,%s,1,2,3);\n",name);
    CHECK(frontend.begin(text(command),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    snprintf(command,sizeof(command),"help; spr(out,1,2,3,a,b,c,%s);\n",name);
    CHECK(frontend.begin(text(command),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    name[61]=0;snprintf(command,sizeof(command),"help; spr(%s,1,2,3,a);\n",name);
    CHECK(frontend.begin(text(command),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    name[61]='a';name[62]=0;snprintf(command,sizeof(command),"help; spr(%s,1,2,3,a);\n",name);
    CHECK(frontend.begin(text(command),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&strstr(err.message,"61"));
    CHECK(frontend.begin(text("begin(run,tree,1,\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err));
    CHECK(frontend.append(text("2,3,1,2,4,2718);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    char path_command[4160]{}; memcpy(path_command,"save(tree,\"",11);
    for(unsigned i=0;i<4095;++i)path_command[11+i]='a'; memcpy(path_command+4106,"\");\n",5);
    CHECK(frontend.begin(text(path_command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    path_command[4106]='a';memcpy(path_command+4107,"\");\n",5);
    CHECK(frontend.begin(text(path_command),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid);
    CHECK(strstr(err.message,"4095"));
    constexpr char nul_path[]="save(tree,\"a\0b\");\n";
    CHECK(frontend.begin({reinterpret_cast<const uint8_t*>(nul_path),sizeof(nul_path)-1,0},err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid && strstr(err.message,"NUL"));
  }
  CHECK(memory.current()==0);
}
void scientific_commands(const char* path, storage_backend backend, uint32_t workers) {
  memory_budget memory{uint64_t{64} << 20}; error err{};
  {
    larch3::workspace workspace{memory,larch3_test::options(backend,workers)};
    larch3::command_frontend frontend{memory}; larch3::dispatch_result dispatched{};
    char source[8192]{};
    snprintf(source,sizeof(source),"load(dag, \"%s\"); sample(tree,dag,1979,12);\n",path);
    CHECK(frontend.begin(text(source),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(workspace.object_count()==0 && workspace.load_count()==0);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==2);
    CHECK(workspace.object_count()==2 && workspace.load_count()==1);
    larch3::object_handle tree{}; CHECK(workspace.lookup("tree",tree,err));
    larch3::object_stats stats{}; CHECK(workspace.inspect(tree,stats,err));
    CHECK(stats.kind==larch3::object_kind::sampled_tree && stats.nodes==16 && stats.edges==15);
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==2);
    CHECK(workspace.object_count()==2 && workspace.load_count()==1);

    // Native graphs are not silently admitted to the tree-only retained API.
    CHECK(frontend.begin(text("begin(bad,dag,1,2,3,1,2,4,2718);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==0);
    CHECK(frontend.begin(text("begin(run,tree,1,2,3,1,2,4,2718); inspect(run);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    auto* output=tmpfile(); CHECK(output);
    CHECK(frontend.dispatch(workspace,output,dispatched,err) && dispatched.committed_commands==2);
    if (output) { CHECK(captured_contains(output,"planned_waves=2")); CHECK(captured_contains(output,"completed_waves=0")); fclose(output); }
    larch3::run_handle run{}; larch3::run_stats state{};
    CHECK(workspace.lookup_run("run",run,err) && workspace.inspect(run,state,err));
    CHECK(state.completed_waves==0 && state.planned_trials==32 && state.planned_publications==8);

    // A failed command retains an exact, sticky command prefix without
    // advancing the still-live run. A new submission can inspect it.
    CHECK(frontend.begin(text("inspect(run); finish(early,run); advance(run);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1);
    CHECK(workspace.inspect(run,state,err) && state.completed_waves==0);
    CHECK(frontend.begin(text("help; begin(other,tree,1,2,3,1,2,4,2718); advance(run);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1);
    CHECK(workspace.inspect(run,state,err) && state.completed_waves==0);

    CHECK(frontend.begin(text("advance(run); inspect(run);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==2);
    CHECK(workspace.inspect(run,state,err) && state.completed_waves==1 && state.completed_trials==16 && state.query_count==20 && state.committed_publications==4);
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==2);
    CHECK(workspace.inspect(run,state,err) && state.completed_waves==1);

    // The nonzero-offset command fact is retained while append completes a
    // later owner. Its names/numeric indices are region-relative; this makes
    // no cross-submission identity guarantee about begin's fresh source.
    CHECK(frontend.begin(text("help; sample(extra,dag,000123,00099); inspect(\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    const auto before_append=frontend.metrics();
    CHECK(frontend.append(text("run);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.metrics().reused_regions>before_append.reused_regions);
    output=tmpfile(); CHECK(output);
    CHECK(frontend.dispatch(workspace,output,dispatched,err) && dispatched.committed_commands==3);
    if (output) { CHECK(captured_contains(output,"sampled extra source=dag")); CHECK(captured_contains(output,"seed=123 id=99")); fclose(output); }
    CHECK(workspace.load_count()==1 && workspace.object_count()==3);
    CHECK(frontend.begin(text("advance(run); inspect(run);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==2);
    CHECK(workspace.inspect(run,state,err) && state.phase==larch3::run_phase::exhausted && state.completed_waves==2 && state.completed_trials==32 && state.query_count==40 && state.committed_publications==8);
    CHECK(frontend.begin(text("advance(run);\n"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==0);
    CHECK(workspace.inspect(run,state,err) && state.completed_waves==2);
    CHECK(frontend.begin(text("finish(result,run); stats(result); inspect(run);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==3);
    CHECK(workspace.inspect(run,state,err) && state.phase==larch3::run_phase::finalized);
    larch3::object_handle result{}; CHECK(workspace.lookup("result",result,err));
    CHECK(workspace.inspect(result,stats,err) && stats.kind==larch3::object_kind::merged_result);

    // Native output is deliberately buffered: fflush must catch the failed
    // write at the committed wave boundary, before the next advance runs.
    CHECK(frontend.begin(text("begin(run2,extra,1,2,3,1,2,4,2718);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1);
    larch3::run_handle run2{}; CHECK(workspace.lookup_run("run2",run2,err));
    CHECK(frontend.begin(text("inspect(run2);\n"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    output=tmpfile(); CHECK(output); CHECK(frontend.dispatch(workspace,output,dispatched,err));
    char expected_generation[128]{}; snprintf(expected_generation,sizeof(expected_generation),
      "inspect run2 generation=%llu source_generation=%llu",(unsigned long long)run2.generation,(unsigned long long)tree.generation);
    if (output) { CHECK(captured_contains(output,expected_generation)); fclose(output); }
    auto* full=fopen("/dev/full","wb"); CHECK(full); char buffer[4096]{};
    if (full) CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    CHECK(frontend.begin(text("advance(run2); advance(run2);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!frontend.dispatch(workspace,full,dispatched,err) && dispatched.committed_commands==1 && err.code==errc::io);
    CHECK(workspace.inspect(run2,state,err) && state.completed_waves==1 && state.committed_publications==4);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1 && err.code==errc::io);
    CHECK(workspace.inspect(run2,state,err) && state.completed_waves==1);
    if (full) fclose(full);
    full=fopen("/dev/full","wb"); CHECK(full);
    if (full) CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    CHECK(frontend.begin(text("finish(prefix_result,run2); stats(tree);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    const auto inspections=workspace.inspection_count();
    CHECK(!frontend.dispatch(workspace,full,dispatched,err) && dispatched.committed_commands==1 && err.code==errc::io);
    CHECK(workspace.lookup("prefix_result",result,err));
    CHECK(workspace.inspect(run2,state,err) && state.phase==larch3::run_phase::finalized && state.completed_waves==1);
    CHECK(workspace.inspection_count()==inspections);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1 && err.code==errc::io);
    if (full) fclose(full);
    CHECK(workspace.load_count()==1);
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
void scientific_streams(const char* path, storage_backend backend, uint32_t workers) {
  memory_budget memory{uint64_t{64} << 20}; error err{};
  {
    larch3::workspace workspace{memory,larch3_test::options(backend,workers)};
    larch3::command_frontend frontend{memory}; char script[8192]{};
    snprintf(script,sizeof(script),
      "load(dag,\"%s\");\nsample(tree,dag,\n1979,12);\nbegin(run,tree,1,2,3,1,2,4,2718);\n"
      "advance(run);\ninspect(run);\nadvance(run);\nfinish(result,run);\nstats(result);\nquit;\nadvance(run);\n",path);
    auto* input=input_script(script); auto* output=tmpfile(); auto* diagnostics=tmpfile(); CHECK(input&&output&&diagnostics);
    CHECK(larch3::run_stream(input,output,diagnostics,false,workspace,frontend,workers,err));
    CHECK(workspace.load_count()==1 && workspace.object_count()==3);
    larch3::run_handle run{}; larch3::run_stats state{};
    CHECK(workspace.lookup_run("run",run,err) && workspace.inspect(run,state,err));
    CHECK(state.phase==larch3::run_phase::finalized && state.completed_waves==2 && state.completed_trials==32 && state.query_count==40 && state.committed_publications==8);
    CHECK(captured_contains(output,"sampled tree source=dag")); CHECK(captured_contains(output,"stats result"));
    fclose(input); fclose(output); fclose(diagnostics);

    input=input_script("inspect(run);\nadvance(run);\ninspect(run);\n"); diagnostics=tmpfile(); CHECK(input&&diagnostics);
    CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,frontend,workers,err));
    CHECK(captured_contains(diagnostics,"committed_commands=1")); fclose(input); fclose(diagnostics);
    input=input_script("not_a_command;\ninspect(run);\nquit;\n"); output=tmpfile(); diagnostics=tmpfile(); CHECK(input&&output&&diagnostics);
    CHECK(larch3::run_stream(input,output,diagnostics,true,workspace,frontend,workers,err));
    CHECK(captured_contains(output,"larch3> ")); CHECK(captured_contains(output,"phase=finalized"));
    fclose(input); fclose(output); fclose(diagnostics);

    input=input_script("sample(output_owned,dag,1979,13);\nstats(tree);\n");
    auto* full=fopen("/dev/full","wb"); diagnostics=tmpfile(); char buffer[4096]{}; CHECK(input&&full&&diagnostics);
    if (full) CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    CHECK(!larch3::run_stream(input,full,diagnostics,false,workspace,frontend,workers,err) && err.code==errc::io);
    CHECK(captured_contains(diagnostics,"committed_commands=1"));
    larch3::object_handle owned{}; CHECK(workspace.lookup("output_owned",owned,err));
    CHECK(workspace.object_count()==4 && workspace.load_count()==1);
    fclose(input); if (full) fclose(full); fclose(diagnostics);
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
void exploration_commands(const char* path, storage_backend backend, uint32_t workers) {
  memory_budget memory{uint64_t{64} << 20}; error err{};
  {
    const auto options=larch3_test::options(backend,workers);
    larch3::workspace workspace{memory,options}; larch3::command_frontend frontend{memory};
    larch3::dispatch_result dispatched{};
    const auto execute=[&](const char* source,FILE* output,uint64_t committed,bool success=true) {
      CHECK(frontend.begin(text(source),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
      const auto actual=frontend.dispatch(workspace,output,dispatched,err);
      CHECK(actual==success && dispatched.committed_commands==committed); return actual;
    };
    char source[8192]{}; snprintf(source,sizeof(source),"load(dag,\"%s\"); sample(tree,dag,1979,12);\n",path);
    execute(source,nullptr,2);
    larch3::object_handle tree{}; CHECK(workspace.lookup("tree",tree,err));
    const auto* tree_view=workspace.graph_view(tree,err); CHECK(tree_view);
    const auto base_owned=workspace.owned_bytes(), base_reserved=workspace.reserved_bytes();
    auto* output=tmpfile(); CHECK(output);
    execute("clades(tree,0,2,8,1,64);\n",output,1);
    if (output) {
      CHECK(captured_contains(output,"prepared_nodes=16 prepared_edges=15"));
      CHECK(captured_contains(output,"examined=1 rows=0 next_cursor=1 done=0 reused_atlas=0"));
      const auto position=ftell(output); const auto allocations=memory.allocation_count();
      CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
      CHECK(frontend.dispatch(workspace,output,dispatched,err) && dispatched.committed_commands==1);
      CHECK(ftell(output)==position && memory.allocation_count()==allocations);
      fclose(output);
    }
    CHECK(workspace.owned_bytes()==base_owned && workspace.reserved_bytes()==base_reserved);
    output=tmpfile(); CHECK(output); execute("clades(tree,1,2,8,16,1);\n",output,1);
    if (output) {
      CHECK(captured_contains(output,"examined=1 rows=1 next_cursor=2 done=0"));
      CHECK(captured_contains(output,"clade tree node=1"));
      CHECK(captured_contains(output,"subtree_nodes=15 subtree_leaves=8 fragment_nodes=16")); fclose(output);
    }
    output=tmpfile(); CHECK(output); execute("clades(tree,4,8,8,3,64); clades(tree,16,2,8,1,64);\n",output,2);
    if (output) {
      CHECK(captured_contains(output,"examined=3 rows=0 next_cursor=7 done=0"));
      CHECK(captured_contains(output,"examined=0 rows=0 next_cursor=16 done=1")); fclose(output);
    }
    const char* rejected[]{"clades(tree,17,2,8,1,1);\n","clades(dag,0,2,8,1,1);\n","retire(tree);\n","retire(missing);\n"};
    for (const auto* command:rejected) {
      const auto allocations=memory.allocation_count(); execute(command,nullptr,0,false);
      CHECK(workspace.owned_bytes()==base_owned && memory.allocation_count()==allocations);
      CHECK(workspace.graph_view(tree,err)==tree_view && workspace.load_count()==1);
    }

    execute("begin(ready,tree,1,2,3,1,2,2,2718);\n",nullptr,1);
    larch3::run_handle ready{}; CHECK(workspace.lookup_run("ready",ready,err));
    CHECK(frontend.begin(text("help; clades(tree,01,02,08,016,01); retire(\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    const auto before_append=frontend.metrics(); larch3::run_stats state{};
    CHECK(workspace.inspect(ready,state,err) && state.completed_waves==0);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==0);
    CHECK(frontend.append(text("ready);\n"),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.metrics().reused_regions>before_append.reused_regions);
    output=tmpfile(); CHECK(output);
    CHECK(frontend.dispatch(workspace,output,dispatched,err) && dispatched.committed_commands==3);
    if (output) {
      CHECK(captured_contains(output,"cursor=1 min_leaves=2 max_leaves=8 scan=16 limit=1"));
      CHECK(captured_contains(output,"reused_atlas=1")); CHECK(captured_contains(output,"retired ready")); fclose(output);
    }
    CHECK(!workspace.inspect(ready,state,err));
    CHECK(workspace.owned_bytes()==base_owned && workspace.reserved_bytes()==base_reserved);
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    CHECK(frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==3);
    execute("retire(ready);\n",nullptr,0,false); // New submission, not replay.

    execute("begin(active,tree,1,2,3,1,2,2,2718); advance(active);\n",nullptr,2);
    larch3::run_handle active{}; CHECK(workspace.lookup_run("active",active,err));
    const auto* search=workspace.search_view(active,err); CHECK(search);
    const auto* previous_output=search?search->output(0):nullptr;
    auto* full=fopen("/dev/full","wb"); CHECK(full); char buffer[4096]{};
    if (full) CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    execute("clades(tree,1,2,8,16,1); retire(active);\n",full,1,false);
    CHECK(err.code==errc::io);
    CHECK(workspace.inspect(active,state,err) && state.completed_waves==1);
    CHECK(workspace.search_view(active,err)==search && (!search || search->output(0)==previous_output));
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1 && err.code==errc::io);
    if (full) fclose(full);

    full=fopen("/dev/full","wb"); CHECK(full);
    if (full) CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    const auto inspections=workspace.inspection_count();
    execute("retire(active); stats(tree);\n",full,1,false);
    CHECK(err.code==errc::io && workspace.inspection_count()==inspections);
    CHECK(!workspace.inspect(active,state,err) && !workspace.search_view(active,err));
    CHECK(workspace.object_count()==2 && workspace.owned_bytes()==base_owned && workspace.reserved_bytes()==base_reserved);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1 && err.code==errc::io);
    if (full) fclose(full);
    CHECK(workspace.graph_view(tree,err)==tree_view && workspace.load_count()==1);

    execute("begin(done,tree,1,2,3,1,1,2,2718); advance(done); finish(saved,done); retire(done); stats(saved);\n",nullptr,5);
    larch3::object_handle saved{}; larch3::object_stats saved_stats{};
    CHECK(workspace.lookup("saved",saved,err) && workspace.inspect(saved,saved_stats,err));
    CHECK(saved_stats.kind==larch3::object_kind::merged_result);
    CHECK(workspace.reserved_bytes()==base_reserved+options.output_bytes && workspace.object_count()==3);
    execute("begin(restarted,tree,1,2,3,1,1,2,2718); retire(restarted);\n",nullptr,2);
    CHECK(workspace.inspect(saved,saved_stats,err) && workspace.graph_view(tree,err)==tree_view && workspace.load_count()==1);

    // The stream path shares the exact same command execution and prefix.
    auto* input=input_script("clades(tree,0,2,8,1,2);\nbegin(stream,tree,1,2,3,1,1,2,2718);\nretire(stream);\nstats(saved);\nquit;\n");
    output=tmpfile(); auto* diagnostics=tmpfile(); CHECK(input&&output&&diagnostics);
    CHECK(larch3::run_stream(input,output,diagnostics,false,workspace,frontend,workers,err));
    CHECK(captured_contains(output,"retired stream")); CHECK(captured_contains(output,"stats saved"));
    fclose(input); fclose(output); fclose(diagnostics);
    input=input_script("begin(last,tree,1,2,3,1,1,2,2718);\nretire(last);\ninspect(last);\nstats(saved);\n");
    diagnostics=tmpfile(); CHECK(input&&diagnostics);
    CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,frontend,workers,err));
    CHECK(captured_contains(diagnostics,"committed_commands=2")); fclose(input); fclose(diagnostics);
    CHECK(workspace.inspect(saved,saved_stats,err) && workspace.load_count()==1 && workspace.object_count()==3);
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
void graph_drop_commands(const char* path, storage_backend backend, uint32_t workers) {
  memory_budget memory{uint64_t{64} << 20}; error err{};
  {
    const auto options=larch3_test::options(backend,workers);
    larch3::workspace workspace{memory,options};
    larch3::command_frontend commands{memory}, original_drop{memory}, failed_drop{memory};
    larch3::dispatch_result dispatched{};
    const auto execute=[&](larch3::command_frontend& frontend,const char* source,FILE* output,uint64_t committed,bool success=true) {
      CHECK(frontend.begin(text(source),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
      const auto actual=frontend.dispatch(workspace,output,dispatched,err);
      CHECK(actual==success && dispatched.committed_commands==committed); return actual;
    };
    char source[8192]{}; snprintf(source,sizeof(source),"load(parent,\"%s\"); sample(tree,parent,1979,12); sample(other,parent,1979,13);\n",path);
    execute(commands,source,nullptr,3);
    larch3::object_handle parent{}, tree{}, other{};
    CHECK(workspace.lookup("parent",parent,err) && workspace.lookup("tree",tree,err) && workspace.lookup("other",other,err));
    const auto* tree_view=workspace.graph_view(tree,err); const auto* other_view=workspace.graph_view(other,err);
    CHECK(tree_view&&other_view);
    CHECK(original_drop.begin(text("drop(parent);\n"),err)); CHECK(original_drop.refine(workers,err)==larch3::parse_status::ready);
    CHECK(workspace.graph_view(parent,err)); // Refinement does not delete anything.
    auto* output=tmpfile(); CHECK(output);
    CHECK(original_drop.dispatch(workspace,output,dispatched,err) && dispatched.committed_commands==1);
    if (output) { CHECK(captured_contains(output,"dropped parent handle=")); fclose(output); }
    CHECK(!workspace.graph_view(parent,err) && workspace.object_count()==2 && workspace.load_count()==1);
    CHECK(workspace.graph_view(tree,err)==tree_view && workspace.graph_view(other,err)==other_view);

    // A consumed submission must never look up its old spelling again after
    // a DIFFERENT submission has reused that graph name and slot.
    snprintf(source,sizeof(source),"load(parent,\"%s\");\n",path); execute(commands,source,nullptr,1);
    larch3::object_handle replacement{}; CHECK(workspace.lookup("parent",replacement,err));
    CHECK(replacement.slot==parent.slot && replacement.generation!=parent.generation);
    CHECK(original_drop.refine(workers,err)==larch3::parse_status::ready);
    CHECK(original_drop.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1);
    CHECK(workspace.graph_view(replacement,err) && workspace.object_count()==3 && workspace.load_count()==2);

    auto* full=fopen("/dev/full","wb"); CHECK(full); char buffer[4096]{};
    if (full) CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    const auto inspections=workspace.inspection_count();
    execute(failed_drop,"drop(parent); stats(tree);\n",full,1,false);
    CHECK(err.code==errc::io && workspace.inspection_count()==inspections);
    CHECK(!workspace.graph_view(replacement,err) && workspace.object_count()==2);
    if (full) fclose(full);
    execute(commands,source,nullptr,1); // Reload using the independent frontend.
    larch3::object_handle newest{}; CHECK(workspace.lookup("parent",newest,err));
    CHECK(newest.slot==parent.slot && newest.generation!=replacement.generation);
    CHECK(failed_drop.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!failed_drop.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1 && err.code==errc::io);
    CHECK(workspace.graph_view(newest,err) && workspace.inspection_count()==inspections && workspace.object_count()==3);
    CHECK(original_drop.refine(workers,err)==larch3::parse_status::ready);
    CHECK(original_drop.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==1);
    CHECK(workspace.graph_view(newest,err));
    // A genuinely NEW request intentionally targets the current name.
    execute(original_drop,"drop(parent);\n",nullptr,1);
    CHECK(!workspace.graph_view(newest,err) && workspace.object_count()==2 && workspace.load_count()==3);
    execute(commands,"sample(parent,tree,1979,14); begin(run,tree,1,2,3,1,1,2,2718);\n",nullptr,2);
    larch3::object_handle sampled_parent{}; CHECK(workspace.lookup("parent",sampled_parent,err));
    CHECK(sampled_parent.slot==parent.slot && sampled_parent.generation!=newest.generation);
    larch3::run_handle run{}; larch3::run_stats state{}; CHECK(workspace.lookup_run("run",run,err));
    const auto before=workspace.owned_bytes(), allocations=memory.allocation_count();
    execute(commands,"help; drop(tree); retire(run);\n",nullptr,1,false);
    CHECK(workspace.inspect(run,state,err) && state.phase==larch3::run_phase::ready);
    CHECK(workspace.graph_view(tree,err)==tree_view && workspace.owned_bytes()==before && memory.allocation_count()==allocations);
    execute(commands,"drop(run);\n",nullptr,0,false); // Run names are not graphs.
    CHECK(workspace.inspect(run,state,err) && state.completed_waves==0);

    CHECK(commands.begin(text("help; drop(other); stats(\n"),err));
    CHECK(commands.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(workspace.graph_view(other,err)==other_view);
    const auto before_append=commands.metrics();
    CHECK(commands.append(text("tree);\n"),err)); CHECK(commands.refine(workers,err)==larch3::parse_status::ready);
    CHECK(commands.metrics().reused_regions>before_append.reused_regions);
    CHECK(commands.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==3);
    CHECK(!workspace.graph_view(other,err) && workspace.inspect(run,state,err) && state.completed_waves==0);
    execute(commands,"retire(run); drop(tree);\n",nullptr,2);
    CHECK(!workspace.graph_view(tree,err) && workspace.graph_view(sampled_parent,err) && workspace.load_count()==3);

    execute(commands,"begin(saved_run,parent,1,2,3,1,1,2,2718); advance(saved_run); finish(saved,saved_run);\n",nullptr,3);
    larch3::object_handle saved{}; CHECK(workspace.lookup("saved",saved,err));
    const auto with_result=workspace.reserved_bytes();
    execute(commands,"drop(saved);\n",nullptr,1);
    CHECK(!workspace.graph_view(saved,err) && workspace.reserved_bytes()==with_result-options.output_bytes);
    execute(commands,"drop(parent);\n",nullptr,0,false); // Finalization does not retire source borrowers.
    CHECK(workspace.graph_view(sampled_parent,err));
    execute(commands,"retire(saved_run);\n",nullptr,1);
    auto* input=input_script("drop(parent);\nstats(parent);\nhelp;\n"); auto* diagnostics=tmpfile(); CHECK(input&&diagnostics);
    CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,commands,workers,err));
    CHECK(captured_contains(diagnostics,"committed_commands=1")); fclose(input); fclose(diagnostics);
    CHECK(workspace.object_count()==0 && workspace.reserved_bytes()==memory.limit() && workspace.load_count()==3);
    CHECK(!workspace.graph_view(sampled_parent,err));
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
void object_commands(const char* path, storage_backend backend, uint32_t workers) {
  memory_budget memory{uint64_t{64} << 20}; error err{};
  {
    larch3::workspace workspace{memory,larch3_test::options(backend,workers)};
    larch3::command_frontend commands{memory}, listing{memory}, failed_listing{memory};
    larch3::dispatch_result dispatched{}; larch3::run_handle run{}; bool has_run{};
    const auto execute=[&](const char* source,uint64_t committed) {
      CHECK(commands.begin(text(source),err)); CHECK(commands.refine(workers,err)==larch3::parse_status::ready);
      CHECK(commands.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==committed);
    };
    const auto observe=[&](larch3::command_frontend& frontend,const char* source,FILE* output,bool success=true) {
      CHECK(frontend.begin(text(source),err)); CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
      const auto current=memory.current(), allocations=memory.allocation_count(), copies=memory.tracked_copy_bytes();
      const auto owned=workspace.owned_bytes(), reserved=workspace.reserved_bytes(), inspections=workspace.inspection_count();
      const auto objects=workspace.object_count(), loads=workspace.load_count();
      const auto* session=has_run?workspace.search_view(run,err):nullptr;
      anchored_retained_session_metrics science{}; const graph* views[8]{};
      if (session) { science=session->metrics(); for (unsigned i=0;i<4;++i) { views[i]=session->projection(i); views[4+i]=session->output(i); } }
      const auto actual=frontend.dispatch(workspace,output,dispatched,err);
      CHECK(actual==success && dispatched.committed_commands==1);
      CHECK(memory.current()==current && memory.allocation_count()==allocations && memory.tracked_copy_bytes()==copies);
      CHECK(workspace.owned_bytes()==owned && workspace.reserved_bytes()==reserved && workspace.inspection_count()==inspections);
      CHECK(workspace.object_count()==objects && workspace.load_count()==loads);
      if (session) {
        const auto after=session->metrics();
        CHECK(workspace.search_view(run,err)==session && after.completed_waves==science.completed_waves &&
          after.completed_trials==science.completed_trials && after.query_count==science.query_count && after.committed==science.committed &&
          after.allocation_count==science.allocation_count && after.tracked_copy_bytes==science.tracked_copy_bytes);
        for (unsigned i=0;i<4;++i) CHECK(session->projection(i)==views[i] && session->output(i)==views[4+i]);
      }
    };
    auto* empty_output=tmpfile(); CHECK(empty_output); observe(listing,"objects;\n",empty_output);
    CHECK(captured_contains(empty_output,"objects graphs=0 has_run=0"));
    CHECK(captured_occurrences(empty_output,"main_owned_bytes=")==1);
    const auto empty_size=ftell(empty_output);
    char source[8192]{}; snprintf(source,sizeof(source),"load(source,\"%s\"); sample(tree,source,1979,12); begin(search,tree,1,2,3,1,2,2,2718);\n",path);
    execute(source,3); CHECK(workspace.lookup_run("search",run,err)); has_run=true;
    CHECK(listing.refine(workers,err)==larch3::parse_status::ready);
    CHECK(listing.dispatch(workspace,empty_output,dispatched,err) && dispatched.committed_commands==1);
    CHECK(ftell(empty_output)==empty_size); fclose(empty_output); // Neither old nor freshly changed state is emitted on replay.

    auto* output=tmpfile(); CHECK(output); observe(listing,"objects();\n",output);
    CHECK(captured_contains(output,"objects graphs=2 has_run=1"));
    CHECK(captured_contains(output,"object source handle=0:1 kind=loaded_dag"));
    CHECK(captured_contains(output,"object tree handle=1:1 kind=sampled_tree"));
    CHECK(captured_contains(output,"run search generation=1 phase=ready source=1:1"));
    CHECK(captured_occurrences(output,"main_owned_bytes=")==1 && captured_occurrences(output,"budget=main")==2);
    const auto ready_size=ftell(output); execute("advance(search);\n",1);
    CHECK(listing.refine(workers,err)==larch3::parse_status::ready);
    CHECK(listing.dispatch(workspace,output,dispatched,err) && dispatched.committed_commands==1);
    CHECK(ftell(output)==ready_size); fclose(output);

    auto* full=fopen("/dev/full","wb"); CHECK(full); char buffer[512]{};
    if (full) CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    observe(failed_listing,"objects; drop(source);\n",full,false); CHECK(err.code==errc::io);
    larch3::object_handle original{}; CHECK(workspace.lookup("source",original,err));
    CHECK(workspace.graph_view(original,err)); if (full) fclose(full);
    execute("drop(source); sample(source,tree,1979,13);\n",2);
    larch3::object_handle replacement{}; CHECK(workspace.lookup("source",replacement,err));
    CHECK(replacement.slot==original.slot && replacement.generation!=original.generation);
    auto* replay_output=tmpfile(); CHECK(replay_output);
    CHECK(failed_listing.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!failed_listing.dispatch(workspace,replay_output,dispatched,err) && dispatched.committed_commands==1 && err.code==errc::io);
    CHECK(ftell(replay_output)==0 && workspace.graph_view(replacement,err)); fclose(replay_output);

    output=tmpfile(); CHECK(output); observe(listing,"objects;\n",output);
    char expected[128]{}; snprintf(expected,sizeof(expected),"object source handle=%u:%llu kind=sampled_tree",replacement.slot,(unsigned long long)replacement.generation);
    CHECK(captured_contains(output,expected) && captured_contains(output,"phase=active")); fclose(output);
    execute("finish(saved,search);\n",1);
    output=tmpfile(); CHECK(output); observe(listing,"objects();\n",output);
    CHECK(captured_contains(output,"kind=merged_result") && captured_contains(output,"phase=finalized"));
    CHECK(captured_occurrences(output,"main_owned_bytes=")==1 && captured_occurrences(output,"private_owned_bytes=")==2);
    CHECK(captured_occurrences(output,"budget=private")==1); fclose(output);

    CHECK(commands.begin(text("objects; drop(\n"),err)); CHECK(commands.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(workspace.graph_view(replacement,err));
    const auto before_append=commands.metrics(); const auto before_dispatch=workspace.inspection_count();
    CHECK(!commands.dispatch(workspace,nullptr,dispatched,err) && dispatched.committed_commands==0);
    CHECK(commands.append(text("source);\n"),err)); CHECK(commands.refine(workers,err)==larch3::parse_status::ready);
    CHECK(commands.metrics().reused_regions>before_append.reused_regions);
    output=tmpfile(); CHECK(output);
    CHECK(commands.dispatch(workspace,output,dispatched,err) && dispatched.committed_commands==2);
    CHECK(captured_contains(output,expected) && captured_contains(output,"dropped source")); fclose(output);
    CHECK(!workspace.graph_view(replacement,err) && workspace.inspection_count()==before_dispatch);

    auto* input=input_script("objects();\nstats(missing);\ndrop(saved);\n"); auto* diagnostics=tmpfile(); CHECK(input&&diagnostics);
    CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,commands,workers,err));
    CHECK(captured_contains(diagnostics,"committed_commands=1")); fclose(input); fclose(diagnostics);
    larch3::object_handle saved{}; CHECK(workspace.lookup("saved",saved,err) && workspace.graph_view(saved,err));
    execute("retire(search);\n",1); has_run=false;
    output=tmpfile(); CHECK(output); observe(listing,"objects;\n",output);
    CHECK(captured_contains(output,"objects graphs=2 has_run=0") && !captured_contains(output,"run search")); fclose(output);
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
void save_commands(const char* input_path,const char* directory,storage_backend backend,uint32_t workers) {
  memory_budget memory{uint64_t{64} << 20}; error err{};
  {
    larch3::workspace workspace{memory,larch3_test::options(backend,workers)};
    larch3::command_frontend commands{memory}, success{memory}, existing_failure{memory}, partial_failure{memory}, output_failure{memory};
    larch3::dispatch_result dispatched{}; char source[16384]{},quoted[8194]{};
    const auto execute=[&](const char* text_source,uint64_t committed) {
      CHECK(commands.begin(text(text_source),err));CHECK(commands.refine(workers,err)==larch3::parse_status::ready);
      CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==committed);
    };
    snprintf(source,sizeof(source),"load(source,\"%s\"); sample(tree,source,1979,12); begin(search,tree,1,2,3,1,1,1,2718); advance(search); finish(result,search);\n",input_path);
    execute(source,5);larch3::run_handle run{};CHECK(workspace.lookup_run("search",run,err));
    const auto* session=workspace.search_view(run,err);CHECK(session);
    struct observation {
      uint64_t current{},peak{},allocations{},copies{},owned{},reserved{},loads{},inspections{},objects{};
      anchored_retained_session_metrics science{};const graph* views[8]{};
    };
    const auto capture=[&]() {
      observation value{memory.current(),memory.peak(),memory.allocation_count(),memory.tracked_copy_bytes(),workspace.owned_bytes(),
        workspace.reserved_bytes(),workspace.load_count(),workspace.inspection_count(),workspace.object_count()};
      if(session){value.science=session->metrics();for(unsigned i=0;i<4;++i){value.views[i]=session->projection(i);value.views[4+i]=session->output(i);}}
      return value;
    };
    const auto unchanged=[&](const observation& before) {
      const auto after=capture();
      CHECK(after.current==before.current&&after.peak==before.peak&&after.allocations==before.allocations&&after.copies==before.copies);
      CHECK(after.owned==before.owned&&after.reserved==before.reserved&&after.loads==before.loads&&after.inspections==before.inspections&&after.objects==before.objects);
      CHECK(workspace.search_view(run,err)==session&&after.science.completed_waves==before.science.completed_waves&&
        after.science.completed_trials==before.science.completed_trials&&after.science.query_count==before.science.query_count&&
        after.science.committed==before.science.committed&&after.science.allocation_count==before.science.allocation_count&&
        after.science.tracked_copy_bytes==before.science.tracked_copy_bytes);
      for(unsigned i=0;i<8;++i)CHECK(after.views[i]==before.views[i]);
    };
    const auto prepare=[&](larch3::command_frontend& frontend,const char* text_source) {
      CHECK(frontend.begin(text(text_source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    };
    char saved_path[4096]{},partial_path[4096]{},output_path[4096]{},stream_path[4096]{};
    const auto* backing=backend==storage_backend::chain?"chain":"cdra";
    snprintf(saved_path,sizeof(saved_path),"%s/save \"quoted\"-%s-%u.pb",directory,backing,workers);
    snprintf(partial_path,sizeof(partial_path),"%s/partial-%s-%u.pb",directory,backing,workers);
    snprintf(output_path,sizeof(output_path),"%s/output-failed-%s-%u.pb",directory,backing,workers);
    snprintf(stream_path,sizeof(stream_path),"%s/stream-save-%s-%u.pb",directory,backing,workers);
    CHECK(quote_path(saved_path,quoted,sizeof(quoted)));
    CHECK(success.begin(text("help; save(result,\n"),err));CHECK(success.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(access(saved_path,F_OK)!=0);const auto before_append=success.metrics();
    snprintf(source,sizeof(source),"%s);\n",quoted);CHECK(success.append(text(source),err));
    CHECK(success.refine(workers,err)==larch3::parse_status::ready&&success.metrics().reused_regions>before_append.reused_regions);
    CHECK(access(saved_path,F_OK)!=0);const auto before_save=capture();
    auto* output=tmpfile();CHECK(output);
    CHECK(success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2);unchanged(before_save);
    CHECK(captured_occurrences(output,"saved result handle=")==1&&captured_contains(output,"buffer_bytes=65536"));fclose(output);
    uint8_t original[65536]{},actual[65536]{};size_t original_size{},actual_size{};
    CHECK(file_bytes(saved_path,original,sizeof(original),original_size)&&original_size>1);
    snprintf(source,sizeof(source),"save(result,%s); drop(result);\n",quoted);prepare(existing_failure,source);
    const auto before_existing=capture();
    CHECK(!existing_failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0&&err.code==errc::io);
    CHECK(strstr(err.message,"partial"));unchanged(before_existing);
    CHECK(file_bytes(saved_path,actual,sizeof(actual),actual_size)&&actual_size==original_size&&!memcmp(original,actual,original_size));
    CHECK(unlink(saved_path)==0);execute("drop(result); sample(result,tree,1979,13);\n",2);
    larch3::object_handle current{};CHECK(workspace.lookup("result",current,err));
    output=tmpfile();CHECK(output);
    CHECK(success.refine(workers,err)==larch3::parse_status::ready);
    CHECK(success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2&&ftell(output)==0);fclose(output);
    CHECK(!existing_failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0&&access(saved_path,F_OK)!=0);
    CHECK(workspace.graph_view(current,err));

    CHECK(quote_path(partial_path,quoted,sizeof(quoted)));snprintf(source,sizeof(source),"save(result,%s); drop(result);\n",quoted);
    prepare(partial_failure,source);const auto before_partial=capture();
    limited_file_write limit{};const auto entered=limit.enter();bool okay{};struct stat partial_stat{};int stat_status=-1;
    if(entered){okay=partial_failure.dispatch(workspace,nullptr,dispatched,err);stat_status=stat(partial_path,&partial_stat);}
    const auto restored=limit.restore(); // Restore process settings BEFORE checks or any stdio output.
    if(!restored)_exit(2); // Never emit diagnostics under an unrecovered process limit.
    CHECK(entered&&restored&&!okay&&dispatched.committed_commands==0&&err.code==errc::io);
    CHECK(stat_status==0&&partial_stat.st_size==1&&strstr(err.message,"partial"));unchanged(before_partial);
    struct rlimit current_limit{};struct sigaction current_signal{};
    CHECK(getrlimit(RLIMIT_FSIZE,&current_limit)==0&&sigaction(SIGXFSZ,nullptr,&current_signal)==0);
    CHECK(current_limit.rlim_cur==limit.prior.rlim_cur&&current_limit.rlim_max==limit.prior.rlim_max&&current_signal.sa_handler==limit.prior_signal.sa_handler);
    CHECK(unlink(partial_path)==0);execute("drop(result); sample(result,tree,1979,14);\n",2);
    CHECK(partial_failure.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!partial_failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0&&access(partial_path,F_OK)!=0);
    CHECK(workspace.lookup("result",current,err)&&workspace.graph_view(current,err));

    CHECK(quote_path(output_path,quoted,sizeof(quoted)));snprintf(source,sizeof(source),"save(result,%s); drop(result);\n",quoted);
    prepare(output_failure,source);const auto before_output=capture();auto* full=fopen("/dev/full","wb");CHECK(full);char buffer[512]{};
    if(full)CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    CHECK(!output_failure.dispatch(workspace,full,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::io);
    unchanged(before_output);if(full)fclose(full);
    struct stat saved_stat{};CHECK(stat(output_path,&saved_stat)==0&&saved_stat.st_size>1&&workspace.graph_view(current,err));
    CHECK(unlink(output_path)==0);execute("drop(result); sample(result,tree,1979,15);\n",2);
    CHECK(output_failure.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!output_failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::io&&access(output_path,F_OK)!=0);
    CHECK(workspace.lookup("result",current,err)&&workspace.graph_view(current,err));
    CHECK(quote_path(stream_path,quoted,sizeof(quoted)));snprintf(source,sizeof(source),"save(result,%s);\nstats(missing);\ndrop(result);\n",quoted);
    auto* input=input_script(source);auto* diagnostics=tmpfile();CHECK(input&&diagnostics);
    CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,commands,workers,err));
    CHECK(captured_contains(diagnostics,"committed_commands=1"));fclose(input);fclose(diagnostics);
    CHECK(stat(stream_path,&saved_stat)==0&&saved_stat.st_size>1&&workspace.graph_view(current,err));CHECK(unlink(stream_path)==0);
  }
  CHECK(memory.current()==0&&memory.scratch_current()==0);
}
void fitch_commands(const char* path,storage_backend backend,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};error err{};
  {
    larch3::workspace workspace{memory,larch3_test::options(backend,workers)};
    larch3::command_frontend commands{memory},success{memory},preflight_failure{memory},output_failure{memory};
    larch3::dispatch_result dispatched{};
    auto prepare=[&](larch3::command_frontend& frontend,const char* source){
      CHECK(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    };
    auto execute=[&](const char* source,uint64_t count){
      prepare(commands,source);CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==count);
    };
    char source[8192]{};snprintf(source,sizeof(source),"load(dag,\"%s\"); sample(tree,dag,1979,12); sample(other,dag,1979,14);\n",path);
    execute(source,3);
    larch3::object_handle tree{},other{},handle{};
    CHECK(workspace.lookup("tree",tree,err)&&workspace.lookup("other",other,err));
    const auto* tree_view=workspace.graph_view(tree,err);const auto* other_view=workspace.graph_view(other,err);
    CHECK(tree_view&&other_view&&!larch3_test::same_graph(*tree_view,*other_view)); // Actual distinct choices, not assumed from IDs.
    const auto source_allocations=tree_view->memory->allocation_count(),source_copies=tree_view->memory->tracked_copy_bytes();
    const auto tree_copies=tree_view->metrics.copied_bytes;
    CHECK(success.begin(text("help; fitch(out,tree,\n"),err));
    CHECK(success.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!success.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0&&workspace.object_count()==3);
    const auto before_append=success.metrics();
    CHECK(success.append(text("other,tree,other);\n"),err));
    CHECK(success.refine(workers,err)==larch3::parse_status::ready&&success.metrics().reused_regions>before_append.reused_regions);
    CHECK(workspace.object_count()==3&&workspace.load_count()==1&&workspace.inspection_count()==0);
    auto* output=tmpfile();CHECK(output);
    CHECK(success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2);
    CHECK(workspace.object_count()==7&&workspace.load_count()==1&&workspace.inspection_count()==0);
    CHECK(captured_contains(output,"fitch out count=4 initialized_sources=2 published=4"));
    CHECK(captured_occurrences(output,"fitch_job out_")==4&&captured_contains(output,"peak_active_job_lifetimes="));fclose(output);
    larch3::workspace_snapshot snapshot{};CHECK(workspace.list_objects(snapshot,err));
    for(unsigned i=0;i<4;++i){
      char name[64]{};snprintf(name,sizeof(name),"out_%u",i);CHECK(workspace.lookup(name,handle,err));
      const auto* view=workspace.graph_view(handle,err);CHECK(view&&larch3_test::exact_assignment(i%2?*other_view:*tree_view,*view));
      CHECK(snapshot.graphs[handle.slot].kind==larch3::object_kind::fitch_tree);
      CHECK(snapshot.graphs[handle.slot].private_budget&&snapshot.graphs[handle.slot].private_reserved_bytes==(uint64_t{32}<<20));
    }
    // Main descriptor allocations are permitted; source graph backing copies
    // stay unchanged. No claim of allocation-counter rollback or zero-copy DP.
    CHECK(tree_view->memory->allocation_count()>=source_allocations&&tree_view->memory->tracked_copy_bytes()==source_copies);
    CHECK(tree_view->metrics.copied_bytes==tree_copies);
    execute("fitch(one,out_1); clades(one_0,0,2,8,64,3); begin(run,one_0,1,2,3,1,1,1,2718); retire(run);\n",4);
    CHECK(workspace.lookup("one_0",handle,err)&&larch3_test::exact_assignment(*other_view,*workspace.graph_view(handle,err)));
    char prefix[62]{};for(unsigned i=0;i<61;++i)prefix[i]='p';
    snprintf(source,sizeof(source),"fitch(%s,tree);\n",prefix);execute(source,1);
    char long_name[64]{};snprintf(long_name,sizeof(long_name),"%s_0",prefix);CHECK(workspace.lookup(long_name,handle,err));

    // Consumed successful replay does not resolve names or print a different
    // snapshot after another frontend replaces a published output.
    CHECK(workspace.lookup("out_0",handle,err));const auto old_output=handle;
    execute("drop(out_0); sample(out_0,other,1979,99);\n",2);
    CHECK(workspace.lookup("out_0",handle,err)&&handle.generation!=old_output.generation);
    output=tmpfile();CHECK(output);const auto replay_count=workspace.object_count(),replay_reserved=workspace.reserved_bytes();
    CHECK(success.refine(workers,err)==larch3::parse_status::ready);
    CHECK(success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2&&ftell(output)==0);fclose(output);
    CHECK(workspace.object_count()==replay_count&&workspace.reserved_bytes()==replay_reserved&&workspace.graph_view(handle,err));

    // Collision at a later generated name rejects the WHOLE command. Reusing
    // names after failure cannot turn consumed replay into an implicit retry.
    execute("sample(collision_1,tree,1979,1);\n",1);
    prepare(preflight_failure,"fitch(collision,tree,other); drop(tree);\n");
    const auto before_failed=workspace.owned_bytes(),reserved_failed=workspace.reserved_bytes();
    CHECK(!preflight_failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0);
    CHECK(workspace.owned_bytes()==before_failed&&workspace.reserved_bytes()==reserved_failed&&!workspace.lookup("collision_0",handle,err));
    execute("drop(collision_1); sample(collision_0,other,1979,2);\n",2);
    output=tmpfile();CHECK(output);
    CHECK(!preflight_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==0&&ftell(output)==0);fclose(output);
    CHECK(!workspace.lookup("collision_1",handle,err)&&workspace.graph_view(tree,err));

    // ALL outputs exist before a response fails, including buffered flush.
    prepare(output_failure,"fitch(bad,tree,other); drop(tree);\n");
    auto* full=fopen("/dev/full","wb");CHECK(full);char buffer[8192]{};
    if(full)CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    CHECK(!output_failure.dispatch(workspace,full,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::io);
    if(full)fclose(full);
    CHECK(workspace.lookup("bad_0",handle,err)&&workspace.lookup("bad_1",handle,err)&&workspace.graph_view(tree,err));
    execute("drop(bad_0); drop(bad_1); sample(bad_0,other,1979,3);\n",3);
    output=tmpfile();CHECK(output);const auto before_output_replay=workspace.object_count();
    CHECK(output_failure.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!output_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::io&&ftell(output)==0);fclose(output);
    CHECK(workspace.object_count()==before_output_replay&&!workspace.lookup("bad_1",handle,err)&&workspace.graph_view(tree,err));
    prepare(commands,"fitch(wrong,dag); drop(tree);\n");
    CHECK(!commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0&&!workspace.lookup("wrong_0",handle,err));
    auto* input=input_script("fitch(stream,tree,other);\nstats(missing);\ndrop(tree);\n");auto* diagnostics=tmpfile();CHECK(input&&diagnostics);
    CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,commands,workers,err));
    CHECK(captured_contains(diagnostics,"committed_commands=1"));fclose(input);fclose(diagnostics);
    CHECK(workspace.lookup("stream_0",handle,err)&&workspace.lookup("stream_1",handle,err)&&workspace.graph_view(tree,err));
  }
  CHECK(memory.current()==0&&memory.scratch_current()==0);
  {
    auto options=larch3_test::options(backend,workers);options.max_active_sites=2; // Fixture has three active sites.
    larch3::workspace workspace{memory,options};larch3::command_frontend failure{memory},commands{memory};larch3::dispatch_result dispatched{};
    char source[8192]{};snprintf(source,sizeof(source),"load(dag,\"%s\"); sample(tree,dag,1979,12);\n",path);
    CHECK(commands.begin(text(source),err)&&commands.refine(workers,err)==larch3::parse_status::ready);
    CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==2);
    CHECK(failure.begin(text("help; fitch(failed,tree,tree); drop(tree);\n"),err)&&failure.refine(workers,err)==larch3::parse_status::ready);
    const auto before=workspace.owned_bytes(),reserved=workspace.reserved_bytes();
    CHECK(!failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==1);
    larch3::object_handle handle{};CHECK(workspace.object_count()==2&&workspace.owned_bytes()==before&&workspace.reserved_bytes()==reserved);
    CHECK(!workspace.lookup("failed_0",handle,err)&&!workspace.lookup("failed_1",handle,err));
    CHECK(commands.begin(text("sample(failed_0,tree,1979,14);\n"),err)&&commands.refine(workers,err)==larch3::parse_status::ready);
    CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==1);
    auto* output=tmpfile();CHECK(output);
    CHECK(!failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==1&&ftell(output)==0);fclose(output);
    CHECK(workspace.object_count()==3&&!workspace.lookup("failed_1",handle,err)&&workspace.lookup("tree",handle,err));
  }
  CHECK(memory.current()==0&&memory.scratch_current()==0);
}
void merge_commands(const char* first_path,const char* second_path,const char* incompatible_path,
                    storage_backend backend,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};error err{};
  {
    larch3::workspace workspace{memory,larch3_test::options(backend,workers)};
    larch3::command_frontend commands{memory},success{memory},preflight_failure{memory},native_failure{memory},output_failure{memory};
    larch3::dispatch_result dispatched{};
    auto prepare=[&](larch3::command_frontend& frontend,const char* source){
      CHECK(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    };
    auto execute=[&](const char* source,uint64_t count){
      prepare(commands,source);CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==count);
    };
    char source[16384]{};snprintf(source,sizeof(source),"load(first,\"%s\"); load(second,\"%s\"); load(incompatible,\"%s\"); sample(tree_a,first,1979,12); sample(tree_b,second,1979,14);\n",
      first_path,second_path,incompatible_path);execute(source,5);
    larch3::object_handle first{},second{},handle{};CHECK(workspace.lookup("first",first,err)&&workspace.lookup("second",second,err));
    const auto* first_view=workspace.graph_view(first,err);const auto* second_view=workspace.graph_view(second,err);
    CHECK(first_view&&second_view&&!larch3_test::same_graph(*first_view,*second_view));
    const auto first_copies=first_view->metrics.copied_bytes,second_copies=second_view->metrics.copied_bytes;
    CHECK(success.begin(text("help; merge(joined,first,\n"),err));
    CHECK(success.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!success.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0&&workspace.object_count()==5);
    const auto before_append=success.metrics();CHECK(success.append(text("second);\n"),err));
    CHECK(success.refine(workers,err)==larch3::parse_status::ready&&success.metrics().reused_regions>before_append.reused_regions);
    CHECK(workspace.object_count()==5&&workspace.load_count()==3&&workspace.inspection_count()==0);
    auto* output=tmpfile();CHECK(output);CHECK(success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2);
    CHECK(workspace.object_count()==6&&workspace.load_count()==3&&workspace.inspection_count()==0);
    CHECK(captured_occurrences(output,"merge_input joined ")==2&&captured_contains(output,"count=2 added=2 published=1"));
    CHECK(captured_contains(output,"workers_used=1")&&captured_contains(output,"merger_current_bytes=0"));fclose(output);
    CHECK(workspace.lookup("joined",handle,err));const auto joined=handle;const auto* joined_view=workspace.graph_view(joined,err);
    CHECK(joined_view&&joined_view->nodes.size()==8&&joined_view->edges.size()==10); // Literal two-choice fixture, not duplicates.
    larch3::workspace_snapshot snapshot{};CHECK(workspace.list_objects(snapshot,err));
    CHECK(snapshot.graphs[joined.slot].kind==larch3::object_kind::merged_result&&snapshot.graphs[joined.slot].private_budget);
    CHECK(first_view->metrics.copied_bytes==first_copies&&second_view->metrics.copied_bytes==second_copies);

    // A merged DAG is not silently relabelled as an eligible Fitch tree.
    prepare(commands,"fitch(denied,joined); drop(first);\n");
    CHECK(!commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0);
    CHECK(!workspace.lookup("denied_0",handle,err)&&workspace.graph_view(first,err));
    execute("merge(one,first); fitch(optimized,tree_a); merge(four,first,tree_a,optimized_0,one);\n",3);
    CHECK(workspace.lookup("four",handle,err)&&workspace.graph_view(handle,err));
    char long_name[64]{};for(unsigned i=0;i<63;++i)long_name[i]='m';
    snprintf(source,sizeof(source),"merge(%s,first);\n",long_name);execute(source,1);CHECK(workspace.lookup(long_name,handle,err));

    // Failed preflight never changes the existing destination. Consumed
    // replay cannot retry after another frontend frees/replaces that name.
    execute("sample(occupied,tree_a,1979,1);\n",1);CHECK(workspace.lookup("occupied",handle,err));const auto occupied=handle;
    prepare(preflight_failure,"merge(occupied,first,second); drop(first);\n");
    const auto before_preflight=workspace.owned_bytes(),reserved_preflight=workspace.reserved_bytes();
    CHECK(!preflight_failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0);
    CHECK(workspace.owned_bytes()==before_preflight&&workspace.reserved_bytes()==reserved_preflight&&workspace.graph_view(occupied,err));
    execute("drop(occupied); merge(occupied,second);\n",2);CHECK(workspace.lookup("occupied",handle,err)&&handle.generation!=occupied.generation);
    output=tmpfile();CHECK(output);CHECK(!preflight_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==0&&ftell(output)==0);fclose(output);
    CHECK(workspace.graph_view(handle,err)&&workspace.graph_view(first,err));

    // Successful replay neither republishes the old DAG nor prints a fresh
    // result after its name/slot has been reused by another command frontend.
    execute("drop(joined); merge(joined,second);\n",2);CHECK(workspace.lookup("joined",handle,err)&&handle.generation!=joined.generation);
    const auto replacement=handle;const auto* replacement_view=workspace.graph_view(replacement,err);
    CHECK(replacement_view&&replacement_view->nodes.size()==6&&replacement_view->edges.size()==5);
    output=tmpfile();CHECK(output);const auto before_replay=workspace.owned_bytes(),reserved_replay=workspace.reserved_bytes();
    CHECK(success.refine(workers,err)==larch3::parse_status::ready);
    CHECK(success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2&&ftell(output)==0);fclose(output);
    CHECK(workspace.owned_bytes()==before_replay&&workspace.reserved_bytes()==reserved_replay&&workspace.graph_view(replacement,err));

    // A successful first native add followed by incompatible reference bytes
    // fails the whole command: no workspace owner or retained quota survives.
    prepare(native_failure,"help; merge(failed,first,incompatible); drop(first);\n");
    const auto before_native=workspace.owned_bytes(),reserved_native=workspace.reserved_bytes(),count_native=workspace.object_count();
    CHECK(!native_failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==1);
    CHECK(workspace.object_count()==count_native&&workspace.owned_bytes()==before_native&&workspace.reserved_bytes()==reserved_native);
    CHECK(!workspace.lookup("failed",handle,err)&&workspace.graph_view(first,err));
    execute("sample(failed,tree_b,1979,2);\n",1);output=tmpfile();CHECK(output);
    CHECK(native_failure.refine(workers,err)==larch3::parse_status::ready);
    CHECK(!native_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==1&&ftell(output)==0);fclose(output);
    CHECK(workspace.lookup("failed",handle,err)&&workspace.graph_view(handle,err));

    // Response failure follows publication and reports ONE committed merge;
    // the later drop is forbidden even after sticky replay/name reuse.
    prepare(output_failure,"merge(bad,first,second); drop(first);\n");
    auto* full=fopen("/dev/full","wb");CHECK(full);char buffer[8192]{};if(full)CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    CHECK(!output_failure.dispatch(workspace,full,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::io);if(full)fclose(full);
    CHECK(workspace.lookup("bad",handle,err)&&workspace.graph_view(handle,err)&&workspace.graph_view(first,err));
    execute("drop(bad); sample(bad,tree_b,1979,3);\n",2);output=tmpfile();CHECK(output);
    CHECK(!output_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::io&&ftell(output)==0);fclose(output);
    CHECK(workspace.lookup("bad",handle,err)&&workspace.graph_view(first,err));
    auto* input=input_script("merge(stream,first,second);\nstats(missing);\ndrop(first);\n");auto* diagnostics=tmpfile();CHECK(input&&diagnostics);
    CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,commands,workers,err));
    CHECK(captured_contains(diagnostics,"committed_commands=1"));fclose(input);fclose(diagnostics);
    CHECK(workspace.lookup("stream",handle,err)&&workspace.graph_view(first,err));
    // No borrowed old input is dereferenced after explicit destruction.
    execute("drop(first); sample(first,tree_b,1979,4);\n",2);CHECK(workspace.lookup("first",handle,err)&&handle.generation!=first.generation);
    output=tmpfile();CHECK(output);CHECK(success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2&&ftell(output)==0);fclose(output);
    CHECK(workspace.graph_view(replacement,err)&&workspace.graph_view(handle,err));
  }
  CHECK(memory.current()==0&&memory.scratch_current()==0);
}
void sample_batch_commands(const char* path,storage_backend backend,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};error err{};
  {
    larch3::workspace workspace{memory,larch3_test::options(backend,workers)};
    larch3::command_frontend commands{memory},success{memory},preflight_failure{memory},output_failure{memory};
    larch3::dispatch_result dispatched{};
    auto prepare=[&](larch3::command_frontend& frontend,const char* source){
      CHECK(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    };
    auto execute=[&](const char* source,uint64_t count){
      prepare(commands,source);CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==count);
    };
    char source[8192]{};snprintf(source,sizeof(source),"load(dag,\"%s\");\n",path);execute(source,1);
    larch3::object_handle dag{},handle{},outputs[4]{};CHECK(workspace.lookup("dag",dag,err));
    const auto* dag_view=workspace.graph_view(dag,err);CHECK(dag_view&&dag_view->nodes.size()==8&&dag_view->edges.size()==10);
    const auto source_copies=dag_view->metrics.copied_bytes;
    CHECK(success.begin(text("help; sample_batch(out,dag,\n"),err));
    CHECK(success.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!success.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0&&workspace.object_count()==1);
    const auto before_append=success.metrics();CHECK(success.append(text("001979,00012,04);\n"),err));
    CHECK(success.refine(workers,err)==larch3::parse_status::ready&&success.metrics().reused_regions>before_append.reused_regions);
    CHECK(workspace.object_count()==1&&workspace.load_count()==1&&workspace.inspection_count()==0);
    auto* output=tmpfile();CHECK(output);CHECK(success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2);
    CHECK(workspace.object_count()==5&&workspace.load_count()==1&&workspace.inspection_count()==0);
    CHECK(captured_contains(output,"seed=1979 start=12 count=4 published=4")&&captured_occurrences(output,"sample_job out_")==4);
    CHECK(captured_contains(output,"choice_groups=1 rng_draws=1")&&captured_contains(output,"controller_current_bytes=0"));fclose(output);
    CHECK(!workspace.lookup("out",handle,err)); // Prefix is not a graph owner or reserved name.
    larch3::workspace_snapshot snapshot{};CHECK(workspace.list_objects(snapshot,err));
    constexpr unsigned choices[4]{1,1,0,1};
    for(unsigned i=0;i<4;++i){
      char name[64]{};snprintf(name,sizeof(name),"out_%u",i);CHECK(workspace.lookup(name,outputs[i],err));
      const auto* sampled=workspace.graph_view(outputs[i],err);
      CHECK(sampled&&sampled->nodes.size()==6&&sampled->edges.size()==5&&larch3_test::independent_sample(*dag_view,*sampled,1979,12+i));
      const auto chosen_edge=dag_view->outgoing[dag_view->nodes[dag_view->root].outgoing_begin+choices[i]];
      CHECK(sampled->nodes[1].source_id==int64_t(dag_view->edges[chosen_edge].child)); // Ordinal, not assumed raw root ID.
      CHECK(snapshot.graphs[outputs[i].slot].kind==larch3::object_kind::sampled_tree&&snapshot.graphs[outputs[i].slot].private_budget);
      CHECK(snapshot.graphs[outputs[i].slot].private_reserved_bytes==(uint64_t{32}<<20));
      snprintf(source,sizeof(source),"sample(serial,dag,1979,%u);\n",12+i);execute(source,1);
      CHECK(workspace.lookup("serial",handle,err)&&larch3_test::same_graph(*sampled,*workspace.graph_view(handle,err)));
      execute("drop(serial);\n",1);
    }
    CHECK(!larch3_test::same_graph(*workspace.graph_view(outputs[0],err),*workspace.graph_view(outputs[2],err)));
    CHECK(dag_view->metrics.copied_bytes==source_copies&&workspace.inspection_count()==0);
    execute("sample_batch(single,out_0,0,18446744073709551615,1); sample(serial,out_0,0,18446744073709551615);\n",2);
    larch3::object_handle single{},serial{};CHECK(workspace.lookup("single_0",single,err)&&workspace.lookup("serial",serial,err));
    CHECK(larch3_test::same_graph(*workspace.graph_view(single,err),*workspace.graph_view(serial,err)));execute("drop(serial);\n",1);
    char prefix[62]{};for(unsigned i=0;i<61;++i)prefix[i]='s';snprintf(source,sizeof(source),"sample_batch(%s,dag,0,0,1);\n",prefix);execute(source,1);
    char long_name[64]{};memcpy(long_name,prefix,61);long_name[61]='_';long_name[62]='0';CHECK(workspace.lookup(long_name,handle,err));
    execute("fitch(optimized,out_0,out_2); merge(enriched,optimized_0,optimized_1);\n",2);
    CHECK(workspace.lookup("enriched",handle,err)&&workspace.graph_view(handle,err));

    // A collision at the LAST generated name rejects the whole command.
    execute("sample(occupied_1,out_0,0,0);\n",1);prepare(preflight_failure,"sample_batch(occupied,dag,1979,12,2); drop(dag);\n");
    const auto before_preflight=workspace.owned_bytes(),reserved_preflight=workspace.reserved_bytes();
    CHECK(!preflight_failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0);
    CHECK(workspace.owned_bytes()==before_preflight&&workspace.reserved_bytes()==reserved_preflight&&!workspace.lookup("occupied_0",handle,err));
    execute("drop(occupied_1); sample(occupied_0,out_2,0,0);\n",2);output=tmpfile();CHECK(output);
    CHECK(!preflight_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==0&&ftell(output)==0);fclose(output);
    CHECK(!workspace.lookup("occupied_1",handle,err)&&workspace.graph_view(dag,err));

    // Batch success commits one operation before any response; flush failure
    // retains BOTH outputs and cannot reach the pending source drop.
    prepare(output_failure,"sample_batch(bad,dag,1979,12,2); drop(dag);\n");
    auto* full=fopen("/dev/full","wb");CHECK(full);char buffer[8192]{};if(full)CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    CHECK(!output_failure.dispatch(workspace,full,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::io);if(full)fclose(full);
    CHECK(workspace.lookup("bad_0",handle,err)&&workspace.lookup("bad_1",handle,err)&&workspace.graph_view(dag,err));
    execute("drop(bad_0); drop(bad_1); sample(bad_0,out_2,0,0);\n",3);output=tmpfile();CHECK(output);
    CHECK(!output_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::io&&ftell(output)==0);fclose(output);
    CHECK(!workspace.lookup("bad_1",handle,err)&&workspace.graph_view(dag,err));
    auto* input=input_script("sample_batch(stream,dag,1979,12,2);\nstats(missing);\ndrop(dag);\n");auto* diagnostics=tmpfile();CHECK(input&&diagnostics);
    CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,commands,workers,err));
    CHECK(captured_contains(diagnostics,"committed_commands=1"));fclose(input);fclose(diagnostics);
    CHECK(workspace.lookup("stream_0",handle,err)&&workspace.lookup("stream_1",handle,err)&&workspace.graph_view(dag,err));

    // Another frontend may replace source/output names; consumed success and
    // failed submissions never resolve those names or print fresh observations.
    execute("drop(out_0); sample(out_0,out_2,0,0); drop(dag); sample(dag,out_2,0,0);\n",4);
    CHECK(workspace.lookup("out_0",handle,err)&&handle.generation!=outputs[0].generation);const auto replacement=handle;
    larch3::object_handle replacement_source{};CHECK(workspace.lookup("dag",replacement_source,err)&&replacement_source.generation!=dag.generation);
    CHECK(larch3_test::independent_sample(*workspace.graph_view(outputs[2],err),*workspace.graph_view(replacement,err),0,0));
    const auto before_replay=workspace.owned_bytes(),reserved_replay=workspace.reserved_bytes();output=tmpfile();CHECK(output);
    CHECK(success.refine(workers,err)==larch3::parse_status::ready);
    CHECK(success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2&&ftell(output)==0);
    CHECK(!preflight_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==0&&ftell(output)==0);
    CHECK(!output_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==1&&ftell(output)==0);fclose(output);
    CHECK(workspace.owned_bytes()==before_replay&&workspace.reserved_bytes()==reserved_replay&&workspace.graph_view(replacement,err)&&workspace.graph_view(replacement_source,err));
  }
  CHECK(memory.current()==0&&memory.scratch_current()==0);
  {
    auto options=larch3_test::options(backend,workers);options.output_bytes=1; // Genuine native output acquisition failure.
    larch3::workspace workspace{memory,options};larch3::command_frontend commands{memory},failure{memory};larch3::dispatch_result dispatched{};
    char source[8192]{};snprintf(source,sizeof(source),"load(dag,\"%s\");\n",path);
    CHECK(commands.begin(text(source),err)&&commands.refine(workers,err)==larch3::parse_status::ready);
    CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==1);
    CHECK(failure.begin(text("help; sample_batch(failed,dag,1979,12,2); drop(dag);\n"),err)&&failure.refine(workers,err)==larch3::parse_status::ready);
    const auto before=workspace.owned_bytes(),reserved=workspace.reserved_bytes();
    CHECK(!failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==1);
    larch3::object_handle handle{};CHECK(workspace.object_count()==1&&workspace.owned_bytes()==before&&workspace.reserved_bytes()==reserved);
    CHECK(!workspace.lookup("failed_0",handle,err)&&!workspace.lookup("failed_1",handle,err));
    CHECK(commands.begin(text("sample(failed_0,dag,1979,14);\n"),err)&&commands.refine(workers,err)==larch3::parse_status::ready);
    CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==1); // Existing serial sample still uses main budget.
    auto* output=tmpfile();CHECK(output);CHECK(!failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==1&&ftell(output)==0);fclose(output);
    CHECK(workspace.object_count()==2&&!workspace.lookup("failed_1",handle,err)&&workspace.lookup("dag",handle,err));
  }
  CHECK(memory.current()==0&&memory.scratch_current()==0);
}
void spr_commands(const char* path,storage_backend backend,uint32_t workers) {
  memory_budget memory{uint64_t{64}<<20};error err{};
  {
    larch3::workspace workspace{memory,larch3_test::options(backend,workers)};
    larch3::command_frontend commands{memory},success{memory},preflight_failure{memory},output_failure{memory};larch3::dispatch_result dispatched{};
    auto prepare=[&](larch3::command_frontend& frontend,const char* source){
      CHECK(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    };
    auto execute=[&](const char* source,uint64_t count){
      prepare(commands,source);CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==count);
    };
    char source[8192]{};snprintf(source,sizeof(source),"load(dag,\"%s\"); sample_batch(tree,dag,1979,12,4);\n",path);execute(source,2);
    larch3::object_handle dag{},trees[4]{},outputs[4]{},handle{};CHECK(workspace.lookup("dag",dag,err));
    for(unsigned i=0;i<4;++i){char name[64]{};snprintf(name,sizeof(name),"tree_%u",i);CHECK(workspace.lookup(name,trees[i],err));}
    CHECK(!larch3_test::same_graph(*workspace.graph_view(trees[0],err),*workspace.graph_view(trees[2],err)));
    CHECK(success.begin(text("help; spr(out,\n"),err));CHECK(success.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!success.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0&&workspace.object_count()==5);
    const auto before_append=success.metrics();CHECK(success.append(text("002718,00012,04,tree_0,tree_1,\ntree_2,tree_3);\n"),err));
    CHECK(success.refine(workers,err)==larch3::parse_status::ready&&success.metrics().reused_regions>before_append.reused_regions);
    CHECK(workspace.object_count()==5&&workspace.load_count()==1&&workspace.inspection_count()==0);
    auto* output=tmpfile();CHECK(output);CHECK(success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2);
    CHECK(workspace.object_count()==9&&workspace.load_count()==1&&workspace.inspection_count()==0);
    CHECK(captured_contains(output,"spr out seed=2718 start=12 trials=4 count=4 published=4"));
    CHECK(captured_occurrences(output,"spr_job out_")==4&&captured_occurrences(output,"spr_trial out_")==16);
    CHECK(captured_contains(output,"working_current_bytes=0")&&captured_contains(output,"controller_current_bytes=0"));
    CHECK(!workspace.lookup("out",handle,err));
    larch3::workspace_snapshot snapshot{};CHECK(workspace.list_objects(snapshot,err));
    for(unsigned i=0;i<4;++i){
      char name[64]{},row[128]{};snprintf(name,sizeof(name),"out_%u",i);CHECK(workspace.lookup(name,outputs[i],err));
      const auto* input=workspace.graph_view(trees[i],err);const auto* assigned=workspace.graph_view(outputs[i],err);
      CHECK(input&&assigned&&input->mutations.size()==5&&assigned->mutations.size()==0&&larch3_test::exact_assignment(*input,*assigned));
      CHECK(snapshot.graphs[outputs[i].slot].kind==larch3::object_kind::fitch_tree&&snapshot.graphs[outputs[i].slot].private_budget);
      for(uint64_t n=0;n<input->nodes.size();++n)if(input->nodes[n].kind==node_kind::leaf){
        CHECK(larch3_test::same_node_payload(*input,n,*assigned,n,false));
        CHECK(assigned->nodes[n].source_id==int64_t(n)); // Compact provenance is the working ID, not the older DAG ID.
      }
      uint64_t parent[6]{};CHECK(input->nodes.size()==6);
      for(uint64_t n=0;n<6;++n)if(n!=input->root)parent[n]=input->edges[input->incoming[input->nodes[n].incoming_begin]].parent;
      const auto tree_root=input->edges[input->outgoing[input->nodes[input->root].outgoing_begin]].child;
      uint64_t state=larch3_test::avalanche(2718+0x9e3779b97f4a7c15ULL*uint64_t(13+i)),actual{};
      snprintf(row,sizeof(row),"spr_job out_%u id=%u ",i,12+i);
      CHECK(captured_number(output,row,"initial_rng_state",actual)&&actual==state);
      CHECK(captured_number(output,row,"initial_score",actual)&&actual==0); // NOT the five original endpoint mutations.
      CHECK(captured_number(output,row,"final_score",actual)&&actual==0);
      CHECK(captured_number(output,row,"accepted",actual)&&actual==0&&captured_number(output,row,"ties",actual)&&actual==4);
      CHECK(captured_number(output,row,"query_count",actual)&&actual==5);
      for(unsigned t=0;t<4;++t){
        snprintf(row,sizeof(row),"spr_trial out_%u id=%u trial=%u ",i,12+i,t);
        CHECK(captured_number(output,row,"state_before",actual)&&actual==state);
        // Independent pair draws and structural predicate, using THIS input's
        // runtime topology. Ties restore the six original active IDs exactly;
        // canonical snapshot/BFS ordering need not match a hand-drawn tree.
        auto draw=[&](){if(!state)state=0x9e3779b97f4a7c15ULL;state^=state>>12;state^=state<<25;state^=state>>27;return state*2685821657736338717ULL;};
        uint64_t attempts{},src{},dst{};bool valid{};
        for(attempts=1;attempts<=1000;++attempts){
          src=draw()%6;dst=draw()%6;
          valid=src!=input->root&&dst!=input->root&&src!=dst&&src!=tree_root;
          if(valid){const auto old_parent=parent[src];const auto suppress=input->nodes[old_parent].outgoing_count==2;
            if(suppress&&(dst==old_parent||parent[dst]==old_parent))valid=false;
            for(auto n=dst;valid&&n!=input->root;n=parent[n])if(n==src)valid=false;
          }
          if(valid)break;
        }
        CHECK(valid&&attempts<=1000);
        CHECK(captured_number(output,row,"attempts",actual)&&actual==attempts);
        CHECK(captured_number(output,row,"invalid_proposals",actual)&&actual+1==attempts);
        CHECK(captured_number(output,row,"src",actual)&&actual==src&&captured_number(output,row,"dst",actual)&&actual==dst);
        CHECK(captured_number(output,row,"state_after",actual)&&actual==state);
        CHECK(captured_number(output,row,"incumbent_score",actual)&&actual==0&&captured_number(output,row,"candidate_score",actual)&&actual==0);
        CHECK(captured_number(output,row,"accepted",actual)&&actual==0);
      }
      snprintf(row,sizeof(row),"spr_job out_%u id=%u ",i,12+i);CHECK(captured_number(output,row,"final_rng_state",actual)&&actual==state);
    }fclose(output);
    execute("spr(single,0,18446744073709551615,1,out_0); drop(single_0); fitch(reassigned,out_0); merge(enriched,out_0,out_2,reassigned_0); drop(reassigned_0); drop(enriched);\n",6);
    char prefix[62]{};for(unsigned i=0;i<61;++i)prefix[i]='r';snprintf(source,sizeof(source),"spr(%s,2718,12,1,tree_0);\n",prefix);execute(source,1);
    char long_name[64]{};memcpy(long_name,prefix,61);long_name[61]='_';long_name[62]='0';CHECK(workspace.lookup(long_name,handle,err));
    snprintf(source,sizeof(source),"drop(%s);\n",long_name);execute(source,1);
    prepare(commands,"spr(wrong,2718,12,1,dag); drop(tree_0);\n");
    CHECK(!commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0&&!workspace.lookup("wrong_0",handle,err));

    execute("sample(occupied_1,tree_0,0,0);\n",1);prepare(preflight_failure,"spr(occupied,2718,12,1,tree_0,tree_2); drop(tree_0);\n");
    const auto before_failed=workspace.owned_bytes(),reserved_failed=workspace.reserved_bytes();
    CHECK(!preflight_failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==0);
    CHECK(workspace.owned_bytes()==before_failed&&workspace.reserved_bytes()==reserved_failed&&!workspace.lookup("occupied_0",handle,err));
    execute("drop(occupied_1); sample(occupied_0,tree_2,0,0);\n",2);output=tmpfile();CHECK(output);
    CHECK(!preflight_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==0&&ftell(output)==0);fclose(output);
    CHECK(!workspace.lookup("occupied_1",handle,err)&&workspace.graph_view(trees[0],err));

    prepare(output_failure,"spr(bad,2718,12,1,tree_0,tree_2); drop(tree_0);\n");
    auto* full=fopen("/dev/full","wb");CHECK(full);char buffer[16384]{};if(full)CHECK(setvbuf(full,buffer,_IOFBF,sizeof(buffer))==0);
    CHECK(!output_failure.dispatch(workspace,full,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::io);if(full)fclose(full);
    CHECK(workspace.lookup("bad_0",handle,err)&&workspace.lookup("bad_1",handle,err)&&workspace.graph_view(trees[0],err));
    execute("drop(bad_0); drop(bad_1); sample(bad_0,tree_2,0,0);\n",3);output=tmpfile();CHECK(output);
    CHECK(!output_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::io&&ftell(output)==0);fclose(output);
    CHECK(!workspace.lookup("bad_1",handle,err));
    auto* input=input_script("spr(stream,2718,12,1,tree_0,tree_2);\nstats(missing);\ndrop(tree_0);\n");auto* diagnostics=tmpfile();CHECK(input&&diagnostics);
    CHECK(!larch3::run_stream(input,nullptr,diagnostics,false,workspace,commands,workers,err));CHECK(captured_contains(diagnostics,"committed_commands=1"));fclose(input);fclose(diagnostics);
    CHECK(workspace.lookup("stream_0",handle,err)&&workspace.lookup("stream_1",handle,err));
    // Drop the actual loaded source and reuse both an input and an output
    // name; consumed replay must never resolve or mutate any replacement.
    execute("drop(dag); drop(out_0); sample(out_0,tree_2,0,0); drop(tree_0); sample(tree_0,tree_2,0,0);\n",5);
    CHECK(workspace.lookup("out_0",handle,err)&&handle.generation!=outputs[0].generation);const auto replacement=handle;
    CHECK(workspace.lookup("tree_0",handle,err)&&handle.generation!=trees[0].generation);const auto replacement_source=handle;
    CHECK(workspace.graph_view(outputs[1],err)&&workspace.graph_view(outputs[2],err)&&workspace.graph_view(outputs[3],err));
    const auto before_replay=workspace.owned_bytes(),reserved_replay=workspace.reserved_bytes();output=tmpfile();CHECK(output);
    CHECK(success.refine(workers,err)==larch3::parse_status::ready&&success.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2&&ftell(output)==0);
    CHECK(!preflight_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==0&&ftell(output)==0);
    CHECK(!output_failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==1&&ftell(output)==0);fclose(output);
    CHECK(workspace.owned_bytes()==before_replay&&workspace.reserved_bytes()==reserved_replay&&workspace.graph_view(replacement,err)&&workspace.graph_view(replacement_source,err));
  }
  CHECK(memory.current()==0&&memory.scratch_current()==0);
  {
    auto options=larch3_test::options(backend,workers);options.attempts=1;
    larch3::workspace workspace{memory,options};larch3::command_frontend commands{memory},failure{memory};larch3::dispatch_result dispatched{};
    char source[8192]{};snprintf(source,sizeof(source),"load(dag,\"%s\"); sample_batch(tree,dag,1979,12,4);\n",path);
    CHECK(commands.begin(text(source),err)&&commands.refine(workers,err)==larch3::parse_status::ready);
    CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==2);
    CHECK(failure.begin(text("help; spr(failed,2718,12,1,tree_0,tree_1,tree_2,tree_3); drop(tree_0);\n"),err)&&failure.refine(workers,err)==larch3::parse_status::ready);
    const auto before=workspace.owned_bytes(),reserved=workspace.reserved_bytes();
    CHECK(!failure.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==1);
    larch3::object_handle handle{};CHECK(workspace.object_count()==5&&workspace.owned_bytes()==before&&workspace.reserved_bytes()==reserved);
    CHECK(!workspace.lookup("failed_0",handle,err)&&!workspace.lookup("failed_1",handle,err)&&!workspace.lookup("failed_2",handle,err)&&!workspace.lookup("failed_3",handle,err));
    CHECK(commands.begin(text("sample(failed_0,tree_2,0,0);\n"),err)&&commands.refine(workers,err)==larch3::parse_status::ready);
    CHECK(commands.dispatch(workspace,nullptr,dispatched,err)&&dispatched.committed_commands==1);
    auto* output=tmpfile();CHECK(output);CHECK(!failure.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==1&&ftell(output)==0);fclose(output);
    CHECK(workspace.object_count()==6&&!workspace.lookup("failed_1",handle,err)&&workspace.lookup("tree_0",handle,err));
  }
  CHECK(memory.current()==0&&memory.scratch_current()==0);
}
}
int main() {
  char directory[]="/tmp/ogi-larch3-XXXXXX"; CHECK(mkdtemp(directory));
  char path[4096]{}; snprintf(path,sizeof(path),"%s/tiny graph.pb",directory); CHECK(make_native(path));
  char science_path[4096]{}; snprintf(science_path,sizeof(science_path),"%s/choice rich.pb",directory); CHECK(make_science_native(science_path));
  char merge_a[4096]{},merge_b[4096]{},merge_c[4096]{};
  snprintf(merge_a,sizeof(merge_a),"%s/merge-a.pb",directory);snprintf(merge_b,sizeof(merge_b),"%s/merge-b.pb",directory);snprintf(merge_c,sizeof(merge_c),"%s/merge-c.pb",directory);
  CHECK(make_merge_native(merge_a,false)&&make_merge_native(merge_b,true)&&make_merge_native(merge_c,false,true));
  char merge_choice[4096]{};snprintf(merge_choice,sizeof(merge_choice),"%s/merge-choice.pb",directory);
  CHECK(make_merge_choice_native(merge_choice,merge_a,merge_b));
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  constexpr uint32_t worker_counts[]{1,4};
  for (auto backend:backends) for (uint32_t workers:worker_counts) {
    roundtrip(path,backend,workers); scientific_commands(science_path,backend,workers); scientific_streams(science_path,backend,workers);
    exploration_commands(science_path,backend,workers);
    graph_drop_commands(science_path,backend,workers);
    object_commands(science_path,backend,workers);
    save_commands(science_path,directory,backend,workers);
    fitch_commands(science_path,backend,workers);
    merge_commands(merge_a,merge_b,merge_c,backend,workers);
    sample_batch_commands(merge_choice,backend,workers);
    spr_commands(merge_choice,backend,workers);
  }
  for (uint32_t workers:worker_counts) grammar_validation(workers);
  streams(path); limits_and_failure(path,directory);
  CHECK(unlink(science_path)==0);
  CHECK(unlink(merge_a)==0&&unlink(merge_b)==0&&unlink(merge_c)==0);
  CHECK(unlink(merge_choice)==0);
  CHECK(unlink(path)==0); CHECK(rmdir(directory)==0);
  return failures ? 1 : 0;
}
