#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/larch3_grammar_union_trace.hpp>
#include <ogi_phylo/larch3_plateau.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

using namespace ogi_phylo;
namespace {
enum class script_mode { lines, submission };
struct publication_sink {
  const char* prefix{};uint64_t limit{},ordinal{};
  memory_budget writer;
  publication_sink(const char* path,uint64_t bytes,uint64_t count) noexcept:prefix{path},limit{count},writer{bytes} {}
  static void receive(void* context,const larch3::spr_whole_publication& event) noexcept {
    auto& self=*static_cast<publication_sink*>(context);error err{};native_save_metrics written{};
    const auto* whole=event.whole;bool okay=whole&&whole->memory&&self.ordinal<self.limit&&self.ordinal!=__UINT64_MAX__;
    if(!okay)fail(err,errc::resource_limit,self.ordinal,"SPR publication capture count/whole is unavailable");
    uint64_t before[7]{},after[7]{};
    const auto observe=[](const memory_budget& memory,uint64_t (&out)[7]) noexcept {
      const uint64_t values[]{memory.limit(),memory.current(),memory.peak(),memory.allocation_count(),
        memory.tracked_copy_bytes(),memory.scratch_current(),memory.scratch_peak()};
      for(unsigned i=0;i<7;++i)out[i]=values[i];
    };
    char path[4096]{};
    if(okay){
      ++self.ordinal;const auto length=snprintf(path,sizeof path,"%s.%06llu.pb",self.prefix,(unsigned long long)self.ordinal);
      okay=length>0&&size_t(length)<sizeof path;
      if(!okay)fail(err,errc::resource_limit,self.ordinal,"SPR publication capture path exceeds4095 bytes");
      observe(*whole->memory,before);
      if(okay)okay=save_native(*whole,path,self.writer,err,written);
      observe(*whole->memory,after);
      for(unsigned i=0;i<7;++i)if(before[i]!=after[i]){
        okay=false;fail(err,errc::invalid_graph,i,"SPR publication capture changed owned graph provider");break;
      }
      if(self.writer.current()||self.writer.scratch_current()){
        okay=false;fail(err,errc::invalid_graph,self.ordinal,"SPR publication writer did not drain");
      }
    }
    fprintf(stdout,"spr_publication ordinal=%llu source=%u:%llu result=%u:%llu score=%llu ua_score=%llu okay=%u bytes=%llu writer_peak_bytes=%llu writer_allocations=%llu writer_copy_bytes=%llu capture_ns=%llu path=",
      (unsigned long long)self.ordinal,event.source.slot,(unsigned long long)event.source.generation,
      event.result.slot,(unsigned long long)event.result.generation,(unsigned long long)event.score,
      (unsigned long long)event.ua_score,unsigned(okay),(unsigned long long)written.bytes_written,
      (unsigned long long)self.writer.peak(),(unsigned long long)self.writer.allocation_count(),
      (unsigned long long)self.writer.tracked_copy_bytes(),(unsigned long long)written.total_ns);
    fputc('"',stdout);for(const unsigned char* p=reinterpret_cast<const unsigned char*>(path);*p;++p){
      if(*p=='"'||*p=='\\')fprintf(stdout,"\\%c",*p);
      else if(*p<32||*p>=127)fprintf(stdout,"\\u%04x",unsigned(*p));else fputc(*p,stdout);
    }fputs("\" scope=owned_checkpoint_not_private_move\n",stdout);
    if(ferror(stdout)&&okay){okay=false;fail(err,errc::io,self.ordinal,"SPR publication metadata output failed");}
    if(!okay){
      fprintf(stderr,"larch3: HOST publication capture failed after owned publication: %s (code%u offset%llu); no further command\n",
        err.message,unsigned(err.code),(unsigned long long)err.offset);
      fflush(stdout);fflush(stderr);::exit(4);
    }
  }
};
struct optimizer_progress_sink {
  uint64_t every{};
  static void receive(void* context,const radius_spr_optimizer_accepted_event& event) noexcept {
    const auto& self=*static_cast<const optimizer_progress_sink*>(context);
    if(!self.every||!event.ordinal||event.ordinal%self.every)return;
    // Best-effort diagnostics only. No return/error feeds optimizer decisions.
    (void)fprintf(stderr,"spr_progress kind=%s phase=%s pulse=%llu committed_moves=%llu src_work=%llu dst_work=%llu before_score=%llu before_ua_score=%llu score=%llu ua_score=%llu elapsed_ns=%llu scope=private_commit_not_owned_checkpoint\n",
      event.neutral?"neutral":"strict",event.pulse?"pulse":"strict",
      (unsigned long long)event.pulse,(unsigned long long)event.ordinal,
      (unsigned long long)event.move.src,(unsigned long long)event.move.dst,
      (unsigned long long)event.before_score,(unsigned long long)event.before_ua_score,
      (unsigned long long)event.score,(unsigned long long)event.ua_score,
      (unsigned long long)event.elapsed_ns);
    (void)fflush(stderr);
  }
};
bool number(const char* input, uint64_t& value) {
  if (!input || !*input) return false;
  return ogi::parse_decimal_u64(ogi::string_view{input}, value);
}
void optimize_usage(FILE* out) {
  fputs("usage: larch3 optimize --source TREE.pb --out NEW_DIR [options]\n"
    "  --cpus A,B,C,D          four logical CPUs (default: select from the current affinity)\n"
    "  --memory-mib N          controller memory budget (default 16384)\n"
    "  --seed N                deterministic selection seed (default 799403361)\n"
    "  --plateau-spr-seconds N SPR handoff deadline from the start (default 900)\n"
    "  --seconds N             total optimization budget (default 2400)\n"
    "  Reads one native Larch3 protobuf TREE. Writes RESULT.json and checked artifacts to NEW_DIR.\n"
    "  Exit status: 0 qualified plateau, 3 checked bounded result, 2 failure.\n", out);
}
bool optimize_cpus(const char* begin, unsigned (&cpus)[4]) noexcept {
  for (size_t i = 0; i < 4; ++i) {
    const auto* separator = strchr(begin, ',');
    if ((i < 3) != bool(separator)) return false;
    uint64_t value{};
    const auto length = separator ? size_t(separator - begin) : strlen(begin);
    if (!length || !ogi::parse_decimal_u64(ogi::string_view{begin, length}, value) ||
        value > __UINT32_MAX__) return false;
    cpus[i] = unsigned(value);
    if (separator) begin = separator + 1;
  }
  return true;
}
int optimize_cli(int argc, char** argv) noexcept {
  larch3::plateau_options options{};
  bool memory_seen{}, seed_seen{}, spr_seen{}, time_seen{};
  for (int i = 2; i < argc; ++i) {
    const auto* key = argv[i];
    if (!strcmp(key, "--help")) { optimize_usage(stdout); return 0; }
    if (i + 1 == argc) { optimize_usage(stderr); return 2; }
    const auto* value = argv[++i];
    bool valid = true;
    if (!strcmp(key, "--source") && !options.source && *value) options.source = value;
    else if (!strcmp(key, "--out") && !options.out && *value) options.out = value;
    else if (!strcmp(key, "--cpus") && !options.explicit_cpu_list)
      valid = options.explicit_cpu_list = optimize_cpus(value, options.cpus);
    else if (!strcmp(key, "--memory-mib") && !memory_seen)
      valid = memory_seen = number(value, options.memory_mib);
    else if (!strcmp(key, "--seed") && !seed_seen)
      valid = seed_seen = number(value, options.seed);
    else if (!strcmp(key, "--plateau-spr-seconds") && !spr_seen)
      valid = spr_seen = number(value, options.spr_seconds);
    else if (!strcmp(key, "--seconds") && !time_seen)
      valid = time_seen = number(value, options.seconds);
    else valid = false;
    if (!valid) {
      fprintf(stderr, "larch3 optimize: invalid, unknown, or repeated option %s\n", key);
      optimize_usage(stderr);
      return 2;
    }
  }
  if (!options.source || !options.out) { optimize_usage(stderr); return 2; }
  return larch3::optimize_plateau(options);
}
void usage(FILE* out) {
  fprintf(out, "usage: larch3 [--script PATH|-] [options]\n"
    "       larch3 optimize --help    native single-TREE drift and grammar optimization\n"
    "  --script-mode lines|submission  per-line execution (default) or one whole file\n"
    "  --check              refine a submission file without executing commands\n"
    "  --stay               continue a successful submission in the same workspace on stdin\n"
    "  --machine-session    framed stdin/stdout session, with increasing request IDs and recovery\n"
    "    Exclusive with script/check/stay and publication capture; diagnostics/progress stay on separate stderr.\n"
    "    See MACHINE-SESSION.md: byte-length request/data frames and one flushed completion per request.\n"
    "  --memory-bytes N      owned application budget (default 512 MiB, not RSS)\n"
    "  --parser-bytes N      ckit owned-memory budget (default 16 MiB)\n"
    "  --max-source-bytes N  command-submission cap (default 1 MiB)\n"
    "  --max-input-bytes N   encoded/decoded native file cap (default 1 TiB)\n"
    "  --storage chain|cdra planned graph backing (default chain)\n"
    "  --workers N          loader, refinement and scientific workers: 1 or 4\n"
    "  --aggregate-bytes N  conservative workspace reservation cap (not RSS)\n"
    "  --controller-bytes N runtime controller or transient extraction-atlas limit\n"
    "  --seed-bytes N       per-anchor seed limit\n"
    "  --working-bytes N    per-anchor/SPR working limit, including compact projection\n"
    "  --score-bytes N      per-anchor score/assignment or EACH validation scratch limit\n"
    "  --merge-bytes N      retained search or explicit merge scratch/state limit\n"
    "  --prepare-bytes N    EACH unique prepared input's private limit (default 128 MiB)\n"
    "  --donor-bytes N      EACH shared selected-DAG donor's limit; 0 uses independent preparation (default)\n"
    "  --output-bytes N     each private result/batch/fragment limit (with scratch)\n"
    "  --max-search-nodes N anchor/SPR-input/extracted-fragment node bound (default 4096)\n"
    "  --max-search-leaves N anchor/SPR-input/extraction leaf bound (default 2048)\n"
    "  --attempts N         candidate attempts per valid trial (default 1000)\n"
    "  --tile-sites N       Fitch site tile (default 16)\n"
    "  --max-active-sites N Fitch active-site bound\n"
    "  --max-node-site-work N Fitch/RS kernel work bound\n"
    "  --chart-work N       native chart cumulative work cap (default 100000000)\n"
    "  --chart-combinations N --chart-states N --chart-patterns N (default 100000 each)\n"
    "  --chart-max-nodes N --chart-max-edges N source caps (default 1000000/4000000)\n"
    "  --chart-outputs 0|1  score-only or one freshly verified owned winner (default 1)\n"
    "  --chart-seed-mode first-parse|all-nodes  ordinary Source seed plan (default first-parse)\n"
    "  --chart-singleton-reuse on|off  deterministic inner frontier reuse (default on)\n"
    "  --chart-reductions unit|general  exact unit-cost reductions (default unit)\n"
    "  --chart-relaxation on|off  optional relaxed bound pass; whole witness export stays supported (default on)\n"
    "  --enrich-outside-preparation active|full  chart_enrich outside preparation only (default active); MODE0 skips unused DP\n"
    "  --enrich-response-bytes N  finite chart_enrich response-file byte cap (default64MiB; at least8192 for a file)\n"
    "  --enrich-round-mode retained|eager  ordinary rounds with an incumbent (default retained); no-incumbent bootstrap stays eager\n"
    "  --enrich-response-diversity on|off  retained-round local response preference (default on); manual commands unchanged\n"
    "  --enrich-target-leaves MIN:MAX  positive finite ordinary-round target band (default 32:96)\n"
    "  --enrich-global-feedback off|observe|steer  admitted whole-union checkpoints (default off); enrich_round unchanged\n"
    "  --enrich-feedback-update incremental|cold  retained repair or explicit cold reference\n"
    "  --enrich-feedback-fallback refuse|cold  explicit unsupported-update handling\n"
    "  --enrich-feedback-response on|off  opt-in typed checkpoint deltas/parent propagation under existing feedback mode\n"
    "  --enrich-feedback-parent-context on|off  opt-in whole-parent/sibling targets; requires response+steer and exploration room\n"
    "  --enrich-feedback-parent-leaves N  positive finite parent ceiling (default128), narrowed by existing search/extraction caps\n"
    "  --enrich-feedback-source-bytes N --enrich-feedback-session-calls N --enrich-feedback-session-work N  positive finite retained lifetime ceilings\n"
    "  --enrich-feedback-work N  per-checkpoint total metered-work cap (default 2000000000000)\n"
    "  --enrich-feedback-owner-bytes N  global chart owner, independent of local RF caps (default 2 GiB)\n"
    "  --enrich-feedback-role-bytes N  each global scratch/working role limit (default 128 MiB)\n"
    "  --enrich-feedback-checkpoints N --enrich-feedback-every N  count0..8/cadence (default 2/1)\n"
    "  --enrich-feedback-total-work N  cumulative checkpoint overhead cap; zero disables (default 4000000000000)\n"
    "  --enrich-feedback-soft-work N --enrich-feedback-soft-peak-bytes N  heuristic pressure thresholds\n"
    "  --enrich-neutral-rounds N  admitted neutral allowance0..8, narrowed by ROUNDS (default native policy)\n"
    "  --fitch-genome-access point|stream|stream-events|stream-bulk  assigned-tree projection/verification (default point)\n"
    "  --fitch-emission two-pass|journal  assigned-tree emission (default two-pass)\n"
    "  --max-fitch-journal-entries N  journal transition cap, zero allowed (default 1000000)\n"
    "  --fitch-verify-lanes N  CURRENT/refresh exact verification lanes, 1..64 (default 1)\n"
    "  --fitch-generate-lanes N  CURRENT/refresh journal generation lanes, 1..64 (default 1)\n"
    "  Saved drift fanout(K,B,WORK,OUTPUT[,scan(P,all_nodes|identical_sibling_leaves)]): P0 full journal, positive P bounded uniform WALK/strict endpoint; opt-ins require B2..4.\n"
    "  --spr-scoring MODE   ordinary radius scans and inner walks: full|index (default full)\n"
    "  --spr-optimizer prefix|productive   spr_checkpoint selection only (default prefix)\n"
    "  --spr-engine radius|grammar   productive SPR edit implementation (default radius)\n"
    "  --grammar-union-trace DIR     exclusively capture checked union and chart artifacts in DIR\n"
    "  --grammar-union-trace-bytes N cumulative capture byte limit (default 2147483648)\n"
    "  --grammar-union-trace-memory N reserved private capture memory (default 536870912)\n"
    "    grammar uses typed production edits and the same exact selection and inner neutral pulses.\n"
    "    It selects productive indexed checkpoints and whole-tree unweighted K1 rounds. Authored drift(...) is unsupported.\n"
    "    Ordinary minimum-record whole-tree K1 optimization uses productive strict passes by default; explicit weighted/ALL/fanout policies stay separate.\n"
    "    The productive options below configure that loop and productive spr_checkpoint calls.\n"
    "  --spr-optimizer-passes N --spr-optimizer-commits N --spr-source-batch N --spr-source-visits N --spr-pairs N\n"
    "  --spr-optimizer-time-ms N   per-tree productive soft scan budget; 0/default disables (checkpoint scan/retain stay authoritative).\n"
    "  --spr-max-radius N   automatic outer-radius ceiling (0 adds none); checkpoint inner growth ceiling (0 fixes radius).\n"
    "  --spr-wide-regions on|off   opt-in region bounds for productive wider-radius search (default off).\n"
    "  --spr-neutral-pulses N --spr-neutral-steps N --spr-neutral-pairs N --spr-neutral-seed N\n"
    "  --spr-neutral-cohort-reuse on|off   productive opt-in: after the seeded first choice, try eligible remaining cohort representatives once in cohort index order; changes trajectory (default off).\n"
    "    pulses=0 keeps strict defaults, steps=1 equal-TOTAL edit/pulse, pairs=1000000 cumulative, seed=2718.\n"
    "    Seeds admit all uint64 values. Strict pulse gains resume full strict scans; all edits share commit/source/pair/work/time caps.\n"
    "  --spr-region-root N    productive checkpoint inside a proper TREE node with fixed exterior; requires zero normalization off.\n"
    "  --spr-progress-every N   stderr after each N actual productive commits; 0/default disables. Final owned PB capture stays separate.\n"
    "  --spr-optimizer-baseline events|tiled --spr-optimizer-neighborhood changed|full\n"
    "  --spr-new-graft-tail on|off   one frozen new-graft generation after each pass (default off)\n"
    "  --spr-ancestor-targets on|off   canonical ancestor child edges at distance<=radius (default off)\n"
    "  --spr-normalize-zero on|off   witnessed internal cleanup at initial/pass boundaries (default off)\n"
    "  --spr-publication-work N   finite direct owned-publication work cap\n"
    "  --spr-source-removal on|off   checkpoint sparse source preparation (default on)\n"
    "  --spr-numeric-source on|off  exact numeric removal forest (default off; requires index+sparse+source on)\n"
    "  --spr-numeric-records N     cached row/site limit (default 1000000; positive finite)\n"
    "  --spr-numeric-bytes N       forest/temp/growth payload (default 67108864; positive finite)\n"
    "  --spr-numeric-work N        cumulative construction units per lane (default 1000000000)\n"
    "  --spr-sparse-build direct|dense   checkpoint sparse construction control (default direct)\n"
    "  --spr-publication-prefix PATH --spr-publication-bytes N --spr-publication-count N\n"
    "    optional caller-owned exclusive PB capture of each published checkpoint; capture refusal exits HOST4.\n"
    "                       index uses SCORE; native fanout is independent; descent stays full\n"
    "  load_usher(NAME,MAT,REFERENCE); original UShER MAT (gzip auto) + explicit raw/one-record FASTA reference.\n"
    "commands: load(NAME, \"PATH\"); save(NAME, \"PATH\"); stats(NAME); rs_score(TREE_OR_FOLD); sample(TREE,DAG,SEED,ID);\n"
    "  optimize(SOURCE,OUT[,SPR_SECONDS,SECONDS,MEMORY_MIB,SEED[,CPU0,CPU1,CPU2,CPU3]]); native single-TREE drift and grammar optimization.\n"
    "  rs_fold(DEST,SOURCE); rs_fold_stats(FOLD); rs_drop(FOLD); owned canonical-left-comb folds from original raw TREEs.\n"
    "  rs_share(DEST,FOLD); share immutable fold storage; rs_compatible(LEFT,RIGHT); exact observation/reference/policy comparison.\n"
    "  rs_union(DEST,LEFT,RIGHT); bounded root union of compatible folds; fixed-display rs_score rejects choices.\n"
    "  rs_optimize(DEST,GRAMMAR); score current root derivations with fixed descendants and own the verified winner.\n"
    "  rs_context_optimize(DEST,CARRIER,CUT,GRAMMAR,PARTITION,SLOT); exact identity plus listed fixed alternatives; TOTAL ties retain identity.\n"
    "  rs_checkpoint(FOLD,\"PATH\"); verified process-persistent fixed witness; exclusive native output, no crash-durability guarantee.\n"
    "  rs_part_bank_begin(BANK,CARRIER,clade(\"NAME\",N)[,partitioned]); strict by default; optional literal admits ordered partition alternatives.\n"
    "  Bank stats/queries report every partition; add/query/retire retain the same bank handle.\n"
    "  rs_part_bank_add_pair(BANK,DONOR,N,\"NAME\"); retain a donor that expands the primary or this disjoint named secondary family.\n"
    "  rs_part_bank_joint(DEST,BANK,clade(\"NAME\",N)); exhaustive two-disjoint-clade product from this bank's retained contributors.\n"
    "  rs_part_bank_bnb(DEST,BANK,clade(\"NAME\",N)); uncached BnB with each A choice frozen into B's current outside context.\n"
    "  rs_part_bank_bnb_cached(DEST,BANK,clade(\"NAME\",N)); same conditioned search with a private RIGHT cache per B solver. Pair early cutoff remains unsupported.\n"
    "  rs_part_bank_checkpoint(BANK,\"PATH\"); exclusively save the frozen carrier and ordered donors; strict uses version1, partitioned version2.\n"
    "  rs_part_bank_accumulation_status(BANK); inspect configured/current stream metadata without consuming its controls or RNG.\n"
    "  rs_part_bank_restore(BANK,\"PATH\"); restore the saved topology mode and family, then continue adds; completed searches are queried again.\n"
    "  Checkpoint reload loader has separate byte/record/node/edge caps; cancellation is checked around that load pass.\n"
    "  rs_envelopes(FOLD); bounded per-class relaxation over every grammar choice.\n"
    "  rs_context(FOLD,CUT); fixed-carrier context at a local fold node ID; CUT accepts checked integer expressions.\n"
    "  rs_context_envelopes(CARRIER,CUT,GRAMMAR,PARTITION,SLOT); contextual per-class relaxation over a selected root slot.\n"
    "  PARTITION and SLOT are zero-based selectors at GRAMMAR's root; CUT is a local CARRIER fold node ID.\n"
    "  Context O excludes the cut part and edge; D includes the edge at the cut state; fixed root closure counts UA once.\n"
    "  load_fasta(NAME,FASTA,NEWICK,REFERENCE); apply_vcf(DEST,SOURCE,VCF,CHROM);\n"
    "  Text imports use quoted/existing path constants and fresh private output limits; explicit fitch assigns raw TREE ancestors.\n"
    "  sample_batch(PREFIX,DAG,SEED,START,COUNT);\n"
    "  sample_min_many(PREFIX,SOURCE,SEED,START,COUNT);\n"
    "  sample_max_many(PREFIX,SOURCE,SEED,START,COUNT); counted maximum stored-record trees (including UA).\n"
    "  trim_max(DEST,SOURCE); maximum stored-record path union, without Fitch reassignment.\n"
    "  sample_rf_min_many/sample_rf_max_many(PREFIX,SOURCE,REFERENCE,SEED,START,COUNT);\n"
    "  trim_rf_min/trim_rf_max(DEST,SOURCE,REFERENCE); separate-reference clade-occurrence RF, not genome distance.\n"
    "  sample_diverse_many(PREFIX,SOURCE,SEED,START,POOL,COUNT[,KEEP]); COUNT1..4, KEEP defaults max(2*COUNT,20), includes Fitch cutoff ties.\n"
    "  edge_penalties(SOURCE); exact integer global forced-edge record penalties.\n"
    "  penalty_graph(DEST,SOURCE); owned exact-float32 edge weights (tree weight sum is not parsimony gap).\n"
    "  score_histogram(SOURCE,SUPPORT,WORK); exact ALL-physical stored-record score/multiplicity, explicit sparse support/work/query budget.\n"
    "  spr_checkpoint(DEST,SOURCE,RADIUS,CAP,PACKET,PACKETS[,ROWS[,MS]]); verified TREE; ROWS0..16/default0 requires index when positive. MS0 disables soft budget; PACKETS0 needs MS>0.\n"
    "  spr_checkpoint(DEST,SOURCE,scan(RADIUS,CAP,PACKET,PACKETS),retain(COMMITS,ROWS[,MS])); indexed multi-commit prefixes; one total soft budget, final verification once.\n"
    "    Prefix-no-winner is not full convergence. retained_* fields sum trajectory work; other scan fields describe LAST. MS may overrun preparation/a packet; final verification is outside it.\n"
    "  Soft scan budgets include preparation and stop at packet boundaries; preparation/one packet/verification may overrun; hard cancellation still aborts.\n"
    "  spr_min_many(PREFIX,SOURCE,SAMPLE_SEED,SPR_SEED,START,COUNT,TRIALS);\n"
    "  spr_min_best_many(PREFIX,SOURCE,SAMPLE_SEED,START,COUNT,RADIUS,PAIR_CAP);\n"
    "  spr_min_descent_many(PREFIX,SOURCE,SAMPLE_SEED,START,COUNT,RADIUS,PAIR_CAP,MAX_EPOCHS);\n"
    "  spr_min_feedback(DEST,BASE,SAMPLE_SEED,COUNT,RADIUS,PAIR_CAP,MAX_EPOCHS,ROUNDS);\n"
    "  spr_min_collect(DEST,BASE,SEED,COUNT,RADIUS,PAIR_CAP,MAX_MOVES,ROUNDS);\n"
    "  merger_collect(BUILDER,SEED,START,COUNT,RADIUS,PAIR_CAP,MAX_MOVES);\n"
    "  merger_collect_neutral(BUILDER,SEED,START,COUNT,RADIUS,PAIR_CAP,MAX_MOVES);\n"
    "  merger_walk_neutral(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,PAIR_CAP,MAX_STEPS);\n"
    "  merger_walk_budgeted(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,budget(STEPS,THRESHOLD,BUDGET));\n"
    "  merger_walk_checkpoints(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,budget(STEPS,THRESHOLD,BUDGET));\n"
    "  merger_walk_fanout(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,search(STEPS,THRESHOLD,BUDGET,MOVES));\n"
    "  spr(PREFIX,SEED,START,TRIALS,TREE0[,TREE1[,TREE2[,TREE3]]]);\n"
    "  fitch(PREFIX,TREE0[,TREE1[,TREE2[,TREE3]]]);\n"
    "  merge(OUT,INPUT0[,INPUT1[,INPUT2[,INPUT3]]]);\n"
    "  merge_prepared(OUT,INPUT0[,INPUT1[,INPUT2[,INPUT3]]]);\n"
    "  merge_subdags_final_prepared(OUT,BASE,DONOR0,EDGE0[,DONOR1,EDGE1[,DONOR2,EDGE2]]);\n"
    "  merge_fragment(DEST,BASE,FRAGMENT);\n"
    "  merge_fragments(DEST,BASE,FRAGMENT0[,FRAGMENT1[,FRAGMENT2]]);\n"
    "  merge_fragments_final(DEST,BASE,FRAGMENT0[,FRAGMENT1[,FRAGMENT2]]);\n"
    "  merge_subdag(DEST,BASE,DONOR,SOURCE_EDGE);\n"
    "  merge_subdags_final(DEST,BASE,DONOR0,EDGE0[,DONOR1,EDGE1[,DONOR2,EDGE2]]);\n"
    "  merger_begin(BUILDER,BASE); merger_stage(BUILDER,DONOR,EDGE);\n"
    "  merger_publish(DEST,BUILDER); merger_retire(BUILDER);\n"
    "  merger_publish_prepared(DEST,BUILDER);\n"
    "  merger_add(BUILDER,SOURCE);\n"
    "  merger_add_prepared(BUILDER,INPUT0[,INPUT1[,INPUT2[,INPUT3]]]);\n"
    "  merger_stage_fragment(BUILDER,SOURCE);\n"
    "  merger_optimize(M,SEED,START,COUNT,sampling(MODE,SOURCE,TREE),rounds(ITERATIONS,PATIENCE,STAGES,CAP,K));\n"
    "  merger_optimize_begin(M,SEED,START,MIN,sampling(MODE,SOURCE,TREE),rounds(TOTAL,PATIENCE,STAGES,CAP,MAX));\n"
    "  merger_optimize_drift_begin(M,SEED,START,MIN,sampling(MODE,SOURCE,TREE),rounds(TOTAL,PATIENCE,STAGES,CAP,MAX),drift(SELECT,EMIT,STEPS,THRESHOLD,BUDGET,TEMP_MILLI,COOL_PPM,ATTEMPTS));\n"
    "  merger_optimize_step(M,CHUNK); merger_optimize_status(M);\n"
    "  Ordinary minimum-record whole-tree unweighted K1 rounds use productive strict optimization by default. --spr-neutral-pulses opts into inner drift.\n"
    "  K>1 retention, weighted/ALL, anchored, fanout/checkpoint and random policies keep specialized output contracts.\n"
    "  Authored drift(...) keeps its legacy WALK law; use --spr-neutral-* on ordinary rounds for the new inner pulse policy.\n"
    "  Productive caps are cumulative within each fresh sampled/refresh TREE; outer iteration and sample bounds stay separate.\n"
    "  sampling MODE: minimum|minimum_uniform|all_local|all_uniform|edge_weight|edge_weight_uniform|rf_minsum|rf_minsum_uniform|rf_maxsum|rf_maxsum_uniform|minimum_ua_free|minimum_ua_free_uniform.\n"
    "  edge_weight modes support COUNT=1..4 in merger_optimize; merger_optimize_begin uses one sample and drift stays disabled.\n"
    "  They minimize stored edge weights including UA; patience takes MIN actual original whole-sample sum across rows.\n"
    "  edge_weight ties sample locally; edge_weight_uniform counts local tolerance-tied completions.\n"
    "  Exact weight ties retain the first logical sample ID; strict preparation minima print separately.\n"
    "  RF modes minimize/maximize summed RF against CURRENT's physical trees, with exact signed scores.\n"
    "  RF _uniform modes count optimal completions; COUNT=1..4, begin=1 and drift disabled.\n"
    "  RF patience observes original whole samples; strict initial/refresh scores print separately.\n"
    "  minimum_ua_free modes exclude UA-edge records from sampling and ordinary patience; raw records and Fitch still include UA.\n"
    "  UA-free drift sampling uses that policy, while drift entry/post gates use full parsimony.\n"
    "  drift: SELECT uniform|weighted; EMIT final|checkpoints; T=TEMP_MILLI/1000, cooling=COOL_PPM/1000000.\n"
    "  drift sampling MODE: minimum|minimum_uniform|minimum_ua_free|minimum_ua_free_uniform; STEPS/ATTEMPTS 1..4; SEED/SOURCE/CAP also configure drift.\n"
    "  validate(NAME0[,NAME1[,NAME2[,NAME3]]]);\n"
    "  extract(DEST,TREE,NODE);\n"
    "  extract_many(PREFIX,TREE,NODE0[,NODE1[,NODE2[,NODE3]]]);\n"
    "  merge_clade(DEST,PARENT,NODE,FRAGMENT);\n"
    "  merge_clades(DEST,PARENT,NODE0,FRAGMENT0[,NODE1,FRAGMENT1[,NODE2,FRAGMENT2]]);\n"
    "  merge_clades_into(DEST,BASE,PARENT,NODE0,FRAGMENT0[,NODE1,FRAGMENT1]);\n"
    "  begin(RUN,TREE,R0,R1,R2,R3,WAVES,TRIALS,SEED); advance(RUN); inspect(RUN);\n"
    "  finish(RESULT,RUN); clades(TREE,CURSOR,MIN_LEAVES,MAX_LEAVES,SCAN,LIMIT);\n"
    "  retire(RUN); drop(NAME); objects; objects(); help; quit;\n"
    "Numeric arguments accept checked unsigned +,-,* and parentheses.\n"
    "  Exception: merge_subdag SOURCE_EDGE, merge_subdags_final EDGE0..2 and merger_stage EDGE are single decimal uint64 literals.\n"
    "  sample_min_many SEED, START and COUNT are also single decimal uint64 literals, not constants/expressions.\n"
    "  spr_min_many SAMPLE_SEED, SPR_SEED, START, COUNT and TRIALS are single decimal uint64 literals.\n"
    "  spr_min_best_many SAMPLE_SEED, START, COUNT, RADIUS and PAIR_CAP are single decimal uint64 literals.\n"
    "  spr_min_descent_many adds MAX_EPOCHS; all six numeric arguments are single decimal uint64 literals.\n"
    "  spr_min_feedback has six literal uint64s, COUNT=1..4, ROUNDS=1..2, positive radius/cap/epochs, DEST<=63.\n"
    "  spr_min_collect replaces epochs with MAX_MOVES=1..4; count/rounds/radius/cap and literal/DEST rules remain.\n"
    "  merger_collect uses six literal uint64s, COUNT/MAX_MOVES=1..4 and positive radius/cap; checked IDs begin at START.\n"
    "  It mutates a READY retained merger without publishing; failures may retain accepted prefixes. Publish explicitly.\n"
    "  merger_collect_neutral explicitly admits profitable AND equal-score records; strict merger_collect is unchanged.\n"
    "  merger_walk_neutral uses seven literals, COUNT/STEPS=1..4; independent move RNG selects uniform nonworsening directed records on each current tree.\n"
    "  merger_walk_budgeted accepts checked expressions/constants; COUNT/STEPS=1..4, positive radius/cap, finite per-trajectory committed worsening budget (no refunds).\n"
    "  merger_walk_checkpoints uses the same grammar/budget; all eligible rows freshly verify before each ordered public level, reusing one assigned output per row. Publish explicitly.\n"
    "  merger_walk_fanout shares RADIUS/CAP across walk and strict collection from those SAME endpoints; COUNT/STEPS/MOVES=1..4, checked expressions/constants. Publish explicitly.\n"
    "  const NAME = EXPR; or const NAME = \"PATH\"; defines a source-local value.\n"
    "  A bare earlier name aliases either type; load/save also accept path names.\n"
    "  At most 22 constants, names<=63 bytes; no assignment or persistent REPL bindings.\n"
    "Four sampled-runtime roots, WAVES=1..4, TRIALS=1..8, one active run.\n"
    "Finish finalizes a successful prefix; no save-and-continue.\n"
    "Sample batch: PREFIX_0.._3, PREFIX<=61, COUNT=1..4, checked contiguous IDs from START.\n"
    "  One source preparation; independent verified trees publish together or none.\n"
    "  Each output reserves --output-bytes, plus one transient --controller-bytes.\n"
    "Minimum sampling: ONE prepared read-only cost table, then 1..4 independent trees published together or none.\n"
    "  Minimizes stored mutation RECORDS including UA edges, not alleles/float weights or a reoptimized Fitch score.\n"
    "  Equal minimum edges tie locally uniformly, NOT uniformly over complete optimal trees.\n"
    "  PREFIX<=61, COUNT=1..4, checked contiguous IDs; existing sample/sample_batch remain uniform and unchanged.\n"
    "  minimum_* preparation timers nest source_prepare_ns; payload capacity is not whole controller charge.\n"
    "  Native source/controller CURRENT charges are copied before runtime with the table once; final controller is retired.\n"
    "Minimum SPR: one cost table selects views directly into retained working trees; no initial owned sample graphs.\n"
    "  SOURCE is a complete DAG/tree, never an anchored fragment. COUNT=1..4, TRIALS=1..8, PREFIX<=61.\n"
    "  Separate sampling/SPR seeds, checked START+COUNT-1; selected views, not all DAG alternatives, obey search caps.\n"
    "  Plan/views retire after working initialization; final exact Fitch assignment and independent owned outputs remain required.\n"
    "Minimum radius-best SPR: one complete lateral neighborhood on each selected minimum tree, not random trials.\n"
    "  COUNT=1..4, RADIUS/PAIR_CAP positive; PAIR_CAP includes native-invalid pairs and plans winner replay slots.\n"
    "  Incomplete scans fail without publication, even with an improving prefix. Complete scans choose strict minimum, ties by(src,dst).\n"
    "  Replay is not rescored; final exact Fitch assignment/full owned verification remain required. No RNG/trial report is invented.\n"
    "Minimum radius-best descent: positive MAX_EPOCHS bounds serial complete epochs on each retained working tree.\n"
    "  Only a complete non-improving epoch converges; an epoch-limit winner is successful unconverged progress.\n"
    "  Pair-cap/error/stop keeps prior private commits but publishes no batch outputs; one final exact assignment is required.\n"
    "Minimum feedback: seed BASE once, then sample each fresh fully validated canonical DAG with IDs round*COUNT+i.\n"
    "  Assign/verify all baselines FIRST, ingest in row order, then search and ingest assigned strict endpoints only.\n"
    "  Baseline-first is a bounded policy, not larch2 alternative-first chronology; no novelty or convergence promise.\n"
    "  ONE free destination slot; private generations/trees retire before reuse and only the final merged_result publishes.\n"
    "  Failure discards the private accepted prefix; public sources/runs/builders are unchanged. Lifetime budgets print once.\n"
    "Minimum collection: scan each frozen baseline COMPLETELY; rank strict-profitable records by(score,src,dst).\n"
    "  Replay each selected pair on the restored baseline, independently assign/verify BOTH total and UA witnesses, then rollback.\n"
    "  All eligible rows verify/rollback before rank ingestion; equivalent output topologies intentionally add separate occurrences.\n"
    "  No descent/convergence/random-trial claim; incomplete/cap/error publishes NONE, never a consumable rank prefix.\n"
    "SPR: 1..4 eligible sampled/Fitch trees or fragments -> PREFIX_0.._3, together or none.\n"
    "  Each fragment-derived output keeps anchored_fragment and its fixed UA, including mixed/repeated/empty-UA inputs.\n"
    "  PREFIX<=61, TRIALS=1..8 valid moves per input, checked logical IDs START+i.\n"
    "  Local search caps bound whole inputs; each job reserves working+output, plus one controller.\n"
    "  Strict Fitch-optimum decrease commits; ties/worse roll back. Improvement is not guaranteed.\n"
    "Fitch: 1..4 sampled/Fitch trees or fragments -> PREFIX_0.._3, published together or none.\n"
    "  Each fragment-derived output keeps anchored_fragment and its fixed UA, including mixed/repeated batches.\n"
    "  PREFIX<=61 identifier bytes; independent jobs use workers, not one tree's DP.\n"
    "  Each output reserves --output-bytes, plus one transient --controller-bytes.\n"
    "Merge: 1..4 ordered compatible reference-UA graphs -> one owned merged_result.\n"
    "  Adds/snapshot/validation are serial even with --workers 4; repeats add multiplicity.\n"
    "  Uses --merge-bytes transiently and retains --output-bytes; no input changes or archive promise.\n"
    "Merge_prepared is OPT-IN: prepare each unique input handle once, then import EVERY argument in order.\n"
    "  Adds one controller and EACH unique input's --prepare-bytes LIMIT to held merge/output limits.\n"
    "  Projection can run in parallel; canonical import/snapshot stay serial. No speedup is promised.\n"
    "  Ordinary merge stays serial and does not consume preparation/controller limits.\n"
    "Merge_fragment seeds one complete BASE, then ingests one anchored_fragment proper-subset tree.\n"
    "  Attaches to ALL call-entry matching child-clade contexts, regardless of parent genome.\n"
    "  Exact native identities/genomes/reference/branching required; no match is an error, never a UA fallback.\n"
    "  One serial merger/snapshot/validation/output, even with --workers 4; added2 means two successful ingestions.\n"
    "  Native graphs_added1 plus local fragment counters, not complete-variant occurrence history or novelty.\n"
    "  Reserves --merge-bytes plus --output-bytes, no controller/atlas or intermediate graph.\n"
    "Merge_fragments adds 1..3 anchored fragments IN ORDER after seeding BASE once, then snapshots/validates/publishes once.\n"
    "  Each sees its own call-entry contexts, including earlier additions but never future ones; ORDER CAN CHANGE SCIENCE.\n"
    "  An unmatched earlier input fails immediately, never rescued by later inputs. Repeats contribute once per ingestion.\n"
    "  One --merge-bytes plus --output-bytes LIMIT; arity does not multiply quotas or create intermediate graphs.\n"
    "Merge_fragments_final stages ALL 1..3 local fragments before attaching ALL roots against ONE final node prefix.\n"
    "  An earlier root may use a legal context from a later input in THIS request; every root must match.\n"
    "  No persistent orphan queue, later-request revival, fixpoint, UA fallback or parallel mutable merge.\n"
    "  Final context sets do not promise bitwise input-order independence for ties, occurrence history or IDs.\n"
    "  Staged is not attached or published; explicit batch/fragment rows separate phases and disjoint active times.\n"
    "  One serial seed/merger/snapshot/validation/output; one merge+output LIMIT each, unchanged compatibility checks.\n"
    "Merge_subdag accepts ordinary complete BASE/DONOR graphs and one DONOR CURRENT RUNTIME edge index.\n"
    "  A real/non-UA parent supplies its absolute boundary genome and selected edge weight; its child selects the closed DAG.\n"
    "  Every reachable node/internal edge/alternative/shared descendant contributes once, not once per path or represented tree.\n"
    "  Full DONOR validation and source-sized selection scratch/scans are charged to --merge-bytes, not fragment-only work.\n"
    "  A branching proper subset with unchanged existing leaf identities/genomes attaches to all exact current contexts.\n"
    "  No temporary fragment/controller/atlas/intermediate output; one merge+output LIMIT and one serial owned publication.\n"
    "  Source IDs, sampled BFS IDs and other outside incoming edges do not replace the explicit runtime edge selection.\n"
    "Merge_subdags_final stages ALL 1..3 selected DAGs, freezes one final canonical prefix, then attaches EVERY root.\n"
    "  Later selections may provide earlier root contexts in THIS request; every root must match, with no persistent orphan queue.\n"
    "  Full validation is reused only for identical immutable DONORs within this call, never cached across calls.\n"
    "  Repeated donors still contribute local records/edges per selection; validation reuse does not deduplicate science.\n"
    "  All local interning precedes attachments; ties/history/IDs are not promised bitwise input-order independence.\n"
    "  One BASE/serial merger/snapshot/validation/output and one merge+output LIMIT, no intermediates or multiplied quotas.\n"
    "  Selection rows identify the first zero-based donor-validation request; validation/selection/alternative times are nested.\n"
    "Merger builder: ONE independently named owner seeds BASE once and retains source-free staged root intents.\n"
    "  BASE/DONOR may drop after ingestion; merger_stage fully validates its DONOR again, with no cross-call cache.\n"
    "  Intent growth uses --merge-bytes/global bounds, not a fixed three-stage cap; no controller/atlas reservation.\n"
    "  Publish preflights ALL roots; WAITING succeeds once with published=0/result=none and allocates no graph output.\n"
    "  A later stage requires a FRESH publish command; replay does not retry an already consumed WAITING response.\n"
    "  READY reconciles old roots against new contexts, then snapshots/validates one independent owned result.\n"
    "  Builder survives repeated publication; prior outputs remain immutable, even after sources/builder retire.\n"
    "  Graph/run/builder names share collision checks. One held merge LIMIT is charged once; each publish admits one output LIMIT.\n"
    "  Objects shows a distinct merger row. Failed native stage/commit remains charged/inspectable until merger_retire.\n"
    "  Output-only failure need not poison; no UA fallback, new taxa, implicit owner replacement or parallel mutable merge.\n"
    "Prepared publication optionally retains canonical order/edge IDs and layout counts inside the same merger budget.\n"
    "  No output/genome handles are cached. Node/edge growth invalidates; occurrence-only/weight updates may hit using live weights.\n"
    "  Every hit still writes a fresh independent graph, transfers genomes, finalizes and performs full output validation.\n"
    "  plan_* reports current-call work; plan_bytes is retained payload capacity, not total private ownership or peak.\n"
    "  Prepare nests snapshot time; transfer-plan/seed-check nest transfer/finalize and must not be double-added.\n"
    "  WAITING returns result=none with no plan attempt. Ordinary merger_publish remains uncached with its old schema.\n"
    "Merger_add ingests one complete compatible ordinary loaded/sampled/Fitch/merged DAG, with no graph publication.\n"
    "  Anchored fragments reject even with empty UA; native mutation projection is authoritative, not full DONOR validation.\n"
    "  No new taxa/changed leaf genomes. Source may drop; its current projection contributes once, not lost snapshot ancestry.\n"
    "  No graph slot/output/controller quota is needed; next publication backfills retained roots against newly added contexts.\n"
    "  Node/edge growth misses the prepared plan; occurrence-only/minimum-weight changes may hit while reading live weights.\n"
    "Merger_add_prepared prepares 1..4 ordered ordinary inputs into the EXISTING merger.\n"
    "  Unique handles prepare once per call; EVERY argument imports in order. Drop donors only after the call returns.\n"
    "  Adds controller/unique preparation limits to the already held MERGE, with no OUTPUT, slot, snapshot or reseed.\n"
    "  Prep failure imports none; an attempted native import can retain a prefix/poison and counts once even on failure.\n"
    "  Publish explicitly afterward; ordinary merger_add stays serial. No speedup is promised.\n"
    "Merger_stage_fragment accepts only an anchored_fragment, including an empty-UA compact tree, with no output publication.\n"
    "  Validates its proper-subset branching tree with the fixed UA, then owns local records and one root intent.\n"
    "  Boundary data reconstructs absolute genomes, not a parent-genome filter; no selection/full-DONOR scan.\n"
    "  Source may drop immediately; mixed tree/DAG intents share all-root WAITING/backfill and the same merger budget/plan.\n"
    "  Local staging, retention and statistics are separate; accepted native failure can poison until explicit retire.\n"
    "Validate checks 1..4 resident graphs exactly, read-only, with no new objects or cache.\n"
    "  Workers run independent graphs; each exact validator remains serial. Repeated graphs are allowed.\n"
    "  Reserves one --controller-bytes runtime plus --score-bytes for EACH job; all work joins before return.\n"
    "Extract owns one unchanged clade of an eligible ordinary-reference-UA sampled/Fitch tree.\n"
    "  NODE is a current sampled-runtime index, not source_id; singleton leaves are valid.\n"
    "  A fresh full-source atlas uses --controller-bytes; fragment+verification use --output-bytes.\n"
    "  Fragment node cap includes its synthetic UA, which owns the exact source-parent genome.\n"
    "  anchored_fragment supports validate/stats/objects/fitch/spr/drop plus merge_fragment/merge_fragments/merge_fragments_final/merger_stage_fragment and checked merge_clade/merge_clades/merge_clades_into bridging.\n"
    "  No fragment export, ordinary merge, samplers, run, clades or single/batch re-extraction.\n"
    "Extract_many owns 1..4 clades as PREFIX_0.._3, PREFIX<=61, from ONE fresh transient atlas.\n"
    "  Repeated/overlapping runtime nodes are allowed; every output has its own --output-bytes LIMIT.\n"
    "  All anchors are checked before outputs; serial extraction/verification publishes all or none.\n"
    "  No persistent cache, per-output atlas, source borrowing or parallel-extraction claim.\n"
    "Merge_clade checks one eligible ordinary-reference-UA sampled/Fitch parent and one compatible fragment.\n"
    "  NODE is the CURRENT parent's non-UA runtime node, not a fragment node or archival identity.\n"
    "  Publishes one independent merged_result with original parent PLUS substituted variant; not a destructive graft.\n"
    "  Canonical sharing can encode recombinations; added means ingestion, not novelty or score improvement.\n"
    "  Reserves full controller/merge/output LIMITs; one fresh atlas and native serial merge, even with --workers 4.\n"
    "Merge_clades checks 1..3 ordered NODE/FRAGMENT pairs against the SAME immutable original parent.\n"
    "  Owns original PLUS independent substituted variants, NOT a cumulative multi-graft or count+1 unique-tree promise.\n"
    "  Repeated/nested/disjoint compatible pairs are allowed; failure discards all, including earlier successful additions.\n"
    "  ONE atlas/bind/snapshot and ONE controller/merge/output LIMIT each; count does not multiply the quotas.\n"
    "  Each serial addition still scans original nodes/edges; no persistent cache or parallel-merge claim.\n"
    "Clades: raw sampled-runtime cursor; MIN_LEAVES>=2, MAX_LEAVES>=MIN_LEAVES,\n"
    "  SCAN>0 examined IDs, LIMIT=1..64 emitted rows. Full atlas setup is separate.\n"
    "Retire discards joined run work/history without finishing; named graphs/results remain.\n"
    "Drop releases one graph/name, with no cascade; retire any run borrowing that graph first.\n"
    "Objects lists copied graph/run metadata; workspace totals appear once, without graph work.\n"
    "Save exclusively creates a new projected native PB (dedicated 128 KiB writer limit).\n"
    "  No overwrite/stdout/atomic/durable promise; a failed write may leave a new partial file.\n"
    "  All fragments reject save; native serialization also rejects nonreference-UA boundaries.\n"
    "Without --script, stdin is a resident REPL (prompts only on a terminal).\n"
    "Lines mode preserves per-line submissions and their committed prefixes.\n"
    "Submission mode requires --script PATH (not '-'); the whole file shares parser limits.\n"
    "  Read/refinement failures have no application effects, including syntax after quit.\n"
    "  A nonempty file without final newline adds one counted byte inside the source cap.\n"
    "  After valid refinement, runtime/output failures retain the reported committed prefix.\n"
    "--check requires explicit --script-mode submission and --script PATH (not '-').\n"
    "  Success is silent; all syntax/constants/domains, including after quit, are checked.\n"
    "  This is not a runtime dry-run: referenced files, graph names/collisions, eligibility,\n"
    "  SPR geometry and runtime budgets are not checked; no command is dispatched.\n"
    "--stay requires explicit --script-mode submission and --script PATH (not '-').\n"
    "  It excludes --check; setup failure or quit prevents stdin execution.\n"
    "  The setup file closes before stdin; resident graphs/runs remain, constants do not.\n"
    "  Stopped diagnostics count committed commands across setup and stdin.\n"
    "  Stdin keeps line submissions/recovery, with prompts only on a terminal.\n");
}

// This is only a bounded file driver. Source ownership, grammar refinement and
// command effects remain in the same frontend used by the line-oriented REPL.
bool run_submission(FILE* input, FILE* output, FILE* diagnostics,
                    larch3::workspace& workspace, larch3::command_frontend& frontend,
                    uint32_t workers, bool check_only, larch3::dispatch_result& result, error& err) {
  result = {};
  auto stopped = [&]() {
    if (diagnostics) fprintf(diagnostics,
      "larch3: stopped after committed_commands=%llu; %s (offset %llu)\n",
      (unsigned long long)result.committed_commands, err.message, (unsigned long long)err.offset);
    return false;
  };
  auto rejected = [&](errc code, uint64_t offset, const char* message) {
    fail(err, code, offset, message); return stopped();
  };
  if (!input) return rejected(errc::io, 0, "missing command input stream");
  if (!frontend.begin({}, err)) return stopped();
  uint8_t chunk[4096]{}; bool nonempty{}; uint8_t last{};
  for (;;) {
    const auto size = fread(chunk, 1, sizeof(chunk), input);
    if (ferror(input)) return rejected(errc::io, frontend.metrics().source_bytes, "command stream read failed");
    if (size) {
      if (!frontend.append({chunk, size, 0}, err)) return stopped();
      nonempty = true; last = chunk[size - 1];
    }
    if (size != sizeof(chunk)) break;
  }
  // Match the frontend's newline termination convention without changing an
  // empty/already-terminated file or growing beyond its explicit source cap.
  if (nonempty && last != '\n') {
    constexpr uint8_t newline = '\n';
    if (!frontend.append({&newline, 1, 0}, err)) return stopped();
  }
  const auto status = frontend.refine(workers, err);
  if (status == larch3::parse_status::need_input)
    return rejected(errc::malformed, frontend.metrics().source_bytes, "EOF in incomplete command");
  if (status != larch3::parse_status::ready) return stopped();
  if (check_only) return true;
  if (!frontend.dispatch(workspace, output, result, err)) return stopped();
  return true;
}
}
int main(int argc, char** argv) {
  if (argc > 1 && !strcmp(argv[1], "optimize")) return optimize_cli(argc, argv);
  uint64_t memory_bytes = uint64_t{512} << 20;
  larch3::workspace_options options{}; larch3::frontend_options parser{};
  const char* script{}; script_mode mode{script_mode::lines}; bool mode_seen{}, check_only{}, stay{},machine_session{};
  const char* publication_prefix{};uint64_t publication_bytes{},publication_count{},progress_every{};
  const char* trace_directory{};uint64_t trace_bytes{},trace_memory{};
  bool spr_optimizer_seen{},spr_scoring_seen{},spr_numeric_seen{};
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--help")) { usage(machine_session?stderr:stdout); return machine_session?2:0; }
    if (!strcmp(argv[i],"--machine-session")) {
      if(machine_session){usage(stderr);return 2;}
      machine_session=true;continue;
    }
    if (!strcmp(argv[i], "--check")) {
      if (check_only) { usage(stderr); return 2; }
      check_only = true; continue;
    }
    if (!strcmp(argv[i], "--stay")) {
      if (stay) { usage(stderr); return 2; }
      stay = true; continue;
    }
    if (i + 1 >= argc) { usage(stderr); return 2; }
    const auto* key = argv[i]; const auto* value = argv[++i]; uint64_t numeric{};
    if (!strcmp(key, "--script")) { if (script) { usage(stderr); return 2; } script = value; }
    else if (!strcmp(key, "--script-mode")) {
      if (mode_seen) { usage(stderr); return 2; }
      mode_seen = true;
      if (!strcmp(value, "lines")) mode = script_mode::lines;
      else if (!strcmp(value, "submission")) mode = script_mode::submission;
      else { usage(stderr); return 2; }
    } else if (!strcmp(key, "--storage")) {
      if (!strcmp(value, "chain")) options.storage = storage_backend::chain;
      else if (!strcmp(value, "cdra")) options.storage = storage_backend::cdra;
      else { usage(stderr); return 2; }
    } else if (!strcmp(key, "--spr-scoring")) {
      spr_scoring_seen=true;
      if (!strcmp(value, "full")) options.radius_scoring = working_fitch_scoring::full_tree;
      else if (!strcmp(value, "index")) options.radius_scoring = working_fitch_scoring::affected_ancestors;
      else { usage(stderr); return 2; }
    } else if (!strcmp(key,"--spr-optimizer")) {
      spr_optimizer_seen=true;
      if(!strcmp(value,"prefix"))options.spr_productive_optimizer=false;
      else if(!strcmp(value,"productive"))options.spr_productive_optimizer=true;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-engine")) {
      if(!strcmp(value,"radius"))options.spr_optimizer.edit_mode=radius_spr_edit_mode::splice;
      else if(!strcmp(value,"grammar"))options.spr_optimizer.edit_mode=radius_spr_edit_mode::grammar;
      else{fprintf(stderr,"larch3: --spr-engine expects radius or grammar\n");return 2;}
    } else if (!strcmp(key,"--grammar-union-trace")) {
      if(trace_directory||!*value){usage(stderr);return 2;}
      trace_directory=value;
    } else if (!strcmp(key,"--spr-optimizer-baseline")) {
      if(!strcmp(value,"events"))options.spr_optimizer.event_baseline=true;
      else if(!strcmp(value,"tiled"))options.spr_optimizer.event_baseline=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-optimizer-neighborhood")) {
      if(!strcmp(value,"changed"))options.spr_optimizer.changed_neighborhood=true;
      else if(!strcmp(value,"full"))options.spr_optimizer.changed_neighborhood=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-new-graft-tail")) {
      if(!strcmp(value,"on"))options.spr_optimizer.new_graft_tail=true;
      else if(!strcmp(value,"off"))options.spr_optimizer.new_graft_tail=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-ancestor-targets")) {
      if(!strcmp(value,"on"))options.spr_optimizer.include_ancestors=true;
      else if(!strcmp(value,"off"))options.spr_optimizer.include_ancestors=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-normalize-zero")) {
      if(!strcmp(value,"on"))options.spr_optimizer.normalize_zero_edges=true;
      else if(!strcmp(value,"off"))options.spr_optimizer.normalize_zero_edges=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-neutral-cohort-reuse")) {
      if(!strcmp(value,"on"))options.spr_optimizer.neutral_cohort_reuse=true;
      else if(!strcmp(value,"off"))options.spr_optimizer.neutral_cohort_reuse=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-wide-regions")) {
      if(!strcmp(value,"on"))options.spr_optimizer.wide_regions=true;
      else if(!strcmp(value,"off"))options.spr_optimizer.wide_regions=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-source-removal")) {
      if(!strcmp(value,"on"))options.spr_source_removal_reuse=true;
      else if(!strcmp(value,"off"))options.spr_source_removal_reuse=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-numeric-source")) {
      spr_numeric_seen=true;
      if(!strcmp(value,"on"))options.spr_numeric_source_removal=true;
      else if(!strcmp(value,"off"))options.spr_numeric_source_removal=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-sparse-build")) {
      if(!strcmp(value,"direct"))options.spr_direct_sparse_build=true;
      else if(!strcmp(value,"dense"))options.spr_direct_sparse_build=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--spr-publication-prefix")) {
      if(publication_prefix||!*value){usage(stderr);return 2;}publication_prefix=value;
    } else if (!strcmp(key,"--chart-relaxation")) {
      if(!strcmp(value,"on"))options.native_chart.limits.relaxation=true;
      else if(!strcmp(value,"off"))options.native_chart.limits.relaxation=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--chart-seed-mode")) {
      if(!strcmp(value,"first-parse"))options.native_chart.limits.first_parse_seed=true;
      else if(!strcmp(value,"all-nodes"))options.native_chart.limits.first_parse_seed=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--chart-singleton-reuse")) {
      if(!strcmp(value,"on"))options.native_chart.limits.singleton_reuse=true;
      else if(!strcmp(value,"off"))options.native_chart.limits.singleton_reuse=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--chart-reductions")) {
      if(!strcmp(value,"unit"))options.native_chart.limits.unit_reductions=true;
      else if(!strcmp(value,"general"))options.native_chart.limits.unit_reductions=false;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--enrich-feedback-update")) {
      if(!strcmp(value,"incremental"))options.enrich_global_feedback.update=larch3::enrich_feedback_update_mode::incremental;
      else if(!strcmp(value,"cold"))options.enrich_global_feedback.update=larch3::enrich_feedback_update_mode::cold;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--enrich-feedback-response")) {
      if(!strcmp(value,"on"))options.enrich_global_feedback.response=larch3::enrich_feedback_response_mode::on;
      else if(!strcmp(value,"off"))options.enrich_global_feedback.response=larch3::enrich_feedback_response_mode::off;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--enrich-feedback-parent-context")) {
      if(!strcmp(value,"on"))options.enrich_global_feedback.parent_context=larch3::enrich_feedback_response_mode::on;
      else if(!strcmp(value,"off"))options.enrich_global_feedback.parent_context=larch3::enrich_feedback_response_mode::off;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--enrich-feedback-parent-leaves")) {
      if(!number(value,numeric)||!numeric||numeric==__UINT64_MAX__){usage(stderr);return 2;}
      options.enrich_global_feedback.parent_leaves={numeric,true};
    } else if (!strcmp(key,"--enrich-feedback-fallback")) {
      if(!strcmp(value,"refuse"))options.enrich_global_feedback.fallback=larch3::enrich_feedback_fallback_mode::refuse;
      else if(!strcmp(value,"cold"))options.enrich_global_feedback.fallback=larch3::enrich_feedback_fallback_mode::cold;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--enrich-global-feedback")) {
      if(!strcmp(value,"off"))options.enrich_global_feedback.mode=larch3::enrich_global_feedback_mode::off;
      else if(!strcmp(value,"observe"))options.enrich_global_feedback.mode=larch3::enrich_global_feedback_mode::observe;
      else if(!strcmp(value,"steer"))options.enrich_global_feedback.mode=larch3::enrich_global_feedback_mode::steer;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--enrich-neutral-rounds")) {
      if(!number(value,numeric)||numeric>8){usage(stderr);return 2;}
      options.enrich_neutral_rounds={numeric,true};
    } else if (!strcmp(key,"--enrich-feedback-work")||!strcmp(key,"--enrich-feedback-owner-bytes")||
               !strcmp(key,"--enrich-feedback-role-bytes")||!strcmp(key,"--enrich-feedback-checkpoints")||
               !strcmp(key,"--enrich-feedback-every")||!strcmp(key,"--enrich-feedback-total-work")||
               !strcmp(key,"--enrich-feedback-soft-work")||!strcmp(key,"--enrich-feedback-soft-peak-bytes")||
               !strcmp(key,"--enrich-feedback-source-bytes")||!strcmp(key,"--enrich-feedback-session-calls")||
               !strcmp(key,"--enrich-feedback-session-work")) {
      const bool count=!strcmp(key,"--enrich-feedback-checkpoints"),total=!strcmp(key,"--enrich-feedback-total-work");
      if(!number(value,numeric)||numeric==__UINT64_MAX__||(!numeric&&!count&&!total)||(count&&numeric>8)){usage(stderr);return 2;}
      auto& feedback=options.enrich_global_feedback;
      if(!strcmp(key,"--enrich-feedback-work"))feedback.work={numeric,true};
      else if(!strcmp(key,"--enrich-feedback-owner-bytes"))feedback.owner_bytes={numeric,true};
      else if(!strcmp(key,"--enrich-feedback-role-bytes"))feedback.role_bytes={numeric,true};
      else if(count)feedback.checkpoints={numeric,true};
      else if(!strcmp(key,"--enrich-feedback-every"))feedback.every_rounds={numeric,true};
      else if(total)feedback.total_work={numeric,true};
      else if(!strcmp(key,"--enrich-feedback-soft-work"))feedback.soft_work={numeric,true};
      else if(!strcmp(key,"--enrich-feedback-source-bytes"))feedback.source_bytes={numeric,true};
      else if(!strcmp(key,"--enrich-feedback-session-calls"))feedback.session_calls={numeric,true};
      else if(!strcmp(key,"--enrich-feedback-session-work"))feedback.session_work={numeric,true};
      else feedback.soft_peak_bytes={numeric,true};
    } else if (!strcmp(key,"--enrich-target-leaves")) {
      const auto* separator=strchr(value,':');uint64_t minimum{},maximum{};
      if(!separator||strchr(separator+1,':')||
         !ogi::parse_decimal_u64(ogi::string_view{value,size_t(separator-value)},minimum)||!number(separator+1,maximum)||
         !minimum||minimum==__UINT64_MAX__||!maximum||maximum==__UINT64_MAX__||minimum>maximum){usage(stderr);return 2;}
      options.enrich_target_leaves={minimum,maximum,true};
    } else if (!strcmp(key,"--enrich-round-mode")) {
      if(!strcmp(value,"retained"))options.enrich_round_mode_override=larch3::enrich_round_mode::retained;
      else if(!strcmp(value,"eager"))options.enrich_round_mode_override=larch3::enrich_round_mode::eager;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--enrich-response-diversity")) {
      if(!strcmp(value,"on"))options.enrich_response_diversity=larch3::enrich_diversity_mode::enabled;
      else if(!strcmp(value,"off"))options.enrich_response_diversity=larch3::enrich_diversity_mode::disabled;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key,"--enrich-response-bytes")) {
      uint64_t n{};if(!number(value,n)||!n||n==__UINT64_MAX__){usage(stderr);return 2;}
      options.enrich_response_bytes=n;
    } else if (!strcmp(key,"--enrich-outside-preparation")) {
      if(!strcmp(value,"active"))options.enrich_outside_preparation=larch3::enrich_preparation_mode::active;
      else if(!strcmp(value,"full"))options.enrich_outside_preparation=larch3::enrich_preparation_mode::full_reference;
      else{usage(stderr);return 2;}
    } else if (!strcmp(key, "--fitch-genome-access")) {
      if (!strcmp(value, "point")) options.genome_access = fitch_genome_access::point;
      else if (!strcmp(value, "stream")) options.genome_access = fitch_genome_access::stream;
      else if (!strcmp(value, "stream-events")) options.genome_access = fitch_genome_access::stream_events;
      else if (!strcmp(value, "stream-bulk")) options.genome_access = fitch_genome_access::stream_bulk;
      else { usage(stderr); return 2; }
    } else if (!strcmp(key, "--fitch-emission")) {
      if (!strcmp(value, "two-pass")) options.emission = fitch_emission::two_pass;
      else if (!strcmp(value, "journal")) options.emission = fitch_emission::transition_journal;
      else { usage(stderr); return 2; }
    } else if (!strcmp(key,"--spr-max-radius")) {
      if(!number(value,numeric)||numeric==__UINT64_MAX__){usage(stderr);return 2;}
      options.spr_optimizer.max_radius=numeric;
    } else if (!strcmp(key,"--spr-neutral-pulses")) {
      if(!number(value,numeric)||numeric==__UINT64_MAX__){usage(stderr);return 2;}
      options.spr_optimizer.neutral_pulses=numeric;
    } else if (!strcmp(key,"--spr-neutral-seed")) {
      if(!number(value,numeric)){usage(stderr);return 2;}
      options.spr_optimizer.neutral_seed=numeric;
    } else if (!strcmp(key,"--spr-optimizer-time-ms")) {
      if(!number(value,numeric)||numeric>__UINT64_MAX__/1000000){usage(stderr);return 2;}
      options.spr_optimizer.max_scan_ns=numeric*1000000;
    } else if (!strcmp(key,"--spr-region-root")) {
      if(!number(value,numeric)||numeric==spr_no_id){usage(stderr);return 2;}
      options.spr_region_root=numeric;
    } else if (!strcmp(key,"--spr-progress-every")) {
      if(!number(value,numeric)||numeric==__UINT64_MAX__){usage(stderr);return 2;}
      progress_every=numeric;
    } else if (!strcmp(key, "--donor-bytes")) {
      if (!number(value, numeric)) { usage(stderr); return 2; }
      options.merge_donor_bytes = numeric;
    } else if (!strcmp(key,"--chart-outputs")) {
      if(!number(value,numeric)||numeric>1){usage(stderr);return 2;}
      options.native_chart.max_outputs=numeric;
    } else if (!strcmp(key, "--max-fitch-journal-entries")) {
      // Unlike resource LIMIT flags below, this generation-only cap admits 0.
      if (!number(value, numeric)) { usage(stderr); return 2; }
      options.max_journal_entries = numeric;
    } else {
      if (!number(value, numeric) || !numeric) { usage(stderr); return 2; }
      if (!strcmp(key, "--memory-bytes")) memory_bytes = numeric;
      else if (!strcmp(key,"--grammar-union-trace-bytes")&&numeric!=__UINT64_MAX__&&!trace_bytes) trace_bytes=numeric;
      else if (!strcmp(key,"--grammar-union-trace-memory")&&numeric!=__UINT64_MAX__&&!trace_memory) trace_memory=numeric;
      else if (!strcmp(key,"--spr-publication-bytes")&&numeric!=__UINT64_MAX__&&!publication_bytes) publication_bytes=numeric;
      else if (!strcmp(key,"--spr-publication-count")&&numeric!=__UINT64_MAX__&&!publication_count) publication_count=numeric;
      else if (!strcmp(key,"--spr-optimizer-passes")&&numeric!=__UINT64_MAX__) options.spr_optimizer.max_passes=numeric;
      else if (!strcmp(key,"--spr-optimizer-commits")&&numeric!=__UINT64_MAX__) options.spr_optimizer.max_commits=numeric;
      else if (!strcmp(key,"--spr-neutral-steps")&&numeric!=__UINT64_MAX__) options.spr_optimizer.neutral_steps=numeric;
      else if (!strcmp(key,"--spr-neutral-pairs")&&numeric!=__UINT64_MAX__) options.spr_optimizer.neutral_pairs=numeric;
      else if (!strcmp(key,"--spr-source-batch")&&numeric!=__UINT64_MAX__) options.spr_optimizer.source_batch=numeric;
      else if (!strcmp(key,"--spr-source-visits")&&numeric!=__UINT64_MAX__) options.spr_optimizer.max_source_visits=numeric;
      else if (!strcmp(key,"--spr-pairs")&&numeric!=__UINT64_MAX__) options.spr_optimizer.max_pairs=numeric;
      else if (!strcmp(key,"--spr-publication-work")&&numeric!=__UINT64_MAX__) options.spr_optimizer.max_publication_work=numeric;
      else if (!strcmp(key,"--spr-numeric-records")&&numeric!=__UINT64_MAX__) options.spr_numeric_source_records=numeric;
      else if (!strcmp(key,"--spr-numeric-bytes")&&numeric!=__UINT64_MAX__) options.spr_numeric_source_bytes=numeric;
      else if (!strcmp(key,"--spr-numeric-work")&&numeric!=__UINT64_MAX__) options.spr_numeric_source_work=numeric;
      else if (!strcmp(key, "--parser-bytes")) parser.memory_bytes = numeric;
      else if (!strcmp(key, "--max-source-bytes")) parser.max_source_bytes = numeric;
      else if (!strcmp(key, "--max-input-bytes")) options.input.max_input_bytes = options.input.max_spool_bytes = numeric;
      else if (!strcmp(key, "--workers") && (numeric == 1 || numeric == 4)) options.workers = uint32_t(numeric);
      else if (!strcmp(key, "--fitch-verify-lanes") && numeric <= 64) options.fitch_verify_lanes = numeric;
      else if (!strcmp(key, "--fitch-generate-lanes") && numeric <= 64) options.fitch_generate_lanes = numeric;
      else if (!strcmp(key, "--aggregate-bytes")) options.aggregate_bytes = numeric;
      else if (!strcmp(key, "--controller-bytes")) options.controller_bytes = numeric;
      else if (!strcmp(key, "--seed-bytes")) options.seed_bytes = numeric;
      else if (!strcmp(key, "--working-bytes")) options.working_bytes = numeric;
      else if (!strcmp(key, "--score-bytes")) options.score_bytes = numeric;
      else if (!strcmp(key, "--merge-bytes")) options.merge_bytes = numeric;
      else if (!strcmp(key, "--prepare-bytes")) options.merge_preparation_bytes = numeric;
      else if (!strcmp(key, "--output-bytes")) options.output_bytes = numeric;
      else if (!strcmp(key, "--max-search-nodes")) options.max_search_nodes = numeric;
      else if (!strcmp(key, "--max-search-leaves")) options.max_search_leaves = numeric;
      else if (!strcmp(key, "--attempts")) options.attempts = numeric;
      else if (!strcmp(key, "--tile-sites")) options.tile_sites = numeric;
      else if (!strcmp(key, "--max-active-sites")) options.max_active_sites = numeric;
      else if (!strcmp(key, "--max-node-site-work")) options.max_node_site_work = numeric;
      else if (!strcmp(key,"--chart-work")) options.native_chart.limits.max_work=numeric;
      else if (!strcmp(key,"--chart-combinations")) options.native_chart.limits.max_combinations=numeric;
      else if (!strcmp(key,"--chart-states")) options.native_chart.limits.max_states=numeric;
      else if (!strcmp(key,"--chart-patterns")) options.native_chart.limits.max_patterns=numeric;
      else if (!strcmp(key,"--chart-max-nodes")) options.native_chart.limits.max_nodes=numeric;
      else if (!strcmp(key,"--chart-max-edges")) options.native_chart.limits.max_edges=numeric;
      else { usage(stderr); return 2; }
    }
  }
  if(options.spr_optimizer.edit_mode==radius_spr_edit_mode::grammar){
    if(spr_optimizer_seen&&!options.spr_productive_optimizer){
      fprintf(stderr,"larch3: --spr-engine grammar conflicts with --spr-optimizer prefix\n");return 2;
    }
    if(spr_scoring_seen&&options.radius_scoring==working_fitch_scoring::full_tree){
      fprintf(stderr,"larch3: --spr-engine grammar conflicts with --spr-scoring full\n");return 2;
    }
    if(spr_numeric_seen&&!options.spr_numeric_source_removal){
      fprintf(stderr,"larch3: --spr-engine grammar conflicts with --spr-numeric-source off\n");return 2;
    }
    if(!options.spr_source_removal_reuse){
      fprintf(stderr,"larch3: --spr-engine grammar conflicts with --spr-source-removal off\n");return 2;
    }
  }
  if(bool(publication_prefix)!=bool(publication_bytes)||bool(publication_prefix)!=bool(publication_count)){
    usage(stderr);return 2;
  }
  if((trace_bytes||trace_memory)&&!trace_directory){usage(stderr);return 2;}
  if(machine_session&&(script||mode_seen||check_only||stay||publication_prefix)){
    usage(stderr);return 2;
  }
  if (((check_only || stay) && (!mode_seen || mode != script_mode::submission)) ||
      (check_only && stay) ||
      (mode == script_mode::submission && (!script || !*script || !strcmp(script, "-")))) {
    usage(stderr); return 2;
  }
  FILE* input = stdin;
  if (script && strcmp(script, "-")) {
    input = fopen(script, "rb");
    if (!input) { fprintf(stderr, "larch3: cannot open script: %s\n", script); return 1; }
  }
  memory_budget memory{memory_bytes}; error err{};
  larch3::grammar_union_trace trace{};
  if(trace_directory){
    if(!trace.open(trace_directory,trace_bytes?trace_bytes:trace.default_bytes,
        trace_memory?trace_memory:trace.default_memory,err)){
      if(input!=stdin)fclose(input);
      fprintf(stderr,"larch3: %s (code %u, offset %llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);
      return 1;
    }
    options.grammar_union_trace=&trace;
  }
  publication_sink publications{publication_prefix,publication_bytes,publication_count};
  if(publication_prefix)options.spr_publications={publication_sink::receive,&publications};
  optimizer_progress_sink progress{progress_every};
  if(progress_every){options.spr_optimizer_accepted=optimizer_progress_sink::receive;
    options.spr_optimizer_accepted_context=&progress;}
  bool okay{}; char message[256]{};
  {
    larch3::workspace workspace{memory, options}; larch3::command_frontend frontend{memory, parser};
    if(machine_session){
      okay=larch3::run_machine_session(stdin,stdout,stderr,workspace,frontend,options.workers,err);
    }else if (mode == script_mode::submission) {
      larch3::dispatch_result setup{};
      okay = run_submission(input, stdout, stderr, workspace, frontend, options.workers, check_only, setup, err);
      if (stay) {
        // A continuation never borrows the setup stream. Even failed fclose
        // consumes the FILE, so clear it before any exit or stdin handoff.
        const bool closed = fclose(input) == 0; input = nullptr;
        if (!closed && okay) {
          fail(err, errc::io, frontend.metrics().source_bytes, "command stream close failed");
          fprintf(stderr, "larch3: stopped after committed_commands=%llu; %s (offset %llu)\n",
            (unsigned long long)setup.committed_commands, err.message, (unsigned long long)err.offset);
          okay = false;
        }
        if (okay && !setup.quit)
          okay = larch3::run_stream(stdin, stdout, stderr, isatty(fileno(stdin)), workspace,
            frontend, options.workers, err, setup.committed_commands);
      }
    } else {
      const bool interactive = !script && isatty(fileno(input));
      okay = larch3::run_stream(input, stdout, stderr, interactive, workspace, frontend, options.workers, err);
    }
    // Refinement diagnostics may borrow frontend storage; preserve the final
    // message before that source/graph is retired.
    if (!okay) { snprintf(message, sizeof(message), "%s", err.message); err.message = message; }
  }
  if (input && input != stdin) fclose(input);
  if(trace_directory){
    error closing{};
    if(!trace.finish(okay,closing)&&okay){okay=false;err=closing;}
  }
  if (!okay) fprintf(stderr, "larch3: %s (code %u, offset %llu)\n", err.message, unsigned(err.code), (unsigned long long)err.offset);
  if (memory.current()) { fprintf(stderr, "larch3: internal ownership imbalance: %llu bytes\n", (unsigned long long)memory.current()); return 1; }
  return okay ? 0 : 1;
}
