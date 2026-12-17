#include "larch3_joint.hpp"
#include "larch3_root.hpp"
#include "larch3_root_sheaf.hpp"
#include "larch3_root_alias.hpp"
#include "larch3_joint_route.hpp"
#include "larch3_joint_rank.hpp"
#include "larch3_root_watch.hpp"
#include "larch3_root_access.hpp"
#include "larch3_root_novelty.hpp"
#include "larch3_joint_g4.hpp"
#include "larch3_quartet.hpp"
#include "larch3_joint_widen.hpp"
#include "larch3_joint_slots.hpp"
#include "larch3_joint_menu.hpp"
#include "larch3_joint_forecast.hpp"
#include "larch3_joint_construct.hpp"
#include "larch3_joint_alternatives.hpp"
#include "larch3_joint_tbr.hpp"
#include "larch3_joint_pair.hpp"
#include "larch3_joint_guidance.hpp"
#include "larch3_joint_profile.hpp"
#include "larch3_joint_proof.hpp"
#include "larch3_joint_condition.hpp"
#include "larch3_joint_recover.hpp"
#include "larch3_joint_request.hpp"
#include "larch3_joint_pricing.hpp"
#include "larch3_joint_snapshot.hpp"
#include "larch3_plateau_session.hpp"
#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_buffered_fd_sink.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/owned_object_array.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <errno.h>

namespace matsen::larch3::tbr {
static int cli(int argc, char** argv, ogi::io::byte_sink out, ogi::io::byte_sink diagnostics) noexcept {
  const auto bad = [&](const char* reason) noexcept {
    if (diagnostics.write("joint --tbr-donor: ") && diagnostics.write(reason) && diagnostics.write("\n"))
      (void)diagnostics.flush();
    return 2;
  };
  uint64_t width{}, units{}, bytes{}, ms{}, deadline{};
  const auto start = clock_ns();
  if (argc != 9 || !*argv[4] || !ogi::parse_decimal_u64(argv[5], width) ||
      !ogi::parse_decimal_u64(argv[6], units) || !ogi::parse_decimal_u64(argv[7], bytes) ||
      !ogi::parse_decimal_u64(argv[8], ms) || !units || !bytes || !ms || units == UINT64_MAX ||
      bytes == UINT64_MAX || !start || ms > UINT64_MAX / 1'000'000 ||
      !checked_add(start, ms * 1'000'000, deadline))
    return bad("expected TREE OUTPUT K WORK BYTES MILLIS");
  topology_bound_meter work{units};
  work.deadline_ns = deadline;
  memory_budget memory{bytes};
  error err{};
  report r{};
  const bool ok = propose(argv[3], argv[4], width, false, r, memory, work, err);
  if (!ok && err.code != errc::resource_limit && work.stop == topology_bound_stop::none)
    return bad(err.message);
  if (ok && !r.available) return bad("expected witness with at least two tips");
  const auto field = [&](const char* key, uint64_t value) noexcept {
    return out.write(key) && ogi::io::decimal_u64(out, value);
  };
  if (!out.write("tbr status=") || !out.write(ok ? "complete" : "limit") || !field(" literal=", r.literal) ||
      !field(" start=", r.start) || !field(" best=", r.best) || !field(" cuts=", r.cuts) ||
      !field(" expanded=", r.expanded) || !field(" pairs=", r.pairs) || !field(" evaluated=", r.evaluated) ||
      !field(" pruned=", r.pruned) || !field(" skipped=", r.skipped) || !field(" sites=", r.sites) ||
      !field(" messages=", r.messages) || !field(" refinements=", r.refinements) ||
      !field(" positions=", r.positions) || !field(" cut=", r.cut) || !field(" first=", r.first) ||
      !field(" second=", r.second) || !field(" both=", r.both) || !field(" work=", work.used) ||
      !field(" peak_bytes=", memory.peak()) || !field(" elapsed_ns=", clock_ns() - start) ||
      !out.write("\n") || !out.flush())
    return 2;
  return ok ? 0 : 2;
}

} // namespace matsen::larch3::tbr

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using io::json_writer;
using ogi::string_view;
using path = char[4096];
using routing::arm;
constexpr uint64_t mib = 1ULL << 20, second = 1'000'000'000;
constexpr size_t max_inputs = plateau_options::donor_capacity, max_rounds = 8;
constexpr size_t max_shared_rounds = 16;
// Each prior may contain both a literal Source and a different witness.
// Plus a cold restore, a chart and a checked literal per barrier, and
// separate request and recovery offers. Backing storage is charged up front.
// Each optional post-request publication may add a literal, a checked
// donor and a chart profile, and trigger another attainment recovery.
constexpr size_t profile_limit(size_t rounds, bool post_request) noexcept {
  const auto capacity = rounds > max_rounds ? rounds : max_rounds;
  return 16 + 6 * max_inputs + (post_request ? 25 : 19) * capacity;
}
// One generated literal plus the chart and writer witnesses per pass.
constexpr size_t max_construct_passes = 16;
constexpr size_t max_proofs = max_inputs + profile_limit(max_shared_rounds, true) + 6*max_construct_passes;
constexpr uint64_t profile_bytes = 128 * mib;

constexpr char usage[]{
    "usage: larch3 joint --source TREE.pb --out NEW_DIR [options]\n"
    "  larch3 joint --forecast FILE [--deeper] [--work N] [--bytes N]\n"
    "  larch3 joint --slot-signal SOURCE [DONORS ...] NEW\n"
    "  larch3 joint --portfolio-replay MODEL FEEDBACK CALLS [--bellman] [--insurance] [--joint-steering]\n"
    "  larch3 joint --portfolio MODEL ARRIVAL CALLS [--bellman] [--insurance] [--joint-steering] --shared-grammar ...\n"
    "                        joint steering uses portfolio2 proof and risk predictions on ties\n"
    "                        1..64 calls, limits per branch, status 0 on completion\n"
    "  --shared-grammar      keep an additive TREE/DAG owner across searches (minimum 2048 MiB)\n"
    "  --cursor TREE         start a producer on a grammar member (up to two)\n"
    "  --cursor-policy MODE  alternate (default), race by price, or gain by projected price\n"
    "  --cursor-model TOKEN  forecast after two two-job probes: v1,intercept,11 signed weights\n"
    "  --cursor-horizon TOKEN  forecast remaining gains with 4 pairs of 27 coefficients\n"
    "  --cursor-stop N       stop if both horizon gains are at most N millionths\n"
    "  --cursor-review N     renew the model decision every N subsequent slices\n"
    "  --cursor-plan BITS    choose position 0 or 1 for each round, overriding the default\n"
    "  larch3 joint --alternative-nni GRAMMAR WITNESS OUTPUT MODE SLACK K SOURCES SEED WORK BYTES MILLIS\n"
    "  larch3 joint --tbr-donor TREE OUTPUT K WORK BYTES MILLIS\n"
    "  --construct tbr       reattach both sides of a cut in the current witness\n"
    "  --tbr-positions K     alternatives per endpoint (default 32, zero for exhaustive)\n"
    "  --tbr-smaller         cap only the side with fewer attachment positions\n"
    "  --tbr-reuse           retain directed messages across TBR passes (64 MiB pool)\n"
    "  larch3 joint --construct-donor TREE POLICY OUTPUT WORK BYTES MILLIS\n"
    "  --coordinate-donors shared|complement|priced  coordinate or generate a pair of trees\n"
    "  --coordinate-work N   limit coordinated donor construction (default 500000000)\n"
    "  --construct POLICY    shared ordered, lookahead, wide, cross, direct, resolve, ordinary, refine or auto\n"
    "                        band, band-only, band-direct, band-uniform, window, larger, shift, neutral\n"
    "                        neutral allows one equal-price experimental offer per plateau\n"
    "  --construct alternatives   binary NNI across the current physical grammar\n"
    "  --nni-mode MODE       incumbent, ranked (default), aligned, random or all\n"
    "                        refine, refine-incumbent or refine-all to resolve fans\n"
    "  --nni-slack N         maximum alternative source excess (default 2)\n"
    "  --nni-positions N     exchanges transferred to each alternative (default 4)\n"
    "  --nni-sources N       physical binary derivation limit per pass (default 4096)\n"
    "  --construct-work N    cumulative proposal work (default 500000000)\n"
    "  --construct-passes N  consecutive strict admissions before search (1 to 16, default 1)\n"
    "  --construct-retain    attempt a proof before each constructive admission\n"
    "  --grammar-snapshot DIR restore a committed shared snapshot on the source basis\n"
    "  --grammar-combinations N  lifetime chart combination cap (up to 1000000)\n"
    "  --paths-after N|off|adaptive  place paths after 0..13 jobs, omit or reschedule\n"
    "  --slice-jobs N        interrupt a shared search slice after N jobs\n"
    "  --request-work N      work per named construction (default 100000000)\n"
    "  --contacts N          enable a bounded bundle search with 1 to 4 contacts\n"
    "  --bundle-trials N     price at most N layouts per request (default 16, maximum 4096)\n"
    "  --bundle-pricing MODE direct, bank or check (default bank)\n"
    "  --bundle-order MODE   signed (default), random, direct, exposure, pilot, contraction or spectral\n"
    "                        pilot, contraction and spectral require at least three contacts\n"
    "  --persistent-mib N    reserve N MiB for cross-request profiles (bank or check)\n"
    "  --root-work N         native root repair work per shared round (off by default)\n"
    "  --root-degree N       1 or 2 marks per chart response (default 2)\n"
    "  --root-contacts N     combine up to 1..4 marks (default 4)\n"
    "  --root-trials N       price 1..65536 forecast supports (default 512)\n"
    "  --root-combinations N partial package budget (default 1000000)\n"
    "  --root-expand N       second chart on seed contacts and 0..65536 neighbors\n"
    "  --root-order MODE     direct (default), random, contraction, spectral, residual or temporal\n"
    "  --route MODE          shared: auto, base, expand, wide, retain, uphill, exchange, rank, abstain,\n"
    "                        wait-wide, wait-exchange or discover\n"
    "  --route-work N        lifetime routing, producer and request allowance\n"
    "  --route-model TOKEN   optional schedule model (p1 for auto, r1 or r2 for rank)\n"
    "  --rank-gate TOKEN     buy r2 measurement only on a small cheap-model margin (g1)\n"
    "  --rank-watch          fixed schedules: reprice named contacts after one search slice\n"
    "  --rank-work N         first-fork conditional probe cap or standalone --root-repair diagnostic\n"
    "  --rank-panel K        maximum number of conditional voters (2..12, default 8)\n"
    "  --rank-hub MODE       choose the partner by votes (default) or interaction\n"
    "  --access-work N       per-stage optional chart work charged to --route-work\n"
    "  --access-panel K      tracked contacts (1..64, default 32)\n"
    "  --access-rounds N     observe the first N routed rounds (default all)\n"
    "  --access-request-only measure only after a named request (no new-contact comparison)\n"
    "  --access-screen       screen optional marks with per-root inside and outside costs\n"
    "  --access-singleton    price only up to one contact in screened request-only single repair\n"
    "  --access-incremental  same singleton prices, reuse exact subcharts across requests\n"
    "  --access-gate MODE    screened request-only single after exchange: novelty, transfer or loss\n"
    "  --access-explore PPM  sample declined access calls (1..1000000, default off)\n"
    "  --post-request MODE   try new singles (new), any single (single) or up to two (pair)\n"
    "  --proof-priority MODE changed, shuffle, obligation or obligation-shuffle (shared, guided)\n"
    "  --neutral-mode MODE   discover or standalone: slots, random, positive, parent or context\n"
    "  --neutral-panel K     voter and neutral contact limit (2..12, default 8)\n"
    "  --neutral-triples N   independent flat triple checks (0..64, default 4)\n"
    "  --neutral-rotate      also try other children in a slot before leaving its parent\n"
    "  --uphill N            propose a jointly improving bundle with a 1..N debit anchor\n"
    "  --uphill-work N       standalone --root-repair allowance (default 100000000)\n"
    "  --uphill-panel N      1..128 repriced contacts (default 32)\n"
    "  --uphill-source MODE  supports (default) or hash\n"
    "  --uphill-marks LIST   standalone explicit comma-separated contact IDs\n"
    "  --uphill-order MODE   best, sum, dedup (default), greedy, residual, shuffle or conditional\n"
    "  --uphill-close        jointly reprice up to three anchors sharing a partner\n"
    "  --uphill-trials N     select up to 1..8 anchors (default 3)\n"
    "  --retain-focus MODE   restrict history to direct ties, motion or flip\n"
    "  --retain-base TOKEN   current-only predictor for focused decisions\n"
    "  --retain N            attempt 1..8 neutral admissions (standalone --root-repair: 1)\n"
    "  --retain-batch N      attempts before each search slice, 1..8 (default 1)\n"
    "  --retain-work N       per-attempt work (default 100000000)\n"
    "  --retain-panel N      sample 1..128 stable contacts (default 32)\n"
    "  --retain-degree N     forced support degree 2 or 3 (default 3)\n"
    "  --retain-order MODE   direct, random, pair, triple (default), temporal or predictive\n"
    "  --retain-model TOKEN  predictive retention only: v1,intercept,28 signed weights\n"
    "  --retain-plan LIST    comma-separated overrides: - skip, * policy, or 0-based rank\n"
    "  --temporal            record advisory contact history and exact pair effects\n"
    "  --root-prefix-work N  observe a committed donor prefix before the final donor\n"
    "  --root-probes N       max explicit four-corner rows (default 256, 0 disables)\n"
    "  --root-gate MODE      shared expansion: expand, base, direction, temporal or predictive\n"
    "  --root-model TOKEN    predictive gate only: v1,intercept,28 signed weights\n"
    "  --root-expand-work N  second-pass cap within root work (default 1000000000)\n"
    "  --root-cold           rebuild the entire second chart as a control\n"
    "  --root-repair         standalone frozen root repair (default 60000000000 work)\n"
    "  --root-exchange       standalone unrestricted clade exchange comparator\n"
    "                        standalone exit 0 checked TREE, 3 capped, 2 error\n"
    "  --adaptive-profiles   use the persistent bank on repeated incumbents only\n"
    "  --preserve-clade      try compatible reattachments for an unforced omission (signed only)\n"
    "  --shape-work N        prove a shared rooted triple over disjoint blocks\n"
    "  --coverage-work N     certify binary grammar and complement (up to 12 leaves)\n"
    "  --prior-g4 DIR        replay a saved G4 proof on the same basis\n"
    "  --prior-quartet DIR   replay G4 shape plus the quartet.txt extension\n"
    "  larch3 joint --quartet DIR OUTPUT N|RANKS MODE WORK BYTES MILLIS\n"
    "                        4..7 tips or comma-separated ranks, modes single/plain/pressure/loose/mixed\n"
    "  larch3 joint --verify-quartet DIR CERTIFICATE WORK BYTES MILLIS\n"
    "  larch3 joint --widen SOURCE RECEIPT OUTPUT WIDTH GROUPS ROUNDS WORK BYTES MILLIS [WITNESS]\n"
    "  larch3 joint --widen-shapes SOURCE RECEIPT OUTPUT WIDTH GROUPS ROUNDS WORK BYTES MILLIS\n"
    "                        [WITNESS] [--panels TIPS COUNT]   price 4..7-tip rows in the same packing\n"
    "  --widen-counter also accepts [--bank-out PATH [--bank-in PATH]\n"
    "                        [--projections FILE LIMIT MODE]] [--converge] before --points FILE\n"
    "  larch3 joint --widen-conflicts ...   same arguments, add pair and triangle separation\n"
    "  larch3 joint --widen-counter ... --points FILE   target integer excess vectors\n"
    "  larch3 joint --verify-g4 DIR WORK BYTES MILLIS   replay one G4 receipt\n"
    "  --recovery-work N     work per score reconstruction method (default 2000000000)\n"
    "  --donor PATH          additional TREE or DAG (up to 6)\n"
    "  --prior DIR           replay source.pb, optional witness.pb and proof.txt (up to 6)\n"
    "  --seconds N           shared wall budget, including replay (default 300)\n"
    "  --memory-mib N        memory allowance per worker phase (default 4096, minimum 1024)\n"
    "  --rounds N            up to 16 shared or 8 ordinary rounds (default 2, 0 for proof only)\n"
    "  --search-seconds N    cap per search round (default 120, minimum 16)\n"
    "  --spr-seconds N       initial SPR allowance (default 0, otherwise at least 10)\n"
    "  --proof-work N        per automatic proof (default 12000000000)\n"
    "  --verify-work N       per independent verification (default 120000000000)\n"
    "  --proof-total-work N  across fresh automatic proofs including guidance (excludes G4)\n"
    "  --verify-total-work N across their replays (excludes priors and G4)\n"
    "  --proof-preflight     skip fresh proofs below a mandatory replay work floor\n"
    "  --proof-reserve       hold work for a final shared proof (requires both totals and rounds)\n"
    "  --proof-compact       use a sufficient unconditional cover for eligible shared proofs\n"
    "  --compact-proofs      omit independent v2 proof banks when a shared witness suffices\n"
    "  --proof-refresh       verify improved shared witnesses separately from lower discovery\n"
    "  --proof-discover      reinvest remaining shared work in lower proofs (refresh, both totals)\n"
    "  --proof-discover-ordinary  use the ordinary producer for discovery (control)\n"
    "  --proof-keep-guide    keep pre-compaction ranking hints (requires guided --proof-compact)\n"
    "  --proof-refresh-guide reprice structural hints on each new witness (guided --proof-refresh)\n"
    "  --proof-candidates N  extra distinct profiles for proof search (0 to 6, default 1)\n"
    "  --path-step N         publish at N path units, resume if gain below two\n"
    "  --online-regions      meter regional and exchange jobs under --online-work\n"
    "  --online-release      also rebalance profile and producer reserves between slices\n"
    "  --online-work N       partition one unguided shared epoch across native work meters\n"
    "  --final-proofs LIST   defer proof to the winner with online caps P/V[,P/V...]\n"
    "  --path-work N         per indexed repair pass (default 500000000)\n"
    "  --seed N              initial search seed (default 799403361)\n"
    "  --diverse-proofs      prioritize site distance over score on extra proofs\n"
    "  --unguided            disable site guidance and default distance tie-break\n"
    "  Exit status: 0 verified optimum, 3 bounded or unresolved, 2 invalid or failed.\n"};

uint64_t smaller(uint64_t a, uint64_t b) noexcept { return a < b ? a : b; }

struct proof_step {
  uint64_t production{}, verification{};
};

// Estimate the gain over the latest *published* chart. The horizon counts
// requested jobs. It makes no promise that a work cap will fund them all.
struct cursor_horizons {
  static constexpr size_t width = 27, count = 4;
  static constexpr uint64_t jobs[count]{2,4,6,12};
  static constexpr uint64_t scale = 1'000'000;
  int64_t weights[count*2*width]{};

  bool parse(const char* token) noexcept {
    // Bound the text too, including leading zeroes, for the settings record.
    return string_view{token}.size() <= 2+12*count*2*width &&
           root_detail::parse_coefficients(token,weights,count*2*width);
  }

  struct prediction {
    uint64_t probability{}, size{}, gain{};
  };

  prediction predict(size_t bin, size_t i, uint64_t total, const uint64_t* price,
                     const uint64_t* age, const plateau_probe* probe) const noexcept {
    const auto clip = [](uint64_t x) noexcept { return int64_t(smaller(x,scale)); };
    const auto excess = [&](uint64_t value) noexcept {
      return value >= total ? clip(value-total) : -clip(total-value);
    };
    int64_t x[width]{1,int64_t(i),clip(total),excess(price[i]),excess(price[1-i]),
                     clip(age[i]),clip(age[1-i])};
    // Own slice first, then the other. Each job contributes one five-tuple.
    for (size_t side=0; side<2; ++side)
      for (size_t j=0; j<2; ++j)
        for (size_t k=0; k<5; ++k)
          x[7+10*side+5*j+k] = clip(probe[i^side].values[k][j]);
    // Each dot product is bounded by 27 * 10^6 * 10^9. Widen before
    // multiplying two fixed-point outputs, then round down exactly once.
    const auto dot = [&](size_t head) noexcept {
      int64_t y{};
      for (size_t k=0; k<width; ++k) y += weights[(2*bin+head)*width+k] * x[k];
      return y > 0 ? uint64_t(y) : 0;
    };
    const auto p = smaller(scale,dot(0)), size = dot(1);
    return {p,size,uint64_t(__uint128_t{p}*size/scale)};
  }
};

struct settings {
  const char* source{};
  const char* out{};
  const char* donors[max_inputs]{};
  const char* cursors[2]{};
  size_t cursor_count{};
  const char* cursor_policy{};
  const char* cursor_plan{};
  const char* cursor_model{};
  const char* cursor_horizon{};
  cursor_horizons horizons{};
  uint64_t cursor_stop{UINT64_MAX};
  uint64_t cursor_review{};
  int64_t cursor_weights[12]{};

  // Predict terminal price on tail 0 minus terminal price on tail 1.
  // Clip after differencing so a large common price does not hide a small
  // difference. 11 * 10^6 * 10^9 plus the intercept fits signed 64 bits.
  int64_t tail_margin(const uint64_t* price, const plateau_probe* probe) const noexcept {
    if (probe[0].count != 2 || probe[1].count != 2) return 0;
    const auto diff = [](uint64_t a, uint64_t b) noexcept {
      return a > b ? int64_t(smaller(a-b,1'000'000)) : -int64_t(smaller(b-a,1'000'000));
    };
    auto score = cursor_weights[0] + cursor_weights[1]*diff(price[0], price[1]);
    for (size_t k=0; k<5; ++k)
      for (size_t j=0; j<2; ++j)
        score += cursor_weights[2+2*k+j]*diff(probe[0].values[k][j],probe[1].values[k][j]);
    return score;
  }

  size_t choose_cursor(size_t round, const uint64_t* price, const uint64_t* gain) const noexcept {
    if (!cursor_count) return SIZE_MAX;
    if (cursor_plan) return size_t(cursor_plan[round]-'0');
    if (round < cursor_count || string_view{cursor_policy} == "alternate") return round%cursor_count;
    // Predict one more slice from each position's most recent local
    // descent. A recombined chart score does not belong to either position.
    const bool project = string_view{cursor_policy} == "gain";
    const auto quote = [&](size_t i) noexcept {
      return !project ? price[i] : gain[i] < price[i] ? price[i]-gain[i] : 0;
    };
    return quote(1) < quote(0) ? 1 : 0;
  }
  const char* priors[max_inputs]{};
  bool prior_g4[max_inputs]{}, prior_quartet[max_inputs]{};
  size_t donor_count{}, prior_count{};
  uint64_t seconds{300}, memory{4096}, rounds{2}, search{120}, spr{};
  uint64_t proof_work{12'000'000'000}, verify_work{120'000'000'000}, candidates{1};
  uint64_t proof_total_work{UINT64_MAX}, verify_total_work{UINT64_MAX};
  const char* final_proofs{};
  proof_step steps[8]{};
  size_t step_count{};

  bool parse_steps() noexcept {
    if (!online_work || proof_refresh || proof_reserve || proof_preflight) return false;
    proof_work = verify_work = proof_total_work = verify_total_work = 0;
    const auto number = [](const char*& p, uint64_t& value, uint64_t& sum, uint64_t& peak) noexcept {
      const auto* begin = p;
      while ('0' <= *p && *p <= '9') ++p;
      const auto length = size_t(p-begin);
      if (!length || length > 12 || *begin == '0' ||
          !ogi::parse_decimal_u64(string_view{begin,length},value)) return false;
      sum += value; // at most eight fields of twelve digits per pool
      if (value > peak) peak = value;
      return true;
    };
    const auto* p = final_proofs;
    for (auto& step : steps) {
      if (!number(p,step.production,proof_total_work,proof_work) || *p++ != '/' ||
          !number(p,step.verification,verify_total_work,verify_work)) return false;
      ++step_count;
      if (!*p) return true;
      if (*p++ != ',') return false;
    }
    return false;
  }
  bool online_regions{}, online_release{};
  bool proof_discover{}, proof_discover_ordinary{}, proof_preflight{};
  bool proof_reserve{}, proof_compact{}, compact_proofs{}, proof_refresh{}, proof_keep_guide{}, proof_refresh_guide{};
  bool metered_proofs() const noexcept {
    return proof_total_work != UINT64_MAX || verify_total_work != UINT64_MAX || proof_preflight;
  }
  uint64_t path_work{500'000'000}, seed{799403361}, path_step{}, online_work{};
  // Reserve lifetime pools before opening the chart. These actual limits
  // also cover checkpoints that change the grammar after a failed job.
  uint64_t intake_limit() const noexcept { return online_work/6; }
  uint64_t producer_limit() const noexcept {
    return online_work - intake_limit() - online_work/12 - online_work/24 -
           online_work/48 - online_work/96 - proof_total_work - verify_total_work;
  }
  const char* restore{};
  const char* construct{};
  const char* nni_mode{};
  alternatives::options nni{};
  uint64_t tbr_positions{32};
  bool reconnect{}, tbr_smaller{}, tbr_reuse{};
  const char* coordinate{};
  uint64_t coordinate_work{500'000'000};
  uint64_t construct_work{500'000'000}, construct_passes{1};
  bool construct_retain{};
  uint64_t request_work{100'000'000}, recovery_work{2'000'000'000};
  const char* paths_position{};
  uint64_t paths_after{UINT64_MAX};
  bool adaptive_paths{};
  uint64_t combinations{1'000'000}, slice_jobs{UINT64_MAX};
  uint64_t contacts{}, trials{16}, shape_work{}, coverage_work{}, persistent_mib{};
  root_detail::limits repair{}, neutral{}, joint{};
  const char* retain_base{};
  const char* focus{};
  routing::menu menu{};
  const char* route{};
  const char* rank_hub{};
  const char* neutral_mode{};
  bool watch{}, access_screen{}, access_request_only{};
  bool access_singleton{}, access_incremental{};
  const char* access_gate{};
  uint64_t access_explore{};
  uint64_t access_work{}, access_panel{32}, access_rounds{};
  const char* post_request{};
  const char* priority_mode{};
  proof_priority priority{proof_priority::normal};
  root_detail::access_mode action{root_detail::access_mode::observe};
  const char* uphill_order{};
  const char* uphill_source{};
  const char* uphill_marks{};
  uint64_t mark_ids[128]{}, uphill_work{100'000'000};
  uint64_t retain{}, batch{1}, retain_work{100'000'000};
  const char* retain_order{};
  const char* retain_model{};
  const char* retain_plan{};
  uint64_t rank[max_rounds]{};
  bool skip[max_rounds]{};

  bool producer_options() noexcept {
    if (!routing::parse(menu, route)) return false;
    if (access_work) {
      if (!route || access_work == UINT64_MAX || !access_panel ||
          access_panel > root_detail::access_panel_limit || access_rounds > rounds) return false;
      if (!access_rounds) access_rounds = rounds;
    } else if (post_request || access_screen || access_request_only) return false;
    if (post_request) {
      if (unguided) return false;
      using mode = root_detail::access_mode;
      const string_view m{post_request};
      if (m == "new") action = mode::new_single;
      else if (m == "single") action = mode::single;
      else if (m == "pair") action = mode::pair;
      else return false;
    }
    if (access_request_only && (unguided || action == root_detail::access_mode::new_single))
      return false;
    if (access_singleton && (access_gate || !access_request_only || !access_screen ||
                             action != root_detail::access_mode::single)) return false;
    if (access_gate) {
      const string_view m{access_gate};
      if (menu.policy != arm::exchange || !access_request_only || !access_screen ||
          action != root_detail::access_mode::single || (m != "novelty" && m != "transfer" && m != "loss"))
        return false;
    }
    if (priority_mode) {
      if (!shared || unguided) return false;
      const string_view m{priority_mode};
      if (m == "changed") priority = proof_priority::changed;
      else if (m == "shuffle") priority = proof_priority::shuffle;
      else if (m == "obligation") priority = proof_priority::obligation;
      else if (m == "obligation-shuffle") priority = proof_priority::obligation_shuffle;
      else return false;
    }
    if (watch && (!route || !menu.rank_work || menu.policy == arm::rank || rounds < 2)) return false;
    if (neutral_mode) {
      auto& c = repair.neutral;
      using mode = root_detail::neutral_mode;
      const string_view m{neutral_mode};
      if (m == "slots") c.mode = mode::slots;
      else if (m == "context") c.mode = mode::context;
      else if (m == "parent") c.mode = mode::parent;
      else if (m == "random") c.mode = mode::random;
      else if (m == "positive") c.mode = mode::positive;
      else return false;
      if ((!repair_only && menu.policy != arm::discover) || repair.expand || repair.temporal ||
          repair.degree != 2 || repair.contacts != 4 || menu.rank_work || retain || joint.uphill.debit ||
          c.panel < 2 || c.panel > 12 || c.triples > 64 || (c.rotate && !c.triples)) return false;
    } else if (menu.policy == arm::discover || repair.neutral.rotate) return false;
    if (rank_hub) {
      if (!menu.rank_work) return false;
      if (string_view{rank_hub} == "interaction") menu.interaction = true;
      else if (string_view{rank_hub} != "votes") return false;
    }
    if (menu.rank_work && (menu.rank_work == UINT64_MAX || menu.panel < 2 || menu.panel > 12 ||
        (!route && (!repair_only || root_work || retain || joint.uphill.debit || repair.temporal))))
      return false;
    const auto selected = menu.policy;
    const bool automatic = selected == arm::automatic;
    if (route && (!shared || !rounds || root_work || repair.temporal || repair.expand ||
                  root_order || repair.cold || gate || token || prefix_work)) return false;
    if (automatic && !retain) retain = 1;
    auto& u = joint.uphill;
    if (automatic && !u.debit) u.debit = 1;
    if ((route && !automatic && (selected == arm::retain) != (retain != 0)) ||
        (route && !automatic && (selected == arm::uphill) != (u.debit != 0))) return false;
    if (!u.debit) return !u.close && !uphill_order && !uphill_marks && !uphill_source;
    if ((!route && (!repair_only || root_work || repair.temporal || retain)) ||
        u.debit > 65535 || !u.trials || u.trials > 8 || !joint.panel || joint.panel > 128 ||
        !uphill_work || uphill_work == UINT64_MAX) return false;
    joint.forced = true;
    joint.seed = seed;
    joint.work_limit = uphill_work;
    using mode = root_detail::uphill_order;
    if (uphill_order) {
      const string_view order{uphill_order};
      if (order == "best") u.order = mode::best;
      else if (order == "conditional") u.order = mode::conditional;
      else if (order == "sum") u.order = mode::sum;
      else if (order == "greedy") u.order = mode::greedy;
      else if (order == "residual") u.order = mode::residual;
      else if (order == "shuffle") u.order = mode::shuffle;
      else if (order != "dedup") return false;
    }
    if (uphill_source) {
      if (string_view{uphill_source} == "hash") joint.seed_panel = false;
      else if (string_view{uphill_source} != "supports") return false;
    }
    if (uphill_marks) {
      if (route || uphill_source) return false;
      joint.explicit_marks = mark_ids;
      joint.seed_panel = false;
      const auto* cursor = uphill_marks;
      for (;;) {
        const auto* begin = cursor;
        while (*cursor && *cursor != ',') ++cursor;
        const string_view field{begin, static_cast<size_t>(cursor-begin)};
        uint64_t id{};
        if (joint.mark_count == joint.panel || !ogi::parse_decimal_u64(field, id) || id == UINT64_MAX)
          return false;
        for (size_t j = 0; j < joint.mark_count; ++j) if (mark_ids[j] == id) return false;
        mark_ids[joint.mark_count++] = id;
        if (!*cursor) break;
        ++cursor;
      }
    }
    return true;
  }

  bool retention_options() noexcept {
    if (!retain) return !focus && !retain_base && !retain_order && !retain_model && !retain_plan;
    if (retain > max_rounds || !batch || batch > max_rounds || !retain_work || retain_work == UINT64_MAX ||
        !neutral.panel || neutral.panel > 128 || neutral.force_degree < 2 || neutral.force_degree > 3 ||
        (!shared && !repair_only) || (shared && !rounds) ||
        (repair_only && (retain != 1 || batch != 1 || root_work || repair.temporal))) return false;
    neutral.forced = true;
    neutral.seed = seed;
    neutral.work_limit = retain_work;
    using mode = root_detail::retain_order;
    if (retain_order) {
      const string_view name{retain_order};
      if (name == "direct") neutral.retention = mode::direct;
      else if (name == "random") neutral.retention = mode::random;
      else if (name == "pair") neutral.retention = mode::pair;
      else if (name == "temporal") neutral.retention = mode::temporal;
      else if (name == "predictive") neutral.retention = mode::predictive;
      else if (name != "triple") return false;
    }
    if ((neutral.retention == mode::predictive) != (retain_model != nullptr) ||
        (retain_model && !root_detail::parse_model(retain_model, neutral.model))) return false;
    if (focus || retain_base) {
      if (!focus || !retain_base || neutral.retention != mode::predictive ||
          !root_detail::parse_model(retain_base, neutral.base) || !root_detail::direct_model(neutral.base))
        return false;
      using f = root_detail::retain_focus;
      if (string_view{focus} == "ties") neutral.focus = f::ties;
      else if (string_view{focus} == "motion") neutral.focus = f::motion;
      else if (string_view{focus} == "flip") neutral.focus = f::flip;
      else return false;
    }
    for (auto& index : rank) index = root_detail::none;
    const char* cursor = retain_plan;
    for (size_t i = 0; cursor; ++i) {
      if (i >= retain || !*cursor) return false;
      const auto* begin = cursor;
      while (*cursor && *cursor != ',') ++cursor;
      const string_view field{begin, static_cast<size_t>(cursor-begin)};
      if (field == "-") skip[i] = true;
      else if (field != "*" && (!ogi::parse_decimal_u64(field, rank[i]) || rank[i] == root_detail::none))
        return false;
      cursor = *cursor ? cursor+1 : nullptr;
    }
    return true;
  }
  root_detail::limits retention_limits(size_t i) const noexcept {
    auto cap = neutral;
    cap.skip = skip[i];
    cap.pick = rank[i];
    return cap;
  }
  uint64_t root_work{}, prefix_work{};
  bool repair_only{}, exchange_only{};
  const char* root_order{};
  const char* gate{};
  const char* token{};
  const char* pricing{};
  const char* order{};
  bool unguided{}, diverse{}, shared{}, preserve{}, adaptive{};

  // Both residents outlive the grammar writer's individual search slices.
  uint64_t phase_mib() const noexcept {
    return memory - profile_bytes/mib - persistent_mib - (tbr_reuse ? tbr::bank_mib : 0);
  }

  bool parse(int argc, char** argv) noexcept {
    struct option { const char* name; uint64_t& value; bool seen{}; };
    option options[]{{"--seconds", seconds}, {"--memory-mib", memory}, {"--rounds", rounds},
                     {"--search-seconds", search}, {"--spr-seconds", spr}, {"--proof-work", proof_work},
                     {"--verify-work", verify_work}, {"--proof-candidates", candidates},
                     {"--proof-total-work", proof_total_work}, {"--verify-total-work", verify_total_work},
                     {"--coordinate-work", coordinate_work},
                     {"--construct-work", construct_work}, {"--construct-passes", construct_passes},
                     {"--nni-slack", nni.slack}, {"--nni-positions", nni.positions},
                     {"--nni-sources", nni.sources}, {"--tbr-positions", tbr_positions},
                     {"--path-work", path_work}, {"--seed", seed},
                     {"--path-step", path_step}, {"--online-work", online_work},
                     {"--grammar-combinations", combinations}, {"--slice-jobs", slice_jobs},
                     {"--request-work", request_work}, {"--recovery-work", recovery_work},
                     {"--contacts", contacts}, {"--bundle-trials", trials},
                     {"--persistent-mib", persistent_mib}, {"--root-work", root_work},
                     {"--access-work", access_work}, {"--access-panel", access_panel},
                     {"--access-rounds", access_rounds},
                     {"--access-explore", access_explore},
                     {"--rank-work", menu.rank_work}, {"--rank-panel", menu.panel},
                     {"--neutral-panel", repair.neutral.panel}, {"--neutral-triples", repair.neutral.triples},
                     {"--route-work", menu.budget}, {"--uphill", joint.uphill.debit},
                     {"--uphill-work", uphill_work}, {"--uphill-panel", joint.panel},
                     {"--uphill-trials", joint.uphill.trials},
                     {"--retain", retain}, {"--retain-batch", batch}, {"--retain-work", retain_work},
                     {"--retain-degree", neutral.force_degree}, {"--retain-panel", neutral.panel},
                     {"--root-expand", repair.additions}, {"--root-expand-work", repair.expansion_work},
                     {"--root-probes", repair.probes}, {"--root-prefix-work", prefix_work},
                     {"--root-degree", repair.degree}, {"--root-contacts", repair.contacts},
                     {"--root-trials", repair.trials}, {"--root-combinations", repair.combinations},
                     {"--shape-work", shape_work}, {"--coverage-work", coverage_work}};
    for (int i = 2; i < argc; ++i) {
      string_view opt{argv[i]};
      if (opt == "--proof-reserve" && !proof_reserve) { proof_reserve = true; continue; }
      if (opt == "--online-regions" && !online_regions) { online_regions = true; continue; }
      if (opt == "--online-release" && !online_release) { online_release = true; continue; }
      if (opt == "--tbr-smaller" && !tbr_smaller) { tbr_smaller = true; continue; }
      if (opt == "--tbr-reuse" && !tbr_reuse) { tbr_reuse = true; continue; }
      if (opt == "--proof-preflight" && !proof_preflight) { proof_preflight = true; continue; }
      if (opt == "--proof-compact" && !proof_compact) { proof_compact = true; continue; }
      if (opt == "--compact-proofs" && !compact_proofs) { compact_proofs = true; continue; }
      if (opt == "--proof-refresh" && !proof_refresh) { proof_refresh = true; continue; }
      if (opt == "--proof-discover" && !proof_discover) { proof_discover = true; continue; }
      if (opt == "--proof-discover-ordinary" && !proof_discover_ordinary) { proof_discover_ordinary = true; continue; }
      if (opt == "--proof-keep-guide" && !proof_keep_guide) { proof_keep_guide = true; continue; }
      if (opt == "--proof-refresh-guide" && !proof_refresh_guide) { proof_refresh_guide = true; continue; }
      if (opt == "--access-screen" && !access_screen) { access_screen = true; continue; }
      if ((opt == "--access-singleton" || opt == "--access-incremental") && !access_singleton) {
        access_singleton = true;
        access_incremental = opt == "--access-incremental";
        continue;
      }
      if (opt == "--access-request-only" && !access_request_only) { access_request_only = true; continue; }
      if (opt == "--rank-watch" && !watch) { watch = true; continue; }
      if (opt == "--neutral-rotate" && !repair.neutral.rotate) { repair.neutral.rotate = true; continue; }
      if (opt == "--uphill-close" && !joint.uphill.close) { joint.uphill.close = true; continue; }
      if (opt == "--root-cold" && !repair.cold) { repair.cold = true; continue; }
      if (opt == "--temporal" && !repair.temporal) { repair.temporal = true; continue; }
      if (opt == "--root-repair" && !repair_only) { repair_only = true; continue; }
      if (opt == "--root-exchange" && !exchange_only) { exchange_only = true; continue; }
      if (opt == "--shared-grammar" && !shared) { shared = true; continue; }
      if (opt == "--construct-retain" && !construct_retain) { construct_retain = true; continue; }
      if (opt == "--adaptive-profiles" && !adaptive) { adaptive = true; continue; }
      if (opt == "--preserve-clade" && !preserve) { preserve = true; continue; }
      if (opt == "--unguided" && !unguided) { unguided = true; continue; }
      if (opt == "--diverse-proofs" && !diverse) { diverse = true; continue; }
      if (++i == argc || !*argv[i]) return false;
      const auto* arg = argv[i];
      if (opt == "--source" && !source) source = arg;
      else if (opt == "--paths-after" && !paths_position) paths_position = arg;
      else if (opt == "--coordinate-donors" && !coordinate) coordinate = arg;
      else if (opt == "--construct" && !construct) construct = arg;
      else if (opt == "--nni-mode" && !nni_mode) nni_mode = arg;
      else if (opt == "--grammar-snapshot" && !restore) restore = arg;
      else if (opt == "--out" && !out) out = arg;
      else if (opt == "--bundle-pricing" && !pricing) pricing = arg;
      else if (opt == "--route" && !route) route = arg;
      else if (opt == "--post-request" && !post_request) post_request = arg;
      else if (opt == "--access-gate" && !access_gate) access_gate = arg;
      else if (opt == "--proof-priority" && !priority_mode) priority_mode = arg;
      else if (opt == "--rank-hub" && !rank_hub) rank_hub = arg;
      else if (opt == "--rank-gate" && !menu.gate) menu.gate = arg;
      else if (opt == "--neutral-mode" && !neutral_mode) neutral_mode = arg;
      else if (opt == "--route-model" && !menu.token) menu.token = arg;
      else if (opt == "--uphill-source" && !uphill_source) uphill_source = arg;
      else if (opt == "--uphill-marks" && !uphill_marks) uphill_marks = arg;
      else if (opt == "--uphill-order" && !uphill_order) uphill_order = arg;
      else if (opt == "--retain-focus" && !focus) focus = arg;
      else if (opt == "--retain-base" && !retain_base) retain_base = arg;
      else if (opt == "--retain-order" && !retain_order) retain_order = arg;
      else if (opt == "--retain-model" && !retain_model) retain_model = arg;
      else if (opt == "--retain-plan" && !retain_plan) retain_plan = arg;
      else if (opt == "--root-order" && !root_order) root_order = arg;
      else if (opt == "--root-gate" && !gate) gate = arg;
      else if (opt == "--root-model" && !token) token = arg;
      else if (opt == "--bundle-order" && !order) order = arg;
      else if ((opt == "--prior-g4" || opt == "--prior-quartet") && prior_count < max_inputs) {
        prior_quartet[prior_count] = opt == "--prior-quartet";
        prior_g4[prior_count] = true;
        priors[prior_count++] = arg;
      }
      else if (opt == "--donor" && donor_count < max_inputs) donors[donor_count++] = arg;
      else if (opt == "--cursor" && cursor_count < 2) cursors[cursor_count++] = arg;
      else if (opt == "--cursor-policy" && !cursor_policy && !cursor_plan) cursor_policy = arg;
      else if (opt == "--cursor-plan" && !cursor_policy && !cursor_plan) cursor_plan = arg;
      else if (opt == "--cursor-model" && !cursor_model) cursor_model = arg;
      else if (opt == "--cursor-horizon" && !cursor_horizon) cursor_horizon = arg;
      else if (opt == "--cursor-stop" && cursor_stop == UINT64_MAX) {
        if (!ogi::parse_decimal_u64(arg,cursor_stop) || cursor_stop > 1'000'000'000'000'000'000ULL) return false;
      }
      else if (opt == "--cursor-review" && !cursor_review) {
        if (!ogi::parse_decimal_u64(arg,cursor_review) || !cursor_review) return false;
      }
      else if (opt == "--final-proofs" && !final_proofs) final_proofs = arg;
      else if (opt == "--prior" && prior_count < max_inputs) priors[prior_count++] = arg;
      else {
        bool set{};
        for (auto& o : options) if (opt == o.name && !o.seen) {
          if (!ogi::parse_decimal_u64(arg, o.value)) return false;
          set = o.seen = true;
        }
        if (!set) return false;
      }
    }
    const bool standalone = repair_only || exchange_only;
    if (cursor_count && (!shared || !rounds || standalone || spr)) return false;
    if (cursor_review && ((!cursor_model && !cursor_horizon) || rounds <= 3 || cursor_review >= rounds-2))
      return false;
    if (cursor_stop != UINT64_MAX && !cursor_horizon) return false;
    if (cursor_horizon) {
      if (cursor_plan || cursor_policy || cursor_model || cursor_count != 2 || rounds < 3 || slice_jobs != 2 ||
          !horizons.parse(cursor_horizon)) return false;
      cursor_policy = "horizon";
    } else if (cursor_model) {
      if (cursor_plan || cursor_policy || cursor_count != 2 || rounds < 3 || slice_jobs != 2 ||
          !root_detail::parse_coefficients(cursor_model, cursor_weights, 12)) return false;
      cursor_policy = "forecast";
    } else if (cursor_plan) {
      if (cursor_count != 2 || string_view{cursor_plan}.size() != rounds) return false;
      for (size_t j=0; j<rounds; ++j)
        if (cursor_plan[j]!='0' && cursor_plan[j]!='1') return false;
      cursor_policy = "plan";
    } else if (cursor_policy) {
      const string_view mode{cursor_policy};
      if (!cursor_count || (mode != "alternate" && (cursor_count != 2 ||
          (mode != "race" && mode != "gain")))) return false;
    } else cursor_policy = "alternate";
    if (standalone && proof_preflight) return false;
    if (coordinate) {
      if (!shared || standalone || !coordinate_work || coordinate_work == UINT64_MAX) return false;
      const string_view mode{coordinate};
      if (mode == "complement" || mode == "priced") {
        if (donor_count > 1 || (!donor_count && !source)) return false;
        if (!donor_count) donors[0] = source;
        donor_count = 2;
      } else if (mode != "shared" || donor_count != 2) return false;
    }
    for (const auto& o : options) {
      if (!o.seen) continue;
      if (&o.value == &coordinate_work && !coordinate) return false;
      if (&o.value == &path_step && (!shared || !rounds || !path_step || path_step >= path_work ||
          (paths_position && string_view{paths_position} == "off"))) return false;
      if (&o.value == &online_work && (online_work < 96 || online_work > 120'000'000'000)) return false;
    }
    if (online_release) online_regions = true;
    if (online_regions && !online_work) return false;
    if (final_proofs) {
      // The list defines both per-attempt and total allowances. Reject
      // conflicting limits rather than silently discarding either budget.
      for (const auto& o : options)
        if (o.seen && (&o.value == &proof_work || &o.value == &verify_work ||
            &o.value == &proof_total_work || &o.value == &verify_total_work)) return false;
      if (!parse_steps()) return false;
    }
    reconnect = construct && string_view{construct} == "tbr";
    if (online_work) {
      // Donors and proof-only epochs draw from the same intake reserve.
      if (!shared || ((!rounds || donor_count) && !online_release) || !unguided || standalone || prior_count ||
          (construct && !reconnect) ||
          spr || shape_work || coverage_work || retain || route || access_work || root_work ||
          joint.uphill.debit || menu.rank_work || contacts || proof_discover) return false;
      for (const auto& o : options) if (o.seen && &o.value == &candidates && candidates) return false;
      candidates = 0;
      if (proof_total_work == UINT64_MAX) proof_total_work = online_work / 16;
      if (verify_total_work == UINT64_MAX) verify_total_work = online_work / 8;
      if (proof_total_work > online_work/2 || verify_total_work > online_work/2 - proof_total_work) return false;
    }
    adaptive_paths = paths_position && string_view{paths_position} == "adaptive";
    if (paths_position && (!shared || !rounds || (!adaptive_paths && string_view{paths_position} != "off" &&
        (!ogi::parse_decimal_u64(paths_position, paths_after) || paths_after > 13)))) return false;
    const bool across = construct && string_view{construct} == "alternatives";
    if (across) {
      if (!nni_mode) nni_mode = "ranked";
      if (!alternatives::parse_mode(nni_mode,nni) || !nni.positions || !nni.sources) return false;
      nni.seed = seed;
    } else {
      if (nni_mode) return false;
      for (const auto& o : options)
        if (o.seen && (&o.value == &nni.slack || &o.value == &nni.positions || &o.value == &nni.sources))
          return false;
    }
    if ((tbr_smaller || tbr_reuse) && !reconnect) return false;
    for (const auto& o : options)
      if (o.seen && &o.value == &tbr_positions && !reconnect) return false;
    if (construct && (!shared || (!across && !reconnect && !constructive::valid(construct)) || !construct_work ||
                      construct_work == UINT64_MAX || !construct_passes ||
                      construct_passes > max_construct_passes)) return false;
    if (construct_retain && (!construct || final_proofs)) return false;
    for (const auto& o : options)
      if (o.seen && !construct && (&o.value == &construct_work || &o.value == &construct_passes)) return false;
    if (((proof_compact || compact_proofs || proof_refresh) && !shared) || (proof_compact && compact_proofs) ||
        (proof_keep_guide && (!proof_compact || unguided)) ||
        (proof_refresh_guide && (!proof_refresh || unguided))) return false;
    if ((proof_discover_ordinary && !proof_discover) ||
        (proof_discover && (!proof_refresh || proof_total_work == UINT64_MAX ||
                            verify_total_work == UINT64_MAX))) return false;
    if (proof_reserve && (!shared || !rounds || proof_total_work == UINT64_MAX ||
                          verify_total_work == UINT64_MAX)) return false;
    for (const auto& o : options) if (&o.value == &repair.additions) repair.expand = o.seen;
    if ((!repair.expand && (repair.cold || root_order)) ||
        (repair.expand && (repair.contacts < 2 || repair.additions > 65536 ||
                          !repair.expansion_work || repair.expansion_work == UINT64_MAX))) return false;
    repair.seed = seed;
    for (const auto& o : options) {
      if (!o.seen) continue;
      if ((&o.value == &proof_total_work || &o.value == &verify_total_work) &&
          (!o.value || o.value == UINT64_MAX)) return false;
      if (&o.value == &access_explore && (!access_gate || !o.value || o.value > 1'000'000)) return false;
      if ((&o.value == &access_work || &o.value == &access_panel || &o.value == &access_rounds) &&
          (!access_work || !o.value)) return false;
      if (((&o.value == &menu.rank_work || &o.value == &menu.panel) && !menu.rank_work) ||
          (&o.value == &menu.budget && !route) ||
          ((&o.value == &joint.uphill.debit || &o.value == &retain) && !o.value) ||
          (route && (&o.value == &uphill_work || &o.value == &retain_work || &o.value == &root_work)))
        return false;
    }
    if (!producer_options() || !retention_options()) return false;
    if (repair.temporal && !(repair_only || (shared && root_work))) return false;
    if (gate) {
      if (!repair.temporal || !repair.expand || !shared) return false;
      const string_view mode{gate};
      if (mode == "base") repair.gate = root_detail::gate_policy::base;
      else if (mode == "direction") repair.gate = root_detail::gate_policy::direction;
      else if (mode == "temporal") repair.gate = root_detail::gate_policy::temporal;
      else if (mode == "predictive") repair.gate = root_detail::gate_policy::predictive;
      else if (mode != "expand") return false;
    }
    if ((repair.gate == root_detail::gate_policy::predictive) != (token != nullptr) ||
        (token && !root_detail::parse_model(token, repair.model))) return false;
    if (root_order) {
      const string_view method{root_order};
      if (method == "random") repair.order = root_detail::expansion_order::random;
      else if (method == "contraction") repair.order = root_detail::expansion_order::contraction;
      else if (method == "spectral") repair.order = root_detail::expansion_order::spectral;
      else if (method == "residual") repair.order = root_detail::expansion_order::residual;
      else if (method == "temporal" && repair.temporal) repair.order = root_detail::expansion_order::temporal;
      else if (method != "direct") return false;
    }
    if (standalone && (shared || (repair_only && exchange_only) || restore || prior_count ||
                       unguided || diverse || adaptive || preserve || pricing || order)) return false;
    if (!repair.degree || repair.degree > 2 || !repair.contacts || repair.contacts > 4 ||
        !repair.trials || repair.trials > 65536 || !repair.combinations ||
        repair.combinations == UINT64_MAX) return false;
    if (contacts > 4 || !trials || trials > 4096 || shape_work == UINT64_MAX ||
        coverage_work == UINT64_MAX || (contacts && unguided) || (!contacts && (order || pricing)))
      return false;
    for (const auto& o : options) {
      if (!o.seen) continue;
      if (&o.value == &repair.expansion_work && !repair.expand) return false;
      const bool discovery = &o.value == &repair.neutral.panel || &o.value == &repair.neutral.triples;
      if (discovery && !neutral_mode) return false;
      if (neutral_mode && (&o.value == &repair.trials || &o.value == &repair.combinations)) return false;
      if (&o.value == &repair.probes && (!repair.temporal || o.value > 65536)) return false;
      if (&o.value == &prefix_work && (!repair.temporal || !shared || !rounds || donor_count < 2 ||
                                     !prefix_work || prefix_work == UINT64_MAX)) return false;
      const bool tuning = &o.value == &repair.probes || &o.value == &repair.additions || &o.value == &repair.expansion_work ||
                          &o.value == &repair.degree || &o.value == &repair.contacts ||
                          &o.value == &repair.trials || &o.value == &repair.combinations;
      const bool retention = &o.value == &retain || &o.value == &batch || &o.value == &retain_work ||
                             &o.value == &neutral.force_degree || &o.value == &neutral.panel;
      const bool uphill = &o.value == &joint.uphill.debit || &o.value == &joint.uphill.trials ||
                          &o.value == &uphill_work || &o.value == &joint.panel;
      if ((uphill && !joint.uphill.debit) || (retention && !retain) ||
          (tuning && (retain || joint.uphill.debit || menu.rank_work) && standalone)) return false;
      if (tuning && !(repair_only || (shared && root_work))) return false;
      if (&o.value == &root_work && ((!standalone && !shared) || !root_work || root_work == UINT64_MAX))
        return false;
      if (standalone && &o.value != &menu.rank_work && &o.value != &menu.panel && !discovery &&
          !tuning && !retention && !uphill &&
          !((repair.expand || retain || joint.uphill.debit || neutral_mode) && &o.value == &seed) &&
          &o.value != &seconds && &o.value != &memory && &o.value != &root_work)
        return false;
      if (&o.value == &trials && !contacts) return false;
      if (&o.value == &persistent_mib && (!o.value || !contacts || o.value > memory ||
          memory - o.value < 1024 + profile_bytes/mib)) return false;
      if ((&o.value == &shape_work || &o.value == &coverage_work || &o.value == &contacts) &&
          (!o.value || !shared)) return false;
    }
    if (standalone && !retain && !joint.uphill.debit && !menu.rank_work && !root_work) root_work = repair.work_limit;
    if (!order) order = "signed";
    if (!pricing) pricing = "bank";
    const string_view rank{order}, price{pricing};
    if (preserve && (!contacts || rank != "signed")) return false;
    const bool pilot = rank == "pilot" || rank == "spectral" || rank == "contraction";
    if ((pilot && contacts < 3) || (persistent_mib && price == "direct") || (adaptive && !persistent_mib) ||
        (!pilot && rank != "signed" && rank != "random" && rank != "direct" && rank != "exposure") ||
        (price != "direct" && price != "bank" && price != "check")) return false;
    if (!shared) {
      for (size_t i = 0; i < prior_count; ++i) if (prior_g4[i]) return false;
      if (restore) return false;
      for (const auto& o : options)
        if (o.seen && (&o.value == &request_work || &o.value == &recovery_work ||
                       &o.value == &combinations || &o.value == &slice_jobs)) return false;
    }
    return (!shared || memory >= 2048) && combinations && combinations <= 1'000'000 && slice_jobs &&
           request_work && request_work != UINT64_MAX && recovery_work && recovery_work != UINT64_MAX &&
           source && out && seconds && seconds <= UINT64_MAX / second &&
           memory >= 1024 && memory < UINT64_MAX / mib && rounds <= (shared ? max_shared_rounds : max_rounds) &&
           search >= 16 && search <= UINT64_MAX / second && (!spr || (spr >= 10 && spr < search-15)) &&
           candidates <= max_inputs && proof_work && proof_work != UINT64_MAX &&
           verify_work && verify_work != UINT64_MAX && path_work && path_work != UINT64_MAX;
  }
};

bool join(path& dest, const char* dir, const char* leaf, error& err) noexcept {
  const string_view parts[]{dir, "/", leaf};
  return bool(ogi::try_build_c_string(dest, sizeof(dest), parts, 3)) ||
         fail(err, errc::overflow, 0, "joint path too long");
}

struct label {
  char name[32]{};
  label(const char* prefix, size_t index, const char* suffix = "") noexcept {
    char text[20];
    const auto n = ogi::try_format_decimal_u64_padded(text, sizeof(text), index, 6);
    if (!n) ogi::trap();
    const string_view parts[]{prefix, {text, *n}, suffix};
    if (!ogi::try_build_c_string(name, sizeof(name), parts, 3)) ogi::trap();
  }
};

bool copy_input(const char* input, const char* dest, error& err) noexcept {
  io::readonly_file_status info{};
  if (io::inspect_path(input, info) || !info.regular || info.negative_size || !info.bytes || info.bytes > 512*mib)
    return fail(err, errc::io, 0, "joint search needs nonempty regular inputs up to 512 MiB");
  path tmp{};
  const string_view parts[]{dest, ".XXXXXX"};
  uint8_t bytes[64 * 1024];
  io::prepared_output file{};
  return (ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) &&
          !file.copy_temporary_from_path(dest, tmp, input, info.bytes, {bytes, sizeof(bytes)}, 0600) &&
          !file.publish_no_replace()) || fail(err, errc::io, 0, "could not freeze a joint input");
}

bool same(const ogi::sha256_digest& a, const ogi::sha256_digest& b) noexcept {
  for (size_t i = 0; i < sizeof(a.bytes); ++i) if (a.bytes[i] != b.bytes[i]) return false;
  return true;
}

void digest(json_writer& j, const char* key, const ogi::sha256_digest& d) noexcept {
  constexpr char hex[] = "0123456789abcdef";
  char text[64];
  for (size_t i = 0; i < sizeof(d.bytes); ++i) {
    text[2*i] = hex[d.bytes[i] >> 4];
    text[2*i+1] = hex[d.bytes[i] & 15];
  }
  j.key(key).string({text, sizeof(text)});
}

void optional(json_writer& j, const char* key, bool have, uint64_t value) noexcept {
  j.key(key);
  if (have) j.number(value);
  else j.null();
}

void root_fields(json_writer& j, const root_detail::result& r, const root_detail::limits& cap) noexcept {
  j.field("verified", r.verified).field("stop", r.stop);
  optional(j, "total", r.verified, r.total);
  optional(j, "ua", r.verified, r.ua);
  optional(j, "baseline", r.baseline != root_detail::none, r.baseline);
  optional(j, "baseline_row", r.baseline_row != root_detail::none, r.baseline_row);
  optional(j, "exact_row", r.exact_row != root_detail::none, r.exact_row);
  optional(j, "winner", r.winner != root_detail::none, r.winner);
  j.field("work", r.work).field("products", r.products).field("rows", r.rows)
    .field("width", r.width).field("peak_bytes", r.peak_bytes).field("partitions", r.partitions)
    .field("roots", r.roots).field("marks", r.marks).field("actions", r.actions)
    .field("combinations", r.combinations).field("forecasts", r.forecasts)
    .field("priced", r.priced).field("rejected", r.rejected).field("truncated", r.truncated)
    .field("grammar_work", r.grammar_work).field("chart_work", r.chart_work)
    .field("discovery_work", r.discovery_work).field("repair_work", r.repair_work);
  if (cap.forced) root_detail::retention_fields(j, cap, r);
  if (cap.neutral.mode != root_detail::neutral_mode::off) {
    j.key("neutral").object();
    root_detail::neutral_fields(j, r.neutral);
    j.end();
  }
  if (cap.expand) {
    j.key("expansion").object();
    root_detail::expansion_fields(j, cap, r.expansion);
    j.end();
  }
  if (cap.temporal) {
    j.key("temporal").object();
    root_detail::temporal_fields(j, cap, r);
    j.end();
  }
}

void root_settings(json_writer& j, const settings& options) noexcept {
  const auto& cap = options.repair;
  if (options.route) {
    j.field("route", options.route).field("route_work", options.menu.budget);
    if (options.menu.token) j.field("route_model", options.menu.token);
    if (options.menu.gate) j.field("rank_gate", options.menu.gate);
  }
  if (options.watch) j.field("rank_watch", true);
  if (options.access_work) {
    j.field("access_work", options.access_work).field("access_panel", options.access_panel)
     .field("access_rounds", options.access_rounds).field("access_screen", options.access_screen);
    if (options.post_request) j.field("post_request", options.post_request);
    if (options.access_request_only) j.field("access_request_only", true);
    if (options.access_singleton)
      j.field("access_singleton", true).field("access_incremental", options.access_incremental);
    if (options.access_gate) j.field("access_gate", options.access_gate).field("access_explore", options.access_explore);
  }
  if (options.neutral_mode) {
    j.field("neutral_mode", options.neutral_mode).field("neutral_panel", cap.neutral.panel)
      .field("neutral_triples", cap.neutral.triples);
    if (cap.neutral.rotate) j.field("neutral_rotate", true);
    if (options.repair_only) j.field("seed", cap.seed);
  }
  if (options.menu.rank_work)
    j.field("rank_work",options.menu.rank_work).field("rank_panel",options.menu.panel)
      .field("rank_hub",options.menu.interaction ? "interaction" : "votes");
  if (options.joint.uphill.debit) {
    const auto& q = options.joint;
    j.field("uphill", q.uphill.debit).field("uphill_panel", q.panel)
      .field("uphill_trials", q.uphill.trials).field("uphill_order", root_detail::uphill_name(q.uphill.order))
      .field("uphill_source", options.uphill_marks ? "explicit" : q.seed_panel ? "supports" : "hash");
    if (q.uphill.close) j.field("uphill_close", true);
    if (options.uphill_marks) j.field("uphill_marks", options.uphill_marks);
    if (options.repair_only) j.field("seed", q.seed).field("uphill_work", options.uphill_work);
  }
  if (options.retain) {
    const auto& r = options.neutral;
    j.field("retain", options.retain).field("retain_batch", options.batch)
      .field("retain_panel", r.panel)
      .field("retain_degree", r.force_degree).field("retain_order", root_detail::retention_name(r.retention));
    if (!options.route) j.field("retain_work", options.retain_work);
    if (options.focus) j.field("retain_focus", options.focus).field("retain_base", options.retain_base);
    if (options.retain_plan) j.field("retain_plan", options.retain_plan);
    if (options.retain_model) j.field("retain_model", options.retain_model);
    if (options.repair_only) j.field("seed", r.seed);
  }
  if (!options.root_work) return;
  j.field("root_work", options.root_work);
  if (cap.temporal) {
    j.field("temporal", true).field("root_probes", cap.probes).field("root_gate", root_detail::gate_name(cap.gate));
    if (options.prefix_work) j.field("root_prefix_work", options.prefix_work);
    if (options.token) j.field("root_model", options.token);
  }
  if (cap.expand) {
    j.field("root_expand", cap.additions).field("root_order", root_detail::order_name(cap.order))
      .field("root_expand_work", cap.expansion_work).field("root_cold", cap.cold);
    if (options.repair_only) j.field("seed", cap.seed);
  }
  if (!options.exchange_only)
    j.field("root_degree", cap.degree).field("root_contacts", cap.contacts)
      .field("root_trials", cap.trials).field("root_combinations", cap.combinations);
}

// A frozen diagnostic emits a checked TREE or reports a cap. Only the joint
// controller can submit the checked tree to the proof/replay path.
int standalone_root(const settings& options, error& err) noexcept {
  auto cap = options.retain ? options.retention_limits(0) :
             options.joint.uphill.debit ? options.joint : options.repair;
  cap.memory_bytes = options.memory * mib;
  routing::decision decision{};
  routing::pilot pilot{options.menu,decision,options.menu.rank_work};
  if (options.menu.rank_work) {
    cap.probe = &pilot;
    cap.work_limit = pilot.allowance;
  } else if (!cap.forced) cap.work_limit = options.root_work;
  const auto now = clock_ns();
  if (!now || !checked_add(now, options.seconds*second, cap.deadline_ns)) {
    fail(err, errc::overflow, 0, "root deadline cannot be represented");
    return 2;
  }
  path output{}, detail{}, manifest{}, tmp{};
  if (!join(output, options.out, "witness.pb", err) || !join(detail, options.out, "trace.json", err) ||
      !join(manifest, options.out, "RESULT.json", err) || !join(tmp, options.out, ".RESULT.XXXXXX", err))
    return 2;
  if (!io::valid_utf8_string(options.out) || io::create_directory_exclusive(options.out)) {
    fail(err, errc::io, 0, "root diagnostics require a new output directory");
    return 2;
  }
  const char* paths[1+max_inputs]{options.source};
  for (size_t i = 0; i < options.donor_count; ++i) paths[i+1] = options.donors[i];
  root_detail::result r{};
  const auto n = options.donor_count + 1;
  const bool ok = options.exchange_only ? plateau::exchange(paths, n, output, cap, r, err)
                                         : root_detail::solve(paths, n, output, detail, cap, r, err);
  if (!ok && err.code != errc::resource_limit) return 2;
  uint8_t bytes[8192];
  io::prepared_output file{};
  if (file.create_temporary(manifest, tmp) || file.bind_buffer({bytes, sizeof(bytes)})) {
    fail(err, errc::io, 0, "could not prepare root result");
    return 2;
  }
  json_writer j{io::buffered_writer_sink(file)};
  j.object().field("controller", options.exchange_only ? "root_exchange" : "root_repair")
    .field("scope", cap.probe ? "diagnostic" : "witness_only").field("inputs", n);
  if (cap.probe) pilot.fields(j);
  root_fields(j, r, cap);
  j.key("settings").object().field("seconds", options.seconds).field("memory_mib", options.memory);
  root_settings(j, options);
  j.end().end();
  if (!j.finish_line(false) || file.finish() || file.publish_no_replace()) {
    fail(err, errc::io, 0, "could not publish root result");
    return 2;
  }
  return ok && (cap.probe ? pilot.s.complete : r.verified) ? 0 : 3;
}

struct candidate {
  path file{};
  joint_profile profile;
  bool probed{}, duplicate{};
  explicit candidate(memory_budget& m) noexcept : profile{m} {}
};

// This is the only place where claims enter the joint interval. A profile,
// chart, suggested split, unverified receipt or partial replay cannot enter.
struct interval {
  bool have_lower{}, have_upper{};
  uint64_t lower{}, upper{};
  size_t lower_id{}, upper_id{};

  bool closed() const noexcept { return have_lower && have_upper && lower == upper; }
  bool admit(const topology_receipt_verification& v, size_t id, error& err) noexcept {
    if (v.status != topology_receipt_status::verified)
      return fail(err, errc::invalid_graph, id, "joint endpoint has no replay");
    if (v.lower_available && (!have_lower || v.lower_bound > lower)) {
      have_lower = true; lower = v.lower_bound; lower_id = id;
    }
    if (v.upper_available && (!have_upper || v.upper_bound < upper)) {
      have_upper = true; upper = v.upper_bound; upper_id = id;
    }
    return !have_lower || !have_upper || lower <= upper ||
           fail(err, errc::invalid_graph, id, "joint certificates disagree on the pinned problem");
  }
};

struct controller {
  const settings& options;
  io::byte_sink diagnostics;
  error& err;
  path root{};
  uint64_t start{}, deadline{}, proof_budget{}, coordinate_used{};
  uint64_t fresh_proof_work{}, fresh_verify_work{}, proof_skips{};
  uint64_t session_work{}, last_intake{}, producer_cap{}, paid_producer{}, paid_jobs{}, construction_paid{};
  uint64_t cursor_decisions{};
  bool cursor_stopped{};
  uint64_t online_used() const noexcept {
    return session_work + intake.used + coordinate_used + fresh_proof_work + fresh_verify_work + construction_paid;
  }
  uint64_t proof_deferrals{}, predicted_replay{};
  lower_feedback basis{};
  size_t basis_owner{SIZE_MAX};
  uint64_t proof_discoveries{}, verified_discoveries{}, discovery_gain{}, discovery_work{};
  uint64_t proof_refreshes{}, verified_refreshes{}, kept_guides{};
  uint64_t refreshed_guides{}, refresh_cost{1}, refresh_replay{1};
  uint8_t storage[16384]{};
  io::owned_buffered_fd_sink ledger{};
  memory_budget retained{profile_bytes};
  ogi::owned_object_array<candidate> pool{};
  joint_guidance guide{retained};
  joint_guide_partition guide_cache{retained};
  size_t guide_origin{SIZE_MAX};
  buffer<uint64_t> prices{retained, true};
  uint64_t denominator{}, price_floor{};
  size_t price_proof{SIZE_MAX};
  topology_bound_meter intake{120'000'000'000};
  topology_bound_meter price_work{2'000'000'000};
  size_t best{}, guide_owner{SIZE_MAX}, guide_proof{SIZE_MAX};
  size_t attempts{}, searches{}, extras{}, proof_count{};
  size_t verified_ids[max_proofs]{};
  uint64_t last_proof_ns{}, last_verify_ns{}, last_gain{};
  // The resident writer never lends a mutable object to the proof side.
  plateau_session session{};
  grammar_commit committed{};
  path grammar_source{};
  char snapshot[32]{}, previous_snapshot[32]{};
  path previous_source{};
  uint64_t previous_generation{};
  root_detail::access_bank access_history{retained};
  uint64_t access_calls{}, access_work{}, post_repairs{};
  root_detail::novelty_bank exchange_rules{retained};
  uint64_t novelty_work{}, access_gate_work{}, access_gates{}, access_buys{}, access_explorations{};
  size_t grammar_owner{SIZE_MAX}, session_best{SIZE_MAX}, barriers{}, requests{}, recoveries{}, recovered_from{SIZE_MAX};
  uint64_t epoch{}, cut{}, request_work{}, recovery_work{}, conditional_work{};
  buffer<uint64_t> cut_mask{retained, true};
  bool pending{}, exhausted{}, score_only{}, deferred{}, repaired{};
  size_t root_owner{SIZE_MAX}, root_requests{};
  uint64_t root_generation{}, root_work{};
  unsigned attempted_methods{};
  root_detail::history_bank history{retained};
  root_detail::sheaf_bank sheaf{retained};
  size_t retentions{};
  uint64_t retention_work{}, route_work{}, decision_work{}, previous_cost{}, rank_work{};
  uint64_t uphill_work{}, exchange_work{}, last_owner_total{};
  size_t routes{}, uphill_calls{}, exchange_calls{};
  arm schedule{arm::off};
  root_detail::watch_bank watch{};
  uint64_t previous_root{}, previous_root_ua{};
  size_t requested_on{SIZE_MAX};
  uint64_t requested_generation{}, requested_upper{};
  const char* recovery_stop{"unneeded"};
  joint_bundle_options bundles{};
  joint_profile_bank bank{options.persistent_mib * mib, options.adaptive};
  size_t triple_proof{SIZE_MAX};
  interval bounds{};
  const char* stop{"round_limit"};
  portfolio::trajectory* observed{};

  io::byte_sink log() noexcept { return io::buffered_writer_sink(ledger); }
  bool write(json_writer& j) noexcept {
    return j.end().finish_line() || fail(err, errc::io, 0, "could not write joint ledger");
  }

  uint64_t left() const noexcept {
    const auto now = clock_ns();
    return now && now < deadline ? deadline - now : 0;
  }

  bool add(const char* file, const char* kind, bool allow_dag, size_t& id,
           const char* input = nullptr) noexcept {
    auto entry = pool.try_emplace_back(retained);
    if (!entry) return fail(err, errc::resource_limit, pool.size(), "joint profile capacity reached");
    id = pool.size()-1;
    auto& c = **entry;
    const string_view parts[]{file};
    if (!ogi::try_build_c_string(c.file, sizeof(c.file), parts, 1))
      return fail(err, errc::overflow, id, "joint witness path too long");
    if (input && !copy_input(input, c.file, err)) return false;
    memory_budget scratch{proof_budget};
    const auto before = intake.used;
    if (!profile_joint_input(c.file, id ? pool[0].file : nullptr, allow_dag, scratch, intake, c.profile, err))
      return false;
    const auto& p = c.profile;
    json_writer j{log()};
    j.object().field("event", "profile").field("index", id).field("kind", kind).field("tree", p.tree)
      .field("file", c.file).field("work", intake.used - before).field("peak_bytes", scratch.peak());
    digest(j, "observations_sha256", p.observations);
    digest(j, "reference_sha256", p.reference);
    if (p.tree) {
      digest(j, "literal_sha256", p.literal);
      digest(j, "topology_sha256", p.topology);
      j.field("total", p.total).field("actual_ua", p.ua);
      if (bounds.have_lower && p.total < bounds.lower)
        return fail(err, errc::invalid_graph, id, "checked literal contradicts verified floor");
      if (!pool[best].profile.tree || p.total < pool[best].profile.total) best = id;
      for (size_t i = 0; i < id; ++i) {
        if (pool[i].profile.tree && same(pool[i].profile.literal, p.literal)) {
          j.field("duplicate", i);
          id = i;
          c.duplicate = true;
          break;
        }
      }
    }
    return write(j);
  }

  bool prepare() noexcept {
    bundles.contacts = options.contacts;
    bundles.trials = options.trials;
    bundles.seed = options.seed;
    bundles.preserve_clade = options.preserve;
    if (options.persistent_mib) bundles.persistent = &bank;
    const string_view rank{options.order}, price{options.pricing};
    bundles.pricing = price == "check" ? joint_bundle_pricing::check :
                      price == "bank" ? joint_bundle_pricing::bank : joint_bundle_pricing::direct;
    bundles.order = rank == "random" ? joint_bundle_order::random :
                    rank == "pilot" ? joint_bundle_order::pilot :
                    rank == "spectral" ? joint_bundle_order::spectral :
                    rank == "contraction" ? joint_bundle_order::contraction :
                    rank == "exposure" ? joint_bundle_order::exposure :
                    rank == "direct" ? joint_bundle_order::direct : joint_bundle_order::signed_rank;
    start = clock_ns();
    if (!start || !checked_add(start, options.seconds*second, deadline))
      return fail(err, errc::overflow, 0, "joint deadline cannot be represented");
    // Reserve a small terminal window for the summary, even on a short run.
    deadline -= smaller(second, options.seconds*second/50);
    intake.deadline_ns = deadline;
    if (options.online_work) {
      intake.limit = options.intake_limit();
      producer_cap = options.producer_limit();
    }
    price_work.deadline_ns = deadline;
    proof_budget = (options.phase_mib() - 512)*mib;
    if (!io::valid_utf8_string(options.out) || io::create_directory_exclusive(options.out) ||
        io::canonical_path(options.out, {root, sizeof(root)}) || !io::valid_utf8_string(root) ||
        string_view{root}.size() > sizeof(path)-300)
      return fail(err, errc::io, 0, "joint requires a new output directory with a usable path");
    path name{};
    if (!join(name, root, "LEDGER.jsonl", err) || ledger.open_exclusive(name, 0600) ||
        ledger.bind_buffer({storage, sizeof(storage)}))
      return fail(err, errc::io, 0, "could not create joint ledger");
    const auto acquire = [](void* data, size_t n) noexcept {
      error ignored{};
      return static_cast<memory_budget*>(data)->allocate(n, ignored, true);
    };
    const size_t extra = options.construct ?
      (constructive::continuation(options.construct) ? 6 : 3)*options.construct_passes : 0;
    if (!pool.try_allocate(profile_limit(options.rounds, options.post_request != nullptr) + extra + options.cursor_count,
                           {&retained, acquire, buffer_detail::release}))
      return fail(err, errc::resource_limit, 0, "joint profile allocation failed");
    size_t index{};
    if (!join(name, root, "source.pb", err) || !add(name, "founder", options.shared, index, options.source)) return false;
    if (options.coordinate) {
      path original[2]{}, generated[2]{};
      for (size_t i=0; i<2; ++i) {
        if (!join(generated[i],root,label{"donor-",i,".pb"}.name,err)) return false;
        if (options.donors[i] &&
            (!join(original[i],root,label{"unpaired-",i,".pb"}.name,err) ||
             !copy_input(options.donors[i],original[i],err))) return false;
      }
      joint_pair_report report{};
      {
        const auto cap = options.online_work ? smaller(options.coordinate_work, intake.limit-intake.used)
                                             : options.coordinate_work;
        if (!cap) return fail(err,errc::resource_limit,0,"no coordinated donor budget left");
        topology_bound_meter cost{cap};
        cost.deadline_ns = deadline;
        memory_budget scratch{proof_budget};
        if (!coordinate_joint_donors(original[0],options.donors[1] ? original[1] : nullptr,
                                     generated[0],generated[1],string_view{options.coordinate} == "priced",
                                     report,scratch,cost,err)) {
          if (err.code == errc::none)
            return fail(err,errc::resource_limit,cost.used,"coordinated donor budget exhausted");
          return false;
        }
        coordinate_used = cost.used;
        if (options.online_work) intake.limit -= cost.used;
        json_writer j{log()};
        j.object().field("event","coordinate").field("mode",options.coordinate)
          .field("work",cost.used).field("peak_bytes",scratch.peak())
          .field("literal0",report.literal[0]).field("literal1",report.literal[1])
          .field("free0",report.free[0]).field("free1",report.free[1])
          .field("shared",report.shared).field("changes",report.changes);
        if (string_view{options.coordinate} == "priced")
          j.field("reversed",report.reversed).field("improving",report.improving)
           .field("singleton_gain",report.singleton_gain);
        if (!write(j)) return false;
      }
      for (size_t i=0; i<2; ++i) {
        if (!add(generated[i],"donor",false,index)) return false;
        if (pool[index].profile.total != report.literal[i])
          return fail(err,errc::invalid_graph,i,"coordinated price changed on readback");
      }
      return true;
    }
    for (size_t i = 0; i < options.donor_count; ++i) {
      label donor{"donor-", i, ".pb"};
      if (!join(name, root, donor.name, err) || !add(name, "donor", true, index, options.donors[i])) return false;
    }
    return true;
  }

  // Every verified ordinary file has an identity. load_bytes charges one
  // open plus every byte, and frame::read charges each line again. Count
  // only the two required 64-character identity digests. collect_leaves
  // charges one unit per reference site. census charges size+sites, then
  // size+prefix+sites, where size >= prefix >= sites. The incumbent TREE
  // has one score per original site on this same basis. This conservative
  // lower limit only excludes impossible jobs. It cannot grant an endpoint.
  uint64_t minimum_replay_work() const noexcept {
    constexpr uint64_t fixed = 1 + 2 * 2 * 64;
    const auto sites = pool[best].profile.scores.size();
    return sites > (UINT64_MAX - fixed) / 6 ? UINT64_MAX : fixed + 6 * uint64_t(sites);
  }

  bool cannot_replay(uint64_t balance) const noexcept {
    return options.proof_preflight && smaller(options.verify_work, balance) < minimum_replay_work();
  }

  // Give verification its own clock window, adjusting to the most recent
  // completed replay. A bounded attempt cannot replace a sealed endpoint.
  bool prove(size_t id, const char* reason, uint64_t distance = 0, const char* prior = nullptr,
             const lower_probe* probe = nullptr, const proof_step* step = nullptr) noexcept {
    // A scheduled probe already spent selection work. Even if the
    // deadline passed, record its debit as an unresolved attempt.
    if (!probe && !left()) return true;
    // Imported evidence has its own replay contract. A new search literal
    // can still be checked after exhaustion, but cannot update the bracket.
    const bool metered = !prior && options.metered_proofs();
    const bool final_pass = probe || string_view{reason} == "final";
    // Keep the earlier independently replayed lower. The new receipt
    // must establish this literal's upper from scratch on the same basis.
    const bool refresh = !probe && !prior && options.proof_refresh && id == best && bounds.have_lower &&
                         (!bounds.have_upper || pool[id].profile.total < bounds.upper);
    auto production_left = options.proof_total_work - fresh_proof_work;
    auto replay_left = options.verify_total_work - fresh_verify_work;
    if (metered && (!production_left || !replay_left || cannot_replay(replay_left))) {
      ++proof_skips;
      last_gain = 0;
      if (id == best) guide_owner = SIZE_MAX;
      json_writer j{log()};
      j.object().field("event", "proof_skip").field("reason", reason).field("candidate", id)
        .field("stop", !production_left ? "proof_total_work" : !replay_left ? "verify_total_work" : "verify_preflight")
        .field("fresh_proof_work", fresh_proof_work).field("fresh_verify_work", fresh_verify_work);
      if (production_left && replay_left)
        j.field("verify_allowance", smaller(options.verify_work, replay_left))
         .field("minimum_verify_work", minimum_replay_work());
      if (options.proof_refresh) j.field("refresh", refresh);
      return write(j);
    }
    // Let the first fresh proof establish a bracket and measure replay.
    // Once either pool cannot fund two passes, leave the balance untouched
    // until the writer has finished. The estimate never authorizes a claim.
    uint64_t production_reserve{}, verification_reserve{};
    if (!prior && options.proof_reserve && !final_pass && predicted_replay) {
      production_reserve = options.proof_work;
      verification_reserve = predicted_replay;
      // Refresh costs only intake and the witness pass. It may try the
      // excess above the held balances even if another full job cannot fit.
      const bool short_production = refresh ? production_left <= production_reserve ||
                                              production_left-production_reserve < refresh_cost :
                                              production_left/2 < production_reserve;
      const bool short_replay = refresh ? replay_left <= verification_reserve ||
                                          replay_left-verification_reserve < refresh_replay :
                                          replay_left/2 < verification_reserve;
      if (short_production || short_replay || cannot_replay(replay_left - verification_reserve)) {
        ++proof_deferrals;
        last_gain = 0;
        if (id == best) guide_owner = SIZE_MAX;
        json_writer j{log()};
        j.object().field("event", "proof_defer").field("reason", reason).field("candidate", id)
          .field("stop", short_production ? "production_reserve" : "verification_reserve")
          .field("production_reserve", production_reserve).field("verification_reserve", verification_reserve)
          .field("fresh_proof_work", fresh_proof_work).field("fresh_verify_work", fresh_verify_work);
        if (options.proof_refresh) j.field("refresh", refresh);
        if (!short_production && !short_replay)
          j.field("verify_allowance", smaller(options.verify_work, replay_left - verification_reserve))
           .field("minimum_verify_work", minimum_replay_work());
        return write(j);
      }
      production_left -= production_reserve;
      replay_left -= verification_reserve;
    }
    if (attempts == max_proofs) return fail(err, errc::overflow, attempts, "joint evidence limit");
    const auto ordinal = attempts;
    const label dir{"proof-", ordinal};
    path folder{}, source{}, witness{}, receipt{};
    if (!join(folder, root, dir.name, err)) return false;
    joint_proof_request req{};
    req.dir = folder;
    req.work = step ? step->production : options.proof_work;
    req.verify_work = step ? step->verification : options.verify_work;
    req.bytes = proof_budget;
    if (probe) req.method = probe->method;
    req.guide_work = probe || (refresh && !options.proof_refresh_guide) ? 0 : 2'000'000'000;
    req.refresh = refresh;
    req.compact = !prior && !refresh && options.proof_compact;
    req.compact_proofs = !prior && !refresh && options.compact_proofs;
    req.keep_guide = req.compact && options.proof_keep_guide;
    if (metered) {
      req.production_remaining = production_left;
      req.work = smaller(req.work, production_left);
      req.verify_work = smaller(req.verify_work, replay_left);
    }
    const auto remaining = left();
    const auto reserve = smaller(remaining/3, last_verify_ns ? last_verify_ns + last_verify_ns/2 + second : remaining/5);
    req.verify_end = deadline;
    req.produce_end = deadline - reserve;
    if (prior) {
      if (!join(source, prior, "source.pb", err) || !join(witness, prior, "witness.pb", err) ||
          !join(receipt, prior, "proof.txt", err)) return false;
      req.source = source;
      req.receipt = receipt;
      io::readonly_file_status info{};
      const auto status = io::inspect_path(witness, info);
      if (!status) req.witness = witness;
      else if (status != ENOENT) return fail(err, errc::io, status, "cannot inspect prior witness");
    } else {
      req.source = snapshot[0] ? grammar_source : pool[0].file;
      req.prefer_literal = snapshot[0] != 0;
      req.grammar = snapshot[0] && !options.unguided && !refresh && req.method == lower_method::ordinary;
      req.grammar_epoch = epoch;
      req.grammar_generation = committed.generation;
      if (req.grammar && options.priority_mode) {
        req.priority = options.priority;
        req.priority_seed = options.seed;
        req.previous_generation = previous_generation;
        if (previous_snapshot[0]) req.previous_source = previous_source;
      }
      if (!cut_mask.empty()) {
        req.cut_mask = cut_mask.data();
        req.cut_words = cut_mask.size();
      } else req.cut = cut;
      req.witness = pool[id].file;
      pool[id].probed = true;
    }
    // A prior can supply a v5 price vector. Cache it only after the
    // independent replay, exact observation match and successful admission.
    buffer<uint64_t> provisional{retained, true};
    topology_site_prices extraction{};
    if (prior && !options.unguided && options.rounds) {
      const auto count = pool[best].profile.scores.size();
      error skipped{};
      if (price_work.take(count) && provisional.resize(count, skipped)) {
        extraction = {provisional.data(), count, 0, &price_work};
        req.prices = &extraction;
      }
    }
    const auto before = bounds;
    joint_proof_result proof{};
    // Never use a profile from a previous winner as if it described a new
    // literal. Alternative probes retain their own proof, without changing
    // the incumbent's path ordering.
    const bool propose = !options.unguided && !prior && !final_pass && id == best &&
                         searches < options.rounds && (!refresh || options.proof_refresh_guide);
    if (propose && options.proof_refresh_guide) req.guide_cache = &guide_cache;
    if (propose || refresh) guide_owner = SIZE_MAX;
    // Planning is a debit inside this call, including an unresolved
    // producer or replay. Restore the gross allowance for the ledger.
    if (probe) req.work -= probe->selection;
    if (!run_joint_proof(req, propose ? &guide : nullptr, proof, err)) return false;
    if (probe) {
      req.work += probe->selection;
      proof.production_work += probe->selection;
      proof.production_ns += probe->selection_ns;
    }
    const auto& v = proof.replay;
    if (metered) {
      if (proof.production_work > req.work || proof.guide_work > production_left - proof.production_work ||
          v.work > req.verify_work)
        return fail(err, errc::overflow, ordinal, "joint proof exceeded its metered allocation");
      fresh_proof_work += proof.production_work + proof.guide_work;
      fresh_verify_work += v.work;
      if (options.proof_reserve) {
        // Add 25% headroom to the largest prior replay, rounding up.
        const auto estimate = v.work ? (__uint128_t{5}*v.work + 3)/4 : 1;
        if (estimate > predicted_replay)
          predicted_replay = estimate > options.verify_work ? options.verify_work : uint64_t(estimate);
      }
    }
    const bool verified = v.status == topology_receipt_status::verified;
    if (refresh) {
      ++proof_refreshes;
      if (verified && v.upper_available) {
        ++verified_refreshes;
        // Estimate the next refresh without optional guidance work.
        refresh_cost = proof.production_work;
        refresh_replay = v.work;
      }
    }
    if (proof.guide_cached) guide_origin = ordinal;
    if (proof.refreshed_guide) ++refreshed_guides;
    if (proof.kept_guide) ++kept_guides;
    bool priced{};
    if (verified && prior) {
      // Validate the actual frozen source that replay consumed. Supplied
      // priors may have a completely different topology or grammar.
      path copy{};
      size_t index{};
      if (!join(copy, folder, "source.pb", err) || !add(copy, "prior_source", true, index)) return false;
      if (req.witness && (!join(copy, folder, "witness.pb", err) ||
                          !add(copy, "prior_witness", false, index))) return false;
    }
    if (verified) {
      if (!bounds.admit(v, ordinal, err)) return false;
      // Prefer a replay carrying an attaining literal when both upper
      // bounds agree. Never invent a UA for a score-only certificate.
      if (v.upper_available && v.upper_bound == bounds.upper &&
          (bounds.upper_id == ordinal || (score_only && v.ua_available))) {
        bounds.upper_id = ordinal;
        score_only = !v.ua_available;
      }
      verified_ids[proof_count++] = ordinal;
      last_verify_ns = proof.verification_ns;
      if (!prior) last_proof_ns = proof.production_ns + proof.guidance_ns;
      if (bounds.have_lower && bounds.lower > pool[best].profile.total)
        return fail(err, errc::invalid_graph, ordinal, "lower bound exceeds checked literal");
      if (extraction.denominator && v.lower_available && v.lower_bound >= price_floor) {
        prices = static_cast<buffer<uint64_t>&&>(provisional);
        denominator = extraction.denominator;
        price_floor = v.lower_bound;
        price_proof = ordinal;
      }
      if (proof.guided) {
        if (denominator) {
          // An exhausted optional pass leaves the fresh, unscaled guide intact.
          priced = apply_joint_prices(guide, prices.data(), prices.size(), denominator, price_work, err);
          if (!priced && err.code != errc::none) return false;
        }
        guide_owner = id;
        guide_proof = ordinal;
      }
    }
    const auto raised = before.have_lower && bounds.lower > before.lower ? bounds.lower-before.lower : 0;
    const auto reduced = before.have_upper && bounds.upper < before.upper ? before.upper-bounds.upper : 0;
    if (!prior) last_gain = raised;
    if (probe) {
      ++proof_discoveries;
      verified_discoveries += verified;
      discovery_gain += raised;
      discovery_work += probe->selection;
    } else if (options.proof_discover && !prior && !refresh && verified && v.lower_available &&
               (basis_owner == SIZE_MAX || raised)) {
      basis = proof.feedback;
      basis_owner = id;
    }
    json_writer j{log()};
    j.object().field("event", "proof").field("dir", dir.name).field("reason", reason)
      .field("verified", verified).field("stop", proof.stop).field("version", v.proof_version)
      .field("guided", proof.guided).field("guide_method", proof.guided ? guide.method : "none")
      .field("positive_sites", proof.guided ? guide.positive : 0).field("groups", proof.guided ? guide.groups : 0)
      .field("min_site_distance", distance).field("work", proof.production_work).field("peak_bytes", proof.production_peak)
      .field("guide_work", proof.guide_work).field("guide_peak", proof.guide_peak)
      .field("verify_work", v.work).field("verify_peak", v.peak_bytes)
      .field("production_ns", proof.production_ns).field("guidance_ns", proof.guidance_ns)
      .field("verification_ns", proof.verification_ns).field("lower_gain", raised).field("upper_gain", reduced);
    if (metered) j.field("proof_allowance", req.work).field("verify_allowance", req.verify_work)
      .field("guide_allowance", smaller(req.guide_work, production_left - proof.production_work))
      .field("fresh_proof_work", fresh_proof_work).field("fresh_verify_work", fresh_verify_work);
    if (step) j.field("final_step", ordinal);
    if (metered && options.proof_reserve) j.field("production_reserve", production_reserve)
      .field("verification_reserve", verification_reserve);
    if (options.proof_refresh && !prior) {
      j.field("refresh", refresh);
      if (refresh) j.field("previous_lower_proof", label{"proof-", before.lower_id}.name);
    }
    if (probe) {
      const auto& f = proof.feedback;
      j.field("discovery_method", lower_method_name(probe->method)).field("discovery_work", probe->selection)
       .field("discovery_ns", probe->selection_ns)
       .field("previous_lower_proof", label{"proof-", before.lower_id}.name)
       .field("basis_blocks", basis.blocks).field("proposed_blocks", f.blocks)
       .field("block_shortlist", f.shortlist).field("block_width", f.width);
    }
    if (options.proof_keep_guide && !prior) j.field("kept_guide", proof.kept_guide);
    if (options.proof_refresh_guide && !prior) {
      j.field("guide_cached", proof.guide_cached).field("guide_cache_work", proof.guide_cache_work)
       .field("guide_cache_bytes", guide_cache.bytes).field("refreshed_guide", proof.refreshed_guide);
      if (proof.refreshed_guide) j.field("guide_origin", label{"proof-", guide_origin}.name);
    }
    if (req.compact) j.field("compact_cover", proof.cover_credit != 0).field("cover_credit", proof.cover_credit)
      .field("omitted_cutoffs", proof.omitted_cutoffs).field("omitted_clauses", proof.omitted_clauses)
      .field("omitted_weights", proof.omitted_weights);
    if (options.compact_proofs) {
      j.field("compact_proofs", true).field("compact_status", prior ? "prior" : refresh ? "refresh" :
          proof.compacted_banks ? "compact" : "full");
      if (proof.compacted_banks)
        j.field("omitted_cutoffs", proof.omitted_cutoffs).field("omitted_clauses", proof.omitted_clauses)
         .field("omitted_weights", proof.omitted_weights).field("omitted_blocks", proof.omitted_blocks)
         .field("omitted_structural_lower", proof.omitted_structural_lower)
         .field("omitted_weighted_lower", proof.omitted_weighted_lower);
    }
    if (!prior && snapshot[0]) {
      j.field("snapshot", snapshot).field("epoch", epoch).field("generation", committed.generation)
       .field("grammar_cuts", proof.grammar_cuts).field("grammar_cases", proof.grammar_cases)
       .field("grammar_required", proof.grammar_required).field("grammar_forbidden", proof.grammar_forbidden)
       .field("grammar_excluded", proof.grammar_excluded).field("grammar_work", proof.grammar_work)
       .field("grammar_receipt_cases", proof.grammar_receipt_cases);
      if (string_view{reason} == "request") j.field("request", requests-1);
      if (string_view{reason} == "post_request")
        j.field("access", access_calls-1).field("request", requests-1);
      if (req.previous_source) j.field("previous_snapshot", previous_snapshot);
      if (req.priority != proof_priority::normal) proof_priority_fields(j, req, proof);
    }
    optional(j, "actual_ua", verified && v.ua_available, v.actual_ua);
    if (priced) j.field("price_proof", label{"proof-", price_proof}.name);
    optional(j, "candidate", !prior, id);
    optional(j, "lower_bound", verified && v.lower_available, v.lower_bound);
    optional(j, "upper_bound", verified && v.upper_available, v.upper_bound);
    if (!write(j)) return false;
    ++attempts;
    return true;
  }

  // Prefer inexpensive trees. Break ties by distance from the nearest
  // already priced profile, then by novelty of the named topology. The
  // experimental distance-first order can also buy a costlier tree.
  bool alternative(size_t& selected, uint64_t& spread) noexcept {
    selected = SIZE_MAX;
    spread = 0;
    bool new_shape{};
    for (size_t i = 0; i < pool.size(); ++i) {
      const auto& c = pool[i];
      if (!c.profile.tree || c.duplicate || c.probed) continue;
      uint64_t distance = UINT64_MAX;
      bool novel = true;
      for (size_t n = 0; n < pool.size(); ++n) {
        const auto& p = pool[n];
        if (!p.profile.tree || !p.probed) continue;
        uint64_t d{};
        if (!joint_profile_distance(c.profile, p.profile, intake, d, err)) return false;
        distance = smaller(distance, d);
        novel &= !same(c.profile.topology, p.profile.topology);
      }
      if (!distance) continue; // Same per-site ordering on the same Source.
      if (options.unguided && !options.diverse) { distance = 0; novel = false; }
      const auto score = c.profile.total;
      const auto previous = selected == SIZE_MAX ? UINT64_MAX : pool[selected].profile.total;
      if (!options.diverse && score > previous) continue;
      if (selected == SIZE_MAX || (!options.diverse && score < previous) ||
          distance > spread || (distance == spread && (novel > new_shape ||
          (novel == new_shape && score < previous)))) {
        spread = distance;
        selected = i;
        new_shape = novel;
      }
    }
    return true;
  }

  bool probe_alternative(bool& changed) noexcept {
    changed = false;
    if (extras >= options.candidates || !left() || proof_deferrals || fresh_proof_work == options.proof_total_work ||
        fresh_verify_work == options.verify_total_work ||
        cannot_replay(options.verify_total_work - fresh_verify_work)) return true;
    size_t index{};
    uint64_t spread{};
    if (!alternative(index, spread) || index == SIZE_MAX) return err.code == errc::none;
    changed = true;
    ++extras;
    const auto* reason = options.diverse ? "diversity" : options.unguided ? "score" : "score_then_distance";
    return prove(index, reason, spread);
  }

  void search_options(plateau_options& p, const char* folder, uint64_t seconds) noexcept {
    const auto current = best;
    p.source = pool[current].file;
    p.out = folder;
    p.seconds = seconds;
    p.threads = 1;
    p.memory_mib = options.memory;
    p.spr_seconds = !searches && options.spr && options.spr < seconds-15 ? options.spr : 0;
    p.seed = options.seed + searches;
    p.repair = p.repair_portfolio = p.wide_releases = p.paid_first = p.paired_seeds = true;
    p.clade_exchange = p.path_releases = p.adaptive_chart = true;
    p.repair_loss_rows = 3;
    p.path_work = options.path_work;
    if (guide_owner == current) p.guide = guide.view();
  }

  // The resident chart is paused during independent intake and proof work.
  // Reserve the same graph pool as run_joint_proof before lending any scratch.
  bool reserve() noexcept {
    const auto available = (options.phase_mib() - 512)*mib;
    const auto held = session.reserved_bytes();
    if (held >= available) return fail(err, errc::resource_limit, held, "no scratch beside resident chart");
    proof_budget = available - held;
    return true;
  }

  bool check_tree(const char* file, const char* role, uint64_t total, uint64_t ua, size_t& index) noexcept {
    if (!add(file, role, false, index)) return false;
    const auto& p = pool[index].profile;
    return (p.total == total && p.ua == ua) ||
           fail(err, errc::invalid_graph, index, "shared witness disagrees with original-column score");
  }

  // A checked literal may outlive a failed adoption. The reverse is unsafe:
  // a partially repaired graph must never displace a committed proof source.
  bool settle(const char* dir, const char* folder, const char* role, const plateau_snapshot& s,
              size_t donor = SIZE_MAX, const grammar_commit* restored = nullptr) noexcept {
    if (!reserve()) return false;
    const auto intake_start = intake.used;
    if (const auto b = options.online_work) {
      if (s.chart_work > b/12 || s.membership_work > b/24 || s.publication_work > b/48 ||
          s.trace_work > b/96 || s.producer_work > producer_cap)
        return fail(err,errc::overflow,s.jobs,"online session exceeded reserved work");
      paid_producer = s.producer_work;
      paid_jobs = s.jobs;
      session_work = s.chart_work + s.membership_work + s.publication_work + s.trace_work + s.producer_work;
    }
    if (!s.best.checked) return fail(err, errc::invalid_graph, 0, "missing shared witness");
    size_t index{};
    if (!check_tree(s.best.witness, "checked", s.best.total, s.best.ua, index)) return false;
    session_best = index;
    pending = s.pending;
    exhausted = s.exhausted;
    if (s.exact) {
      path file{}, source{};
      if (!join(file, folder, "witness.pb", err) || !join(source, folder, "source.pb", err)) return false;
      if (string_view{file} != s.best.witness) {
        if (!check_tree(file, "chart", s.total, s.ua, index)) return false;
      } else if (s.total != s.best.total || s.ua != s.best.ua) {
        return fail(err, errc::invalid_graph, index, "inconsistent chart and witness");
      }
      if (s.pending || (snapshot[0] && (committed.total < s.total || committed.generation > s.generation)) ||
          (s.accepted && donor != SIZE_MAX && pool[donor].profile.tree &&
           pool[donor].profile.total < s.total))
        return fail(err, errc::invalid_graph, s.generation, "exact additive chart lost an embedded witness");
      if (restored && (s.total != restored->total || s.nodes != restored->nodes || s.edges != restored->edges))
        return fail(err, errc::invalid_graph, s.generation, "cold chart disagrees with grammar commit");
      grammar_commit next{epoch, s.generation, s.total, s.ua, s.nodes, s.edges};
      if (!next.publish(folder, intake, err)) return false;
      if (snapshot[0] && (options.priority == proof_priority::changed || options.priority == proof_priority::shuffle)) {
        const string_view prior[]{snapshot}, prior_path[]{grammar_source};
        if (!ogi::try_build_c_string(previous_snapshot, sizeof(previous_snapshot), prior, 1) ||
            !ogi::try_build_c_string(previous_source, sizeof(previous_source), prior_path, 1))
          return fail(err, errc::overflow, 0, "previous grammar snapshot name overflow");
        previous_generation = committed.generation;
      }
      const string_view parts[]{dir}, path_parts[]{source};
      if (!ogi::try_build_c_string(snapshot, sizeof(snapshot), parts, 1) ||
          !ogi::try_build_c_string(grammar_source, sizeof(grammar_source), path_parts, 1))
        return fail(err, errc::overflow, 0, "grammar snapshot name overflow");
      committed = next;
      grammar_owner = index;
      if (pool[best].profile.total == s.total) best = index;
    }
    json_writer j{log()};
    j.object().field("event", s.exact ? "commit" : "pending").field("snapshot", dir)
      .field("reason", role).field("accepted", s.accepted).field("exhausted", exhausted)
      .field("stop", s.best.stop).field("chart_work", s.chart_work).field("combinations", s.combinations)
      .field("states", s.states).field("jobs", s.jobs).field("rounds", s.rounds)
      .field("trace_work", s.trace_work).field("trace_retained", s.trace_retained)
      .field("producer_work", s.producer_work).field("membership_work", s.membership_work)
      .field("publication_work", s.publication_work).field("reserved_bytes", session.reserved_bytes());
    last_intake = intake.used - intake_start;
    if (options.online_work) j.field("online_used",online_used());
    optional(j, "donor", donor != SIZE_MAX, donor);
    if (string_view{role} == "retention") j.field("retention", retentions-1);
    if (string_view{role} == "uphill") j.field("uphill_request", uphill_calls-1);
    if (string_view{role} == "exchange") j.field("exchange_request", exchange_calls-1);
    if (string_view{role} == "root_repair") j.field("root_request", root_requests-1);
    if (string_view{role} == "request") j.field("request", requests-1);
    if (string_view{role} == "post_request")
      j.field("access", access_calls-1).field("request", requests-1);
    if (string_view{role} == "attainment") j.field("proof", label{"proof-", recovered_from}.name);
    if (donor != SIZE_MAX && pool[donor].profile.tree && snapshot[0]) {
      const auto score = pool[donor].profile.total;
      j.field("offered_total", score);
      optional(j, "chart_below_offer", s.exact && s.accepted,
               s.exact && s.total < score ? score - s.total : 0);
    }
    if (s.exact) committed.fields(j);
    else j.field("generation", s.generation).field("epoch", epoch);
    return write(j);
  }

  bool offer(size_t donor, const char* reason) noexcept {
    if (pending || exhausted || !left()) return true;
    const label dir{"grammar-", barriers++};
    path folder{};
    plateau_snapshot s{};
    return join(folder, root, dir.name, err) && session.admit(pool[donor].file, folder, s, err) &&
           settle(dir.name, folder, reason, s, donor);
  }

  // Observe only a committed prefix. A better literal from a donor that
  // has not arrived at the writer yet cannot influence this measurement.
  bool observe_prefix() noexcept {
    path detail{}, unused{};
    if (!join(detail, root, "root-prefix.json", err) ||
        !join(unused, root, "root-prefix.pb", err)) return false;
    auto cap = options.repair;
    cap.expand = false;
    cap.gate = root_detail::gate_policy::base;
    cap.history = &history;
    cap.work_limit = options.prefix_work;
    cap.improve_on = 0; // No publication, pilot only.
    cap.memory_bytes = proof_budget;
    cap.deadline_ns = deadline - left()/2;
    cap.context.epoch = epoch;
    cap.context.generation = committed.generation;
    const char* paths[]{pool[grammar_owner].file, grammar_source};
    root_detail::result r{};
    const bool done = root_detail::solve(paths, 2, unused, detail, cap, r, err);
    if (!done) {
      if (err.code != errc::resource_limit && err.code != errc::unsupported) return false;
      err = {};
    } else {
      previous_root = committed.total;
      previous_root_ua = committed.ua;
    }
    root_work = r.work;
    json_writer j{log()};
    j.object().field("event", "root_prefix").field("scope", "advisory")
      .field("epoch", epoch).field("generation", committed.generation)
      .field("snapshot", snapshot).field("candidate", grammar_owner).field("inputs", 2u);
    root_fields(j, r, cap);
    return write(j);
  }

  bool open_grammar() noexcept {
    grammar_commit imported{};
    plateau_options config{};
    config.memory_mib = options.phase_mib();
    config.adaptive_chart = true;
    config.source = pool[0].file;
    path resume{}, from{}, to{}, staged{};
    if (options.restore) {
      if (!join(resume, root, "import", err) || io::create_directory_exclusive(resume))
        return fail(err, errc::io, 0, "cannot stage shared grammar");
      const char* files[]{"source.pb", "witness.pb", "trace.jsonl", "COMMIT.txt"};
      for (auto file : files)
        if (!join(from, options.restore, file, err) || !join(to, resume, file, err) ||
            !copy_input(from, to, err)) return false;
      size_t source{}, tree{};
      if (!imported.read(resume, intake, err) || !join(staged, resume, files[0], err) ||
          !add(staged, "restored_source", true, source) || !join(to, resume, files[1], err) ||
          !check_tree(to, "restored_witness", imported.total, imported.ua, tree)) return false;
      if (!checked_add(imported.epoch, 1, epoch)) return fail(err, errc::overflow, 0, "epoch overflow");
      config.source = staged;
      json_writer j{log()};
      j.object().field("event", "restore");
      imported.fields(j);
      if (!write(j)) return false;
    }
    const label dir{"grammar-", barriers++};
    path folder{};
    plateau_snapshot initial{};
    plateau_session_limits limits{.combinations=options.combinations,.jobs_per_slice=options.slice_jobs,
      .paths_after=options.paths_after,
      .omit_paths=options.paths_position && string_view{options.paths_position}=="off",
      .adaptive_paths=options.adaptive_paths,
      .path_step=options.path_step};
    if (const auto b = options.online_work) {
      limits.chart_work = b/12;
      limits.membership_work = b/24;
      limits.publication_work = b/48;
      limits.trace_work = b/96;
      limits.producer_work = producer_cap;
      limits.online_regions = options.online_regions;
    }
    if (!join(folder, root, dir.name, err) ||
        !session.open(config, deadline, err, limits) ||
        (options.restore && !session.verify_member(to, err)) ||
        !session.checkpoint(folder, initial, err) ||
        !settle(dir.name, folder, "bootstrap", initial, SIZE_MAX, options.restore ? &imported : nullptr))
      return false;
    // A broad union can consume the whole combination quota before a
    // producer runs. Use the existing deep-tree portfolio boundary. Keep
    // the frozen inputs as exchange donors and admit only materializations.
    if (initial.nodes > 12000 && options.rounds && options.donor_count && !options.cursor_count && !options.online_work) {
      deferred = true;
      json_writer j{log()};
      j.object().field("event", "defer").field("reason", "deep_exchange")
        .field("donors", options.donor_count).field("snapshot", snapshot);
      return write(j);
    }
    for (size_t i = 0; i < options.donor_count && !pending; ++i) {
      if (options.prefix_work && i+1 == options.donor_count && !exhausted && left() &&
          !observe_prefix()) return false;
      if (!offer(i+1, "donor")) return false;
    }
    return true;
  }

  bool limited(const topology_bound_meter& work) noexcept {
    if (err.code != errc::resource_limit && (err.code != errc::none || work.stop == topology_bound_stop::none))
      return false;
    err = {};
    return true;
  }

  // Only an independently replayed upper can sponsor a recovery. Recompute
  // the topology from the *same* frozen evidence, including any branch cuts.
  bool recover() noexcept {
    if (!bounds.have_upper || !score_only || bounds.upper >= pool[best].profile.total ||
        recovered_from == bounds.upper_id || !left()) return true;
    recovered_from = bounds.upper_id;
    const auto target = bounds.upper;
    label proof{"proof-", recovered_from}, file{"attainment-", recovered_from, ".pb"};
    path folder{}, source{}, receipt{}, output{};
    if (!join(folder, root, proof.name, err) || !join(source, folder, "source.pb", err) ||
        !join(receipt, folder, "proof.txt", err) || !join(output, root, file.name, err)) return false;
    bool found{};
    for (unsigned step = 0; step < 2 && !found && left(); ++step) {
      topology_bound_meter work{options.recovery_work};
      work.deadline_ns = deadline - left()/4;
      memory_budget scratch{proof_budget};
      const bool done = step ? recover_joint_refinement(source, target, output, receipt, scratch, work, found, err)
                             : recover_joint_connector(source, target, output, scratch, work, found, err);
      if (!done && !limited(work)) return false;
      if (!checked_add(recovery_work, work.used, recovery_work))
        return fail(err, errc::overflow, 0, "recovery work overflow");
      if (!done) recovery_stop = "resource_limit";
      else if (found) recovery_stop = "recovered";
      else if (string_view{recovery_stop} != "resource_limit") recovery_stop = "unavailable";
      json_writer j{log()};
      j.object().field("event", "recovery").field("proof", proof.name).field("target", target)
        .field("method", step ? "refinement" : "connector").field("recovered", found)
        .field("stop", recovery_stop).field("work", work.used).field("peak_bytes", scratch.peak());
      if (!write(j)) return false;
    }
    if (!found) return true;
    ++recoveries;
    size_t index{};
    if (!add(output, "attainment", false, index)) return false;
    if (pool[index].profile.total != target)
      return fail(err, errc::invalid_graph, index, "recovered score changed at readback");
    return offer(index, "attainment") && prove(index, "attainment");
  }

  // The queried originals share one legal physical parse. Its excess over
  // the incumbent can only prioritize search when that literal still belongs
  // to this generation. This price has no all-topology authority.
  bool condition(size_t id, const joint_request_report& request) noexcept {
    const auto& scores = pool[best].profile.scores;
    uint64_t sites[]{request.site,request.other_site};
    if (!sites[0] || sites[0] > scores.size() || sites[1] > scores.size()) return true;
    const size_t count = sites[1] && sites[1] != sites[0] ? 2 : 1;
    memory_budget memory{proof_budget};
    if (options.route && !remaining()) return true;
    topology_bound_meter work{options.route ? smaller(options.request_work, remaining()) : options.request_work};
    work.deadline_ns = deadline - left()/2;
    graph source;
    joint_condition_result result{memory};
    const bool done = load_joint_graph(grammar_source, source, memory, work, err) &&
        joint_condition(source, {.sites=sites,.count=count,.trace=true}, memory, work, result, err);
    if (!done && !limited(work)) return false;
    if (!charge(work.used)) return false;
    if (!checked_add(conditional_work, work.used, conditional_work))
      return fail(err, errc::overflow, 0, "conditional work overflow");
    bool boosted{};
    const auto incumbent = scores[sites[0]-1] + (count > 1 ? scores[sites[1]-1] : 0);
    if (done && result.feasible && guide_owner == best && best == grammar_owner &&
        (incumbent > result.minimum || (request.required && !request.represented))) {
      // Preserve coverage of the unconstrained portfolio. Boost either a
      // reachable cheaper pair or a flat pair blocked by a missing carrier.
      for (size_t i = 0; i < count; ++i) {
        auto& value = guide.priorities[sites[i]-1];
        value = uint32_t(smaller(UINT32_MAX, uint64_t(value)*2 + 1));
      }
      boosted = true;
    }
    json_writer j{log()};
    j.object().field("event", "condition").field("id", id).field("snapshot", snapshot)
      .field("epoch", epoch).field("generation", committed.generation).field("scope", "restricted")
      .field("complete", done).field("feasible", result.feasible).field("boosted", boosted)
      .field("work", work.used).field("peak_bytes", memory.peak()).field("literal_cost", incumbent)
      .field("actions", result.actions.size()).field("trace", result.trace.size());
    if (options.route) j.field("route", routes-1).field("allowance", work.limit);
    optional(j, "minimum", done && result.feasible, result.minimum);
    // Keep diagnostic output finite. The in-memory query retains every
    // action and one full traceback even when the ledger truncates them.
    constexpr size_t limit = 256;
    j.field("sampled", result.actions.size() > limit || result.trace.size() > limit).key("prices").array();
    for (size_t i = 0; i < result.actions.size() && i < limit; ++i) {
      const auto& a = result.actions[i];
      j.object().field("parent", a.parent).field("slot", a.slot).field("parent_words", a.parent_words);
      optional(j, "edge", a.edge != UINT64_MAX, a.edge);
      optional(j, "minimum", a.minimum != UINT64_MAX, a.minimum);
      j.end();
    }
    j.end().key("steps").array();
    for (size_t i = 0; i < result.trace.size() && i < limit; ++i) {
      const auto& t = result.trace[i];
      j.array().number(t.edge).number(t.parent_word).number(t.child_word).end();
    }
    j.end();
    return write(j);
  }

  // A coverage proof supplies an explicit whole-tree traceback. Rebuild
  // and reprofile it on a separate allowance before touching the writer.
  bool coverage_tree(const char* source, const coverage_result& r, size_t id) noexcept {
    if (r.minimum >= pool[best].profile.total || !left()) return true;
    const label file{"coverage-", id, ".pb"};
    path output{};
    if (!join(output, root, file.name, err)) return false;
    topology_bound_meter work{options.recovery_work};
    work.deadline_ns = deadline;
    bool saved{};
    {
      memory_budget memory{proof_budget};
      graph g;
      saved = load_joint_graph(source, g, memory, work, err) &&
              save_coverage(g, r, output, memory, work, err);
    }
    if (!saved && !limited(work)) return false;
    if (!checked_add(recovery_work, work.used, recovery_work))
      return fail(err, errc::overflow, 0, "coverage reconstruction work overflow");
    recovery_stop = saved ? "recovered" : "resource_limit";
    json_writer j{log()};
    j.object().field("event", "recovery").field("proof", label{"proof-", id}.name)
     .field("target", r.minimum).field("method", "coverage").field("recovered", saved)
     .field("stop", recovery_stop).field("work", work.used);
    if (!write(j)) return false;
    if (!saved) return true;
    size_t index{};
    if (!check_tree(output, "coverage", r.minimum, r.actual_ua, index)) return false;
    ++recoveries;
    return offer(index, "coverage");
  }

  bool g4(g4_method method, uint64_t limit, const char* prior = nullptr, bool quartet = false) noexcept {
    path sidecar{};
    uint64_t quartet_lower{};
    if (!left() || (!prior && (!limit || !snapshot[0]))) return true;
    if (attempts == max_proofs) return fail(err, errc::overflow, attempts, "joint evidence limit");
    const auto id = attempts;
    const label dir{"proof-", id};
    path folder{}, source{}, receipt{}, input{};
    if (!join(folder, root, dir.name, err) || io::create_directory_exclusive(folder) ||
        !join(source, folder, "source.pb", err) || !join(receipt, folder, "proof.txt", err))
      return fail(err, errc::io, id, "cannot stage G4 proof");
    if (prior && !join(input, prior, "source.pb", err)) return false;
    const auto start_ns = clock_ns();
    if (!copy_input(prior ? input : grammar_source, source, err)) return false;
    topology_bound_meter production{limit}, verification{options.verify_work};
    production.deadline_ns = deadline - left()/3;
    verification.deadline_ns = deadline;
    memory_budget scratch{proof_budget}, replay_memory{proof_budget};
    bool published{};
    const char* status = "no_panel";
    if (prior) {
      if (!join(input, prior, "proof.txt", err) || !copy_input(input, receipt, err)) return false;
      if (quartet && (!join(input, prior, "quartet.txt", err) ||
                      !join(sidecar, folder, "quartet.txt", err) || !copy_input(input, sidecar, err))) return false;
      published = true;
    } else if (!produce_g4(method, source, receipt, scratch, production, published, err)) {
      if (!limited(production)) return false;
      status = "production_limit";
    } else if (!published && method == g4_method::coverage) status = "unsupported_scope";
    const auto replay_ns = clock_ns();
    g4_result r{};
    if (published) {
      const bool accepted = quartet ?
          replay_quartet(source, receipt, sidecar, replay_memory, verification, r, quartet_lower, err) :
          replay_g4(source, receipt, replay_memory, verification, r, err);
      if (accepted) {
        if (!same(pool[0].profile.observations, r.observations) ||
            !same(pool[0].profile.reference, r.reference))
          return fail(err, errc::invalid_graph, id, "G4 receipt belongs to a different source basis");
        status = "none";
        method = r.method;
      } else {
        if (!limited(verification)) return false;
        status = "verification_limit";
      }
    }
    const auto verified_ns = clock_ns();
    const auto& v = r.replay;
    const bool verified = v.status == topology_receipt_status::verified;
    const auto before = bounds;
    if (verified) {
      // Imported evidence may be on another grammar. Also check the
      // actual source names, reference and observations against our founder.
      size_t imported{};
      if (prior && !add(source, "prior_source", true, imported)) return false;
      if (!bounds.admit(v, id, err)) return false;
      if (bounds.lower > pool[best].profile.total)
        return fail(err, errc::invalid_graph, id, "G4 lower exceeds a checked literal");
      verified_ids[proof_count++] = id;
      if (v.upper_available && v.upper_bound == bounds.upper && (bounds.upper_id == id || score_only)) {
        bounds.upper_id = id;
        score_only = false;
      }
    }
    const bool shape = method == g4_method::shape;
    const auto raised = before.have_lower && bounds.lower > before.lower ? bounds.lower-before.lower : 0;
    const auto reduced = before.have_upper && bounds.upper < before.upper ? before.upper-bounds.upper : 0;
    json_writer j{log()};
    j.object().field("event", "proof").field("dir", dir.name).field("reason", prior ? "prior" : "g4")
     .field("format", quartet ? "g4-quartet-v1" : "g4-v1").field("method", shape ? "shape" : "coverage").field("version", 1u)
     .field("verified", verified).field("stop", status).field("work", production.used)
     .field("peak_bytes", scratch.peak()).field("verify_work", verification.used)
     .field("verify_peak", replay_memory.peak()).field("production_ns", replay_ns-start_ns)
     .field("verification_ns", verified_ns-replay_ns).field("lower_gain", raised).field("upper_gain", reduced);
    if (!prior) j.field("snapshot", snapshot).field("generation", committed.generation).field("epoch", epoch);
    optional(j, "lower_bound", verified, v.lower_bound);
    optional(j, "upper_bound", v.upper_available, v.upper_bound);
    optional(j, "actual_ua", v.ua_available, v.actual_ua);
    if (verified && shape) {
      if (quartet) j.field("quartet_lower", quartet_lower);
      const auto& p = r.panel;
      j.field("singleton", p.singleton).field("independent", p.independent).field("blocks", p.count)
       .field("preferred", p.preferred).key("totals").array();
      for (auto t : p.totals) j.number(t);
      j.end().key("anchors").array();
      for (auto a : p.anchors) j.number(a);
      j.end();
      // This is an induced triple on every topology. It does not force
      // the closer two tips to be a cherry, or exclude either other arm.
      bundles.triple = true;
      triple_proof = id;
      bundles.a = p.anchors[p.preferred == 2 ? 1 : 0];
      bundles.b = p.anchors[p.preferred == 0 ? 1 : 2];
      bundles.c = p.anchors[2-p.preferred];
    } else if (verified) {
      const auto& c = r.coverage;
      j.field("inside_count", c.inside_count).field("outside_count", c.outside_count)
       .field("states", c.states).field("transitions", c.transitions);
      optional(j, "inside_minimum", c.inside_count, c.inside_minimum);
      optional(j, "outside_minimum", c.outside_count, c.outside_minimum);
    }
    if (!write(j)) return false;
    ++attempts;
    return !verified || shape || coverage_tree(source, r.coverage, id);
  }

  // Nominate a request on the common parent before the root intervention.
  // Neither branch has yet generated a witness or received a new proof.
  bool preview(root_detail::limits& cap, size_t id) noexcept {
    cap.history = &history;
    cap.tick = root_work;
    auto& c = cap.context;
    c.epoch = epoch;
    c.generation = committed.generation;
    c.request = id;
    c.tick = root_work;
    c.previous = previous_root;
    c.previous_ua = previous_root_ua;
    const auto now = pool[best].profile.total;
    if (previous_root > now) c.previous_gain = previous_root - now;
    if (options.unguided || !bounds.have_upper || !bounds.upper || best != grammar_owner ||
        cap.work_limit < 4) return true;
    const auto cutoff = bounds.upper < now ? bounds.upper : bounds.upper - 1;
    topology_bound_meter work{smaller(options.request_work, cap.work_limit / 4)};
    work.deadline_ns = cap.deadline_ns;
    memory_budget scratch{proof_budget};
    joint_request_report q{};
    if (!preview_joint_request(grammar_source, pool[best].file, committed.generation,
                               cutoff, scratch, work, q, err)) {
      if (!limited(work)) return false;
      c.preview_capped = true;
    } else if (string_view{q.status} == "nominated") {
      c.nominated = true;
      c.present = q.present;
      c.absent = q.absent;
      c.positions = q.positions;
      c.cut = q.cut;
    }
    c.preview_work = work.used;
    cap.work_limit -= work.used;
    return true;
  }

  uint64_t remaining() const noexcept { return options.menu.budget - route_work; }

  bool charge(uint64_t amount) noexcept {
    if (!options.route) return true;
    if (amount > remaining()) return fail(err, errc::overflow, amount, "producer budget overrun");
    route_work += amount;
    return true;
  }

  // Every slot, including a deliberate hold, sees the same complete pricing
  // pass. Admission goes through the single writer and can itself expose a
  // strict recombinant. Re-read the committed literal before the next slot.
  bool retain_batch() noexcept {
    const auto initial = grammar_owner;
    for (size_t slot = 0; slot < options.batch && retentions < options.retain; ++slot) {
      if ((options.route && !remaining()) || !snapshot[0] || pending || exhausted || !left() || bounds.closed() ||
          pool[best].profile.total != committed.total) break;
      const auto id = retentions++;
      const label file{"retain-", id, ".pb"}, trace{"retain-", id, ".json"};
      path output{}, detail{};
      if (!join(output, root, file.name, err) || !join(detail, root, trace.name, err)) return false;
      const char* paths[2+max_inputs]{pool[grammar_owner].file, grammar_source};
      size_t n = 2;
      for (size_t i = 1; i <= options.donor_count; ++i)
        if (i != grammar_owner && !pool[i].duplicate) paths[n++] = pool[i].file;
      auto cap = options.retention_limits(id);
      if (options.route) cap.work_limit = remaining();
      cap.memory_bytes = proof_budget;
      cap.deadline_ns = deadline - left()/2;
      cap.sheaf = &sheaf;
      cap.tick = retention_work;
      cap.context.epoch = epoch;
      cap.context.generation = committed.generation;
      cap.context.request = id;
      root_detail::result r{};
      const bool done = root_detail::solve(paths, n, output, detail, cap, r, err);
      if (!done) {
        if (err.code != errc::resource_limit && err.code != errc::unsupported) return false;
        err = {};
      }
      if (!charge(r.work)) return false;
      if (!checked_add(retention_work, r.work, retention_work))
        return fail(err, errc::overflow, id, "retention work overflow");
      json_writer j{log()};
      j.object().field("event", "retention").field("id", id).field("scope", "advisory")
        .field("epoch", epoch).field("generation", committed.generation).field("snapshot", snapshot)
        .field("candidate", grammar_owner).field("inputs", n).field("incumbent", committed.total)
        .field("searches", searches).field("complete", done);
      if (options.route) j.field("route", routes-1).field("allowance", cap.work_limit);
      root_fields(j, r, cap);
      if (!write(j)) return false;
      if (!done || !r.verified) continue;
      if (r.total != committed.total || r.retention.mark == root_detail::none)
        return fail(err, errc::invalid_graph, id, "ineligible retention witness");
      size_t index{};
      if (!check_tree(output, "retention", r.total, r.ua, index) || !offer(index, "retention")) return false;
      // Prioritize a fresh proof at a known floor. The score comparison
      // alone never seals an upper endpoint or establishes closure.
      if (bounds.have_lower && committed.total == bounds.lower) break;
    }
    return initial == grammar_owner || (prove(best, "retention") && recover());
  }

  size_t root_inputs(const char** paths) const noexcept {
    paths[0] = pool[best].file;
    paths[1] = grammar_source;
    size_t n = 2;
    for (size_t i = 1; i <= options.donor_count; ++i)
      if (i != best && !pool[i].duplicate) paths[n++] = pool[i].file;
    return n;
  }

  struct resumed_call {
    root_detail::result result{};
    bool done{};
  };

  // Run the cheap prefix and make the schedule decision while its buffers
  // are live. A winning wide call continues in-place. Its remaining work
  // and any publication are accounted by root_request after the route event.
  bool rank_first(routing::pilot& pilot, resumed_call& ready) noexcept {
    if (!pilot.allowance) { pilot.failed("work_cap",0); return true; }
    const label file{"root-",root_requests,".pb"}, trace{"root-",root_requests,".json"};
    path output{}, detail{};
    if (!join(output,root,file.name,err) || !join(detail,root,trace.name,err)) return false;
    const char* paths[2+max_inputs]{};
    const auto n = root_inputs(paths);
    auto cap = options.repair;
    cap.probe = &pilot;
    cap.expand = true;
    cap.additions = 65536;
    cap.improve_on = pool[best].profile.total;
    cap.memory_bytes = proof_budget;
    cap.work_limit = remaining();
    cap.deadline_ns = deadline - left()/2;
    cap.context.epoch = epoch;
    cap.context.generation = committed.generation;
    cap.context.request = root_requests;
    auto& r = ready.result;
    ready.done = root_detail::solve(paths,n,output,detail,cap,r,err);
    if (!ready.done && err.code != errc::resource_limit && err.code != errc::unsupported)
      return false;
    if (pilot.work > pilot.allowance || pilot.work > r.work || (!pilot.resumed && pilot.work != r.work))
      return fail(err,errc::invalid_graph,0,"inconsistent rank work split");
    if (pilot.resumed) {
      r.work -= pilot.work;
      r.grammar_work = r.chart_work = 0;
    } else if (!ready.done) err = {};
    if (!charge(pilot.work)) return false;
    pilot.d.work += pilot.work;
    if (!remaining()) { pilot.d.choice = arm::off; pilot.d.reason = "work_cap"; }
    rank_work += pilot.work;
    return true;
  }

  // Every strict producer receives the same paused grammar and donor basis.
  // Exchange always checks its best tree, even when it ties the incumbent.
  bool root_request(arm method = arm::base, const resumed_call* ready = nullptr) noexcept {
    if (!(options.route ? remaining() : options.root_work) || !snapshot[0] || pending ||
        exhausted || (!ready && !left())) return true;
    // Unchanged frontiers can still admit a different producer on a later
    // slice. Suppress only methods already attempted at this exact fork.
    if (root_owner != best || root_generation != committed.generation) {
      root_owner = best;
      root_generation = committed.generation;
      attempted_methods = 0;
    }
    const auto bit = 1u << static_cast<unsigned>(method);
    if (attempted_methods & bit) {
      if (!options.route) return true;
      json_writer j{log()};
      j.object().field("event", "route_skip").field("route", routes-1)
        .field("producer", routing::name(method)).field("reason", "unchanged")
        .field("candidate", best).field("generation", committed.generation);
      return write(j);
    }
    attempted_methods |= bit;
    static_assert(max_inputs + 2 <= root_detail::input_limit);
    const bool uphill = method == arm::uphill, exchange = method == arm::exchange;
    const auto id = uphill ? uphill_calls++ : exchange ? exchange_calls++ : root_requests++;
    const auto* prefix = uphill ? "uphill-" : exchange ? "exchange-" : "root-";
    const auto* kind = uphill ? "uphill" : exchange ? "exchange" : "root_repair";
    const label file{prefix, id, ".pb"}, trace{prefix, id, ".json"};
    path output{}, detail{};
    if (!join(output, root, file.name, err) || !join(detail, root, trace.name, err)) return false;
    const char* paths[2+max_inputs]{};
    const auto n = root_inputs(paths);
    auto cap = uphill ? options.joint : options.repair;
    if (options.route) {
      cap.expand = method == arm::expand || method == arm::wide;
      if (cap.expand) cap.additions = method == arm::wide ? 65536 : 3;
      cap.context.epoch = epoch;
      cap.context.generation = committed.generation;
      cap.context.request = id;
    }
    cap.memory_bytes = proof_budget;
    cap.improve_on = pool[best].profile.total;
    cap.deadline_ns = deadline - left()/2;
    cap.work_limit = options.route ? remaining() : options.root_work;
    if (exchange && options.access_gate && string_view{options.access_gate} != "loss" &&
        searches < options.access_rounds)
      cap.novelty = &exchange_rules;
    if (cap.temporal && !preview(cap, id)) return false;
    root_detail::result r{};
    if (ready) r = ready->result;
    const bool done = ready ? ready->done :
                      exchange ? plateau::exchange(paths, n, output, cap, r, err)
                               : root_detail::solve(paths, n, output, detail, cap, r, err);
    r.work += cap.context.preview_work;
    if (!charge(r.work)) return false;
    if (!done) {
      if (err.code != errc::resource_limit && err.code != errc::unsupported) return false;
      err = {};
    }
    auto& used = uphill ? uphill_work : exchange ? exchange_work : root_work;
    if (!checked_add(used, r.work, used))
      return fail(err, errc::overflow, id, "root work overflow");
    const auto previous = pool[best].profile.total;
    const bool eligible = done && r.verified && r.total < previous;
    json_writer j{log()};
    j.object().field("event", kind).field("id", id).field("scope", "advisory")
      .field("epoch", epoch).field("generation", committed.generation).field("snapshot", snapshot)
      .field("candidate", best).field("inputs", n).field("incumbent", previous)
      .field(uphill ? "admissible" : "eligible", eligible);
    if (options.route) j.field("route", routes-1).field("allowance", cap.work_limit)
      .field("complete", done).field("producer", routing::name(method));
    if (ready) j.field("reused_rank",true);
    if (cap.novelty) {
      if (exchange_rules.work > r.work)
        return fail(err, errc::overflow, id, "exchange index exceeded charged work");
      novelty_work += exchange_rules.work;
      j.field("novelty_work", exchange_rules.work).field("novelty_valid", exchange_rules.valid)
        .field("novelty_bytes", exchange_rules.bytes);
    }
    root_fields(j, r, cap);
    if (!write(j)) return false;
    if (done && cap.temporal) {
      previous_root = pool[best].profile.total;
      previous_root_ua = pool[best].profile.ua;
    }
    if (!eligible && uphill && remaining()) return root_request(arm::base);
    if (!eligible) return true;
    // The intake pass checks the saved literal against the pinned basis. A
    // pending admission never turns the repair forecast into a certificate.
    size_t index{};
    return check_tree(output, kind, r.total, r.ua, index) &&
           offer(index, kind) && prove(best, kind) && recover();
  }

  bool producers() noexcept {
    if (!options.route) return retain_batch() && (bounds.closed() || root_request());
    if (!remaining() || !snapshot[0] || pending || exhausted || !left()) return true;
    const auto allowance = remaining();
    const auto& owner = pool[best].profile;
    const joint_profile* donors[max_inputs]{};
    size_t count{};
    for (size_t i = 1; i <= options.donor_count; ++i)
      if (i != best && !pool[i].duplicate) donors[count++] = &pool[i].profile;
    const auto gap = bounds.have_lower ? owner.total - bounds.lower : owner.total;
    const bool can_retain = retentions < options.retain && committed.total == owner.total;
    routing::decision d;
    if (!routing::decide(options.menu, owner, donors, count, committed.nodes, committed.edges,
                         gap, allowance, deadline, can_retain, routes != 0, schedule, previous_cost,
                         last_owner_total == owner.total, d, err) || !charge(d.work)) return false;
    // The second measurement is observational. Keep the chosen schedule
    // and rebuild the chart against the new committed grammar.
    const bool measure = d.buy || (routes == 1 && watch.initialized);
    routing::pilot pilot{options.menu,d,remaining()};
    resumed_call ready{};
    if (measure) {
      if (options.watch) {
        pilot.watch = &watch;
        // Never start a continuation which root_request would skip.
        pilot.reuse = root_owner != best || root_generation != committed.generation ||
                      !(attempted_methods & (1u << static_cast<unsigned>(arm::wide)));
      }
      if (!rank_first(pilot,ready)) return false;
    }
    decision_work += d.work;
    if (!routes) schedule = d.choice;
    const auto id = routes++;
    last_owner_total = owner.total;
    json_writer j{log()};
    j.object().field("event", "route").field("id", id).field("policy", options.route)
      .field("scope", "advisory").field("budget", allowance).field("work", d.work)
      .field("snapshot", snapshot).field("epoch", epoch).field("generation", committed.generation)
      .field("searches", searches).field("candidate", best).field("incumbent", owner.total)
      .field("reason", d.reason).field("selected", routing::name(d.choice))
      .field("estimate", d.estimate).field("previous_cost", previous_cost)
      .field("contested", d.contested).field("can_retain", can_retain).key("features").array();
    for (auto v : d.features) j.number(v);
    j.end();
    routing::gate_fields(j,d);
    if (measure) pilot.fields(j);
    if (!write(j)) return false;
    if (d.choice == arm::off || d.choice == arm::abstain || routing::deferred(d.choice)) return true;
    if (d.choice == arm::retain && !retain_batch()) return false;
    if (!bounds.closed() && !root_request(d.choice == arm::retain ? arm::base : d.choice,
                                          pilot.resumed ? &ready : nullptr)) return false;
    return true;
  }

  bool request() noexcept {
    // At most one named batch per slice. The ordinary signed producers
    // retain their own opportunity even if all named trials fail.
    if ((options.route && !remaining()) || options.unguided || !bounds.have_upper || !bounds.upper ||
        pending || exhausted || best != grammar_owner || !left()) return true;
    if (requested_on == best && requested_generation == committed.generation &&
        requested_upper == bounds.upper) return true;
    requested_on = best;
    requested_generation = committed.generation;
    requested_upper = bounds.upper;
    const auto id = requests++;
    // If replay established a better score without a literal, asking for a
    // strictly lower one would also exclude the construction we need.
    const auto cutoff = bounds.upper < pool[best].profile.total ? bounds.upper : bounds.upper - 1;
    const label file{"request-", id, ".pb"}, trace{"request-", id, ".json"};
    path output{}, detail{};
    if (!join(output, root, file.name, err) || !join(detail, root, trace.name, err)) return false;
    joint_request_report q{};
    topology_bound_meter work{options.route ? smaller(options.request_work, remaining()) : options.request_work};
    work.deadline_ns = deadline - left()/2;
    memory_budget scratch{proof_budget};
    const bool done = build_joint_request(grammar_source, pool[best].file, output, detail,
                                          committed.generation, cutoff, scratch, work, q, err, &cut_mask,
                                          options.contacts ? &bundles : nullptr);
    if (!done && !limited(work)) return false;
    // A speculative losing donor can be very expensive to admit. Require
    // an actual missing clade and a live conditional obligation to buy it.
    const bool eligible = done && q.verified && (q.total <= pool[best].profile.total ||
        ((q.required || q.forbidden) && q.new_clade));
    if (!charge(work.used)) return false;
    if (!checked_add(request_work, work.used, request_work))
      return fail(err, errc::overflow, 0, "request work overflow");
    json_writer j{log()};
    j.object().field("event", "request").field("id", id).field("proof", label{"proof-", bounds.upper_id}.name)
      .field("epoch", epoch).field("generation", committed.generation).field("snapshot", snapshot)
      .field("candidate", best).field("cutoff", cutoff).field("scope", "advisory")
      .field("status", done ? q.status : "resource_limit").field("verified", done && q.verified)
      .field("eligible", eligible).field("new_clade", q.new_clade).field("cut_words", cut_mask.size())
      .field("cut", q.cut).field("required", q.required).field("forbidden", q.forbidden)
      .field("represented", q.represented).field("present", q.present).field("absent", q.absent)
      .field("site", q.site).field("other_site", q.other_site).field("positions", q.positions)
      .field("scanned", q.scanned).field("work", work.used).field("peak_bytes", scratch.peak());
    if (options.route) j.field("route", routes-1).field("allowance", work.limit);
    if (options.contacts) {
      j.field("trials", q.trials).field("contacts", q.contacts).field("bank_hits", q.bank_hits)
       .field("bank_misses", q.bank_misses).field("bank_fallbacks", q.bank_fallbacks)
       .field("bank_bytes", q.bank_bytes).field("bank_work", q.bank_work)
       .field("direct_work", q.direct_work).field("triple_realized", q.triple_realized);
      if (options.adaptive) j.field("reuse_policy", q.reuse_policy).field("reuse_age", q.reuse_age);
      if (options.persistent_mib)
        j.field("persistent_hits", q.persistent_hits).field("persistent_resets", q.persistent_resets)
         .field("persistent_bytes", bank.bytes()).field("persistent_work", q.persistent_work);
      if (uses_contact_pilot(bundles.order))
        j.field("pilot_triples", q.pilot_triples).field("positive_triples", q.positive_triples)
         .field("pilot_work", q.pilot_work).field("mode_iterations", q.mode_iterations);
      if (bundles.triple) j.field("shape_proof", label{"proof-", triple_proof}.name);
      if (options.preserve) j.field("preserved_clade", q.preserved_clade);
    }
    optional(j, "total", done && q.verified, q.total);
    optional(j, "actual_ua", done && q.verified, q.ua);
    if (!write(j)) return false;
    if (!done) return true;
    cut = q.cut;
    if (!condition(id, q)) return false;
    if (!q.verified) return true;
    size_t index{};
    const auto previous = best, generation = committed.generation;
    if (!check_tree(output, "request", q.total, q.ua, index)) return false;
    json_writer decision{log()};
    decision.object().field("event", "offer").field("request", id).field("snapshot", snapshot)
      .field("candidate", index).field("previous", previous).field("generation", committed.generation)
      .field("epoch", epoch).field("total", q.total).field("actual_ua", q.ua)
      .field("decision", index == previous ? "duplicate" : eligible ? "submit" : "screened")
      .field("direct_gain", pool[previous].profile.total > q.total ? pool[previous].profile.total-q.total : 0);
    if (!write(decision)) return false;
    if (!eligible || index == previous) return true;
    if (!offer(index, "request")) return false;
    // Reprice a forced new cut even if admitting it did not lower TOTAL.
    if (previous == best && (generation == committed.generation || (!q.required && !q.forbidden)))
      return true;
    return prove(best, "request") && recover();
  }

  // Structural gates compare only with this round's exchange. The cheaper
  // loss control reads the two profiles directly. An incomplete comparison
  // leaves the ordinary quote eligible under its remaining cap.
  bool gate_access(size_t round, size_t prior, uint64_t& allowance, bool& buy) noexcept {
    const auto mix = [](uint64_t x) noexcept {
      x = (x^(x>>30))*0xbf58476d1ce4e5b9ULL;
      x = (x^(x>>27))*0x94d049bb133111ebULL;
      return x^(x>>31);
    };
    uint64_t identity{};
    for (size_t i = 0; i < 8; ++i) identity = (identity << 8) | pool[0].profile.observations.bytes[i];
    const auto draw = mix(identity ^ options.seed ^ mix(requests)) % 1'000'000;
    const auto overhead = smaller(allowance, 12);
    plateau::exchange_limits cap{};
    cap.memory_bytes = proof_budget;
    cap.work_limit = allowance - overhead;
    cap.deadline_ns = deadline - left()/2;
    root_detail::novelty_result r{};
    const string_view mode{options.access_gate};
    if (mode == "loss") {
      r.complete = cap.work_limit != 0;
      r.stop = "complete";
    } else if (cap.work_limit && !root_detail::novelty(grammar_source, cap, exchange_rules, r, err)) {
      if (err.code != errc::resource_limit && err.code != errc::unsupported) return false;
      err = {};
    }
    if (r.work > cap.work_limit) return fail(err, errc::overflow, round, "novelty work overflow");
    topology_bound_meter profile{cap.work_limit-r.work};
    profile.deadline_ns = cap.deadline_ns;
    uint64_t lost{}, gained{};
    bool complete = r.complete;
    if (complete && mode != "novelty") {
      const auto& a = pool[prior].profile;
      const auto& b = pool[best].profile;
      uint64_t distance{};
      if (!joint_profile_distance(a, b, profile, distance, err)) {
        if (!limited(profile)) return false;
        complete = false;
      } else {
        // L1 distance equals the sum of gains and losses. Each side
        // fits its own checked total even if their sum with TOTAL does not.
        lost = uint64_t((__uint128_t{distance} + b.total - a.total) / 2);
        gained = distance - lost;
      }
    }
    const auto spent = overhead + r.work + profile.used;
    if (!charge(spent)) return false;
    access_gate_work += spent;
    const bool structural = r.novel && (r.new_roots || r.opportunities);
    const bool pass = mode == "loss" ? lost >= 4 :
                      structural && (mode == "novelty" || (lost && lost >= r.opportunities));
    const bool explore = spent < allowance && complete && !pass && draw < options.access_explore;
    buy = spent < allowance && (!complete || pass || explore);
    const auto* reason = spent == allowance ? "work_cap" : !complete ? "unavailable" :
                         explore ? "explore" : pass ? options.access_gate :
                         mode != "loss" && !structural ? "no_opportunity" : "low_transfer";
    json_writer j{log()};
    j.object().field("event", "access_gate").field("id", access_gates++).field("scope", "advisory")
      .field("mode", options.access_gate).field("snapshot", snapshot).field("epoch", epoch)
      .field("generation", committed.generation).field("round", round).field("route", routes-1)
      .field("request", requests-1).field("candidate", best).field("prior_candidate", prior)
      .field("allowance", allowance).field("work", spent).field("remaining", remaining())
      .field("peak_bytes", r.peak_bytes).field("complete", complete)
      .field("stop", !cap.work_limit ? "decision_limit" : r.complete && !complete ? "profile_limit" : r.stop)
      .field("novel", r.novel).field("new_rules", r.new_rules).field("new_roots", r.new_roots)
      .field("opportunities", r.opportunities).field("profile_work", profile.used)
      .field("lost", lost).field("gained", gained).field("draw", draw)
      .field("explore", explore).field("buy", buy).field("reason", reason);
    access_buys += buy;
    access_explorations += buy && explore;
    allowance -= spent;
    return write(j);
  }

  // Measure at a committed barrier. A failed stage breaks the comparison,
  // even when an older observation had the same owner or generation.
  bool access_stage(const char* stage, size_t round, size_t request_owner = SIZE_MAX) noexcept {
    const bool after_request = request_owner != SIZE_MAX;
    if (round >= options.access_rounds || (options.access_request_only && !after_request)) return true;
    if (!snapshot[0] || pending || best != grammar_owner || !remaining() ||
        !left() || bounds.closed()) {
      access_history.invalidate();
      return true;
    }
    auto allowance = smaller(options.access_work, remaining());
    if (options.access_gate && after_request) {
      bool buy{};
      if (!gate_access(round, request_owner, allowance, buy)) return false;
      if (!buy) {
        access_history.invalidate();
        return true;
      }
    }
    const auto id = access_calls++;
    const label file{"access-", id, ".pb"}, trace{"access-", id, ".json"};
    path output{}, detail{};
    if (!join(output, root, file.name, err) || !join(detail, root, trace.name, err)) return false;
    const char* paths[2+max_inputs]{};
    const auto n = root_inputs(paths);
    const bool intervene = after_request && options.post_request && !exhausted;
    root_detail::access_limits cap{};
    if (intervene) cap.mode = options.action;
    cap.panel = options.access_panel;
    cap.screen = options.access_screen;
    cap.singleton = options.access_singleton;
    cap.incremental = options.access_incremental;
    cap.work_limit = allowance;
    cap.deadline_ns = deadline - left()/2;
    cap.memory_bytes = proof_budget;
    cap.improve_on = pool[best].profile.total;
    cap.context.epoch = epoch;
    cap.context.generation = committed.generation;
    cap.context.request = id;
    root_detail::access_result r{};
    const auto prior = access_history.valid;
    const bool done = root_detail::access(paths, n, intervene ? output : nullptr, detail,
                                         cap, access_history, r, err);
    if (!charge(r.work)) return false;
    access_work += r.work; // A subset of the finite route allowance.
    const bool complete = done && r.complete;
    if (!complete) access_history.invalidate();
    const bool unsupported = !done && err.code == errc::unsupported;
    if (!done) {
      if (!unsupported && err.code != errc::resource_limit) return false;
      err = {};
    }
    const bool eligible = complete && intervene && r.verified && r.total < cap.improve_on;
    json_writer j{log()};
    j.object().field("event", "access").field("id", id).field("scope", "advisory")
      .field("stage", stage).field("round", round).field("candidate", best)
      .field("snapshot", snapshot).field("epoch", epoch).field("generation", committed.generation)
      .field("mode", intervene ? options.post_request : "observe").field("screened", cap.screen)
      .field("prior", prior).field("incumbent", cap.improve_on).field("inputs", n)
      .field("allowance", cap.work_limit).field("work", r.work).field("remaining", remaining())
      .field("complete", complete).field("eligible", eligible).field("verified", complete && r.verified)
      .field("stop", done ? r.stop : unsupported ? "unsupported" : "resource_limit")
      .field("peak_bytes", r.peak_bytes).field("grammar_work", r.grammar_work)
      .field("identity_work", r.identity_work).field("screen_work", r.screen_work)
      .field("chart_work", r.chart_work).field("quote_work", r.quote_work)
      .field("repair_work", r.repair_work).field("publication_work", r.publication_work).field("products", r.products)
      .field("rows", r.rows).field("marks", r.marks).field("roots", r.roots);
    if (cap.singleton) {
      j.field("singleton", true).field("incremental", cap.incremental);
      if (cap.incremental)
        j.field("reused_nodes", r.reused_nodes).field("reused_rows", r.reused_rows)
          .field("reused_roots", r.reused_roots).field("invalidated", r.invalidated)
          .field("cache_bytes", r.cache_bytes).field("cache_work", r.cache_work);
    }
    if (routes) j.field("route", routes-1);
    if (after_request) j.field("request", requests-1);
    optional(j, "lower_bound", bounds.have_lower, bounds.lower);
    optional(j, "upper_bound", bounds.have_upper, bounds.upper);
    optional(j, "total", complete && r.verified, r.total);
    optional(j, "actual_ua", complete && r.verified, r.ua);
    if (complete) {
      j.field("trace", trace.name).field("newly", r.newly);
      j.key("curve").array();
      for (unsigned i = 0; i < (cap.singleton ? 2u : 3u); ++i) j.number(r.a[i]);
      j.end().key("selected").array();
      for (const auto k : r.selected) if (k != root_detail::none) j.number(k);
      j.end();
    }
    if (!write(j)) return false;
    if (!eligible) return true;
    ++post_repairs;
    size_t index{};
    return check_tree(output, "post_request", r.total, r.ua, index) &&
           offer(index, "post_request") && prove(best, "post_request") && recover();
  }

  bool can_repair() const noexcept {
    return !options.online_work && exhausted && pending && !repaired && snapshot[0] && session_best == best &&
           pool[best].profile.total < committed.total;
  }

  // Only after the writer and final witness have had their opportunity.
  // Never combine credits from two partitions. Admission takes the maximum
  // of independently replayed complete-domain bounds.
  bool discover_lower() noexcept {
    if (!bounds.have_lower || !bounds.have_upper || pool[best].profile.total < bounds.upper) return true;
    lower_method first = lower_method::ordinary;
    for (unsigned round = 0; round < 2 && left() && !bounds.closed(); ++round) {
      const auto allowance = smaller(options.proof_work, options.proof_total_work - fresh_proof_work);
      const auto verify = smaller(options.verify_work, options.verify_total_work - fresh_verify_work);
      // A smaller allowance than the last observed intake cannot reliably
      // pay even for the common witness and census. Do not retry a stop.
      if (allowance < 2 || allowance - 1 <= basis.intake || !verify || cannot_replay(verify) ||
          (round && !verified_discoveries)) break;
      const auto began = clock_ns();
      lower_probe probe{};
      size_t id = best;
      probe.selection = 1;
      if (!round) {
        // A missing counted partition is evidence that the first proposal
        // was too expensive. Concentrate work on W's excess columns. If a
        // partition already sealed, try a changed witness or another width.
        if (basis.leaves > 4096) first = lower_method::complement;
        else if (!basis.blocks) first = lower_method::witness_blocks;
        else if (basis_owner == best) first = lower_method::support_blocks;
        probe.method = first;
      } else {
        // A witness partition that failed to lift the floor may have
        // missed correlations with zero-excess columns. Give the complete
        // conflict cover a turn unless it already won the ordinary proof.
        if (first == lower_method::witness_blocks && !last_gain && !basis.cover_won)
          probe.method = lower_method::cover;
        else if (first == lower_method::support_blocks || first == lower_method::complement)
          probe.method = lower_method::witness_blocks;
        else
          probe.method = lower_method::support_blocks;
      }
      if (options.proof_discover_ordinary) probe.method = lower_method::ordinary;
      if (round && probe.method == lower_method::ordinary) {
        // The ordinary control may buy a second distinct profile. Spend
        // at most 1% on comparisons, never trusting a partial distance.
        // Preserve the last intake estimate plus at least one unit of
        // new work after paying for scheduling and witness comparison.
        topology_bound_meter meter{smaller(allowance / 100, allowance - 2 - basis.intake)};
        meter.deadline_ns = deadline;
        for (size_t i = 0; i < pool.size() && meter.take(); ++i) {
          const auto& c = pool[i];
          if (i == best || !c.profile.tree || c.duplicate) continue;
          if (c.profile.scores.size() > meter.limit - meter.used) break;
          uint64_t distance{};
          if (!joint_profile_distance(c.profile, pool[best].profile, meter, distance, err)) {
            if (err.code != errc::resource_limit) return false;
            err = {};
            break;
          }
          if (distance > probe.distance) {
            probe.distance = distance;
            id = i;
          }
        }
        probe.selection += meter.used;
      }
      const auto end = clock_ns();
      if (began && end >= began) probe.selection_ns = end - began;
      if (!prove(id, "discovery", probe.distance, nullptr, &probe)) return false;
    }
    return true;
  }

  // Use one paused writer throughout. Only a checked strict decrease is
  // eligible. Proofs bought before admission retain their own source.
  bool construct() noexcept {
    uint64_t balance = options.construct_work;
    tbr::bank messages;
    const auto* follow = constructive::continuation(options.construct);
    const auto limit = (follow ? 2 : 1) * options.construct_passes;
    // A neutral addition may leave the old literal at the chart root. Only
    // the immediately following local job borrows the new physical tree.
    size_t alternative = SIZE_MAX;
    for (size_t pass = 0; pass < limit && balance && left() &&
         !pending && !exhausted && !bounds.closed() && snapshot[0]; ++pass) {
      // A cold chart may prefer a different ordering of an equal-score tree.
      // Keep the imported ordering exactly while it still defines this epoch.
      path input{}, output{};
      const bool active = alternative != SIZE_MAX;
      const auto* policy = active ? follow : follow ? "neutral" : options.construct;
      const bool imported = !active && options.restore && barriers == 1;
      const label name{"construct-", pass, ".pb"};
      if ((imported && !join(input, root, "import/witness.pb", err)) ||
          !join(output, root, name.name, err)) return false;
      const char* witness = active ? pool[alternative].file : imported ? input : pool[grammar_owner].file;
      auto grant = balance;
      if (options.online_work) {
        // Price the possible donor and both readbacks before spending on
        // the search. Preserve proof budgets and every paid producer job.
        const auto free = producer_cap - paid_producer;
        const auto need = 3 * last_intake;
        const auto room = intake.limit - intake.used;
        const auto delta = need > room ? need - room : 0;
        const bool fit = (!delta || options.online_release) && delta <= free / 2 && free > delta + 1;
        grant = fit ? smaller(balance, free - delta - 1) : 0;
        json_writer reserve{log()};
        reserve.object().field("event","tbr-reserve").field("pass",pass)
          .field("transfer",fit ? delta : 0).field("grant",grant);
        if (!write(reserve)) return false;
        if (!grant) break;
        intake.limit += delta;
        producer_cap -= delta;
      }
      topology_bound_meter work{grant};
      work.deadline_ns = deadline - left()/4;
      constructive::report r{};
      alternatives::report ar{};
      tbr::report tr{};
      const auto began = clock_ns();
      uint64_t peak{};
      bool complete{};
      {
        memory_budget scratch{proof_budget};
        if (options.reconnect) {
          complete = tbr::propose(witness,output,options.tbr_positions,true,tr,scratch,work,err,
                                  options.tbr_smaller,options.tbr_reuse ? &messages : nullptr);
          r.literal = tr.literal;
          r.start = r.sixth = tr.start;
          r.terminal = tr.best;
          r.offers = tr.evaluated;
          r.refinements = tr.refinements;
          r.offered = complete && tr.available && tr.best < tr.literal;
          if (tr.available) r.reason = r.offered ? "strict" : "no_gain";
          if (r.offered) r.status = "offered";
        } else if (options.nni_mode) {
          complete = alternatives::propose(grammar_source,witness,output,options.nni,true,ar,scratch,work,err);
          r.literal = ar.literal;
          r.start = r.sixth = ar.start;
          r.terminal = ar.best;
          r.offers = ar.moves;
          r.refinements = ar.refined;
          r.hits = ar.hits;
          r.misses = ar.misses;
          r.offered = complete && ar.available && ar.best < (options.nni.refine ? ar.literal : ar.start);
          if (ar.available) r.reason = r.offered ? "strict" : "no_gain";
          if (r.offered) r.status = "offered";
        } else {
          complete = constructive::propose(witness, policy, output, r, scratch, work, err);
        }
        peak = scratch.peak();
      }
      if (!complete && !limited(work)) return false;
      balance -= work.used;
      if (options.online_work) {
        producer_cap -= work.used;
        construction_paid += work.used;
        if (!session.producer_limit(producer_cap, err)) return false;
      }
      json_writer j{log()};
      j.object().field("event", "construct").field("policy", policy);
      if (options.reconnect) {
        if (options.tbr_reuse)
          j.field("reused",tr.reused).field("bank_bytes",messages.memory.current())
           .field("bank_hits",tr.hits).field("bank_probes",tr.probes);
        j.field("cuts",tr.cuts).field("expanded",tr.expanded).field("pairs",tr.pairs)
          .field("evaluated",tr.evaluated).field("pruned",tr.pruned).field("skipped",tr.skipped)
          .field("sites",tr.sites).field("messages",tr.messages).field("positions",tr.positions)
          .field("both",tr.both).field("cut",tr.cut).field("first",tr.first).field("second",tr.second);
      }
      if (options.nni_mode) {
        j.field("nni_mode", options.nni_mode).field("scanned", ar.scanned).field("unique", ar.unique)
          .field("eligible", ar.eligible).field("improving", ar.improving).field("novel", ar.novel)
          .field("source_price", ar.source).field("truncated", ar.truncated).field("sites", ar.sites);
        if (ar.position!=UINT64_MAX) j.field("position", ar.position);
      }
      if (follow) {
        j.field("requested", options.construct).field("active", active);
        if (active) j.field("alternative", alternative);
      }
      if (r.far_checks || r.stable) j.field("far_checks", r.far_checks).field("stable", r.stable);
      j.field("pass", pass).field("snapshot", snapshot).field("imported", imported)
        .field("status", complete ? r.status : "limit").field("reason", complete ? r.reason : "resource")
        .field("literal", r.literal).field("start", r.start).field("sixth", r.sixth)
        .field("terminal", r.terminal).field("count", r.count).field("ternary", r.ternary)
        .field("offers", r.offers).field("second_offers", r.second_offers)
        .field("low", r.low).field("high", r.high).field("ties", r.ties).field("selected", r.selected)
        .field("refinements", r.refinements).field("refinement", r.refinement)
        .field("crossings", r.crossings).field("crossed", r.crossed)
        .field("scans",r.scans).field("reserved",r.reserved).field("local_checks",r.local_checks)
        .field("windows", r.region.windows).field("equal",r.region.equal)
        .field("different",r.region.different).field("kept",r.region.kept)
        .field("carried",r.region.carried).field("span",r.region.span)
        .field("changed_sites",r.region.first).field("shifted",r.region.shifted)
        .field("debit", r.debit).field("hits", r.hits).field("misses", r.misses)
        .field("work", work.used).field("remaining", balance).field("peak_bytes", peak)
        .field("elapsed_ns", clock_ns()-began).key("moves").array();
      if (complete && !r.ternary && !r.crossed && !r.region.windows)
        for (size_t i = 0; i < r.count; ++i) {
          const auto& m = r.moves[i];
          j.object().field("parent", m.parent).field("stay", m.stay).field("swap", m.swap)
           .field("sibling", m.sibling).field("debit", m.debit).field("gain", m.gain).end();
        }
      j.end();
      if (!write(j)) return false;
      if (!complete || !r.offered) break;
      if (r.literal != (active ? pool[alternative].profile.total : committed.total) ||
          r.terminal > r.literal ||
          (r.terminal == r.literal && (!r.neutral || string_view{policy}!="neutral")))
        return fail(err, errc::invalid_graph, pass, "constructive offer disagrees with snapshot");
      if (options.construct_retain && !prove(grammar_owner, "pre_construct")) return false;
      const auto before = committed.total;
      size_t id{};
      if (!add(output, "construct", false, id)) return false;
      if (pool[id].profile.total != r.terminal)
        return fail(err, errc::invalid_graph, id, "constructive score changed at readback");
      if (!offer(id, "construct")) return false;
      if (follow && !active) {
        if (!r.neutral || r.terminal != before) break;
        alternative = id;
      } else {
        alternative = SIZE_MAX;
        if (committed.total >= before) break;
      }
    }
    return true;
  }

  // Budget one more snapshot than the number of slices left, at the
  // latest measured price. Do not recall more than half of unspent search.
  // Neither proof balance participates. No paid work can change owners.
  bool rebalance() noexcept {
    const auto combined = intake.limit + producer_cap;
    const auto available = intake.limit - intake.used + (producer_cap - paid_producer)/2;
    // A one-slice follow-up to a reconnection scan can publish both
    // a producer winner and a different chart file, in addition to the
    // larger DAG. Keep room for the third intake even if the scan stopped.
    const auto slots = options.rounds - searches + 1;
    const auto request = last_intake * (options.reconnect && !searches && slots < 3 ? 3 : slots);
    const auto target = intake.used + smaller(available, request);
    if (target == intake.limit) return true;
    if (!session.producer_limit(combined-target, err)) return false;
    producer_cap = combined-target;
    intake.limit = target;
    json_writer j{log()};
    j.object().field("event","online-transfer").field("jobs",paid_jobs)
      .field("searches",searches).field("last_intake",last_intake)
      .field("producer_limit",producer_cap).field("intake_reserve",intake.limit+coordinate_used);
    return write(j);
  }

  bool choose_horizon(const uint64_t* price, const uint64_t* last_slice,
                      const plateau_probe* probe, size_t& tail) noexcept {
    const uint64_t age[2]{searches-last_slice[0],searches-last_slice[1]};
    const auto jobs = 2*(options.rounds-searches);
    size_t bin{};
    while (bin+1 < cursor_horizons::count && cursor_horizons::jobs[bin+1] <= jobs) ++bin;
    const bool complete = snapshot[0] && probe[0].count == 2 && probe[1].count == 2;
    cursor_horizons::prediction q[2]{};
    if (complete) {
      for (size_t i=0; i<2; ++i)
        q[i] = options.horizons.predict(bin,i,committed.total,price,age,probe);
    }
    // Equal forecasts, including missing probes, use the local price race.
    // A missing measurement must never trigger a voluntary early stop.
    tail = q[0].gain == q[1].gain ? size_t(price[1] < price[0]) : size_t(q[1].gain > q[0].gain);
    cursor_stopped = complete && options.cursor_stop != UINT64_MAX && q[tail].gain <= options.cursor_stop;
    ++cursor_decisions;
    json_writer j{log()};
    j.object().field("event","cursor-decision").field("searches",searches)
      .field("jobs",jobs).field("horizon",cursor_horizons::jobs[bin])
      .field("snapshot",snapshot).field("total",committed.total).field("complete",complete)
      .field("age0",age[0]).field("age1",age[1])
      .field("probability0",q[0].probability).field("size0",q[0].size).field("return0",q[0].gain)
      .field("probability1",q[1].probability).field("size1",q[1].size).field("return1",q[1].gain)
      .field("cursor",tail).field("stop",cursor_stopped);
    return write(j);
  }

  bool shared_run() noexcept {
    // A prior receipt can bring a better literal on exactly this basis.
    if (best != grammar_owner && best > options.donor_count && !pending &&
        pool[best].profile.total < committed.total && !offer(best, "prior")) return false;
    if (options.construct && !construct()) return false;
    uint64_t local_price[2]{}, last_gain[2]{}, last_slice[2]{};
    plateau_probe probes[2]{};
    size_t tail = SIZE_MAX;
    int64_t margin{};
    for (size_t i=0; i<options.cursor_count; ++i) {
      path copy{};
      size_t id{};
      uint64_t work{};
      if (!join(copy,root,label{"cursor-",i,".pb"}.name,err) ||
          !add(copy,"cursor",false,id,options.cursors[i])) return false;
      const auto& p = pool[id].profile;
      if (!session.pin_cursor(copy,p.total,p.ua,work,err)) return false;
      local_price[i]=p.total;
      if (options.online_work) session_work += work;
      json_writer j{log()};
      j.object().field("event","cursor-init").field("index",i).field("candidate",id)
        .field("total",p.total).field("actual_ua",p.ua).field("membership_work",work);
      if (!write(j)) return false;
    }
    if (!options.final_proofs && !bounds.closed() && !prove(best, "incumbent")) return false;
    if (!g4(g4_method::shape, options.shape_work) || !g4(g4_method::coverage, options.coverage_work) ||
        !recover()) return false;
    if (bounds.closed() && score_only && pool[best].profile.total == bounds.upper &&
        !pool[best].probed && !prove(best, "attainment")) return false;
    while (!bounds.closed() && left() && (!exhausted || can_repair()) && searches < options.rounds) {
      if (options.online_release && !rebalance()) return false;
      if (options.online_work && last_intake > (intake.limit - intake.used)/2) {
        stop = "online_profile_reserve";
        break;
      }
      const auto before = route_work;
      // The preceding search observation is also the next initial state.
      if ((!searches && !access_stage("before", searches)) || !producers() ||
          !access_stage("repair", searches)) return false;
      const auto prior_requests = requests;
      const auto request_owner = best;
      if (!bounds.closed() && !request()) return false;
      if (requests != prior_requests && !access_stage("request", searches, request_owner)) return false;
      if (options.access_gate) exchange_rules.reset();
      if (options.route) previous_cost = route_work - before;
      if (bounds.closed() || (exhausted && !can_repair())) break;
      const auto available = left();
      const auto reserve_ns = smaller(available/3, last_proof_ns + last_verify_ns + second);
      const auto seconds = smaller(options.search, (available-reserve_ns)/second);
      if (seconds < 16) { stop = "search_reserve"; break; }
      const auto current = best;
      const label dir{"search-", searches};
      path folder{};
      if (!join(folder, root, dir.name, err)) return false;
      plateau_options p{};
      search_options(p, folder, seconds);
      p.memory_mib = options.phase_mib();
      p.exchange_source = committed.edges + 1 > committed.nodes;
      if (deferred)
        for (size_t i = 1; i <= options.donor_count; ++i)
          if (i != grammar_owner && !pool[i].duplicate) p.donors[p.donor_count++] = pool[i].file;
      if (current != grammar_owner || pending || options.cursor_count) p.guide = {};
      // Reconsider the displaced position using its last paid slice. The
      // controller never borrows a new chart winner as its local observation.
      const bool review = options.cursor_review && searches > 2 &&
                          (searches-2)%options.cursor_review == 0;
      if (options.cursor_model && (searches == 2 || review)) {
        margin = options.tail_margin(local_price,probes);
        tail = margin ? size_t(margin > 0) : size_t(local_price[1] < local_price[0]);
      }
      if (options.cursor_horizon && (searches == 2 || review) && !can_repair()) {
        if (!choose_horizon(local_price,last_slice,probes,tail)) return false;
        if (cursor_stopped) { stop = "cursor_stop"; break; }
      }
      const auto turn=tail != SIZE_MAX ? tail : options.choose_cursor(searches,local_price,last_gain);
      plateau_snapshot s{};
      const auto started = clock_ns();
      if (can_repair()) {
        repaired = true;
        p.spr_seconds = 0;
        if (guide_owner == current) p.guide = guide.view();
        if (!session.repair_literal(p, s, err) || !settle(dir.name, folder, "literal_repair", s)) return false;
      } else if (!session.advance_slice(p, s, err, turn) || !settle(dir.name, folder, "search", s)) return false;
      const bool improved = pool[best].profile.total < pool[current].profile.total;
      json_writer j{log()};
      j.object().field("event", "search").field("dir", dir.name)
        .field("literal_repair", repaired).field("donors", p.donor_count)
        .field("start_total", pool[current].profile.total).field("total", s.best.total)
        .field("actual_ua", s.best.ua).field("seed", p.seed).field("seconds", p.seconds)
        .field("spr_seconds", p.spr_seconds).field("elapsed_ns", clock_ns()-started)
        .field("epoch", epoch).field("generation", s.generation).field("qualified", s.best.qualified)
        .field("exact", s.exact).field("stop", s.best.stop).field("restart", false)
        .field("guided", p.guide.active()).field("improved", improved);
      if (options.cursor_count && !repaired) {
        if (turn>=options.cursor_count || s.cursor_total>local_price[turn])
          return fail(err,errc::invalid_graph,turn,"invalid local cursor transition");
        last_gain[turn]=local_price[turn]-s.cursor_total;
        j.field("cursor",turn).field("cursor_before",local_price[turn])
          .field("cursor_after",s.cursor_total).field("cursor_gain",last_gain[turn]);
        if (options.cursor_model || options.cursor_horizon) {
          if (searches < 2 || options.cursor_review) probes[turn] = s.probe;
          last_slice[turn] = searches+1;
          if (options.cursor_review) j.field("cursor_reassessed",review);
          if (options.cursor_model && searches >= 2) j.field("cursor_margin",uint64_t(margin < 0 ? -margin : margin))
                .field("cursor_negative",margin < 0);
        }
        local_price[turn]=s.cursor_total;
      }
      if (p.guide.active()) j.field("guide_proof", label{"proof-", guide_proof}.name);
      if (!write(j)) return false;
      ++searches;
      if (observed) observed->score[searches] = committed.total;
      // A settled expansion with the same literal can wait for the next
      // proof job. Its old guide belongs to the exact same original tree.
      if (current != best && !options.final_proofs) {
        if (!prove(best, improved ? "improvement" : "grammar") || !recover()) return false;
      }
      if (!access_stage("search", searches-1)) return false;
      if (s.best.qualified) { stop = "plateau"; break; }
      if (options.online_work) {
        const string_view why{s.best.stop};
        if (why == "online_regional_reserve" || why == "online_exchange_reserve" ||
            why == "online_reserve") { stop = s.best.stop; break; }
        if (s.producer_work >= producer_cap) { stop = "online_reserve"; break; }
      }
    }
    if (exhausted) stop = "repair_exhausted";
    // Keep the search lease and winner in place. A failed or weaker
    // receipt at a later step cannot displace either verified endpoint.
    for (size_t i=0; i<options.step_count && left() && !bounds.closed(); ++i)
      if (!prove(best,"final",0,nullptr,nullptr,&options.steps[i])) return false;
    while (!bounds.closed() && left() && extras < options.candidates) {
      bool tried{};
      if (!probe_alternative(tried) || !recover()) return false;
      if (!tried) break;
    }
    // A clipped refresh may run out of work without ever deferring.
    // Release the held balances for the last improved witness as well.
    const bool lag = options.proof_reserve && proof_refreshes > verified_refreshes &&
                     bounds.have_lower && (!bounds.have_upper || pool[best].profile.total < bounds.upper);
    if ((proof_deferrals || lag) && !bounds.closed() && !prove(best, "final")) return false;
    if (options.proof_discover && !discover_lower()) return false;
    if (!left()) stop = "deadline";
    return true;
  }

  // Keep the expanded owner on disk, but use the best checked literal as
  // a fresh founder if that owner's combination cap prevented settlement.
  bool search(bool restart, uint64_t seconds, bool& improved, bool& capped) noexcept {
    const auto current = best;
    const label dir{"search-", searches};
    path folder{};
    if (!join(folder, root, dir.name, err)) return false;
    plateau_options p{};
    search_options(p, folder, seconds);
    if (!restart) {
      for (size_t n = 0; n < pool.size() && p.donor_count < max_inputs; ++n) {
        if (n == current || pool[n].duplicate) continue;
        const auto& profile = pool[n].profile;
        if (profile.tree && same(profile.literal, pool[current].profile.literal)) continue;
        p.donors[p.donor_count++] = pool[n].file;
      }
    }
    plateau_outcome outcome{};
    p.outcome = &outcome;
    const auto started = clock_ns();
    const int code = optimize_plateau(p, {}, diagnostics);
    const auto elapsed = clock_ns() - started;
    if (code == 2 && outcome.resource_stop)
      return fail(err, errc::resource_limit, searches, "joint search stopped before publishing a witness");
    if ((code != 0 && code != 3) || !outcome.checked)
      return fail(err, errc::invalid_graph, searches, "joint optimizer failed to publish a checked witness");
    size_t index{};
    if (!add(outcome.witness, "winner", false, index)) return false;
    const auto& actual = pool[index].profile;
    if (actual.total != outcome.total || actual.ua != outcome.ua)
      return fail(err, errc::invalid_graph, searches, "joint search witness differs from published score");
    // Ties remain eligible for a separate proof even when the incumbent
    // file has not changed. The terminal witness can be a different tree.
    if (outcome.exact) {
      path other{};
      if (!join(other, folder, "witness.pb", err)) return false;
      if (string_view{other} != outcome.witness) {
        size_t terminal{};
        if (!add(other, "terminal", false, terminal)) return false;
      }
    }
    improved = pool[best].profile.total < pool[current].profile.total;
    capped = !outcome.exact && improved;
    json_writer j{log()};
    j.object().field("event", "search").field("dir", dir.name)
      .field("start_total", pool[current].profile.total).field("total", outcome.total)
      .field("actual_ua", outcome.ua).field("seed", p.seed).field("seconds", p.seconds)
      .field("spr_seconds", p.spr_seconds).field("donors", p.donor_count).field("elapsed_ns", elapsed)
      .field("generation", outcome.generation).field("qualified", outcome.qualified)
      .field("exact", outcome.exact).field("stop", outcome.stop).field("restart", restart)
      .field("guided", p.guide.active()).field("improved", improved);
    if (p.guide.active()) j.field("guide_proof", label{"proof-", guide_proof}.name);
    if (!write(j)) return false;
    ++searches;
    return true;
  }

  bool run() noexcept {
    if (options.shared && !open_grammar()) return false;
    if (observed) {
      if (deferred || pending || barriers != 1 + options.donor_count)
        return fail(err, errc::resource_limit, barriers, "incomplete portfolio intake");
      observed->score[0] = committed.total;
    }
    for (size_t i = 0; i < options.prior_count && left(); ++i)
      if (options.prior_g4[i]) {
        if (!g4(g4_method::shape, 0, options.priors[i], options.prior_quartet[i])) return false;
      } else if (!prove(0, "prior", 0, options.priors[i])) return false;
    if (options.shared) return shared_run();
    if (bounds.closed()) return true;
    if (!prove(best, "incumbent")) return false;
    bool restart{};
    while (!bounds.closed() && left() && searches < options.rounds) {
      // Leave time for a changed witness to go through the entire proof
      // cycle. An early finish returns the unused slice to the controller.
      const auto available = left();
      const auto reserve = smaller(available/3, last_proof_ns + last_verify_ns + second);
      const auto seconds = smaller(options.search, (available-reserve)/second);
      if (seconds < 16) { stop = "search_reserve"; break; }
      bool improved{}, capped{};
      if (!search(restart, seconds, improved, capped)) return false;
      restart = capped;
      if (improved) {
        if (!prove(best, "improvement")) return false;
      } else {
        bool tried{};
        if (!probe_alternative(tried)) return false;
        if (!tried || !last_gain) { stop = "no_progress"; break; }
      }
    }
    while (!bounds.closed() && left() && extras < options.candidates) {
      bool tried{};
      if (!probe_alternative(tried)) return false;
      if (!tried) break;
    }
    if (!left()) stop = "deadline";
    return true;
  }

  bool publish() noexcept {
    const auto& c = pool[best];
    if (!c.profile.tree) return fail(err, errc::resource_limit, 0, "could not settle initial grammar");
    if (bounds.have_lower && bounds.lower > c.profile.total)
      return fail(err, errc::invalid_graph, best, "joint lower exceeds exported literal");
    if (bounds.closed()) stop = "optimum";
    const bool bracket = bounds.have_lower && bounds.have_upper;
    const auto status = bounds.closed() ? "optimal" : bracket ? "bounded" : "unresolved";
    path result{}, tmp{}, winner{};
    if (!join(result, root, "RESULT.json", err) || !join(tmp, root, ".RESULT.XXXXXX", err) ||
        !join(winner, root, "witness.pb", err) || !copy_input(c.file, winner, err)) return false;
    if (ledger.finish()) return fail(err, errc::io, 0, "could not close joint ledger");
    io::prepared_output file{};
    if (file.create_temporary(result, tmp) || file.bind_buffer({storage, sizeof(storage)}))
      return fail(err, errc::io, 0, "could not open joint result");
    json_writer j{io::buffered_writer_sink(file)};
    j.object().field("controller", "joint").field("status", status).field("stop", stop)
      .field("globally_optimal", bounds.closed()).field("searches", searches).field("attempts", attempts)
      .field("wall_ns", clock_ns()-start).field("profile_work", intake.used).field("price_work", price_work.used)
      .field("retained_peak_bytes", retained.peak());
    if (options.metered_proofs()) j.field("fresh_proof_work", fresh_proof_work)
      .field("fresh_verify_work", fresh_verify_work).field("proof_skips", proof_skips);
    if (options.online_work) {
      if (online_used() > options.online_work) return fail(err,errc::overflow,online_used(),"online work exceeded");
      if (options.reconnect) j.field("construction_paid",construction_paid);
      j.field("online_work",options.online_work).field("online_used",online_used());
    }
    if (options.cursor_horizon)
      j.field("cursor_decisions",cursor_decisions).field("cursor_stopped",cursor_stopped);
    if (options.proof_reserve) j.field("proof_deferrals", proof_deferrals);
    if (options.proof_refresh)
      j.field("proof_refreshes", proof_refreshes).field("verified_refreshes", verified_refreshes);
    if (options.proof_discover)
      j.field("proof_discoveries", proof_discoveries).field("verified_discoveries", verified_discoveries)
       .field("discovery_gain", discovery_gain).field("discovery_work", discovery_work);
    if (options.coordinate) j.field("coordinate_work",coordinate_used);
    if (options.proof_keep_guide) j.field("kept_guides", kept_guides);
    if (options.proof_refresh_guide) j.field("refreshed_guides", refreshed_guides);
    digest(j, "observations_sha256", pool[0].profile.observations);
    digest(j, "reference_sha256", pool[0].profile.reference);
    optional(j, "lower_bound", bounds.have_lower, bounds.lower);
    optional(j, "upper_bound", bounds.have_upper, bounds.upper);
    optional(j, "gap", bracket, bracket ? bounds.upper-bounds.lower : 0);
    if (bounds.have_lower) j.field("lower_proof", label{"proof-", bounds.lower_id}.name);
    if (bounds.have_upper) j.field("upper_proof", label{"proof-", bounds.upper_id}.name);
    if (options.shared) {
      if (snapshot[0]) {
        j.key("grammar").object().field("snapshot", snapshot);
        committed.fields(j);
        j.end();
      }
      if (options.retain) j.field("retentions", retentions).field("retention_work", retention_work);
      if (options.root_work || options.route) j.field("root_requests", root_requests).field("root_work", root_work);
      if (options.menu.rank_work) j.field("rank_work",rank_work);
      if (options.access_work)
        j.field("access_calls",access_calls).field("access_work",access_work).field("post_repairs",post_repairs);
      if (options.access_gate)
        j.field("access_gates", access_gates).field("access_buys", access_buys)
         .field("access_explorations", access_explorations).field("access_gate_work", access_gate_work)
         .field("novelty_work", novelty_work);
      if (options.route) j.field("routes", routes).field("route_work", route_work)
        .field("route_remaining", remaining()).field("decision_work", decision_work)
        .field("uphill_calls", uphill_calls).field("uphill_work", uphill_work)
        .field("exchange_calls", exchange_calls).field("exchange_work", exchange_work);
      j.field("pending", pending).field("exhausted", exhausted)
       .field("deferred_donors", deferred).field("literal_repair", repaired)
       .field("requests", requests).field("request_work", request_work)
       .field("conditional_work", conditional_work).field("recovery_work", recovery_work)
       .field("recoveries", recoveries).field("recovery_stop", recovery_stop);
      optional(j, "witness_gap", bounds.have_upper,
               bounds.have_upper && c.profile.total > bounds.upper ? c.profile.total - bounds.upper : 0);
    }
    j.key("best_checked").object().field("path", winner).field("TOTAL", c.profile.total)
      .field("actual_UA", c.profile.ua).field("candidate", best);
    digest(j, "literal_sha256", c.profile.literal);
    j.end().key("proofs").array();
    for (size_t i = 0; i < proof_count; ++i) j.string(label{"proof-", verified_ids[i]}.name);
    j.end().key("settings").object().field("unguided", options.unguided)
      .field("diverse_proofs", options.diverse).field("seconds", options.seconds)
      .field("search_seconds", options.search).field("spr_seconds", options.spr).field("rounds", options.rounds)
      .field("proof_candidates", options.candidates).field("memory_mib", options.memory).field("seed", options.seed)
      .field("proof_work", options.proof_work).field("verify_work", options.verify_work)
      .field("path_work", options.path_work).field("shared_grammar", options.shared);
    if (options.proof_total_work != UINT64_MAX) j.field("proof_total_work", options.proof_total_work);
    if (options.final_proofs) j.field("final_proofs",options.final_proofs);
    if (options.verify_total_work != UINT64_MAX) j.field("verify_total_work", options.verify_total_work);
    if (options.proof_reserve) j.field("proof_reserve", true);
    if (options.proof_preflight) j.field("proof_preflight", true);
    if (options.proof_compact) j.field("proof_compact", true);
    if (options.compact_proofs) j.field("compact_proofs", true);
    if (options.proof_refresh) j.field("proof_refresh", true);
    if (options.proof_discover) j.field("proof_discover", true)
      .field("proof_discover_ordinary", options.proof_discover_ordinary);
    if (options.proof_keep_guide) j.field("proof_keep_guide", true);
    if (options.proof_refresh_guide) j.field("proof_refresh_guide", true);
    if (options.shared) j.field("request_work", options.request_work).field("recovery_work", options.recovery_work)
      .field("grammar_combinations", options.combinations).field("slice_jobs", options.slice_jobs);
    if (options.paths_position) j.field("paths_after", options.paths_position);
    if (options.path_step) j.field("path_step", options.path_step);
    if (const auto b = options.online_work)
      j.field("online_work", b).field("online_regions",options.online_regions)
       .field("online_release",options.online_release)
       .field("intake_reserve",options.intake_limit()).field("chart_reserve",b/12)
       .field("membership_reserve",b/24).field("publication_reserve",b/48).field("trace_reserve",b/96)
       .field("producer_limit",options.producer_limit());
    if (options.cursor_count) j.field("cursors", options.cursor_count).field("cursor_policy",options.cursor_policy);
    if (options.cursor_plan) j.field("cursor_plan",options.cursor_plan);
    if (options.cursor_model) j.field("cursor_model",options.cursor_model);
    if (options.cursor_horizon) j.field("cursor_horizon",options.cursor_horizon);
    if (options.cursor_stop != UINT64_MAX) j.field("cursor_stop",options.cursor_stop);
    if (options.cursor_review) j.field("cursor_review",options.cursor_review);
    if (options.coordinate) j.field("coordinate_donors",options.coordinate).field("coordinate_work", options.coordinate_work);
    if (options.reconnect) j.field("tbr_positions",options.tbr_positions);
    if (options.reconnect && options.online_release) j.field("tbr_first_intakes",3u);
    if (options.tbr_reuse) j.field("tbr_reuse",true);
    if (options.tbr_smaller) j.field("tbr_smaller",true);
    if (options.nni_mode) j.field("nni_mode", options.nni_mode).field("nni_slack", options.nni.slack)
      .field("nni_positions", options.nni.positions).field("nni_sources", options.nni.sources);
    if (options.construct) j.field("construct", options.construct)
      .field("construct_work", options.construct_work).field("construct_passes", options.construct_passes)
      .field("construct_retain", options.construct_retain);
    if (options.contacts) j.field("contacts", options.contacts).field("bundle_trials", options.trials)
      .field("bundle_pricing", options.pricing).field("bundle_order", options.order)
      .field("preserve_clade", options.preserve);
    if (options.root_work || options.retain || options.route) root_settings(j, options);
    if (options.priority_mode) j.field("proof_priority", options.priority_mode);
    if (options.shape_work) j.field("shape_work", options.shape_work);
    if (options.adaptive) j.field("adaptive_profiles", true);
    if (options.persistent_mib) j.field("persistent_mib", options.persistent_mib)
                                 .field("persistent_peak_bytes", bank.peak_bytes());
    if (options.coverage_work) j.field("coverage_work", options.coverage_work);
    j.end().end();
    return (j.finish_line(false) && !file.finish() && !file.publish_no_replace()) ||
           fail(err, errc::io, 0, "could not publish joint result");
  }
};

// A portfolio owns no interval. Every branch starts with its own grammar,
// verifies its own receipts, and can be replayed as an ordinary joint run.
// Reuse the frozen common inputs from the first purchase on subsequent calls.
struct rollout {
  settings base{};
  const char* arrival{};
  path common[2 + max_inputs]{};
  bool frozen{};
  uint64_t slot_work{};

  bool buy(size_t index, portfolio::menu::action& a, io::byte_sink diagnostics, error& err) noexcept {
    settings opt = base;
    for (size_t j = 0; j < a.count; ++j) opt.donors[opt.donor_count++] = a.paths[j];
    opt.donors[opt.donor_count++] = arrival;
    char digits[20]{};
    const auto n = ogi::try_format_decimal_u64(digits, sizeof(digits), index);
    if (!n) return fail(err, errc::overflow, index, "portfolio index overflow");
    const string_view parts[]{base.out, "/action-", {digits, *n}};
    path folder{};
    if (!ogi::try_build_c_string(folder, sizeof(folder), parts, 3))
      return fail(err, errc::overflow, index, "portfolio output path too long");
    opt.out = folder;
    controller run{opt, diagnostics, err};
    run.observed = &a.response;
    if (!run.prepare()) return false;
    if (!frozen) {
      for (size_t j = 0; j <= base.donor_count+1; ++j) {
        const string_view file[]{run.pool[j <= base.donor_count ? j : opt.donor_count].file};
        if (!ogi::try_build_c_string(common[j], sizeof(path), file, 1))
          return fail(err, errc::overflow, index, "portfolio input path too long");
      }
      base.source = common[0];
      for (size_t j = 0; j < base.donor_count; ++j) base.donors[j] = common[j+1];
      arrival = common[base.donor_count+1];
      frozen = true;
    }
    if (a.sense_slot) {
      memory_budget memory{run.proof_budget};
      topology_bound_meter meter{500'000'000};
      const char* donors[max_inputs]{};
      for (size_t j = 0; j < opt.donor_count; ++j) donors[j] = run.pool[j+1].file;
      if (!joint_slots(run.pool[0].file, donors, opt.donor_count, memory, meter, a.response.slot, err))
        return false;
      slot_work += meter.used;
    }
    if (!run.run() || !run.publish()) return false;
    // A closed grammar may need fewer rounds. The terminal price always
    // names the checked literal, even if recovery improved the last slice.
    const auto total = run.pool[run.best].profile.total;
    for (size_t k = run.searches + 1; k <= opt.rounds; ++k) a.response.score[k] = total;
    a.response.score[opt.rounds] = total;
    a.proof = run.bounds.have_lower;
    return true;
  }
};

bool portfolio_run(int argc, char** argv, io::byte_sink out, io::byte_sink diagnostics, error& err) noexcept {
  const auto invalid = [&]() noexcept {
    return fail(err, errc::malformed, 0, "invalid portfolio options or branch dimensions");
  };
  if (string_view{argv[2]} == "--slot-signal") {
    if (argc < 5) return invalid();
    memory_budget memory{1024*mib};
    topology_bound_meter meter{500'000'000};
    uint64_t slot{};
    return joint_slots(argv[3], argv+4, size_t(argc-4), memory, meter, slot, err) &&
           out.write("slot_signal=") && io::decimal_u64(out, slot) &&
           out.write(" work=") && io::decimal_u64(out, meter.used) && out.write("\n") && out.flush();
  }
  const bool replay = string_view{argv[2]} == "--portfolio-replay";
  uint64_t limit{};
  if (argc < 6 || !ogi::parse_decimal_u64(argv[5], limit) || !limit || limit > 64) return invalid();
  bool bellman{}, insure{}, steering{};
  int pos = 6;
  for (; pos < argc; ++pos) {
    if (string_view{argv[pos]} == "--bellman" && !bellman) bellman = true;
    else if (string_view{argv[pos]} == "--insurance" && !insure) insure = true;
    else if (string_view{argv[pos]} == "--joint-steering" && !steering) steering = true;
    else break;
  }
  memory_budget memory{10*mib};
  portfolio::menu data{memory};
  if (!data.load(argv[3], replay ? argv[4] : nullptr, memory, err)) return false;
  if (steering && !data.annotated) return invalid();
  data.forecast[0].joint = steering;
  const auto& m = data.forecast[0];
  portfolio::state state{};
  topology_bound_meter meter{500'000'000};
  if (!portfolio::prepare(m, state, meter, err)) return false;
  rollout live{};
  if (replay) {
    if (pos != argc) return invalid();
  } else {
    auto& base = live.base;
    live.arrival = argv[4];
    if (!base.parse(argc-pos+2, argv+pos-2) || !base.shared || base.coordinate || base.exchange_only || base.repair_only ||
        base.rounds+1 != m.stages) return invalid();
    for (size_t i = 0; i < m.actions; ++i)
      if (base.donor_count + data.actions[i].count + 1 > max_inputs ||
          (base.restore && data.actions[i].sense_slot)) return invalid();
    if (!io::valid_utf8_string(base.out) || io::create_directory_exclusive(base.out))
      return fail(err, errc::io, 0, "portfolio requires a new output directory");
  }
  size_t best_action{};
  while (state.calls < limit) {
    portfolio::decision pick{};
    if (!portfolio::choose(m, state, bellman, insure, pick, meter, err)) return false;
    if (pick.action == 64) break;
    auto& a = data.actions[pick.action];
    if (!replay && !live.buy(pick.action, a, diagnostics, err)) return false;
    if (!state.calls || a.response.score[m.stages-1] < state.best) best_action = pick.action;
    if (!portfolio::observe(m, state, pick, a.response, a.proof, meter, err) ||
        !data.trace(out, state, pick)) return false;
  }
  return out.write("portfolio_stop calls=") && io::decimal_u64(out, state.calls) &&
         out.write(" work=") && io::decimal_u64(out, state.work) &&
         out.write(" slot_work=") && io::decimal_u64(out, live.slot_work) &&
         out.write(" best_action=") && io::decimal_u64(out, best_action) &&
         out.write(" best_total=") && io::decimal_u64(out, state.best) &&
         out.write("\n") && out.flush();
}
} // namespace

int joint_cli(int argc, char** argv, io::byte_sink output, io::byte_sink diagnostics) noexcept {
  if (argc >= 3 && string_view{argv[2]} == "--tbr-donor")
    return tbr::cli(argc, argv, output, diagnostics);
  if (argc >= 3 && string_view{argv[2]} == "--alternative-nni")
    return alternatives::cli(argc, argv, output, diagnostics);
  if (argc >= 3 && string_view{argv[2]} == "--construct-donor")
    return constructive::cli(argc, argv, output, diagnostics);
  if (argc >= 3 && string_view{argv[2]} == "--forecast")
    return forecast_cli(argc, argv, output, diagnostics);
  if (argc >= 3 && (string_view{argv[2]} == "--portfolio" ||
                    string_view{argv[2]} == "--portfolio-replay" || string_view{argv[2]} == "--slot-signal")) {
    error err{};
    if (portfolio_run(argc, argv, output, diagnostics, err)) return 0;
    if (diagnostics.write("larch3 joint: ") &&
        diagnostics.write(err.code == errc::none ? "portfolio work or output failure" : err.message) &&
        diagnostics.write("\n")) (void)diagnostics.flush();
    return 2;
  }
  if (argc >= 3 && (string_view{argv[2]} == "--quartet" || string_view{argv[2]} == "--verify-quartet"))
    return quartet_cli(argc, argv, output, diagnostics);
  if (argc >= 3 && (string_view{argv[2]} == "--widen" || string_view{argv[2]} == "--widen-shapes" ||
                    string_view{argv[2]} == "--widen-conflicts" || string_view{argv[2]} == "--widen-counter"))
    return widen_cli(argc, argv, output, diagnostics);
  if (argc >= 3 && string_view{argv[2]} == "--verify-g4")
    return verify_g4_cli(argc, argv, output, diagnostics);
  if (argc == 3 && string_view{argv[2]} == "--help")
    return output.write(usage) && output.flush() ? 0 : 2;
  settings options{};
  if (!options.parse(argc, argv)) {
    (void)diagnostics.write(usage);
    (void)diagnostics.flush();
    return 2;
  }
  error err{};
  controller run{options, diagnostics, err};
  const auto failed = [&]() noexcept {
    if (diagnostics.write("larch3 joint: ") && diagnostics.write(err.message) && diagnostics.write("\n"))
      (void)diagnostics.flush();
    return 2;
  };
  if (options.repair_only || options.exchange_only) {
    const int status = standalone_root(options, err);
    return status == 2 ? failed() : status;
  }
  if (!run.prepare()) return failed();
  if (!run.run()) {
    if (err.code != errc::resource_limit) return failed();
    run.stop = "resource_limit";
    err = {};
  }
  if (!run.publish()) return failed();
  if (!output.write("joint stop=") || !output.write(run.stop) || !output.write(" verified_proofs=") ||
      !io::decimal_u64(output, run.proof_count) || !output.write(" best_checked=") ||
      !io::decimal_u64(output, run.pool[run.best].profile.total) ||
      (run.bounds.have_lower && (!output.write(" lower_bound=") || !io::decimal_u64(output, run.bounds.lower))) ||
      (run.bounds.have_upper && (!output.write(" upper_bound=") || !io::decimal_u64(output, run.bounds.upper))) ||
      !output.write("\n") || !output.flush()) return 2;
  return run.bounds.closed() ? 0 : 3;
}
} // namespace matsen::larch3
