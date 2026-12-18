#include "larch3_certificate_portfolio.hpp"
#include "larch3_certificate_cli.hpp"

#include <errno.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <ogi/c_string_build.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_temporary_directory.hpp>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using path = char[4096];
constexpr const char* openings[]{"classic", "early", "challenger", "resume"};
constexpr const char* restarts[]{"proof", "rows", "basis", "full", "resume"};
constexpr const char* adaptive_stages[]{"full", "proof", "extra", "resume"};
constexpr const char* completion_stages[]{"rows", "full", "resume"};
constexpr topology_starter starts[]{topology_starter::classic, topology_starter::early, topology_starter::challenger};
using topology_receipt_detail::restore_policy;
using topology_receipt_detail::branch_bank_policy;
constexpr restore_policy policies[]{restore_policy::proof, restore_policy::rows, restore_policy::basis, restore_policy::full};
constexpr const char* const* stage_names(const certificate_portfolio_report& p) noexcept {
  if (p.completion_restart) return completion_stages;
  return p.adaptive_restart ? adaptive_stages : p.restart_race ? restarts : openings;
}
constexpr size_t pilots(const certificate_portfolio_report& p) noexcept {
  if (p.completion_restart) return 2;
  return p.restart_race && !p.adaptive_restart ? 4 : 3;
}
constexpr uint64_t rounds = 2;
constexpr uint64_t second = 1'000'000'000;

bool join(path& out, ogi::string_view base, const char* suffix, error& err) noexcept {
  const ogi::string_view parts[]{base, suffix};
  return bool(ogi::try_build_c_string(out, sizeof(out), parts, 2)) ||
         fail(err, errc::overflow, 0, "portfolio path exceeds 4095 bytes");
}

// Keep every verified bundle private until the final no-replace rename.
// Only completed child runs create directories inside this scratch area.
struct scratch {
  const char* const* names;
  size_t count;
  path destination{}, root{}, dirs[5]{};
  io::owned_temporary_directory temp{};
  bool owned[5]{};

  explicit scratch(const certificate_portfolio_report& p) noexcept : names{stage_names(p)}, count{pilots(p) + 1} {}

  ~scratch() {
    const char* files[]{"source.pb", "witness.pb", "proof.txt", "plan.txt", "discovery.bin", "RESULT.json"};
    for (size_t i = 0; i < count; ++i) {
      if (!owned[i]) continue;
      io::owned_readonly_file dir{};
      if (dir.adopt(int(::syscall(SYS_openat, temp.descriptor(), names[i],
                                  O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC))))
        continue;
      for (auto file : files) (void)io::remove_child(dir.descriptor(), file);
      (void)::unlinkat(temp.descriptor(), names[i], AT_REMOVEDIR);
    }
  }

  bool start(const char* out, error& err) noexcept {
    ogi::string_view base{out};
    while (base.size() > 1 && base[base.size() - 1] == '/') base = base.substr(0, base.size() - 1);
    if (!join(destination, base, "", err) || !join(root, base, ".portfolio.XXXXXX", err)) return false;
    struct stat status{};
    if (!::lstat(destination, &status) || errno != ENOENT || temp.create(root))
      return fail(err, errc::io, 0, "portfolio requires a fresh directory with an existing parent");
    for (size_t i = 0; i < count; ++i) {
      const ogi::string_view parts[]{root, "/", names[i]};
      if (!ogi::try_build_c_string(dirs[i], sizeof(path), parts, 3))
        return fail(err, errc::overflow, 0, "portfolio stage path exceeds 4095 bytes");
    }
    return true;
  }

  bool publish(size_t winner, const certificate_result& result, error& err) noexcept {
    path file{};
    if (!join(file, dirs[winner], "/RESULT.json", err)) return false;
    if (io::remove_file(file))
      return fail(err, errc::io, winner, "cannot retire private portfolio report");
    if (!write_portfolio_result(file, result, err)) return false;
    if (::syscall(SYS_renameat2, temp.descriptor(), names[winner], AT_FDCWD, destination, RENAME_NOREPLACE))
      return fail(err, errc::io, winner, "cannot publish portfolio without replacement");
    owned[winner] = false;
    return true;
  }
};

uint64_t gain(const certificate_portfolio_stage& s) noexcept {
  return s.lower > s.starter_lower ? s.lower - s.starter_lower : 0;
}

// Prefer the tightest checked interval at the best lower bound. This
// keeps an exact result ahead of any open tie. Then compare the checked
// end gain per complete production cost and the last charge.
// Equal ratios keep the first policy. Use exact 64-by-64 products.
bool prefer(const certificate_portfolio_stage& a, const certificate_portfolio_stage& b,
            bool race = false) noexcept {
  if (a.lower_available != b.lower_available) return a.lower_available;
  if (a.lower != b.lower) return a.lower > b.lower;
  if (a.globally_optimal != b.globally_optimal) return a.globally_optimal;
  if (a.upper_available != b.upper_available) return a.upper_available;
  if (a.upper_available && a.upper != b.upper) return a.upper < b.upper;
  const auto left = __uint128_t{gain(a)} * (b.certify_work + b.improvement_work);
  const auto right = __uint128_t{gain(b)} * (a.certify_work + a.improvement_work);
  if (left != right) return left > right;
  // With equal verified returns, favor the cheaper observed marginal
  // round. A zero estimate means no completed sample, never free work.
  if (race && a.projected_next_work != b.projected_next_work)
    return a.projected_next_work && (!b.projected_next_work || a.projected_next_work < b.projected_next_work);
  return __uint128_t{a.pack_d ? a.pack_n : 0} * (b.pack_d ? b.pack_d : 1) >
         __uint128_t{b.pack_d ? b.pack_n : 0} * (a.pack_d ? a.pack_d : 1);
}

bool valid(const certificate_options& q, error& err) noexcept {
  if (!q.source || !*q.source || !q.out || !*q.out || ogi::string_view{q.out} == "-" || !q.improve ||
      q.plan || q.resume || q.proof || q.prior_state || q.next_state || q.prices ||
      q.starter != topology_starter::automatic || q.branch_percent == 100 ||
      q.restart_race || q.adaptive_restart || q.completion_restart || q.keep_incumbent ||
      q.campaign.restore_set || q.campaign.pilot_rounds ||
      q.campaign.attribute || q.campaign.donor || q.campaign.donor_batch != UINT64_MAX)
    return fail(err, errc::malformed, 0, "portfolio needs fresh discovery with automatic starters and donor");
  if (q.work == UINT64_MAX || q.verify_work == UINT64_MAX || q.work < 5 || q.verify_work < 5 ||
      q.seconds < 5 || q.starter_work > q.work / 5 || q.starter_seconds > (q.seconds / 5) * 2 / 3)
    return fail(err, errc::malformed, 0, "portfolio needs five shares with each starter inside one share");
  return true;
}

// The proof and observations are checked independently by every pilot.
// The optional search history must also stay fixed across a comparison.
// Its file identity is an experiment guard only. No proof relies on it.
struct checkpoint {
  path file{};
  struct stat before{};
  bool start(const certificate_options& q, error& err) noexcept {
    if (!q.resume || !*q.resume || !q.out || !*q.out || ogi::string_view{q.out} == "-" || !q.improve ||
        q.portfolio || q.source || q.witness || q.plan || q.proof || q.prior_state || q.next_state || q.prices ||
        q.starter != topology_starter::automatic || q.starter_work || q.starter_seconds || q.branch_percent == 100 ||
        q.campaign.attribute || q.campaign.donor || q.campaign.donor_batch != UINT64_MAX ||
        q.campaign.restore_set || q.campaign.pilot_rounds || q.campaign.early_challenger ||
        (q.restart_race && q.adaptive_restart) || (q.completion_restart && (q.restart_race || q.adaptive_restart)) ||
        (q.keep_incumbent && !q.completion_restart))
      return fail(err, errc::malformed, 0, "restart race needs an unplanned resume without donor or pilot controls");
    const auto& c = q.campaign;
    if ((q.branch_percent != UINT64_MAX && q.branch_percent > 100) || !c.branch_scale || c.branch_scale > 64 ||
        (!q.branch_percent && (c.branch_bank != branch_bank_policy::adaptive || c.branch_scale != 1)) ||
        ((c.cache_leaves || c.revalidate) && (!q.branch_percent || c.branch_bank == branch_bank_policy::full)))
      return fail(err, errc::malformed, 0, "invalid branch controls for restart continuation");
    const uint64_t shares = q.completion_restart ? 2 : 8;
    if (q.work == UINT64_MAX || q.verify_work == UINT64_MAX ||
        q.work < shares || q.verify_work < shares || q.seconds < shares)
      return fail(err, errc::malformed, 0, "restart needs a positive share of work, verification and time per pilot");
    if (!join(file, q.resume, "/plan.txt", err)) return false;
    if (!::lstat(file, &before) || errno != ENOENT)
      return fail(err, errc::malformed, 0, "restart race cannot resume a supplied plan");
    if (!join(file, q.resume, "/discovery.bin", err)) return false;
    if (::lstat(file, &before) || !S_ISREG(before.st_mode) || before.st_size <= 0)
      return fail(err, errc::io, 0, "restart race requires a regular discovery.bin");
    return true;
  }
  bool unchanged(error& err) const noexcept {
    struct stat now{};
    return (!::lstat(file, &now) && now.st_dev == before.st_dev && now.st_ino == before.st_ino &&
            now.st_size == before.st_size && now.st_ctim.tv_sec == before.st_ctim.tv_sec &&
            now.st_ctim.tv_nsec == before.st_ctim.tv_nsec) ||
           fail(err, errc::io, 0, "restart checkpoint changed between pilots");
  }
};

// Each restart pays for file staging plus discovery startup, including
// graph and receipt replay, restored state, first fit and first snapshot.
// Estimate the next ordinary round from the latest completed interval.
// When the exact fractional charge rises, extrapolate half the observed
// growth in interval cost. A flat but rising fractional bound gets one
// unit of upside. Neither forecast can change a verified endpoint.
void forecast(certificate_portfolio_stage& s) noexcept {
  s.charge_rising = s.first_pack_d && s.second_pack_d &&
      __uint128_t{s.second_pack_n} * s.first_pack_d > __uint128_t{s.first_pack_n} * s.second_pack_d;
  s.projected_next_work = 0;
  if (!s.startup_work || s.first_work <= s.startup_work) return;
  const auto first = s.first_work - s.startup_work;
  const bool two = s.second_work > s.first_work;
  const auto latest = two ? s.second_work - s.first_work : first;
  const auto trend = s.charge_rising && latest > first ? (latest - first) / 2 : 0;
  const auto cost = __uint128_t{s.certify_work} + s.startup_work + latest + trend;
  s.projected_next_work = cost > UINT64_MAX ? UINT64_MAX : uint64_t(cost);
  const auto prior = two ? s.first_lower : s.starter_lower;
  const auto current = two ? s.second_lower : s.first_lower;
  s.projected_gain = current > prior ? current - prior : uint64_t(s.charge_rising);
}

// R10 rows pilots often needed more than two initial fits' worth of
// work just to finish one ordinary interval. Use actual measured startup
// and interval costs. Price further pivot growth with one row scan and
// two column scans per extra pivot, capped at one observed interval.
// The producer withholds 1/16 of discovery work for publication.
void completion_forecast(certificate_portfolio_stage& s, bool limited) noexcept {
  s.censored = !s.first_work && (s.interrupted_round || limited);
  if (!s.first_work && !s.censored) return;
  const auto attempt = s.first_work ? s.first_work :
                       s.first_attempt_work ? s.first_attempt_work : s.improvement_work;
  s.observed_work = s.certify_work + attempt;
  // An interrupted fit only gives a lower limit. Never infer zero gain
  // or an affordable continuation from a missing completed interval.
  if (s.censored || !s.startup_work || attempt <= s.startup_work) return;
  const auto interval = attempt - s.startup_work;
  const auto growth = s.first_round_pivots > s.startup_pivots ? s.first_round_pivots - s.startup_pivots : 0;
  const auto scans = __uint128_t{s.startup_rows} + 2 * __uint128_t{s.startup_columns};
  const auto extra = growth && scans > interval / growth ? interval : scans * growth;
  const auto cost = s.certify_work + ((__uint128_t{attempt} + extra) * 16 + 14) / 15;
  s.forecast_work = cost > UINT64_MAX ? UINT64_MAX : uint64_t(cost);
}

void check_budget(certificate_portfolio_stage& s, uint64_t budget) noexcept {
  s.forecast_budget = budget;
  s.forecast_fits = s.forecast_work && s.forecast_work <= budget;
}

// Only the trailing route can usefully change the decision. It must
// reach the incumbent (strictly beat it for proof-only) before another
// round on the leader, with room in both its production and replay caps.
const char* extra_decision(const certificate_portfolio_report& r, size_t leader) noexcept {
  if (leader == SIZE_MAX || !r.stages[0].verified || !r.stages[1].verified) return "unavailable";
  const auto& a = r.stages[leader];
  const auto& b = r.stages[1 - leader];
  if (a.globally_optimal) return "closed";
  if (!a.lower_available || !b.lower_available || !b.checkpointed) return "no-checkpoint";
  if (!a.projected_next_work || !b.projected_next_work) return "no-round";
  // A copied opening or a snapshot of an earlier round can survive a
  // failed write. It cannot continue the trajectory just measured.
  if (!b.passes || b.snapshot_pass != b.start_pass + b.passes) return "stale-checkpoint";
  if (b.lower != (b.second_work ? b.second_lower : b.first_lower)) return "unchecked-milestone";
  const auto gap = a.lower - b.lower;
  if (b.projected_gain < gap || (leader == 0 && b.projected_gain == gap)) return "insufficient-gain";
  if (b.projected_next_work > r.work_limit / 8 || b.verify_work > r.verify_limit / 8) return "cap";
  if (b.projected_next_work > a.projected_next_work) return "slower";
  return "competitive";
}

bool schedule(const certificate_options& options, certificate_result& result, error& err, bool race) noexcept {
  const auto start = clock_ns();
  uint64_t duration{}, deadline{};
  checkpoint state{};
  if (!(race ? state.start(options, err) : valid(options, err))) return false;
  if (!start || !checked_mul(options.seconds, second, duration) || !checked_add(start, duration, deadline))
    return fail(err, errc::malformed, 0, "portfolio deadline is unrepresentable");
  const auto adaptive = options.adaptive_restart;
  const auto completion = options.completion_restart;
  certificate_portfolio_report report{};
  report.restart_race = race;
  report.adaptive_restart = adaptive;
  report.completion_restart = completion;
  report.keep_incumbent = options.keep_incumbent;
  scratch files{report};
  if (!files.start(options.out, err)) return false;
  const auto continuation = pilots(report);
  const auto* names = files.names;
  report.work_limit = options.work;
  report.verify_limit = options.verify_work;
  report.seconds = options.seconds;
  uint64_t certify{}, improve{}, verify{}, peak{};
  size_t recipient = SIZE_MAX, extra_parent = SIZE_MAX;
  path source{}, witness{};
  error last{};
  const auto run = [&](size_t i, certificate_options call) noexcept {
    auto& stage = report.stages[i];
    const auto now = clock_ns();
    if (!now || now >= deadline || deadline - now < second) return true;
    const auto remaining = (deadline - now) / second;
    if (call.seconds > remaining) call.seconds = remaining;
    if (call.starter_seconds > call.seconds * 2 / 3 || !call.work || !call.verify_work) return true;
    call.portfolio = false;
    call.restart_race = false;
    call.adaptive_restart = false;
    call.completion_restart = call.keep_incumbent = false;
    call.out = files.dirs[i];
    stage.attempted = true;
    stage.work_limit = call.work;
    stage.verify_limit = call.verify_work;
    stage.seconds = call.seconds;
    certificate_result child{};
    if (!certify_directory(call, child, last)) {
      // The public child API clears all counters on failure. Reserve both
      // complete shares, including a failed continuation, before fallback.
      stage.elapsed_ns = clock_ns() - now;
      stage.certify_work = call.work;
      stage.verify_work = call.verify_work;
      certify += call.work;
      verify += call.verify_work;
      if (completion && i == 1) check_budget(report.stages[0], options.work - certify - improve);
      if ((race || recipient == SIZE_MAX) && last.code != errc::resource_limit) {
        err = last;
        return false;
      }
      return true;
    }
    files.owned[i] = true;
    if (child.certify_work > call.work || child.improvement_work > call.work - child.certify_work ||
        child.verify_work > call.verify_work)
      return fail(err, errc::overflow, i, "portfolio stage exceeded its allowance");
    stage.verified = true;
    stage.lower_available = child.verified.lower_available;
    stage.lower = child.verified.lower_bound;
    stage.upper_available = child.verified.upper_available;
    stage.upper = child.verified.upper_bound;
    stage.globally_optimal = child.verified.globally_optimal;
    stage.starter_limit = child.starter_limit;
    stage.starter_time_ns = child.starter_time_ns;
    stage.starter_blocks = child.starter_blocks;
    stage.starter_structure = child.starter_structure;
    stage.starter_lower = child.starter_lower;
    stage.pack_n = child.discovery.pack_n;
    stage.pack_d = child.discovery.pack_d;
    if (race) {
      const auto& d = child.discovery;
      stage.status = child.improvement_status;
      stage.start_pass = d.start_pass;
      stage.passes = d.passes;
      stage.restored = d.restored;
      stage.checkpointed = d.checkpointed;
      stage.skipped_state = d.skipped_state;
      stage.first_work = d.details.first_round_work;
      stage.first_lower = d.details.first_round_lower;
      stage.second_work = d.details.second_round_work;
      stage.second_lower = d.details.second_round_lower;
      // Round one includes initial restoration. When two rounds
      // complete, use their difference for the next-round estimate.
      if (stage.first_work)
        stage.projected_next_work = stage.second_work > stage.first_work
            ? stage.second_work - stage.first_work : stage.first_work;
      __builtin_memcpy(stage.prior_proof_sha256, child.prior_proof_sha256, sizeof(stage.prior_proof_sha256));
    }
    stage.certify_work = child.certify_work;
    stage.improvement_work = child.improvement_work;
    stage.verify_work = child.verify_work;
    if (adaptive || completion) {
      const auto& m = child.discovery.details;
      stage.startup_work = m.startup_work;
      stage.snapshot_pass = m.snapshot_pass;
      stage.restore_fit_work = m.restore_fit_work;
      stage.first_pack_n = m.first_pack_n;
      stage.first_pack_d = m.first_pack_d;
      stage.second_pack_n = m.second_pack_n;
      stage.second_pack_d = m.second_pack_d;
      forecast(stage);
      if (completion) {
        stage.startup_rows = m.startup_rows;
        stage.startup_columns = m.startup_columns;
        stage.startup_pivots = m.startup_pivots;
        stage.first_round_pivots = m.first_round_pivots;
        stage.first_attempt_work = m.first_attempt_work;
        stage.interrupted_round = child.discovery.interrupted_round;
        completion_forecast(stage, child.discovery.limited);
        if (i == 1) report.kept_live = m.kept_live;
      }
    }
    stage.elapsed_ns = child.elapsed_ns;
    for (size_t j = 0; j < sizeof(stage.proof_sha256); ++j) stage.proof_sha256[j] = child.proof_sha256[j];
    certify += child.certify_work;
    improve += child.improvement_work;
    verify += child.verify_work;
    if (completion) {
      const auto left = options.work - certify - improve;
      check_budget(stage, left);
      if (i == 1) check_budget(report.stages[0], left);
    }
    if (peak < child.peak_bytes) peak = child.peak_bytes;
    if (race && (child.plan_sha256[0] || !child.prior_proof_sha256[0]))
      return fail(err, errc::invalid_graph, i, "restart stage needs an unplanned proof");
    if (recipient == SIZE_MAX) {
      // Subsequent independent starts read the first checked snapshot.
      if (!join(source, call.out, "/source.pb", err) ||
          (call.witness && !join(witness, call.out, "/witness.pb", err))) return false;
    } else if (ogi::string_view{result.source_sha256} != child.source_sha256 ||
               ogi::string_view{result.witness_sha256} != child.witness_sha256)
      return fail(err, errc::invalid_graph, i, "portfolio input changed across stages");
    if (i == continuation) {
      if (ogi::string_view{result.proof_sha256} != child.prior_proof_sha256 ||
          !stage.lower_available || stage.lower < result.verified.lower_bound ||
          (result.verified.upper_available &&
           (!child.verified.upper_available || child.verified.upper_bound > result.verified.upper_bound)))
        return fail(err, errc::invalid_graph, i, "portfolio continuation lost a checked endpoint");
    } else {
      if (adaptive && i == 2) {
        const auto& parent = report.stages[extra_parent];
        if (ogi::string_view{parent.proof_sha256} != child.prior_proof_sha256 ||
            !stage.lower_available || stage.lower < parent.lower ||
            (parent.upper_available && (!stage.upper_available || stage.upper > parent.upper)))
          return fail(err, errc::invalid_graph, i, "extra pilot lost its checked parent");
      } else if (race && recipient != SIZE_MAX &&
                 ogi::string_view{result.prior_proof_sha256} != child.prior_proof_sha256)
        return fail(err, errc::invalid_graph, i, "restart parent changed between pilots");
      if (recipient != SIZE_MAX) {
        const auto& best = report.stages[recipient];
        if (completion) {
          // Both policies buy the same first ordinary round on full.
          // A checked lead is never discarded for a cheaper prediction.
          if (!stage.lower_available || (best.lower_available && stage.lower < best.lower)) {
            report.decision = "rows-leads";
            return true;
          }
          const bool tie = best.lower_available && stage.lower == best.lower;
          if (tie && !report.kept_live && best.forecast_fits && !stage.forecast_fits &&
              (stage.forecast_work || stage.censored) && best.checkpointed && best.passes &&
              best.snapshot_pass == best.start_pass + best.passes && best.lower == best.first_lower) {
            report.decision = "rows-fits";
            return true;
          }
          report.decision = report.kept_live ? "live" : tie ? "full-tie" : "full-leads";
        } else if (adaptive) {
          // Retain full on ties, including when its extra fit catches up.
          if (!stage.lower_available || (best.lower_available &&
              (stage.lower < best.lower || (stage.lower == best.lower && extra_parent != 0)))) return true;
        } else if (!prefer(stage, best, race)) return true;
      }
      recipient = i;
    }
    result = child;
    report.published = names[i];
    return true;
  };

  for (size_t i = 0; i < continuation; ++i) {
    auto call = options;
    if (completion && i == 1) {
      const auto& rows = report.stages[0];
      if (rows.globally_optimal) break;
      // The gate is inside ordinary discovery. In both arms full starts
      // from the original directory with exactly the same residual cap.
      call.campaign.completion_gate = true;
      call.campaign.completion_keep = options.keep_incumbent;
      call.campaign.completion_target = rows.lower_available ? rows.lower : 0;
      call.work -= certify + improve;
      call.verify_work -= verify;
      if (!run(i, call) || !state.unchanged(err)) return false;
      continue;
    }
    if (race) {
      call.campaign.restore = completion ? restore_policy::rows :
          adaptive ? (i == 1 ? restore_policy::proof : restore_policy::full) : policies[i];
      call.campaign.pilot_rounds = completion ? 1 : rounds;
      if (adaptive && i == 1 && report.stages[0].globally_optimal) {
        report.extra_reason = "closed";
        break;
      }
      if (adaptive && i == 2) {
        report.extra_reason = extra_decision(report, recipient);
        if (ogi::string_view{report.extra_reason} != "competitive") break;
        extra_parent = 1 - recipient;
        report.extra_parent = names[extra_parent];
        call.resume = files.dirs[extra_parent];
        call.campaign.pilot_rounds = 1;
      }
      call.branch_percent = 0;
      call.campaign.branch_bank = branch_bank_policy::adaptive;
      call.campaign.branch_scale = 1;
      call.campaign.cache_leaves = call.campaign.revalidate = false;
      const auto shares = completion || (adaptive && i == 0) ? 2 : 8;
      call.work /= shares;
      call.verify_work /= shares;
      call.seconds /= shares;
      if (!run(i, call) || !state.unchanged(err)) return false;
      if (adaptive && i == 2 && !report.stages[i].attempted) {
        report.extra_reason = "deadline";
        report.extra_parent = "none";
      }
      continue;
    }
    if (recipient != SIZE_MAX) {
      call.source = source;
      if (options.witness) call.witness = witness;
    }
    call.starter = starts[i];
    call.work /= 5;
    call.verify_work /= 5;
    call.seconds /= 5;
    // Give eligible panels the early structure pass even at the default
    // total budget. Keep the ordinary one-fifth allocation on larger jobs.
    if (!call.starter_work && call.work > 2'050'000'000 && call.work / 5 < 2'000'000'000)
      call.starter_work = 2'000'000'000;
    if (!run(i, call)) return false;
  }
  if (recipient == SIZE_MAX) {
    if (last.code != errc::none) {
      err = last;
      return false;
    }
    return fail(err, errc::resource_limit, 0, "no portfolio opening could finish");
  }
  report.recipient = names[recipient];
  size_t donor = SIZE_MAX;
  for (size_t i = 0; !race && i < continuation; ++i) {
    const auto& stage = report.stages[i];
    if (i == recipient || !stage.verified || !stage.lower_available) continue;
    const auto same = [&](size_t j) noexcept {
      return ogi::string_view{report.stages[j].proof_sha256} == result.proof_sha256;
    };
    if (donor == SIZE_MAX || (same(donor) != same(i) ? same(donor) : prefer(stage, report.stages[donor])))
      donor = i;
  }
  if (donor != SIZE_MAX) report.donor = names[donor];
  const auto& winner = report.stages[recipient];
  const bool live = completion && report.kept_live && recipient == 1;
  const bool censored = completion && winner.censored && winner.observed_work >= options.work - certify - improve;
  if (completion) {
    if (result.verified.globally_optimal) report.decision = "closed";
    else if (live) report.decision = "live";
    else if (censored) report.decision = "censored";
    else if (!report.stages[0].verified || !report.stages[1].verified) report.decision = "fallback";
  }
  if (!live && !censored && !result.verified.globally_optimal && result.verified.lower_available) {
    auto call = options;
    call.source = call.witness = nullptr;
    call.starter_work = call.starter_seconds = 0;
    call.resume = files.dirs[recipient];
    // Continue the selected pilot's own output. Even a proof-only
    // start can have produced a useful new checkpoint.
    if (race) call.campaign.restore = restore_policy::full;
    if (donor != SIZE_MAX) {
      call.campaign.donor = files.dirs[donor];
      call.campaign.donor_batch = 0;
    }
    call.work -= certify + improve;
    call.verify_work -= verify;
    if (!run(continuation, call)) return false;
  }
  if (race) {
    // Externally this is one resume of the requested directory. Keep
    // the immediate internal edge in the continuation stage record.
    const auto& chosen = report.stages[adaptive && recipient == 2 ? extra_parent : recipient];
    __builtin_memcpy(result.prior_proof_sha256, chosen.prior_proof_sha256, sizeof(result.prior_proof_sha256));
    result.starter_lower = chosen.starter_lower;
    result.improved = result.verified.lower_available && result.verified.lower_bound > result.starter_lower;
  }
  result.portfolio = report;
  result.certify_work = certify;
  result.improvement_work = improve;
  result.verify_work = verify;
  result.peak_bytes = peak;
  result.elapsed_ns = clock_ns() - start;
  return files.publish(report.stages[continuation].verified ? continuation : recipient, result, err);
}
} // namespace

bool certify_portfolio(const certificate_options& q, certificate_result& result, error& err) noexcept {
  return schedule(q, result, err, false);
}

bool certify_restart_race(const certificate_options& q, certificate_result& result, error& err) noexcept {
  return schedule(q, result, err, true);
}

void describe_portfolio(io::json_writer& json, const certificate_portfolio_report& p) noexcept {
  if (!p.recipient) return;
  const auto* names = stage_names(p);
  json.key(p.restart_race ? "restart_race" : "portfolio").object().field("recipient", p.recipient);
  if (p.restart_race) json.field("pilot_rounds", p.completion_restart ? 1 : rounds);
  else json.field("donor", p.donor ? p.donor : "none");
  if (p.adaptive_restart)
    json.field("extra_parent", p.extra_parent).field("extra_reason", p.extra_reason);
  if (p.completion_restart) {
    const auto& rows = p.stages[0];
    json.field("keep_incumbent", p.keep_incumbent).field("kept_live", p.kept_live)
        .field("decision", p.decision).field("delay_work", rows.certify_work + rows.improvement_work)
        .field("delay_verify_work", rows.verify_work).field("delay_ns", rows.elapsed_ns);
  }
  json.field("published", p.published).field("work_limit", p.work_limit)
      .field("verify_work_limit", p.verify_limit).field("seconds", p.seconds);
  for (size_t i = 0; i <= pilots(p); ++i) {
    const auto& s = p.stages[i];
    json.key(names[i]).object().field("attempted", s.attempted).field("verified", s.verified)
        .field("charged_full", s.attempted && !s.verified)
        .field("work_limit", s.work_limit).field("verify_work_limit", s.verify_limit)
        .field("seconds", s.seconds).field("elapsed_ns", s.elapsed_ns)
        .field("work", s.certify_work + s.improvement_work)
        .field("certify_work", s.certify_work).field("improvement_work", s.improvement_work)
        .field("verify_work", s.verify_work);
    if (s.verified) {
      json.field("proof_sha256", s.proof_sha256).field("starter_lower", s.starter_lower)
          .field("starter_work_limit", s.starter_limit).field("starter_time_ns", s.starter_time_ns)
          .field("starter_blocks", s.starter_blocks).field("starter_intrinsic", s.starter_structure)
          .field("last_pack_n", s.pack_n).field("last_pack_d", s.pack_d);
      if (s.lower_available) json.field("lower_bound", s.lower).field("gain", gain(s));
      if (s.upper_available) json.field("upper_bound", s.upper);
      json.field("globally_optimal", s.globally_optimal);
      if (p.restart_race)
        json.field("prior_proof_sha256", s.prior_proof_sha256).field("status", s.status)
            .field("restored", s.restored).field("checkpointed", s.checkpointed)
            .field("state_skipped", s.skipped_state).field("start_pass", s.start_pass).field("passes", s.passes)
            .field("first_round_work", s.first_work).field("first_round_lower", s.first_lower)
            .field("second_round_work", s.second_work).field("second_round_lower", s.second_lower)
            .field("projected_next_work", s.projected_next_work);
      if (p.adaptive_restart || p.completion_restart)
        json.field("startup_work", s.startup_work).field("snapshot_pass", s.snapshot_pass)
            .field("restore_fit_work", s.restore_fit_work)
            .field("first_pack_n", s.first_pack_n).field("first_pack_d", s.first_pack_d)
            .field("second_pack_n", s.second_pack_n).field("second_pack_d", s.second_pack_d)
            .field("charge_rising", s.charge_rising).field("projected_gain", s.projected_gain);
      if (p.completion_restart)
        json.field("startup_rows", s.startup_rows).field("startup_columns", s.startup_columns)
            .field("startup_pivots", s.startup_pivots).field("first_round_pivots", s.first_round_pivots)
            .field("first_attempt_work", s.first_attempt_work).field("interrupted_round", s.interrupted_round)
            .field("censored", s.censored).field("observed_work", s.observed_work)
            .field("forecast_work", s.forecast_work).field("forecast_budget", s.forecast_budget)
            .field("forecast_fits", s.forecast_fits);
    }
    json.end();
  }
  json.end();
}

} // namespace matsen::larch3
