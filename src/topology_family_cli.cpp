#include "topology_family_commands.hpp"
#include "topology_family_conditional.hpp"
#include "topology_family_winners.hpp"
#include "topology_family_stars.hpp"
#include "topology_family_proof.hpp"
#include "topology_family_plan.hpp"
#include "topology_family_slack.hpp"
#include "topology_family_target.hpp"
#include "topology_family_suffix.hpp"
#include "topology_family_contexts.hpp"
#include "topology_family_moments.hpp"
#include "topology_family_lift.hpp"
#include "topology_family_cli.hpp"
#include "topology_certify_intake.hpp"
#include "larch3_certificate_cli.hpp"

#include <errno.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <ogi/c_string_build.hpp>
#include <ogi/io/protobuf_writer.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <sys/syscall.h>
#include <unistd.h>

namespace matsen::larch3::family_commands {
constexpr char usage[] =
    "larch3 optimal-topologies --source INPUT.pb --out NEW_DIR [--conditional | --bounded-chart "
    "[--certificate DIR [--slack [--repack]]]] [--grammar [--symbolic-replay]]\n"
    "larch3 optimal-topologies --source INPUT.pb --out NEW_DIR --direct [--factor] "
    "[--decompose | --certificate DIR --slack [--repack [--joint]]]\n"
    "larch3 optimal-topologies --source TREE.pb --out NEW_DIR --certificate DIR --direct "
    "--frontier [--factor] [--reuse PLAN_DIR]\n"
    "larch3 factor-grammar --source INPUT.pb --grammar FILE --out NEW_DIR\n"
    "larch3 optimal-topologies --source TREE.pb --out NEW_DIR --tight-covers [--multiset] [--grammar] [queries]\n"
    "larch3 plan-topologies --source TREE.pb --out NEW_DIR [--certificate DIR [--slack [--repack]] [--probes K]]\n"
    "larch3 plan-topologies --source TREE.pb --out NEW_DIR --certificate DIR --slack [--if-better] "
    "[--repack] [--target [--joint [--residual]]]\n"
    "larch3 plan-topologies --source TREE.pb --out NEW_DIR --certificate DIR --frontier "
    "[--if-better] [--reuse PLAN_DIR] [--multiset] [--pairs K [--partitioned] [--adaptive N]]\n"
    "larch3 plan-topologies --source TREE.pb --out NEW_DIR --certificate DIR --frontier "
    "--reuse PLAN_DIR --extend SHA256 [--focus ID,ID,...] [--propagate [--pair-focus ID,ID,...]] "
    "[--if-better] [--partitioned] [--multiset]\n"
    "larch3 plan-topologies --source TREE.pb --out NEW_DIR --certificate DIR --frontier "
    "--reuse PLAN_DIR --extend SHA256 (--disjoint | --resume-boxes | --continue-boxes) "
    "[--early-stop [--recycle | --reserve-tests K]] [--priority SITE/BITS,...] [--absence-prefix K] "
    "[--local-focus IDS [--responses]] "
    "[--focus IDS] [--pair-focus IDS] [--split-focus IDS [--chart-split]] "
    "[--limited-focus IDS] [--probe-work N] [--if-better] [--partitioned] [--multiset]\n"
    "larch3 symbolic-topologies --source TREE.pb --out NEW_DIR [--union TREE.pb]... [queries] [--probes K]\n"
    "larch3 symbolic-topologies --source TREE.pb --out NEW_DIR --release K [--random-release] "
    "[--protect HEX]... --samples N [--seed N]\n"
    "larch3 symbolic-topologies --source TREE.pb --out NEW_DIR --exchange [--union TREE.pb]... [--locality] [--compact [--directed]]\n"
    "larch3 symbolic-topologies --source TREE.pb --out NEW_DIR --founders LIST [--second N] [--iterations 1..64]\n"
    "larch3 symbolic-topologies --source TREE.pb --out NEW_DIR --menus LIST [--iterations 1..64 [--second N]]\n"
    "larch3 symbolic-topologies --source TREE.pb --out NEW_DIR --rectangles GRAMMAR.tsv [--singleton-boxes | --shared-sides [--rectangle-base OLD.tsv]]\n"
    "larch3 count-topologies --source DAG.pb --out NEW_DIR [--support] "
    "[--proof | --suffix [--cover] | --contexts [--generators] | (--moments | --lift) [--tuple-limit N]] [identity]\n"
    "larch3 query-topologies --source DAG.pb --out NEW_DIR [queries] [identity]\n"
    "larch3 query-grammar --source INPUT.pb --grammar FILE --out NEW_DIR [queries]\n"
    "Replay with verify-topologies, verify-plan, verify-symbolic, verify-count, verify-factor, verify-grammar or verify-query\n"
    "and --result DIR in place of --out NEW_DIR. Repeat the other flags.\n"
    "Queries: [--require HEX]... or --contains FILE (one proper clade mask per line)\n"
    "         [--samples N --seed N]  Exact set membership uses --contains.\n"
    "Probes: --probes 1..8 compares split policies on a witness or a certified plan.\n"
    "Identity: --leaf-identity name|node-id  (node IDs require unnamed tips).\n"
    "Limits: --memory-mib 1024 --work 12000000000 --seconds 120 --max-limbs 65536\n"
    "The joint chart uses 2..63 tips (127 with --slack), up to 16 children per region.\n"
    "Direct emits only a grammar (2..127 tips). Proven free regions bypass the 16-child limit.\n"
    "Factor searches for disjoint local choices, preserving coupled regions.\n"
    "Joint propagates strict exclusions after repacking. Plans also need --target.\n"
    "Residual counts refinements satisfying all joint binary decisions (128 bans per junction).\n"
    "Frontier runs slack, repacking, joint bounds and residual counts. Reuse rechecks a joint residual plan.\n"
    "Plans profile the constrained regions. Pairs tests K balanced binary pairs. Multiset scores the plan.\n"
    "Partitioned scores each disjoint surviving family and sums the counts at the minimum.\n"
    "Adaptive rechecks conditional bounds and spends up to N splits reducing the largest chart.\n"
    "Extend trusts the prior verified partition pinned by SHA256(RESULT.json || adaptive.tsv).\n"
    "Focus takes increasing adaptive node IDs for two-sided pricing. Partitioned includes losing controls.\n"
    "Propagate intersects all forced clades until stable. Pair-focus tests all pairs at a subset of focus IDs.\n"
    "Disjoint extends a verified propagation pinned by SHA256 of RESULT.json, propagation.json, "
    "rounds.tsv, deductions.tsv, cross.tsv, best.tsv, variants.tsv and common.tsv in order.\n"
    "Use separate seed lists for individual questions, pairs, one split and limited individual questions. "
    "Probe-work stops pairs and limited questions between trials per seed.\n"
    "Continue-boxes accepts pinned continuation v1 and v2 plans. With a proved minimum,\n"
    "--responses saves tied local grammars and bounds the optimum count on --local-focus boxes.\n"
    "Separate continuation analyses (one per run):\n"
    "  --equal-partitions [--partitions FILE | --pivot-partitions] [--seed N] searches equal-floor bridge covers on optimal-topologies.\n"
    "  With --partitions the input fixes the menu. The seed is recorded only.\n"
    "  --block-ranges tracks exact tied costs with --bounded-chart --certificate DIR.\n"
    "  plan-topologies --certificate DIR (--pressure-census | --pressure SIGNED.tsv) replays block slack at the certified lower endpoint.\n"
    "  --pressure-arm bridge|once-subsets|fixed-subsets|once|fixed selects the signed screen (default fixed).\n"
    "  --compatible extends --spectrum. --winning requires --mixed --overlaps.\n"
    "  --thresholds extends --compatible. --fourth extends --winning.\n"
    "  --single-credit extends --thresholds using fixed orders and one credit per site.\n"
    "  plan-topologies --pivot-blocks FILE explores single-column exchanges under explicit signed premises.\n"
    "  --update-menu extends --menus --compact for incremental grammar updates.\n"
    "  --lazy-probes [--any-probe] searches --condition-probes for a witness.\n"
    "  --stream-suffix or --batch-suffix extends --contexts --generators.\n"
    "  --separators extends --shared-sides without a base. --intersection-sums requires --rectangle-base.\n"
    "  --blocks [--local-focus ID [--interfaces [--witnesses [--coarsen [--spectrum]]]]] [--priority SITE/BITS,...] checks common subtree replacements.\n"
    "  --regions [--reroot] [--distinguish [--exact-marks [--capacity [--mixed]]] [--witnesses [--condition-probes]]] [--overlaps] checks d6 responses.\n"
    "  --transfer RECEIPTS --priority SITE/BITS,... --if-better [--reverse-delete] verifies joint absence prices.\n"
    "  --sweep balanced|mass|history|largest|signed|amended|complete --pair-focus IDS [--probe-work N].\n"
    "Exchange builds the minimum-score family within the pooled splits of the input trees.\n"
    "Directed compares the sets of optimum continuations at compact exchange boundaries.\n"
    "Use --menus --compact for the restricted exterior quotient on a fixed menu (one iteration).\n"
    "--founders reads one tree path per line. --second limits contacts in a separate expansion.\n"
    "--menus reprices the named split union of TSV files listed one per line. --iterations 1 prices the union.\n"
    "Further menu rounds sample --second orientations per round (default 65536), counting repeated draws.\n"
    "--rectangles checks the response grammar and groups disjoint child products.\n"
    "--iterations sets the number of splice and reprice rounds (default 1).\n"
    "--contexts tests whole-tree acceptance. --generators removes redundant Boolean tests.\n"
    "Suffix compresses equivalent continuations. Moments tries low route multiplicity first.\n"
    "With --focus or --limited-focus, --absence-prefix K prices all-absent prefixes separately.\n"
    "With only --split-focus, it partitions at the first strict rejection (K <= 32).\n"
    "Direct frontier construction excludes forbidden clades from the chart.\n"
    "--decompose packs multistate pairs and tries a perfect-character grammar before the direct chart.\n"
    "Default and conditional modes replay all remaining refinements.\n"
    "Bounded mode prunes by a feasible score and rescores every winner. Its optional\n"
    "certificate must match the named observations of the supplied witness.\n"
    "Slack uses per-site minima and verified packing rows to prove more necessary clades.\n"
    "Repack solves the residual packing for each remaining binary omission after the slack rounds.\n"
    "Grammar output records the full family. Queries on it check structure and count distinct displays.\n"
    "With a bounded chart, --symbolic-replay checks every unresolved grammar derivation.\n"
    "A higher-scoring multifurcation fails this check. Omit the option for full binary replay.\n"
    "Tight covers count all optima when the conflict cover certifies the score. Fully\n"
    "resolved symbolic families support queries. Multiset checks their counts by a second DP.\n"
    "Plan reports compulsory clades and the space of remaining refinements.\n"
    "With --if-better the plan only applies if the witness can be improved.\n"
    "Symbolic counts binary refinements of up to eight contracted witnesses.\n"
    "Count and query preserve displayed arities. Support columns are mask, tree and route numerators.\n";

bool options::parse(int argc, char** argv) noexcept {
  const string_view cmd{argv[1]};
  optimal = cmd == "optimal-topologies" || cmd == "verify-topologies";
  plan = cmd == "plan-topologies" || cmd == "verify-plan";
  symbolic = cmd == "symbolic-topologies" || cmd == "verify-symbolic";
  query = cmd == "query-topologies" || cmd == "verify-query";
  refactor = cmd == "factor-grammar" || cmd == "verify-factor";
  read_grammar = cmd == "query-grammar" || cmd == "verify-grammar" || refactor;
  const bool count = cmd == "count-topologies" || cmd == "verify-count";
  if (!(optimal || plan || symbolic || query || count || read_grammar)) return false;
  verify = cmd.substr(0, 7) == "verify-";
  args = argv;
  nargs = argc;
  bool identity{};
  unsigned seen{};
  for (int i = 2; i < argc; ++i) {
    string_view arg{argv[i]};
    if (arg == "--equal-partitions" && optimal && !equal_partitions) { equal_partitions = true; continue; }
    if (arg == "--pivot-partitions" && optimal && !pivot_partitions) { pivot_partitions = true; continue; }
    if (arg == "--block-ranges" && optimal && !block_ranges) { block_ranges = true; continue; }
    if (arg == "--pressure-census" && plan && !pressure_census) { pressure_census = true; continue; }
    if (arg == "--single-credit" && plan && !single_credit) { single_credit = true; continue; }
    if (arg == "--thresholds" && plan && !thresholds) { thresholds = true; continue; }
    if (arg == "--fourth" && plan && !fourth) { fourth = true; continue; }
    if (arg == "--update-menu" && symbolic && !update_menu) { update_menu = true; continue; }
    if (arg == "--compatible" && plan && !compatible) { compatible = true; continue; }
    if (arg == "--winning" && plan && !winning) { winning = true; continue; }
    if (arg == "--lazy-probes" && plan && !lazy_probes) { lazy_probes = true; continue; }
    if (arg == "--any-probe" && plan && !any_probe) { any_probe = true; continue; }
    if (arg == "--intersection-sums" && symbolic && !intersection_sums) { intersection_sums = true; continue; }
    if (arg == "--separators" && symbolic && !separators) { separators = true; continue; }
    if (arg == "--stream-suffix" && count && !stream_suffix) { stream_suffix = true; continue; }
    if (arg == "--batch-suffix" && count && !batch_suffix) { batch_suffix = true; continue; }
    if (arg == "--exact-marks" && plan && !exact_marks) { exact_marks = true; continue; }
    if (arg == "--witnesses" && plan && !witnesses) { witnesses = true; continue; }
    if (arg == "--reverse-delete" && plan && !reverse_delete) { reverse_delete = true; continue; }
    if (arg == "--contexts" && count && !contexts) { contexts = true; continue; }
    if (arg == "--generators" && count && !generators) { generators = true; continue; }
    if (arg == "--directed" && symbolic && !directed) { directed = true; continue; }
    if (arg == "--interfaces" && plan && !interfaces) { interfaces = true; continue; }
    if (arg == "--distinguish" && plan && !distinguish) { distinguish = true; continue; }
    if (arg == "--overlaps" && plan && !overlaps) { overlaps = true; continue; }
    if (arg == "--compact" && symbolic && !compact) { compact = true; continue; }
    if (arg == "--cover" && count && !cover) { cover = true; continue; }
    if (arg == "--lift" && count && !lift) { lift = true; continue; }
    if (arg == "--singleton-boxes" && symbolic && !singleton_boxes) { singleton_boxes = true; continue; }
    if (arg == "--shared-sides" && symbolic && !shared_sides) { shared_sides = true; continue; }
    if (arg == "--capacity" && plan && !capacity) { capacity = true; continue; }
    if (arg == "--mixed" && plan && !mixed) { mixed = true; continue; }
    if (arg == "--spectrum" && plan && !spectrum) { spectrum = true; continue; }
    if (arg == "--condition-probes" && plan && !condition_probes) { condition_probes = true; continue; }
    if (arg == "--coarsen" && plan && !coarsen) { coarsen = true; continue; }
    if (arg == "--blocks" && plan && !blocks) { blocks = true; continue; }
    if (arg == "--regions" && plan && !regions) { regions = true; continue; }
    if (arg == "--reroot" && plan && !reroot) { reroot = true; continue; }
    if (arg == "--exchange" && symbolic && !exchange) { exchange = true; continue; }
    if (arg == "--locality" && symbolic && !locality) { locality = true; continue; }
    if (arg == "--suffix" && count && !suffix) { suffix = true; continue; }
    if (arg == "--moments" && count && !moments) { moments = true; continue; }
    if (arg == "--support" && count && !support) {
      support = true;
      continue;
    }
    if (arg == "--grammar" && optimal && !grammar) {
      grammar = true;
      continue;
    }
    if (arg == "--decompose" && optimal && !decompose) {
      decompose = true;
      continue;
    }
    if (arg == "--direct" && optimal && !direct) {
      direct = true;
      continue;
    }
    if (arg == "--factor" && optimal && !factor) {
      factor = true;
      continue;
    }
    if (arg == "--joint" && (plan || optimal) && !joint) {
      joint = true;
      continue;
    }
    if (arg == "--frontier" && (plan || optimal) && !frontier) {
      frontier = true;
      continue;
    }
    if (arg == "--partitioned" && plan && !partitioned) {
      partitioned = true;
      continue;
    }
    if (arg == "--disjoint" && plan && !disjoint) {
      disjoint = true;
      continue;
    }
    if (arg == "--resume-boxes" && plan && !resume_boxes) {
      resume_boxes = true;
      continue;
    }
    if (arg == "--continue-boxes" && plan && !continue_boxes) {
      continue_boxes = true;
      continue;
    }
    if (arg == "--responses" && plan && !responses) {
      responses = true;
      continue;
    }
    if (arg == "--chart-split" && plan && !chart_split) {
      chart_split = true;
      continue;
    }
    if (arg == "--early-stop" && plan && !early_stop) {
      early_stop = true;
      continue;
    }
    if (arg == "--recycle" && plan && !recycle) {
      recycle = true;
      continue;
    }
    if (arg == "--propagate" && plan && !propagate) {
      propagate = true;
      continue;
    }
    if (arg == "--residual" && plan && !residual) {
      residual = true;
      continue;
    }
    if (arg == "--symbolic-replay" && optimal && !stars) {
      stars = true;
      continue;
    }
    if (arg == "--repack" && (plan || optimal) && !repack) {
      repack = true;
      continue;
    }
    if (arg == "--target" && plan && !target) {
      target = true;
      continue;
    }
    if (arg == "--random-release" && symbolic && !random_release) {
      random_release = true;
      continue;
    }
    if (arg == "--proof" && count && !proof) {
      proof = true;
      continue;
    }
    if (arg == "--conditional" && optimal && !conditional) {
      conditional = true;
      continue;
    }
    if (arg == "--bounded-chart" && optimal && !bounded) {
      bounded = true;
      continue;
    }
    if (arg == "--slack" && (plan || optimal) && !slack) {
      slack = true;
      continue;
    }
    if (arg == "--if-better" && plan && !if_better) {
      if_better = true;
      continue;
    }
    if (arg == "--tight-covers" && optimal && !tight) {
      tight = true;
      continue;
    }
    if (arg == "--multiset" && (optimal || plan) && !multiset) {
      multiset = true;
      continue;
    }
    if (++i == argc || !*argv[i]) return false;
    const string_view value{argv[i]};
    if (arg == "--certificate" && (plan || optimal) && !certificate)
      certificate = argv[i];
    else if (arg == "--reuse" && (plan || optimal) && !reuse)
      reuse = argv[i];
    else if (arg == "--extend" && plan && !extend)
      extend = argv[i];
    else if (arg == "--focus" && plan && !focus)
      focus = argv[i];
    else if (arg == "--pair-focus" && plan && !pair_focus)
      pair_focus = argv[i];
    else if (arg == "--limited-focus" && plan && !limited_focus)
      limited_focus = argv[i];
    else if (arg == "--split-focus" && plan && !split_focus)
      split_focus = argv[i];
    else if (arg == "--priority" && plan && !priority)
      priority = argv[i];
    else if (arg == "--local-focus" && plan && !local_focus)
      local_focus = argv[i];
    else if (arg == "--pivot-blocks" && plan && !pivot_blocks)
      pivot_blocks = argv[i];
    else if (arg == "--pressure-arm" && plan && !pressure_arm)
      pressure_arm = argv[i];
    else if (arg == "--pressure" && plan && !pressure)
      pressure = argv[i];
    else if (arg == "--partitions" && optimal && !partitions)
      partitions = argv[i];
    else if (arg == "--transfer" && plan && !transfer)
      transfer = argv[i];
    else if (arg == "--founders" && symbolic && !founders)
      founders = argv[i];
    else if (arg == "--menus" && symbolic && !menus)
      menus = argv[i];
    else if (arg == "--rectangles" && symbolic && !rectangles)
      rectangles = argv[i];
    else if (arg == "--rectangle-base" && symbolic && !rectangle_base)
      rectangle_base = argv[i];
    else if (arg == "--sweep" && plan && !sweep)
      sweep = argv[i];
    else if (arg == "--grammar" && read_grammar && !program)
      program = argv[i];
    else if (arg == "--protect" && symbolic)
      ++protected_count;
    else if (arg == "--require" && (query || symbolic || optimal || read_grammar))
      ++filters;
    else if (arg == "--contains" && (query || symbolic || optimal || read_grammar) && !contains)
      contains = argv[i];
    else if (arg == "--union" && symbolic && unions < 7)
      others[unions++] = argv[i];
    else if (arg == "--source" && !source)
      source = argv[i];
    else if (arg == (verify ? "--result" : "--out") && !out)
      out = argv[i];
    else if (arg == "--leaf-identity" && (count || query) && !identity) {
      if (value != "name" && value != "node-id") return false;
      node_ids = value == "node-id";
      identity = true;
    } else {
      const auto numeric = [&](unsigned flag, uint64_t& dst) noexcept {
        if (seen & flag) return false;
        seen |= flag;
        return ogi::parse_decimal_u64(value, dst) && (flag == 32 || (dst && dst != UINT64_MAX));
      };
      if (arg == "--memory-mib") {
        if (!numeric(1, memory_mib)) return false;
      } else if (arg == "--work") {
        if (!numeric(2, work)) return false;
      } else if (arg == "--seconds") {
        if (!numeric(4, seconds)) return false;
      } else if (arg == "--max-limbs") {
        if (!numeric(8, max_limbs)) return false;
      } else if (arg == "--probes" && (symbolic || plan)) {
        if (!numeric(64, probes) || probes > 8) return false;
      } else if (arg == "--pairs" && plan) {
        if (!numeric(256, pairs)) return false;
      } else if (arg == "--probe-work" && plan) {
        if (!numeric(1024, probe_work)) return false;
      } else if (arg == "--reserve-tests" && plan) {
        if (!numeric(2048, reserve_tests)) return false;
      } else if (arg == "--absence-prefix" && plan) {
        if (!numeric(4096, absence_prefix) || absence_prefix > SIZE_MAX) return false;
      } else if (arg == "--tuple-limit" && count) {
        if (!numeric(8192, tuple_limit)) return false;
      } else if (arg == "--second" && symbolic) {
        if (!numeric(16384, second) || second > SIZE_MAX) return false;
      } else if (arg == "--iterations" && symbolic) {
        if (!numeric(32768, iterations) || iterations > 64) return false;
      } else if (arg == "--adaptive" && plan) {
        if (!numeric(512, adaptive)) return false;
      } else if (arg == "--release" && symbolic) {
        if (!numeric(128, release)) return false;
      } else if (arg == "--samples" && (query || symbolic || optimal || read_grammar)) {
        if (!numeric(16, samples)) return false;
      } else if (arg == "--seed" && (query || symbolic || optimal || read_grammar)) {
        if (!numeric(32, seed)) return false;
      } else
        return false;
    }
  }
  if (decompose && (!direct || certificate)) return false;
  if (frontier) {
    if (!certificate || (!plan && !direct) || probes || slack || repack || target || joint || residual)
      return false;
    slack = repack = target = joint = residual = true;
  }
  if (pressure_arm) {
    string_view arm{pressure_arm};
    if (!pressure || (arm != "bridge" && arm != "once-subsets" && arm != "fixed-subsets" &&
                      arm != "once" && arm != "fixed")) return false;
  }
  if ((pressure || pressure_census) && (!certificate || (pressure && pressure_census) ||
      slack || probes || frontier || reuse || if_better || priority || multiset)) return false;
  if ((pivot_blocks && (certificate || pressure || pressure_census || slack || probes || frontier ||
                        reuse || if_better || priority || multiset)) ||
      (single_credit && !thresholds) || (thresholds && !compatible) || (fourth && !winning) ||
      (update_menu && !(menus && compact && iterations == 1)) ||
      (compatible && !spectrum) || (winning && !(mixed && overlaps)) ||
      (lazy_probes && !condition_probes) || (any_probe && !lazy_probes) ||
      ((stream_suffix || batch_suffix) && !generators) || (stream_suffix && batch_suffix) ||
      (intersection_sums && !rectangle_base) || (separators && (!shared_sides || rectangle_base)) ||
      (block_ranges && (!bounded || !certificate || grammar || direct || conditional || target || joint)) ||
      (equal_partitions && (bounded || certificate || direct || conditional || grammar || tight || probes)) ||
      (partitions && !equal_partitions) || (pivot_partitions && (!equal_partitions || partitions))) return false;
  const bool boxes = disjoint || continuation();
  if (((reroot || distinguish || overlaps) && !regions) || (interfaces && (!blocks || !local_focus)) ||
      (exact_marks && !distinguish) || (witnesses && !distinguish && !interfaces) ||
      (reverse_delete && !transfer) || (directed && !compact) || (generators && !contexts) ||
      (capacity && !exact_marks) || (condition_probes && !(witnesses && distinguish)) ||
      (coarsen && !(interfaces && witnesses)) ||
      (mixed && !capacity) || (spectrum && !coarsen) || (rectangle_base && !shared_sides) ||
      (shared_sides && (!rectangles || singleton_boxes)) ||
      (singleton_boxes && !rectangles) ||
      (bool(founders) + bool(menus) + bool(rectangles) > 1) ||
      ((second || (seen & 32768)) && !founders && !menus) || (menus && second && iterations == 1) ||
      ((founders || menus || rectangles) && (unions || exchange || probes || release || samples || filters || contains)) ||
      (locality && !exchange) || (directed && !exchange) || (compact && !exchange && !(menus && iterations == 1)) || (cover && !suffix) || (proof + suffix + moments + lift + contexts > 1) ||
      ((seen & 8192) && !moments && !lift) ||
      (exchange && (probes || release || samples || filters || contains))) return false;
  const int analysis = blocks + regions + bool(transfer) + bool(sweep);
  if (analysis && (analysis > 1 || !continue_boxes || focus || limited_focus || split_focus ||
                   responses || absence_prefix || early_stop || partitioned || multiset ||
                   bool(pair_focus) != bool(sweep) || (local_focus && !blocks) ||
                   (priority && !(blocks || transfer)) || (transfer && !priority) ||
                   if_better != bool(transfer))) return false;
  return out && source && memory_mib <= (SIZE_MAX >> 21) && max_limbs <= SIZE_MAX / 4 &&
         (!(reuse || pairs) || frontier) && (!partitioned || pairs || extend) && (!adaptive || pairs) &&
         (!extend || (reuse && !pairs)) && (!focus || extend) &&
         (!propagate || extend) && (!pair_focus || boxes || (propagate && focus)) &&
         (!boxes || (extend && !propagate && disjoint + resume_boxes + continue_boxes == 1)) &&
         (!split_focus || boxes) && (!chart_split || (continue_boxes && split_focus)) &&
         (!responses || (continue_boxes && local_focus && !if_better)) &&
         (!absence_prefix || (continue_boxes && !responses && !pair_focus &&
             (split_focus ? (!focus && !limited_focus && !chart_split && absence_prefix <= 32)
                          : (focus || limited_focus)))) &&
         (!limited_focus || (boxes && probe_work)) &&
         (!probe_work || (boxes && (limited_focus || pair_focus))) &&
         (!(early_stop || priority || local_focus) || continuation()) &&
         (!recycle || (early_stop && probe_work)) &&
         (!reserve_tests || (continue_boxes && limited_focus && early_stop && !recycle &&
                             !focus && !pair_focus && !split_focus)) &&
         (!certificate || plan || bounded || direct) && !(bounded && conditional) &&
         (!slack || certificate) && (!plan || !probes || certificate) &&
         (!if_better || (slack && !probes)) &&
         (!(target || repack) || slack) && (!read_grammar || program) &&
         (!joint || ((target || direct) && repack && !probes)) &&
         (!residual || joint) &&
         (!refactor || !(samples || filters || contains)) &&
         (!factor || direct) && (!direct || (!(tight || conditional || bounded || stars || grammar) &&
                                             (!certificate || slack))) &&
         (!stars || (bounded && grammar)) &&
         (!(protected_count || random_release) || release) &&
         (!release || (samples && !probes && !unions && !filters && !contains)) &&
         !(tight && (bounded || conditional)) && (!multiset || tight || (plan && frontier)) &&
         !(optimal && !tight && (filters || contains || samples)) &&
         !(probes && (contains || filters || unions)) && !(contains && filters) && (!(seen & 32) || samples || equal_partitions);
}
void format_hash(ogi::sha256_digest hash, hash_text& text) noexcept {
  for (size_t i = 0; i < 32; ++i) {
    text[2 * i] = hex_digits[hash.bytes[i] >> 4];
    text[2 * i + 1] = hex_digits[hash.bytes[i] & 15];
  }
  text[64] = 0;
}

bool join(path& dest, string_view base, const char* suffix, error& err) noexcept {
  const string_view parts[]{base, suffix};
  return bool(ogi::try_build_c_string(dest, sizeof(dest), parts, 2)) ||
         fail(err, errc::overflow, 0, "output path exceeds 4095 bytes");
}

run::~run() {
  if (published || temp.descriptor() < 0) return;
  const char* names[]{"dag.json",        "topologies.pb",  "support.tsv", "RESULT.json",
                      "transitions.bin", "samples.tsv",    "sample.pb",   "scores.tsv",
                      "hierarchy.tsv",   "conditions.tsv", "probes.tsv",  "branches.tsv",
                      "grammar.tsv",     "grammar.json", "target.tsv", "released.tsv", "protected.tsv",
                      "joint.tsv", "binary.tsv", "plan.json", "profiles.tsv", "frontier.json",
                      "masses.tsv", "pairs.tsv", "closure.tsv", "partitions.tsv", "prices.tsv",
                      "adaptive.tsv", "lookahead.tsv", "projections.tsv", "bounds.tsv", "adaptive.json",
                      "families.tsv", "questions.tsv", "wide.tsv", "triangles.tsv", "pooled.tsv", "extension.json",
                      "rounds.tsv", "deductions.tsv", "cross.tsv", "common.tsv", "best.tsv", "variants.tsv",
                      "propagation.json", "visits.tsv", "boxes.tsv", "trials.tsv", "disjoint.json",
                      "schedule.tsv", "local.tsv", "passes.tsv", "conditional.tsv", "inside.tsv",
                      "response.tsv", "parents.tsv", "junction.tsv", "optimal.tsv",
                      "absence.tsv", "absence-best.tsv", "moments.tsv", "exchange.tsv", "interfaces.tsv",
                      "states.tsv", "rules.tsv", "locality.tsv", "sweep.tsv", "sweep-menu.tsv",
                      "sweep-cells.tsv", "sweep-boxes.tsv", "sweep-best.tsv", "sweep-variants.tsv",
                      "transfer.json", "transfer-clauses.tsv", "transfer-prices.tsv", "transfer-pieces.tsv",
                      "transfer-counts.tsv", "blocks.json", "blocks.tsv", "block-boxes.tsv",
                      "block-required.tsv", "block-responses.tsv", "block-counterexamples.tsv",
                      "block-placements.tsv", "block-prices.tsv", "block-repriced.tsv",
                      "transfer-screen.tsv", "transfer-joint.tsv", "lift.tsv", "lift-check.tsv",
                      "founder-inputs.tsv", "expansion.tsv", "wave-1.tsv", "wave-2.tsv", "splice.tsv",
                      "witness.pb", "wave-2.pb", "contexts.tsv", "reprice.tsv", "reprice.pb",
                      "closure.tsv", "closure.pb", "iterations.tsv",
                      "directed.tsv", "stem-probes.tsv", "stem-moments.tsv", "exact-marks.tsv", "exact-bounds.tsv",
                      "witness-baselines.tsv", "witness-scores.tsv", "witness-moments.tsv", "witness-exteriors.tsv",
                      "witnesses.json", "transfer-queue.tsv", "stem-conditions.tsv",
                      "coarsen-exteriors.tsv", "coarsen-moments.tsv", "coarsen-requirements.tsv", "coarsen-cover.tsv",
                      "spectrum-cover.tsv", "spectrum-sites.tsv", "spectrum-union.tsv", "transfer-projection.tsv",
                      "rectangle-update.tsv", "gained.pb", "lost.pb",
                      "rectangles.tsv", "rectangles-support.tsv", "rectangle-factors.tsv", "menu-inputs.tsv",
                      "repriced.tsv", "repriced.pb", "batches.tsv", "acquired.tsv",
                      "interfaces-prices.tsv", "interfaces.json", "interfaces-pairs.tsv", "refined.tsv",
                      "overlaps.tsv", "distinguish.tsv", "stem-prices.tsv", "messages.tsv", "swaps.tsv", "witnesses.tsv",
                      "single-credit-cover.tsv", "single-credit-paths.tsv",
                      "single-credit-policies.tsv", "single-credit-junctions.tsv",
                      "thresholds-cover.tsv", "thresholds-low.tsv", "thresholds-schedules.tsv",
                      "thresholds-paths.tsv", "pivot-scan.tsv", "pivot-cuts.tsv", "pivot-options.tsv",
                      "menu-updates.tsv",
                      "compatible-cover.tsv", "compatible-search.tsv", "compatible-stages.tsv",
                      "partitions.tsv", "bridges.tsv", "resolutions.tsv", "projections.tsv", "sample.pb",
                      "restricted.tsv", "restricted.pb", "options.tsv", "partition-core.tsv", "site-ranges.tsv", "pressure-families.tsv", "pressure-steps.tsv",
                      "pressure.tsv", "ranges.tsv", "range-conflicts.tsv", "separators.tsv", "classes.tsv",
                      "regional.tsv", "regional-rules.tsv",
                      "block-closure.tsv", "regional-inputs.tsv", "pool.tsv", "regions.json", "regions.tsv", "events.tsv", "replacements.tsv", "uppers.tsv"};
  for (auto file : names) (void)io::remove_child(temp.descriptor(), file);
}

bool run::start() noexcept {
  const auto now = clock_ns();
  uint64_t duration{};
  if (!now || !checked_mul(opts.seconds, 1'000'000'000ULL, duration) ||
      !checked_add(now, duration, work.deadline_ns))
    return fail(err, errc::overflow, 0, "invalid time allowance");
  string_view base{opts.out};
  while (base.size() > 1 && base[base.size() - 1] == '/') base = base.substr(0, base.size() - 1);
  if (!join(destination, base, "", err)) return false;
  if (opts.verify) {
    if (!join(dir, base, "", err)) return false;
  } else {
    struct stat st{};
    if (!join(dir, base, ".tmp.XXXXXX", err) || !::lstat(destination, &st) || errno != ENOENT ||
        temp.create(dir))
      return fail(err, errc::io, 0, "a fresh result path with existing parent is required");
  }
  return load(opts.source, source, pin);
}

bool run::load(const char* filename, graph& g, hash_text& digest_text) noexcept {
  buffer<uint8_t> raw{memory, true};
  if (!topology_receipt_detail::load_bytes(filename, raw, work, err) || !work.take(raw.size())) return false;
  ogi::sha256_digest digest{};
  if (!ogi::sha256({raw.data(), raw.size()}, digest))
    return fail(err, errc::overflow, 0, "source hash extent overflows");
  format_hash(digest, digest_text);
  if (!decode_certificate_graph(raw, memory, work, err) || !work.take(raw.size())) return false;
  const load_options loader{.memory = &memory, .max_native_clade_work = work.limit - work.used};
  if (!load_native({raw.data(), raw.size()}, loader, g, err) ||
      !work.take(g.metrics.native_clade_repair_work))
    return false;
  if (g.metrics.native_clade_groups_repaired || g.metrics.native_clade_edges_reassigned)
    return fail(err, errc::invalid_graph, 0, "source would require a change to its raw child slots");
  if ((opts.optimal || opts.symbolic || opts.plan || opts.read_grammar) &&
      (!finalize_graph(g, loader, err) || !validate_semantics(g, loader, err)))
    return false;
  return work.take(0);
}

bool run::publish() noexcept {
  if (!work.take(0)) return false;
  if (opts.verify) return true;
  if (::syscall(SYS_renameat2, AT_FDCWD, dir, AT_FDCWD, destination, RENAME_NOREPLACE))
    return fail(err, errc::io, 0, "cannot publish topology result without replacement");
  published = true;
  temp.retain();
  return true;
}

bool run::label(size_t id, buffer<char>& text) noexcept {
  const auto& n = source.nodes[id];
  const auto name = n.sample_count ? source.samples[n.samples_begin] : n.compat_sample;
  if (!work.take(name.size) || !text.resize(name.size, err)) return false;
  for (size_t j = 0; j < name.size; ++j) text[j] = char(source.strings[name.offset + j]);
  if (text.empty() || !io::valid_utf8_string({text.data(), text.size()}))
    return fail(err, errc::invalid_graph, id, "tip name must be nonempty UTF-8");
  return true;
}

bool run::ranks(json_writer& json, const buffer<uint64_t>& leaves) noexcept {
  buffer<char> text{memory, true};
  json.key("mask_order").array();
  for (auto v : leaves) {
    if (!work.take()) return false;
    if (opts.node_ids) {
      const auto id = source.nodes[v].source_id;
      if (id < 0) return fail(err, errc::unsupported, v, "negative positional node ID");
      json.number(uint64_t(id));
    } else {
      if (!label(v, text)) return false;
      json.string({text.data(), text.size()});
    }
  }
  json.end();
  return true;
}

bool run::counts() noexcept {
  family_graph graph{memory};
  if (!intake(source, opts.node_ids, memory, work, graph, err)) return false;
  const auto clades = opts.support ? graph.clades : 0;
  family_totals routes{memory}, shapes{memory};
  family_circuit c{memory};
  family_totals moment_count{memory};
  suffix_stats stats{};
  context_stats contexts{};
  lift_stats lifted{};
  if (opts.moments && !route_moments(*this, graph, moment_count)) return false;
  const bool shortcut = moment_count.root.count && !opts.support;
  if (opts.proof && opts.verify) {
    family_circuit raw{memory};
    if (!artifact("/transitions.bin",
                  [&](byte_sink sink) noexcept {
                    return check_counts(graph, opts.support, memory, work, sink, c, raw, err) && sink.flush();
                  }) ||
        !verify_totals(raw, clades, routes) || !verify_totals(c, clades, shapes))
      return false;
  } else {
    {
      family_circuit raw{memory};
      if (!compile_counts(graph, false, opts.support, memory, work, raw, err) ||
          !evaluate(raw, clades, opts.max_limbs, memory, work, routes, err))
        return false;
    }
    if (shortcut) {
      shapes = static_cast<family_totals&&>(moment_count);
    } else if (opts.lift) {
      if (!compile_lift(*this, graph, c, lifted, moment_count)) return false;
    } else if (opts.contexts) {
      if (!artifact("/contexts.tsv", [&](byte_sink sink) noexcept {
            return compile_context_counts(graph, opts.support, opts.generators, memory, work, c, contexts,
                                          sink, err, opts.stream_suffix, opts.batch_suffix) && sink.flush();
          }))
        return false;
    } else if (opts.suffix) {
      if (!compile_suffix_counts(graph, opts.support, memory, work, c, stats, err, opts.cover)) return false;
    } else if (opts.proof) {
      if (!artifact("/transitions.bin", [&](byte_sink sink) noexcept {
            return prove_counts(graph, opts.support, memory, work, sink, c, err) && sink.flush();
          }))
        return false;
    } else if (!compile_counts(graph, true, opts.support, memory, work, c, err))
      return false;
    if (!shortcut && !evaluate(c, clades, opts.max_limbs, memory, work, shapes, err)) return false;
    if (!shortcut && moment_count.root.count &&
        decimal(shapes, shapes.root) != decimal(moment_count, moment_count.root))
      return fail(err, errc::invalid_graph, 0, opts.lift ? "lift disagrees with distinct counter"
                                                       : "route moments disagree with distinct counter");
  }
  const size_t proper = graph.clades - graph.tips.size() - (graph.tips.size() > 1);
  if (opts.support && !artifact("/support.tsv", [&](byte_sink sink) noexcept {
        size_t rows = 0;
        for (size_t i = 0; i < graph.clades; ++i) {
          if (!work.take()) return false;
          const auto t = shapes.support[i], p = routes.support[i];
          if (!t.count && !p.count) continue;
          if (!t.count || !p.count || !work.take(graph.words) || !work.take(t.count + p.count)) return false;
          ++rows;
          if (!write_mask(sink, graph.masks.data() + i * graph.words, graph.words) || !sink.write("\t") ||
              !sink.write(decimal(shapes, t)) || !sink.write("\t") || !sink.write(decimal(routes, p)) ||
              !sink.write("\n"))
            return false;
        }
        return rows == proper && sink.flush();
      }))
    return false;

  return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.distinct-topologies.v1")
        .field("complete", true)
        .field("source_sha256", pin)
        .field("leaf_identity", opts.node_ids ? "node-id" : "name")
        .field("scope", "input_rooted_unordered_displayed_arities")
        .field("leaves", graph.tips.size())
        .field("nodes", graph.nodes.size())
        .field("edges", graph.children.size())
        .field("distinct_topologies", decimal(shapes, shapes.root))
        .field("routes", decimal(routes, routes.root))
        .field("proper_clades", proper)
        .field("support", opts.support)
        .field("states", c.states)
        .field("products", c.products)
        .field("max_prefix", c.max_prefix)
        .field("max_partition_nodes", c.max_partition_nodes)
        .field("gates", c.gates.size());
    if (opts.proof) j.field("proof", "L3B2v1");
    if (opts.suffix) stats.write(j);
    if (opts.contexts) contexts.write(j);
    if (opts.lift) lifted.write(j);
    if (opts.moments)
      j.field("tuple_limit", opts.tuple_limit).field("moment_shortcut", shortcut);
    return ranks(j, graph.tips) && j.end().finish_line();
  });
}

// Export one physical production per child pair. Expanding each child's
// alternatives independently is safe only AFTER choosing this production.
// This is a topology-only protobuf with names and no sequence payloads.
bool run::projection(byte_sink sink, const family_dag& dag, const buffer<uint64_t>& tips) noexcept {
  namespace pb = ogi::io::protobuf;
  auto word = [&](uint64_t x) noexcept {
    char text[10];
    size_t n = 0;
    if (!pb::write_varint(x, [&](uint8_t b) noexcept {
          text[n++] = char(b);
          return true;
        }))
      return false;
    return sink.write({text, n});
  };
  const size_t ua = tips.size() + dag.choices.size();
  size_t edge = 0;
  auto slot = [&](size_t parent, size_t side, size_t child) noexcept {
    const auto& node = dag.nodes[child];
    const size_t first = node.count ? tips.size() + node.begin : child;
    const size_t end = first + (node.count ? node.count : 1);
    for (size_t c = first; c < end; ++c, ++edge) {
      const auto size = 5 + pb::varint_size(edge) + pb::varint_size(parent) + pb::varint_size(c);
      if (!work.take(size) || !word(10) || !word(size) || !word(8) || !word(edge) || !word(16) ||
          !word(parent) || !word(24) || !word(side) || !word(32) || !word(c))
        return false;
    }
    return true;
  };
  if (!slot(ua, 0, dag.nodes.size() - 1)) return false;
  for (size_t i = 0; i < dag.choices.size(); ++i) {
    auto pair = dag.choices[i];
    if (!slot(tips.size() + i, 0, pair.left) || !slot(tips.size() + i, 1, pair.right)) return false;
  }
  buffer<char> text{memory, true};
  for (size_t v = 0; v <= ua; ++v) {
    if (!work.take()) return false;
    auto size = 1 + pb::varint_size(v);
    if (v < tips.size()) {
      if (!label(tips[v], text)) return false;
      size += 1 + pb::varint_size(text.size()) + text.size();
    }
    if (!word(18) || !word(size) || !word(8) || !word(v)) return false;
    if (v < tips.size() && (!word(18) || !word(text.size()) || !sink.write({text.data(), text.size()})))
      return false;
  }
  return sink.flush();
}

bool run::optimal() noexcept {
  if (opts.equal_partitions) return equal_partitions();
  buffer<uint64_t> tips{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  uint64_t deviations{};
  topology_bound_report basis{};
  uint64_t witness_upper{};
  if (!topology_intake::collect_leaves(source, opts.certificate != nullptr, tips, work, err)) return false;
  if (tips.size() < 2 || tips.size() > (opts.slack || opts.direct ? 127u : 63u))
    return fail(err, errc::unsupported, tips.size(), opts.slack || opts.direct ? "wide chart needs 2 to 127 named tips"
                                                                : "optimal-topologies needs 2 to 63 named tips");
  if (!topology_intake::check_routes(source, memory, work, opts.certificate ? &witness_upper : nullptr,
                                     nullptr, err) ||
      !topology_intake::census(source, tips, columns, deviations, memory, work, basis, err) ||
      !topology_intake::gather_columns(source, tips, columns, deviations, memory, entries, work, err))
    return false;
  const topology_bound_input input{columns.data(), columns.size(), tips.size()};
  uint64_t upper{}, examined{}, winners{};
  buffer<forced_clade> required{memory};
  family_dag dag{memory};
  conditional_report bounds{memory};
  dual_report evidence{memory};
  buffer<uint64_t> prices{memory, true};
  hierarchy_plan plan{memory};
  size_t joint_clades{};
  if (opts.slack || (opts.direct && tips.size() > 63)) {
    slack_rows rows{memory, 1ULL << 20};
    const plan_prices price{evidence, rows, prices, opts.repack, opts.joint};
    if (opts.slack) {
      upper = witness_upper;
      if (!reprice(input, upper, basis, evidence, prices, &rows)) return false;
    } else if (!insertion_upper(input, memory, work, upper, err)) return false;
    if (!plan_hierarchy(input, upper, memory, work, plan, err, &evidence.sites, opts.slack ? &price : nullptr))
      return false;
    for (size_t i = 0; i + 1 < plan.regions.size(); ++i) {
      const auto& region = plan.regions[i];
      uint64_t omission = region.omission;
      if (!region.round) {
        for (auto v : evidence.clades) {
          if (!work.take()) return false;
          if (v.site == region.site) omission = v.omission;
        }
      }
      const auto* mask = plan.masks.data() + i * plan.words;
      if (!work.take() || !required.push({mask[0], region.site, region.weight, omission, region.round,
                                          plan.words == 2 ? mask[1] : 0}, err)) return false;
    }
    if (opts.joint) {
      buffer<uint64_t> sites{memory, true};
      if (!artifact("/joint.tsv", [&](byte_sink sink) noexcept {
            return joint(input, upper, plan, price, memory, work, sink, err, &sites) && sink.flush();
          })) return false;
      // Only a proved perfect binary partition implies a single clade.
      // Orient it away from the fixed reference and retain its site ID.
      for (const auto site : sites) {
        if (!site || site > input.sites)
          return fail(err, errc::invalid_graph, site, "invalid joint support coordinate");
        const auto& c = input.columns[site - 1];
        if (!work.take(c.size)) return false;
        __uint128_t key{};
        for (size_t j = 0; j < c.size; ++j) {
          const auto d = c.deviations[j];
          if (d.mask != c.deviations[0].mask || d.leaf >= tips.size())
            return fail(err, errc::invalid_graph, site, "invalid joint binary partition");
          key |= __uint128_t{1} << d.leaf;
        }
        if (!required.push({uint64_t(key), site, 0, 0, 0, uint64_t(key >> 64)}, err)) return false;
      }
      joint_clades = sites.size();
    }
  } else if (opts.certificate) {
    upper = witness_upper;
    if (!reprice(input, upper, basis, evidence, prices)) return false;
    for (size_t i = 0; i < evidence.clades.size(); ++i) {
      const auto row = evidence.clades[i];
      if (!required.push({evidence.masks[i], row.site, row.weight, row.omission, 0}, err)) return false;
    }
  } else if (!insertion_upper(input, memory, work, upper, err) ||
             !force(input, upper, memory, work, required, err))
    return false;
  if (opts.block_ranges) return block_ranges(input, upper, tips, basis, required);
  if (opts.direct) return direct_optimal(input, upper, tips, basis, required, evidence, plan, joint_clades);
  const auto initial = required.size();
  if (opts.conditional) {
    if (!family::conditional(input, upper, required, memory, work, bounds, err)) return false;
    for (auto bound : bounds.bounds) {
      if (!work.take()) return false;
      if (bound.omission > upper && !required.push({bound.mask, 0, 0, bound.omission, 0}, err)) return false;
    }
    if (bounds.proved != required.size() - initial)
      return fail(err, errc::invalid_graph, 0, "conditional proof count mismatch");
  }
  if (opts.bounded) {
    // Coverage comes from the exact chart. Prove unique derivations
    // before using support sums to compile a factored grammar.
    if (!(opts.slack ? wide_chart(input, upper, required, memory, work, dag, err)
                     : chart(input, upper, required, memory, work, dag, err))) return false;
    if (opts.stars) {
      if (!check_chart_grammar(dag, tips.size(), memory, work, err)) return false;
    } else {
      if (!replay_winners(input, required, dag, memory, work, examined, err)) return false;
      winners = examined;
    }
  } else if (!admit_replay(tips.size(), required, work, err) ||
             !chart(input, required, memory, work, dag, err) ||
             !family::replay(input, required, dag, memory, work, examined, winners, err))
    return false;
  // The chart score must lie within the verified bounds, including when
  // the initial insertion bound was loose.
  if (dag.score < certificate_lower || dag.score > upper ||
      (opts.conditional && bounds.minimum != dag.score) || dag.nodes.size() <= tips.size())
    return fail(err, errc::invalid_graph, 0, "optimal family missed a feasible upper bound");
  family_circuit c{memory};
  buffer<size_t> ids{memory, true};
  if (!work.take(dag.nodes.size()) || !ids.resize(dag.nodes.size(), err)) return false;
  for (size_t i = tips.size(); i < ids.size(); ++i) {
    const auto& node = dag.nodes[i];
    for (size_t j = 0; j < node.count; ++j) {
      if (!work.take()) return false;
      auto pair = dag.choices[node.begin + j];
      size_t product{};
      if (!c.append(ids[pair.left], ids[pair.right], true, product, err)) return false;
      if (j == 0)
        ids[i] = product;
      else if (!c.append(ids[i], product, false, ids[i], err))
        return false;
    }
  }
  c.root = ids[ids.size() - 1];
  family_totals totals{memory};
  if (!evaluate(c, 0, opts.max_limbs, memory, work, totals, err)) return false;
  const auto count = decimal(totals, totals.root);
  uint64_t checked{};
  if (!opts.stars && (!ogi::parse_decimal_u64(count, checked) || checked != winners))
    return fail(err, errc::invalid_graph, 0, "exact topology count disagrees with exhaustive verification");
  if (opts.grammar) {
    family_grammar g{memory};
    if (!compile_grammar(dag, tips.size(), memory, work, g, err) ||
        !emit_grammar(g, tips, basis, dag.score, count)) return false;
    // A hard star scoring at the global lower bound witnesses every
    // binary refinement by assigning all new vertices its state.
    if (opts.stars && !replay_stars(g, input, dag.score, required, memory, work, examined, err))
      return false;
  }
  hash_text reference{}, observations{};
  format_hash(basis.reference_sha256, reference);
  format_hash(basis.observations_sha256, observations);
  auto common = [&](json_writer& j) noexcept {
    j.field("complete", true)
        .field("source_sha256", pin)
        .field("reference_sha256", reference)
        .field("observations_sha256", observations)
        .field("scope", "named_rooted_binary")
        .field("scoring", "unit_free_internal_fixed_reference_ua")
        .field("minimum_changes", dag.score)
        .field("represented_trees", count);
  };
  if (!artifact("/dag.json",
                [&](byte_sink sink) noexcept {
                  json_writer j{sink};
                  j.object().field("schema", "larch3.optimal-dag.v1");
                  common(j);
                  if (!ranks(j, tips)) return false;
                  j.key("nodes").array();
                  buffer<char> text{memory, true};
                  for (size_t v = 0; v < dag.nodes.size(); ++v) {
                    if (!work.take()) return false;
                    j.object();
                    if (v < tips.size()) {
                      if (!label(tips[v], text)) return false;
                      j.field("taxon", string_view{text.data(), text.size()});
                    } else {
                      const auto& node = dag.nodes[v];
                      j.key("choices").array();
                      if (!work.take(node.count)) return false;
                      for (size_t i = 0; i < node.count; ++i) {
                        const auto pair = dag.choices[node.begin + i];
                        j.array().number(pair.left).number(pair.right).end();
                      }
                      j.end();
                    }
                    j.end();
                  }
                  return j.end().field("root", dag.nodes.size() - 1).end().finish_line();
                }) ||
      !artifact("/topologies.pb", [&](byte_sink sink) noexcept { return projection(sink, dag, tips); }))
    return false;

  return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    j.object().field("schema", opts.slack ? "larch3.optimal-topologies.v2" : "larch3.optimal-topologies.v1");
    common(j);
    j.field("leaves", tips.size())
        .field("sites", columns.size())
        .field(opts.certificate ? "witness_upper" : "insertion_upper", upper)
        .field("forced_clades", required.size())
        .field("max_arity", dag.max_arity)
        .field("profiles", dag.profiles)
        .field("joins", dag.joins)
        .field("nodes", dag.nodes.size())
        .field("child_pairs", dag.choices.size())
        .field("examined", examined)
        .field("replay", opts.stars ? "all_grammar_stars_sankoff"
                         : opts.bounded ? "all_winners_sankoff" : "all_refinements_sankoff")
        .key("exclusions")
        .array();
    for (size_t i = 0; i < initial; ++i) {
      const auto r = required[i];
      j.object().field("mask", r.mask);
      if (opts.slack) j.field("mask_high", r.high);
      j.field("site", r.site)
          .field("weight", r.weight)
          .field("round", r.round);
      if (!r.omission && opts.slack) j.field("exchange", true);
      else j.field("omission_floor", r.omission);
      j.end();
    }
    j.end();
    if (opts.bounded) j.field("coverage", "upper_bounded_joint_chart").field("pruned", dag.pruned);
    if (opts.certificate) write_dual(j, evidence);
    if (opts.repack && !write_repacking(j, plan)) return false;
    if (opts.conditional) {
      j.key("conditional")
          .object()
          .field("initial", initial)
          .field("tested", bounds.attempted)
          .field("proved", bounds.proved)
          .field("ties_at_upper", bounds.tied)
          .field("minimum", bounds.minimum)
          .field("profiles", bounds.profiles)
          .field("joins", bounds.joins)
          .field("outside_joins", bounds.outside_joins)
          .field("max_arity", bounds.max_arity)
          .field("work", bounds.work)
          .key("bounds")
          .array();
      for (auto b : bounds.bounds)
        j.object().field("mask", b.mask).field("inclusion", b.inclusion).field("omission", b.omission).end();
      j.end().end();
    }
    return j.end().finish_line();
  });
}
bool run::dispatch() noexcept {
  if (opts.frontier) return hierarchy();
  if (opts.read_grammar) return grammar_query();
  if (opts.tight) return tight_covers();
  if (opts.optimal) return optimal();
  if (opts.pressure || opts.pressure_census) return projection_pressure();
  if (opts.pivot_blocks) return pivot_blocks();
  if (opts.plan) return hierarchy();
  if (opts.exchange) return exchange();
  if (opts.founders || opts.menus) return expansion();
  if (opts.rectangles) return rectangles();
  if (opts.symbolic) return refinements();
  if (opts.query) return query_dag();
  return counts();
}
}  // namespace matsen::larch3::family_commands

namespace matsen::larch3 {
using namespace family_commands;
int topology_family_cli(int argc, char** argv, byte_sink output, byte_sink diagnostics) noexcept {
  if (argc == 3 && string_view{argv[2]} == "--help") return output.write(usage) && output.flush() ? 0 : 2;
  options opts{};
  if (argc < 2 || !opts.parse(argc, argv)) {
    (void)diagnostics.write(usage);
    return 2;
  }
  run job{opts};
  const auto started = clock_ns();
  const bool complete = job.start() && job.dispatch() && job.publish();
  const bool limited = job.work.stop != topology_bound_stop::none || job.err.code == errc::resource_limit;
  json_writer j{complete ? output : diagnostics};
  j.object()
      .field("complete", complete)
      .field("operation", argv[1])
      .field("work", job.work.used)
      .field("peak_bytes", job.receipt_peak > job.memory.peak() ? job.receipt_peak : job.memory.peak())
      .field("elapsed_ns", clock_ns() - started);
  if (!complete) {
    const auto stop = job.work.stop;
    const auto message = stop == topology_bound_stop::work_limit ? "work limit reached"
                         : stop == topology_bound_stop::deadline ? "time limit reached"
                         : job.err.message && *job.err.message   ? job.err.message
                                                                 : "topology calculation incomplete";
    j.field("error", message).field("offset", job.err.offset);
  }
  if (!j.end().finish_line()) return 2;
  return complete ? 0 : limited ? 3 : 2;
}

}  // namespace matsen::larch3
