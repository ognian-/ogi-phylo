#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include "larch3_science_fixture.hpp"
#include <stdio.h>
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
bool captured_contains(FILE* stream, const char* expected) {
  char content[8192]{};
  if (fflush(stream) || fseek(stream,0,SEEK_SET)) return false;
  const auto bytes = fread(content,1,sizeof(content)-1,stream); content[bytes]=0;
  return strstr(content,expected) != nullptr;
}
uint64_t captured_occurrences(FILE* stream,const char* expected) {
  char content[8192]{};
  if (fflush(stream) || fseek(stream,0,SEEK_SET)) return 0;
  const auto bytes=fread(content,1,sizeof(content)-1,stream); content[bytes]=0;
  uint64_t count{}; const auto step=strlen(expected); const char* at=content;
  while (step && (at=strstr(at,expected))) { ++count; at+=step; }
  return count;
}
FILE* input_script(const char* source) {
  auto* stream=tmpfile(); if (!stream) return nullptr;
  if (fwrite(source,1,strlen(source),stream)!=strlen(source) || fseek(stream,0,SEEK_SET)) { fclose(stream); return nullptr; }
  return stream;
}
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
      "clades(tree,18446744073709551615,2,18446744073709551615,18446744073709551615,1);\n"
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
      "objects(name);\n", "objects(1);\n", "objects(\"name\");\n", "objects(;);\n", "objects(name,other);\n"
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
    CHECK(frontend.begin(text("begin(run,tree,1,\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);
    CHECK(!frontend.dispatch(workspace,nullptr,dispatched,err));
    CHECK(frontend.append(text("2,3,1,2,4,2718);\n"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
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
}
int main() {
  char directory[]="/tmp/ogi-larch3-XXXXXX"; CHECK(mkdtemp(directory));
  char path[4096]{}; snprintf(path,sizeof(path),"%s/tiny graph.pb",directory); CHECK(make_native(path));
  char science_path[4096]{}; snprintf(science_path,sizeof(science_path),"%s/choice rich.pb",directory); CHECK(make_science_native(science_path));
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  constexpr uint32_t worker_counts[]{1,4};
  for (auto backend:backends) for (uint32_t workers:worker_counts) {
    roundtrip(path,backend,workers); scientific_commands(science_path,backend,workers); scientific_streams(science_path,backend,workers);
    exploration_commands(science_path,backend,workers);
    graph_drop_commands(science_path,backend,workers);
    object_commands(science_path,backend,workers);
  }
  for (uint32_t workers:worker_counts) grammar_validation(workers);
  streams(path); limits_and_failure(path,directory);
  CHECK(unlink(science_path)==0);
  CHECK(unlink(path)==0); CHECK(rmdir(directory)==0);
  return failures ? 1 : 0;
}
