#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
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
bool captured_contains(FILE* stream, const char* expected) {
  char content[8192]{};
  if (fflush(stream) || fseek(stream,0,SEEK_SET)) return false;
  const auto bytes = fread(content,1,sizeof(content)-1,stream); content[bytes]=0;
  return strstr(content,expected) != nullptr;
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
}
int main() {
  char directory[]="/tmp/ogi-larch3-XXXXXX"; CHECK(mkdtemp(directory));
  char path[4096]{}; snprintf(path,sizeof(path),"%s/tiny graph.pb",directory); CHECK(make_native(path));
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  constexpr uint32_t worker_counts[]{1,4};
  for (auto backend:backends) for (uint32_t workers:worker_counts) roundtrip(path,backend,workers);
  streams(path); limits_and_failure(path,directory);
  CHECK(unlink(path)==0); CHECK(rmdir(directory)==0);
  return failures ? 1 : 0;
}
