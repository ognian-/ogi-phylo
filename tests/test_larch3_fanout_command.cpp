#include "merger_checkpoints_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace cp = checkpoint_test;
namespace wt = radius_walk_test;
namespace {
int failures{};
void check(bool good, int line) {
  if (!good) { fprintf(stderr, "fanout command assertion at %d\n", line); ++failures; }
}
#define CHECK(v) check(bool(v), __LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false, __LINE__); return; } } while (false)
byte_view text(const char* p) { return {reinterpret_cast<const uint8_t*>(p), strlen(p)}; }
bool ready(larch3::command_frontend& f, const char* s, uint32_t workers, error& e) {
  return f.begin(text(s), e) && f.refine(workers, e) == larch3::parse_status::ready;
}
struct ledger { uint64_t current{}, peak{}, allocations{}, copies{}, scratch{}, scratch_peak{}; };
ledger observe(const memory_budget& m) {
  return {m.current(), m.peak(), m.allocation_count(), m.tracked_copy_bytes(), m.scratch_current(), m.scratch_peak()};
}
bool same(ledger a, ledger b) {
  return a.current == b.current && a.peak == b.peak && a.allocations == b.allocations &&
    a.copies == b.copies && a.scratch == b.scratch && a.scratch_peak == b.scratch_peak;
}
bool same(const larch3::merger_stats& a, const larch3::merger_stats& b) {
  return a.handle.owner == b.handle.owner && a.handle.generation == b.handle.generation &&
    a.phase == b.phase && a.nodes == b.nodes && a.edges == b.edges && a.problem == b.problem &&
    a.problem_offset == b.problem_offset && a.retained.dirty == b.retained.dirty &&
    a.merger.current_bytes == b.merger.current_bytes && a.merger.peak_bytes == b.merger.peak_bytes &&
    a.merger.allocations == b.merger.allocations && a.merger.tracked_copy_bytes == b.merger.tracked_copy_bytes;
}
bool open(larch3::workspace& w, const char* path, larch3::merger_handle& h, error& e) {
  larch3::object_handle source{}; larch3::resident_merger_begin_report b{};
  return w.load("source", path, source, e) && w.begin_merger("builder", source, h, b, e) && w.drop_graph(source, e);
}

// These fixed witnesses were independently enumerated before the native87
// admission. The model scores/assigns their worlds; it does not call native SPR,
// sampling, Fitch or merging, and never reads a production rank table.
constexpr uint64_t available[]{1, 4, 1, 0};
constexpr radius_spr_rank witnesses[3][4]{
  {{17,5,2,1,2,1}},
  {{9,3,7,1,2,1},{26,7,3,1,2,1},{27,7,8,1,2,1},{28,7,9,1,2,1}},
  {{22,6,2,1,2,1}}
};
struct expected {
  cp::union_model all{};
  cp::step walk[4]{};
  wt::model models[4]{};
  uint64_t ranked[4]{}, pairs[4]{}, scored[4]{}, profits[4]{}, ties[4]{}, worse[4]{};
  uint64_t rank_rows[4]{}, scan_nodes[4]{}, scan_edges[4]{}, rank_compact[4][4]{}, endpoints{}, alternatives{};
  radius_spr_rank ranks[4][4]{};
  bool initialize(const graph& source, uint64_t start, size_t count, uint64_t moves, uint64_t budget) {
    wt::model initial{};
    if (!initial.initialize(source) || !all.add(initial, true)) return false;
    for (size_t i = 0; i < count; ++i) {
      models[i] = initial;
      if (!all.add(initial, true)) return false;
      uint64_t rng = wt::keyed(2718, start + i), spent{};
      if (!cp::advance(models[i], rng, spent, {3,64,1,2718,1,budget}, walk[i]) || !walk[i].scan.complete) return false;
    }
    for (size_t i = 0; i < count; ++i) if (walk[i].scan.committed) {
      ++endpoints; if (!all.add(models[i], true)) return false;
    }
    for (size_t i = 0; i < count; ++i) {
      wt::pair values[wt::pair_capacity]{}; size_t size{};
      if (!models[i].enumerate(3, values, size) || size > 64) return false;
      pairs[i] = size;
      for (size_t p = 0; p < size; ++p) if (values[p].valid) {
        const auto& v = values[p]; ++scored[i];
        if (v.score < walk[i].score) ++profits[i];
        else if (v.score == walk[i].score) ++ties[i]; else ++worse[i];
        const auto before = models[i]; models[i].apply(v.src, v.dst);
        const auto n = models[i].slots, e = models[i].edge_slots;
        models[i] = before; models[i].slots = n; models[i].edge_slots = e;
      }
      scan_nodes[i] = models[i].slots; scan_edges[i] = models[i].edge_slots;
      const auto row = start + i - 12;
      if (row >= 4 || profits[i] != (budget ? available[row] : 0)) return false;
      ranked[i] = profits[i] < moves ? profits[i] : moves;
      for (uint64_t k = 0; k < ranked[i]; ++k) {
        ranks[k][i] = witnesses[row][k]; const auto& r = ranks[k][i];
        if (r.candidate_index >= size || values[r.candidate_index].src != r.src ||
            values[r.candidate_index].dst != r.dst || values[r.candidate_index].score != r.score ||
            values[r.candidate_index].ua != r.ua_score) return false;
      }
    }
    for (uint64_t k = 0; k < moves; ++k) for (size_t i = 0; i < count; ++i) if (k < ranked[i]) {
      ++rank_rows[k]; ++alternatives; const auto before = models[i]; const auto& r = ranks[k][i];
      models[i].apply(r.src, r.dst); rank_compact[k][i] = models[i].endpoint();
      if (!all.add(models[i], true)) return false;
      const auto n = models[i].slots, e = models[i].edge_slots;
      models[i] = before; models[i].slots = n; models[i].edge_slots = e;
    }
    return true;
  }
};
bool number(const char* row, const char* key, uint64_t& value) {
  char needle[96]{}; snprintf(needle, sizeof needle, " %s=", key);
  const auto* p = strstr(row, needle); if (!p) return false; p += strlen(needle);
  char* end{}; value = strtoull(p, &end, 10);
  return end > p && (*end == ' ' || *end == '\n' || !*end);
}
bool field(const char* row, const char* key, uint64_t want) {
  uint64_t got{}; return number(row, key, got) && got == want;
}
void response(FILE* file, const expected& e, uint64_t start, size_t count,
              uint64_t moves, uint64_t budget, uint32_t workers) {
  REQUIRE(!fflush(file) && !fseek(file,0,SEEK_SET));
  char row[8192]{}; uint64_t lines{}, summaries{}, walks{}, scans{}, ranks{}, records{};
  bool walked[4]{}, scanned[4]{}, ranked[4]{}, moved[4][4]{};
  while(fgets(row,sizeof row,file)) {
    ++lines; CHECK(strchr(row,'\n')); char tag[64]{},builder[64]{};
    REQUIRE(sscanf(row,"%63s %63s",tag,builder)==2); CHECK(!strcmp(builder,"builder"));
    uint64_t keys{}; for(const char* p=row;*p;++p)keys+=*p=='=';
    if(!strcmp(tag,"merger_walk_fanout")) {
      ++summaries;
      CHECK(lines==1 && keys==54 && field(row,"sample_seed",1979) && field(row,"move_seed",2718) &&
        field(row,"start",start) && field(row,"count",count) && field(row,"walk_radius",3) &&
        field(row,"walk_pair_cap",64) && field(row,"fanout_radius",3) && field(row,"fanout_pair_cap",64) &&
        field(row,"max_steps",1) && field(row,"accept_threshold",1) && field(row,"worsening_budget",budget) &&
        field(row,"max_moves",moves) && field(row,"selection_mode",0) && field(row,"completed",1) &&
        field(row,"caller_report_bytes",sizeof(larch3::resident_merger_walk_fanout_report)) &&
        field(row,"baseline_added",count) && field(row,"endpoint_added",e.endpoints) &&
        field(row,"fanout_attempted",1) && field(row,"fanout_completed",1) &&
        field(row,"fanout_ranked_moves",e.alternatives) && field(row,"alternatives_added",e.alternatives) &&
        field(row,"after_nodes",e.all.nodes) && field(row,"after_edges",e.all.edges) &&
        field(row,"cumulative_graphs_added",e.all.inputs) && field(row,"cumulative_source_nodes",e.all.source_nodes) &&
        field(row,"cumulative_source_edges",e.all.source_edges) && field(row,"cumulative_add_failures",0) &&
        field(row,"source_current_bytes",0) && field(row,"controller_current_bytes",0));
      continue;
    }
    uint64_t rank{},index{};
    if(!strcmp(tag,"merger_walk_fanout_rank")) {
      REQUIRE(number(row,"rank",rank) && rank<moves); ++ranks; CHECK(!ranked[rank]);ranked[rank]=true;
      CHECK(lines==2+2*count+rank*(1+count) && keys==14 && field(row,"eligible",e.rank_rows[rank]) &&
        field(row,"added",e.rank_rows[rank]) && field(row,"batch_started",bool(e.rank_rows[rank])) &&
        field(row,"submitted",e.rank_rows[rank]) && field(row,"succeeded",e.rank_rows[rank]) &&
        field(row,"workers_used",workers<e.rank_rows[rank]?workers:e.rank_rows[rank]));
      continue;
    }
    REQUIRE(number(row,"index",index) && index<count); CHECK(field(row,"id",start+index));
    const auto& p=e.walk[index];const auto& s=p.scan;
    if(!strcmp(tag,"merger_walk_fanout_walk")) {
      ++walks;CHECK(!walked[index]);walked[index]=true;
      CHECK(lines==2+index && keys==63 && field(row,"score_known",1) && field(row,"initial_score",2) &&
        field(row,"initial_ua_score",1) && field(row,"score",p.score) && field(row,"ua_score",p.ua) &&
        field(row,"accepted_steps",s.committed) && field(row,"worsening_budget_exhausted",p.blocked) &&
        field(row,"worsening_spent",p.spent_after) && field(row,"blocked_worsening",p.blocked?p.delta:0) &&
        field(row,"initial_rng_state",s.initial_rng) && field(row,"final_rng_state",s.final_rng) &&
        field(row,"rng_draws",s.draws) && field(row,"chosen_index",s.chosen) &&
        field(row,"last_selected",s.chosen!=wt::none) && field(row,"last_committed",s.committed) &&
        field(row,"last_budget_blocked",p.blocked) && field(row,"scan_best_index",s.best) &&
        field(row,"scan_best_score",s.best_score) && field(row,"baseline_attempted",1) &&
        field(row,"baseline_verified",1) && field(row,"baseline_add_attempted",1) && field(row,"baseline_added",1) &&
        field(row,"baseline_score",2) && field(row,"baseline_ua_score",1) &&
        field(row,"endpoint_attempted",s.committed) && field(row,"endpoint_verified",s.committed) &&
        field(row,"endpoint_add_attempted",s.committed) && field(row,"endpoint_added",s.committed) &&
        field(row,"whole_working_trial_committed",s.committed) &&
        field(row,"whole_working_trial_rolled_back",s.scored+e.scored[index]+e.ranked[index]) &&
        field(row,"whole_working_node_slots",e.models[index].slots) && field(row,"whole_working_edge_slots",e.models[index].edge_slots) &&
        field(row,"working_current_bytes",0) && field(row,"assigned_current_bytes",0));
      if(s.chosen!=wt::none)CHECK(field(row,"src",s.pairs[s.chosen].src) && field(row,"dst",s.pairs[s.chosen].dst) &&
        field(row,"chosen_score",s.pairs[s.chosen].score) && field(row,"chosen_ua_score",s.pairs[s.chosen].ua));
      if(s.committed)CHECK(field(row,"endpoint_score",p.score) && field(row,"endpoint_ua_score",p.ua));
    } else if(!strcmp(tag,"merger_walk_fanout_scan")) {
      ++scans;CHECK(!scanned[index]);scanned[index]=true;
      CHECK(lines==2+count+index && keys==29 && field(row,"attempted",1) && field(row,"baseline_scored",1) &&
        field(row,"complete",1) && field(row,"incomplete",0) && field(row,"baseline_score",p.score) &&
        field(row,"baseline_ua_score",p.ua) && field(row,"pairs",e.pairs[index]) &&
        field(row,"invalid_pairs",e.pairs[index]-e.scored[index]) && field(row,"scored_pairs",e.scored[index]) &&
        field(row,"profitable_pairs",e.profits[index]) && field(row,"ties",e.ties[index]) && field(row,"worse",e.worse[index]) &&
        field(row,"query_count",1+e.scored[index]) && field(row,"ranked_moves",e.ranked[index]) &&
        field(row,"initial_node_slots",s.final_nodes) && field(row,"initial_edge_slots",s.final_edges) &&
        field(row,"node_slots",e.scan_nodes[index]) && field(row,"edge_slots",e.scan_edges[index]));
    } else if(!strcmp(tag,"merger_walk_fanout_move")) {
      REQUIRE(number(row,"rank",rank) && rank<moves);++records;CHECK(!moved[rank][index]);moved[rank][index]=true;
      const bool active=rank<e.ranked[index];const auto& r=e.ranks[rank][index];
      CHECK(lines==3+2*count+rank*(1+count)+index && keys==32 && field(row,"eligible",active) &&
        field(row,"begun",active) && field(row,"rolled_back",active) && field(row,"assignment_attempted",active) &&
        field(row,"assignment_verified",active) && field(row,"add_attempted",active) && field(row,"added",active));
      if(active)CHECK(field(row,"candidate_index",r.candidate_index) && field(row,"src",r.src) && field(row,"dst",r.dst) &&
        field(row,"lca",r.lca) && field(row,"selected_score",r.score) && field(row,"selected_ua_score",r.ua_score) &&
        field(row,"assignment_score",r.score) && field(row,"assignment_ua_score",r.ua_score) &&
        field(row,"assigned_mutations",r.score) && field(row,"compact_mutations",e.rank_compact[rank][index]));
      else CHECK(field(row,"candidate_index",spr_no_id) && field(row,"src",spr_no_id) && field(row,"selected_score",0) &&
        field(row,"assignment_score",0) && field(row,"assigned_nodes",0) && field(row,"compact_mutations",0));
    } else CHECK(false);
  }
  CHECK(!ferror(file) && summaries==1 && walks==count && scans==count && ranks==moves && records==moves*count &&
    lines==1+2*count+moves*(1+count));
}

void science(const char* path, const graph& source, uint64_t start, size_t count,
             uint64_t moves, uint64_t budget, storage_backend backing, uint32_t workers) {
  expected want{}; REQUIRE(want.initialize(source, start, count, moves, budget));
  if (start == 12 && count == 1 && budget) CHECK(want.all.nodes == 15 && want.all.edges == 22 && want.all.mutations() == 5);
  if (start == 13) CHECK(want.all.nodes == 18 && want.all.edges == 29 && want.all.mutations() == 8 && want.alternatives == 4);
  if (count == 4) CHECK(want.all.nodes == 24 && want.all.edges == 45 && want.all.mutations() == 12 && want.alternatives == 4);
  auto o = larch3_test::options(backing, workers);
  memory_budget main{64*cp::mib}, parse{16*cp::mib}, scratch{16*cp::mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    larch3::object_handle before{}, output{}; larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("before",h,before,pub,e));
    const auto* old = w.graph_view(before,e); REQUIRE(old); fitch_test::frozen frozen{*old};
    char command[1024]{};
    snprintf(command,sizeof command,
      "const s=1978;const m=2719;const first=%llu;const width=%zu;const r=3;const cap=64;"
      "const n=1;const t=1;const b=%llu;const k=%llu;"
      "merger_walk_fanout(builder,s+1,m-1,first+(1-1),width*(2-1),r+0,cap*1,search(n+0,t-0,b+0,k*(1+0)));",
      (unsigned long long)start,count,(unsigned long long)budget,(unsigned long long)moves);
    larch3::command_frontend front{parse}; larch3::dispatch_result result{};
    REQUIRE(ready(front,command,workers,e)); FILE* stream=tmpfile(); REQUIRE(stream);
    const auto objects=w.object_count(), held=w.reserved_bytes();
    REQUIRE(front.dispatch(w,stream,result,e));
    CHECK(result.committed_commands==1 && w.object_count()==objects && w.reserved_bytes()==held && frozen.unchanged(*old));
    response(stream,want,start,count,moves,budget,workers); fclose(stream);
    larch3::merger_stats once{},again{}; REQUIRE(w.inspect_merger(h,once,e)); const auto history=observe(main);
    REQUIRE(front.refine(workers,e)==larch3::parse_status::ready && front.dispatch(w,nullptr,result,e) && w.inspect_merger(h,again,e));
    CHECK(result.committed_commands==1 && same(once,again) && same(history,observe(main)));
    REQUIRE(w.publish_merger_prepared("after",h,output,pub,e)); const auto* out=w.graph_view(output,e); REQUIRE(out);
    fitch_test::frozen survivor{*out}; larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h,retired,e));
    CHECK(!retired.released.current_bytes && frozen.unchanged(*old) && survivor.unchanged(*out));
    CHECK(want.all.matches(*out) && validate_semantics(*out,{.memory=&scratch},e)); w.clear();
  }
  CHECK(!main.current() && !parse.current());
}

void failed_effects(const char* path, const graph& source, unsigned kind) {
  auto o=larch3_test::options(storage_backend::cdra,4);
  if(kind==1)o.controller_bytes=1;
  if(kind==2)o.max_nodes=10;
  if(kind==4){o.emission=fitch_emission::transition_journal;o.max_journal_entries=2;}
  if(kind==6)o.max_nodes=14;
  if(kind==7)o.max_nodes=18;
  const size_t count=kind==2||kind==6?1:2;
  const uint64_t start=kind==3?4:12, cap=kind==3?44:kind==5?45:64, steps=kind==3?3:1;
  memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::merger_stats before{},after{},again{};REQUIRE(w.inspect_merger(h,before,e));const auto initial=observe(main);
    char command[512]{};snprintf(command,sizeof command,
      "merger_walk_fanout(%s,1979,2718,%llu,%zu,3,%llu,search(%llu,1,1,4));merger_retire(builder);",
      kind==0?"missing":"builder",(unsigned long long)start,count,(unsigned long long)cap,(unsigned long long)steps);
    larch3::command_frontend front{parse};larch3::dispatch_result result{};REQUIRE(ready(front,command,4,e));
    CHECK(!front.dispatch(w,nullptr,result,e) && result.committed_commands==uint64_t(kind>=2));
    const auto code=e.code;const auto offset=e.offset;REQUIRE(w.inspect_merger(h,after,e));
    if(!kind)CHECK(same(before,after) && same(initial,observe(main)));
    if(kind==1)CHECK(after.phase==larch3::merger_phase::ready && after.nodes==10 && after.edges==9);
    const auto history=observe(main);
    CHECK(!front.dispatch(w,nullptr,result,e) && result.committed_commands==uint64_t(kind>=2) && e.code==code && e.offset==offset);
    REQUIRE(w.inspect_merger(h,again,e));CHECK(same(after,again) && same(history,observe(main)));
    larch3::object_handle output{};larch3::resident_merger_publish_report p{};
    if(kind>=3 && kind<=5){
      wt::model initial_model{};cp::union_model prefix{};REQUIRE(initial_model.initialize(source) && prefix.add(initial_model,true));
      for(size_t i=0;i<count;++i)REQUIRE(prefix.add(initial_model,true));
      if(kind==5)for(size_t i=0;i<count;++i){auto m=initial_model;uint64_t rng=wt::keyed(2718,12+i),spent{};cp::step step{};
        REQUIRE(cp::advance(m,rng,spent,{3,64,1,2718,1,1},step) && prefix.add(m,true));}
      REQUIRE(w.publish_merger("prefix",h,output,p,e));const auto* out=w.graph_view(output,e);REQUIRE(out);
      CHECK(prefix.matches(*out) && p.merge.graphs_added==prefix.inputs && !p.merge.add_failures);
    }
    if(kind==2||kind==6||kind==7){
      CHECK(after.phase==larch3::merger_phase::failed && !w.publish_merger("never",h,output,p,e) && !output.owner);
      const uint64_t inputs=kind==2?1:kind==6?3:6;
      CHECK(p.merge.graphs_added==inputs && p.merge.add_calls==inputs+1 && p.merge.add_failures==1);
    }
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));w.clear();
  }
  CHECK(!main.current() && !parse.current());
}

void append_and_slots(const char* path, const graph& source) {
  auto o=larch3_test::options(storage_backend::cdra,4);memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(front.begin(text("const k=4;merger_walk_fanout(builder,1979,2718,12,1,3,64,search(1,1,1,"),e));
    const auto untouched=observe(main);CHECK(front.refine(4,e)==larch3::parse_status::need_input && same(untouched,observe(main)));
    REQUIRE(front.append(text("k));"),e));CHECK(front.refine(4,e)==larch3::parse_status::ready && same(untouched,observe(main)));
    larch3::object_handle held[16]{};
    for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto reserved=w.reserved_bytes();REQUIRE(front.dispatch(w,nullptr,result,e));
    CHECK(result.committed_commands==1 && w.object_count()==16 && w.reserved_bytes()==reserved);
    REQUIRE(front.begin(text("merger_walk_fanout(builder,1979,2718,12,1,3,64,search(1,1,1,k));"),e));
    const auto history=observe(main);CHECK(front.refine(4,e)==larch3::parse_status::invalid && same(history,observe(main)));
    REQUIRE(w.drop_graph(held[0],e));larch3::object_handle output{};larch3::resident_merger_publish_report p{};
    REQUIRE(w.publish_merger("survivor",h,output,p,e));
    for(unsigned i=1;i<16;++i)REQUIRE(w.drop_graph(held[i],e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    const auto* out=w.graph_view(output,e);REQUIRE(out);expected want{};REQUIRE(want.initialize(source,12,1,4,1));
    CHECK(want.all.matches(*out));w.clear();
  }
  CHECK(!main.current() && !parse.current());
}
void io_failure(const char* path, const graph& source) {
  auto o=larch3_test::options(storage_backend::chain,1);memory_budget main{64*cp::mib},parse{16*cp::mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::command_frontend front{parse};larch3::dispatch_result result{};
    REQUIRE(ready(front,"merger_walk_fanout(builder,1979,2718,12,1,3,64,search(1,1,1,4));merger_retire(builder);",1,e));
    int pipefd[2]{};REQUIRE(!pipe(pipefd));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);
    REQUIRE(!close(pipefd[0]));FILE* sink=fdopen(pipefd[1],"w");REQUIRE(sink);REQUIRE(!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!front.dispatch(w,sink,result,e) && e.code==errc::io && result.committed_commands==1);fclose(sink);signal(SIGPIPE,previous);
    larch3::merger_stats once{},again{};REQUIRE(w.inspect_merger(h,once,e));const auto history=observe(main);
    CHECK(!front.dispatch(w,nullptr,result,e) && result.committed_commands==1);REQUIRE(w.inspect_merger(h,again,e));
    CHECK(same(once,again) && same(history,observe(main)));
    larch3::object_handle output{};larch3::resident_merger_publish_report p{};REQUIRE(w.publish_merger("survivor",h,output,p,e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    const auto* out=w.graph_view(output,e);REQUIRE(out);expected want{};REQUIRE(want.initialize(source,12,1,4,1));
    CHECK(want.all.matches(*out) && p.merge.graphs_added==4);w.clear();
  }
  CHECK(!main.current() && !parse.current());
}
} // namespace

int main() {
  char directory[]="/tmp/larch3-fanout-command-XXXXXX";if(!mkdtemp(directory))return 1;
  char path[256]{},biased[256]{};snprintf(path,sizeof path,"%s/source.pb",directory);snprintf(biased,sizeof biased,"%s/biased.pb",directory);
  memory_budget memory{32*cp::mib},writer{8*cp::mib};graph source{},other{};error e{};
  if(!budgeted_command_test::source(source,{.memory=&memory},e)||!budgeted_command_test::source(other,{.memory=&memory},e,true)||
     !save_native(source,path,writer,e)||!save_native(other,biased,writer,e))return 1;
  science(path,source,12,1,4,1,storage_backend::chain,1);
  science(path,source,13,1,4,1,storage_backend::cdra,4);
  science(path,source,12,4,2,1,storage_backend::chain,1);
  science(path,source,12,4,2,1,storage_backend::cdra,4);
  science(path,source,12,1,4,0,storage_backend::chain,1);
  for(unsigned kind=0;kind<8;++kind)failed_effects(kind==2?biased:path,source,kind);
  append_and_slots(path,source);io_failure(path,source);
  CHECK(!unlink(path) && !unlink(biased) && !rmdir(directory));
  if(!failures)puts("fanout command expressions, same-endpoint science and durable public attempts passed");
  return failures?1:0;
}
