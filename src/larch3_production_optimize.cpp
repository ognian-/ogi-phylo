#include "larch3_production_optimize.hpp"

#include "larch3_affinity.hpp"
#include "larch3_joint_profile.hpp"
#include "larch3_joint_tbr.hpp"
#include "larch3_plateau_exchange.hpp"
#include "larch3_plateau_pairs.hpp"
#include "larch3_plateau_session.hpp"
#include "larch3_plateau_spr.hpp"
#include <larch3/save_native.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/coro/deadline_stop.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <ogi/time.hpp>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using ogi::string_view;
using path = char[4096];
constexpr uint64_t mib = 1ULL << 20;
constexpr uint64_t second = 1'000'000'000;
constexpr uint64_t width = 32, pass_limit = 64;

constexpr char usage[]{
    "usage: larch3 optimize --source TREE.pb --out NEW_DIR [options]\n"
    "  --seconds N       overall budget (default 2400)\n"
    "  --memory-mib N    memory allowance (default 16384, minimum 1024)\n"
    "  --threads N       cap SPR parallelism (default available CPUs)\n"
    "  --cpus A,B,C,D    pin four SPR workers on distinct cores instead of --threads\n"
    "  --no-affinity     leave CPU selection to the OS (default)\n"
    "  --plateau-spr-seconds N   SPR handoff deadline from the start (default 900)\n"
    "  --seed N          search seed (799403361)\n"
    "  Exit 0 qualified plateau, 3 checked bounded result, 2 failure.\n"
    "\n"
    "Any option below selects extended optimization with a TREE or DAG.\n"
    "  Defaults are 360 seconds, 4096 MiB, four SPR workers and automatic SPR time.\n"
    "  --donor PATH      exchange a compatible tree or DAG (up to six)\n"
    "  --refine          start from the supplied grammar, skip SPR and plateau search\n"
    "  --tbr-passes N    K32 calls including stalled-chart donor probes (7, 0 to 64)\n"
    "  --tbr-work N      cumulative reconnection work allowance (500000000)\n"
    "  Large trees with donors use compact clade exchange and indexed path repair.\n"
    "  Exit 0 completed, 3 bounded with a checked witness, 2 error.\n"};

int diagnostic(io::byte_sink sink, const char* message) noexcept {
  if (sink && sink.write("optimize: ") && sink.write(message) && sink.write("\n"))
    (void)sink.flush();
  return 2;
}

#ifdef LARCH3_RESEARCH_CONTROLS
#include "larch3_research_optimize_cli.inc"
#endif

enum class optimize_mode { plateau, extended, help };

bool parse(int argc, char** argv, production_optimize_options& opts, optimize_mode& mode) noexcept {
  auto& p = opts.base;
  plateau_options native{};
  struct argument { const char* key; uint64_t* value; uint64_t* shared{}; bool seen{}; };
  argument numbers[]{{"--seconds", &p.seconds, &native.seconds}, {"--memory-mib", &p.memory_mib, &native.memory_mib},
                     {"--threads", &p.threads, &native.threads}, {"--seed", &p.seed, &native.seed},
                     {"--tbr-passes", &opts.tbr_passes}, {"--tbr-work", &opts.tbr_work},
                     {"--plateau-spr-seconds", &p.spr_seconds, &native.spr_seconds}};
#ifdef LARCH3_RESEARCH_CONTROLS
  founder_arguments extra{opts};
#endif
  for (int i = 2; i < argc; ++i) {
    const string_view key{argv[i]};
    if (key == "--help") {
      mode = optimize_mode::help;
      return true;
    }
#ifdef LARCH3_RESEARCH_CONTROLS
    bool handled{};
    if (!extra.consume(key, argc, argv, i, handled)) return false;
    if (handled) {
      mode = optimize_mode::extended;
      continue;
    }
#endif
    if (key == "--no-affinity") {
      if (p.disable_affinity) return false;
      p.disable_affinity=true;
      continue;
    }
    if (key == "--refine") {
      if (opts.refine) return false;
      opts.refine = true;
      continue;
    }
    if (++i == argc || !*argv[i]) return false;
    if (key == "--source" && !p.source) p.source = argv[i];
    else if (key == "--out" && !p.out) p.out = argv[i];
    else if (key == "--cpus" && !p.explicit_cpu_list) {
      if (!plateau_cli::parse_affinity(argv[i], p.cpus)) return false;
      p.explicit_cpu_list = true;
    }
    else if (key == "--donor" && p.donor_count < plateau_options::donor_capacity)
      p.donors[p.donor_count++] = argv[i];
    else {
      argument* target{};
      for (auto& a : numbers) if (key == a.key) target = &a;
      if (!target || target->seen || !ogi::parse_decimal_u64(argv[i], *target->value)) return false;
      target->seen = true;
      if (target->value == &p.threads && !p.threads) return false;
      if (target->shared) *target->shared = *target->value;
      else mode = optimize_mode::extended;
      if (target->value == &p.spr_seconds) opts.automatic_spr=false;
    }
  }
  if (!p.source || !p.out) return false;
  if (opts.refine || p.donor_count) mode = optimize_mode::extended;
  if (mode == optimize_mode::plateau) {
    // Keep the workspace optimizer's defaults and let it validate CPU
    // placement and the two time windows before creating any output.
    native.source = p.source;
    native.out = p.out;
    native.disable_affinity = p.disable_affinity;
    native.explicit_cpu_list = p.explicit_cpu_list;
    for (unsigned i = 0; i < 4; ++i) native.cpus[i] = p.cpus[i];
    p = native;
    return true;
  }
#ifdef LARCH3_RESEARCH_CONTROLS
  if (!extra.finish(numbers[0].seen, numbers[1].seen, numbers[4].seen)) return false;
#endif
  if (p.explicit_cpu_list) {
    if (opts.refine || p.disable_affinity || numbers[2].seen) return false;
    p.threads=0;
  }
  return opts.automatic_spr || (!opts.refine && p.seconds>15 && p.spr_seconds<p.seconds-15);
}

bool join(path& output, const char* root, const char* name, error& err) noexcept {
  const string_view parts[]{root, "/", name};
  return bool(ogi::try_build_c_string(output, sizeof(output), parts, 3)) ||
         fail(err, errc::overflow, 0, "output path too long");
}

bool numbered(path& output, const char* root, const char* prefix,
              uint64_t number, const char* suffix, error& err, unsigned padding=0) noexcept {
  char digits[20];
  const auto n = padding ? ogi::try_format_decimal_u64_padded(digits, sizeof(digits), number, padding)
                         : ogi::try_format_decimal_u64(digits, sizeof(digits), number);
  if (!n) return fail(err, errc::overflow, number, "invalid pass number");
  const string_view parts[]{root, "/", prefix, {digits, *n}, suffix};
  return bool(ogi::try_build_c_string(output, sizeof(output), parts, 5)) ||
         fail(err, errc::overflow, number, "pass path too long");
}

bool copy_file(const char* from, const char* to, error& err) noexcept {
  io::readonly_file_status s{};
  if (io::inspect_path(from, s) || !s.regular || s.negative_size || !s.bytes || s.bytes > 512 * mib)
    return fail(err, errc::io, 0, "expected a nonempty regular file up to 512 MiB");
  path tmp{};
  const string_view parts[]{to, ".XXXXXX"};
  uint8_t bytes[64 * 1024];
  io::prepared_output file{};
  return (ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) &&
          !file.copy_temporary_from_path(to, tmp, from, s.bytes, {bytes, sizeof(bytes)}, 0600) &&
          !file.publish_no_replace()) || fail(err, errc::io, 0, "could not publish a native file");
}

void digest(io::json_writer& j, const char* name, const ogi::sha256_digest& d) noexcept {
  constexpr char hex[] = "0123456789abcdef";
  char text[64];
  for (size_t i = 0; i < sizeof(d.bytes); ++i) {
    text[2*i] = hex[d.bytes[i] >> 4];
    text[2*i+1] = hex[d.bytes[i] & 15];
  }
  j.key(name).string({text, sizeof(text)});
}

struct step {
  uint64_t literal{}, proposed{}, checked{}, work{}, evaluations{}, refinements{};
  bool available{}, strict{}, admitted{}, exact{};
  uint64_t spr_donor{}, supplied_donor{}; // One-based, zero means the chart owner.
  uint64_t positions{},pairs{},skipped{},continued{};
  bool leader{};
};

struct optimizer {
  production_optimize_options opts;
  error err{};
  path root{}, source{}, donors[plateau_options::donor_capacity]{};
  uint64_t began{}, deadline{}, finish_search{}, bytes{};
  topology_bound_meter intake{120'000'000'000}, tbr_work{};
  plateau_outcome best{}, plateau{};
  step passes[pass_limit]{};
  uint64_t count{}, opening{}, spr_seconds{}, plateau_seconds{};
  bool tree{}, bounded{}, chart_exact{};
  bool compact{}, deep{}, small{}, literal[plateau_options::donor_capacity]{};
  unsigned generated{};
  plateau_handoff handoff{};
  ogi::sha256_digest observations{}, reference{};
  plateau::exchange_result exchange{};
  plateau_detail::pair_report repair{};
  const char* stop{"complete"};

#ifdef LARCH3_RESEARCH_CONTROLS
#include "larch3_research_founders.inc"
#endif

  bool long_search() const noexcept {
    return opts.frontier && opts.automatic_spr && !opts.refine && tree && !small &&
           !opts.base.donor_count && opts.base.seconds>=300;
  }

  bool initialize() noexcept {
    auto& p = opts.base;
    bool exchange_inputs = p.donor_count != 0;
    bool automatic_polish = true;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (!validate_experiment()) return false;
    exchange_inputs &= !horizon();
    automatic_polish = !controlled();
#endif
    p.clade_exchange |= exchange_inputs;
    // Validate all non-clock fields with an admissible plateau window. The
    // actual window is derived after intake and checked again by the search.
    auto check = p;
    if (!exchange_inputs) check.donor_count=0;
    check.spr_seconds = 10;
    check.seconds = 26;
    if (const auto* reason = plateau_options_error(check))
      return fail(err, errc::invalid_graph, 0, reason);
    uint64_t duration{};
    began = clock_ns();
    if (!began || p.seconds < (opts.refine ? 1u : 26u) ||
        (!opts.refine && !opts.automatic_spr && p.spr_seconds < 10) ||
        !checked_mul(p.seconds, second, duration) || !checked_add(began, duration, deadline) ||
        deadline == UINT64_MAX || opts.tbr_passes > pass_limit || !opts.tbr_work ||
        opts.tbr_work == UINT64_MAX || !io::valid_utf8_string(p.source))
      return fail(err, errc::invalid_graph, 0, "invalid search budget or path");
    if (io::create_directory_exclusive(p.out) || io::canonical_path(p.out, {root, sizeof(root)}) ||
        !io::valid_utf8_string(root) || string_view{root}.size() >= sizeof(root)-192)
      return fail(err, errc::io, 0, "expected a new output directory");
    bytes = p.memory_mib * mib;
    intake.deadline_ns = deadline;
    tbr_work.limit = opts.tbr_work;
    if (!join(source, root, "source.pb", err) || !copy_file(p.source, source, err)) return false;
    memory_budget memory{bytes};
    joint_profile original{memory};
    if (!profile_joint_input(source, nullptr, true, memory, intake, original, err)) return false;
    tree = original.tree;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (!accept_input()) return false;
#endif
    observations = original.observations;
    reference = original.reference;
    if (tree && !remember(source, original.total, original.ua)) return false;
    // Export compares two files in a fresh workspace. Protect that step
    // even on large founders and machines that slow down during a run.
    const auto sample = clock_ns()-began;
    const auto reserve = sample > duration/8 ? duration/2 :
        4*sample + (duration < 20*second ? duration/10 : 2*second);
    finish_search = deadline - (reserve > duration/2 ? duration/2 : reserve);
    tbr_work.deadline_ns = finish_search;
    size_t sites = original.scores.size();
    if ((tree && (!opts.refine || exchange_inputs)) || (!tree && p.guide.active())) {
      graph input{};
      if (!load_joint_graph(source, input, memory, intake, err)) return false;
      sites = input.reference_sequence.size;
      // Use the plateau controller's deep-tree threshold. The compact
      // exchange projects onto a checked physical tree before chart repair.
      deep = tree && input.nodes.size() > 12'000;
      small = input.nodes.size() < 256;
      compact = deep && exchange_inputs;
    }
    if (long_search() && !deep && automatic_polish) {
      // One interleaved probe, owner descent, an unrestricted follow-up
      // and the retained leader/scouts all draw on a single meter.
      opts.tbr_passes=10;
      tbr_work.limit=opts.tbr_work=1'000'000'000;
    }
    if ((p.guide.values || p.guide.sites) && (!p.guide.active() || p.guide.sites != sites))
      return fail(err, errc::invalid_graph, 0, "site priorities must match the source coordinates");
    p.source = source;
    for (unsigned i = 0; i < p.donor_count; ++i) {
      joint_profile donor{memory};
      if (!numbered(donors[i], root, "input-", i, ".pb", err) ||
          !copy_file(p.donors[i], donors[i], err) ||
          !profile_joint_input(donors[i], source, true, memory, intake, donor, err)) return false;
#ifdef LARCH3_RESEARCH_CONTROLS
      if (!exchange_inputs && !record_input(i, donor)) return false;
#endif
      if (exchange_inputs && donor.tree && !remember(donors[i], donor.total, donor.ua)) return false;
      literal[i] = donor.tree;
      p.donors[i] = donors[i];
    }
    return true;
  }

  bool remember(const char* file, uint64_t total, uint64_t ua) noexcept {
    if (best.checked && best.total <= total) return true;
    const string_view parts[]{file};
    best = {.total=total, .ua=ua, .checked=true};
    return bool(ogi::try_build_c_string(best.witness, sizeof(best.witness), parts, 1)) ||
           fail(err, errc::overflow, 0, "checked tree path too long");
  }

  // A full union of large donors can saturate the shared chart before it
  // produces any witness. Exchange whole named clades in the compact DP,
  // then price short paths on its independently assigned winning tree.
  // Both files remain available even if a later chart hits its own limit.
  bool compact_exchange(bool internal=false) noexcept {
    const auto& p = opts.base;
    path candidates[plateau_options::donor_capacity]{};
    const char* inputs[1+plateau_options::donor_capacity]{internal ? best.witness : source};
    unsigned n{};
    if (internal) {
      // Use distinct topology profiles selected from independently seeded
      // worker waves even if admitting the full union ran out of chart space.
      static_assert(plateau_options::donor_capacity > plateau::spr_donor_capacity);
      const auto append = [&]() noexcept {
        uint8_t x[8192], y[8192];
        for (unsigned i = 0; i <= n; ++i) {
          if (clock_ns() >= finish_search) return true;
          bool same{};
          if (io::compare_regular_files(inputs[i], candidates[n], {x, sizeof(x)}, {y, sizeof(y)},
                                        512*mib, same))
            return fail(err, errc::io, 0, "could not compare checked SPR donors");
          if (same) return true;
        }
        inputs[n+1] = candidates[n];
        ++n;
        return true;
      };
      for (unsigned i = 0; i < handoff.donors && i < plateau::spr_donor_capacity; ++i) {
        if (!numbered(candidates[n], root, "search/spr-donor-", i, ".pb", err, 6) ||
            !append()) return false;
      }
      if (handoff.leader_saved && !n &&
          (!join(candidates[n], root, "search/spr-leader.pb", err) || !append())) return false;
      if (!n && !handoff.leader_saved) return true;
      generated = n;
      compact = true;
    } else {
      n = p.donor_count;
      for (unsigned i = 0; i < n; ++i) inputs[i+1] = p.donors[i];
    }
    path combined{}, improved{};
    if (!join(combined, root, "exchange.pb", err) || !join(improved, root, "repair.pb", err)) return false;
    ogi::deadline_stop timer{};
    if (timer.start({int64_t(finish_search/second), int32_t(finish_search%second)}))
      return fail(err, errc::resource_limit, 0, "could not start exchange deadline");
    const plateau::exchange_limits limits{.memory_bytes=bytes, .deadline_ns=finish_search,
                                           .cancellation=timer.token()};
    if (!n) {
      // The leader may itself be the final checked tree. Skip the duplicate
      // exchange, leaving more of the window for indexed repair.
      exchange.stop = "no_distinct_donor";
    } else if (!plateau::exchange(inputs, n+1, combined, limits, exchange, err)) {
      if (err.code != errc::resource_limit && !(internal && err.code == errc::unsupported))
        return false;
      err = {};
      bounded = true;
      stop = "exchange_limit";
      return true;
    }
    if (n && !exchange.verified)
      return fail(err, errc::invalid_graph, 0, "clade exchange produced no verified literal");
    if (n && !remember(combined, exchange.total, exchange.ua)) return false;
    return repair_literal(n ? combined : best.witness, improved, indexed_policy(), repair, timer.token());
  }

  plateau_detail::pair_policy indexed_policy(uint64_t left=UINT64_MAX) const noexcept {
    const auto& p = opts.base;
    const auto search = left/4<p.path_work ? left/4 : p.path_work;
    const auto publish = left-search<600'000'000'000 ? left-search : 600'000'000'000;
    return {.deep=true, .rung=3, .search_work=search, .publication_work=publish,
            .deadline_ns=finish_search, .replacement=true, .repair_only=true,
            .repair_limit=search-search/5, .portfolio=true, .loss_rows=3, .paths=true, .guide=p.guide};
  }

  bool repair_literal(const char* from, const char* improved, const plateau_detail::pair_policy& policy,
                      plateau_detail::pair_report& result, ogi::stop_token cancel, bool* capped_job=nullptr) noexcept {
    const auto part = (bytes-4*mib)/4;
    memory_budget original{part}, scratch{part}, staging{part}, output{part}, writer{4*mib};
    graph basis{}, candidate{};
    if (!load_joint_graph(from, basis, original, intake, err))
      return limited("repair_intake");
    const fitch_options algorithm{
      .tile_sites=64, .max_active_sites=30000, .max_node_site_work=policy.publication_work,
      .genome_access=fitch_genome_access::stream_bulk, .emission=fitch_emission::transition_journal,
      .max_journal_entries=10'000'000};
    const load_options loader{.memory=&output, .max_nodes=120000, .max_edges=240000};
#ifdef LARCH3_RESEARCH_CONTROLS
    auto active = policy;
    buffer<uint32_t> ranks{scratch, true};
    if (opts.probe_guide != probe_policy::off && policy.replacement &&
        !prepare_guide(basis, scratch, ranks, active, cancel)) {
      capped = true;
      result.stop = "probe_limit";
      return limited(result.stop);
    }
#else
    const auto& active = policy;
#endif
    const bool success=plateau_detail::produce_pairs(basis, candidate, loader, scratch, staging, algorithm,
                                                     active, result, err, cancel);
    if (!success) {
      if (capped_job) *capped_job=true;
      return limited("repair_limit");
    }
    if (!result.verified) return true;
    native_save_metrics saved{};
    return save_native_bounded_atomic(candidate, improved, 512*mib, writer, err, saved) &&
           remember(improved, result.total, result.ua);
  }

  bool plateau_stage(io::byte_sink diagnostics) noexcept {
    auto p = opts.base;
    path dir{};
    if (!join(dir, root, "search", err)) return false;
    plateau_snapshot initial{};
    if (compact && best.checked) {
      p.source = best.witness;
      p.donor_count = 0;
    } else if (!tree) {
      // The SPR controller expects one TREE. A DAG supplies its chart winner.
      // Keep the original DAG for subsequent exchange and reconnection.
      plateau_session opener{};
      path folder{};
      p.donor_count = 0;
      if (!join(folder, root, "founder", err) || !opener.open(p, finish_search, err) ||
          !opener.checkpoint(folder, initial, err)) return false;
      if (!best.checked || initial.best.total <= best.total) best = initial.best;
      p = opts.base;
      p.source = best.witness;
    }
    const auto now = clock_ns();
    if (!now || now >= finish_search || (finish_search-now)/second < 16) {
      bounded = true;
      stop = "startup_limit";
      return true;
    }
    // Reserve a final exchange and polish window when there is room. If
    // fewer than 26 whole seconds remain, only the enrichment menu fits.
    const auto left = (finish_search-now)/second;
    auto reserve = (left > 26 ? left-26 : 0) / (long_search() && !deep ? 7 : 3);
    uint64_t cap = long_search() ? 180 : deep && !compact ? 100 : !small && opts.tbr_passes > 3 ? 32 : 25;
    uint64_t maximum = long_search() ? (deep ? 1800 : 1200) : deep ? 840 : 480;
    if (long_search()) {
      handoff.leader_pulses=deep ? 16 : 30;
      handoff.scout_waves=2;
    }
#ifdef LARCH3_RESEARCH_CONTROLS
    experiment_schedule(left, reserve, cap, maximum);
#endif
    p.seconds = left - (reserve > cap ? cap : reserve);
    if (opts.automatic_spr) {
      const auto seconds = p.seconds*3/4;
      p.spr_seconds = seconds < 60 ? 60 : seconds > maximum ? maximum : seconds;
    }
    if (p.seconds < 26) {
      p.spr_seconds = 0;
      p.clade_exchange = true;
      bounded = true;
      stop = "spr_window";
    } else if (p.spr_seconds > p.seconds - 16) p.spr_seconds = p.seconds - 16;
    spr_seconds = p.spr_seconds;
    plateau_seconds = p.seconds;
    p.out = dir;
    p.outcome = &plateau;
    p.clade_exchange = true;
    p.handoff = &handoff;
    if (opts.tbr_passes >= 2) handoff.allowance = opts.tbr_work/3;
    const int code = optimize_plateau(p, {}, diagnostics);
    if (handoff.work > tbr_work.limit)
      return fail(err, errc::overflow, 0, "handoff exceeded reconnection allowance");
    tbr_work.used = handoff.work;
    if ((code != 0 && code != 3) || !plateau.checked) {
      fail(err, plateau.resource_stop ? errc::resource_limit : errc::invalid_graph, 0,
           "plateau search did not return a checked tree");
      return limited("plateau_limit");
    }
    if (!best.checked || plateau.total <= best.total) best = plateau;
    if (code == 3) { bounded = true; stop = "plateau_bounded"; }
    return true;
  }

  bool limited(const char* reason) noexcept {
    if (!best.checked || (err.code != errc::none && err.code != errc::resource_limit)) return false;
    err = {};
    bounded = true;
    stop = reason;
    return true;
  }

  bool polish() noexcept {
    auto config = opts.base;
    path search_source{};
    if (compact && best.checked) {
      config.source = best.witness;
      config.donor_count = 0;
    }
    // Preserve all physical productions of a settled SPR grammar. If the
    // chart stopped pending, its checked tree is still an admissible basis.
    if (plateau.checked && tree && (!compact || opts.base.donor_count)) {
      if (plateau.exact) {
        if (!join(search_source, root, "search/source.pb", err)) return false;
        config.source = search_source;
      } else config.source = plateau.witness;
    }
    plateau_session session{};
    plateau_snapshot snap{};
    path folder{};
    if (!join(folder, root, "chart-0", err) || !session.open(config, finish_search, err) ||
        !session.checkpoint(folder, snap, err)) return limited("chart_limit");
    if (best.checked && best.total < snap.total) {
      if (!join(folder, root, "chart-best", err) || !session.admit(best.witness, folder, snap, err))
        return limited("exchange_limit");
    }
    if (snap.best.checked && (!best.checked || snap.best.total <= best.total)) best = snap.best;
    if (!snap.exact || !best.checked || snap.total != best.total) return limited("exchange_pending");
    chart_exact = true;
    opening = snap.total;
    uint64_t generated_cursor{};
    unsigned supplied_cursor{};
    bool stalled{},expand{},probed_leader{};
    uint64_t continuation{};
    for (uint64_t pass = 0; pass + uint64_t(handoff.attempted) < opts.tbr_passes; ++pass) {
      path offered{}, donor_path{};
      const char* basis = best.witness;
      uint64_t spr{}, supplied{};
      bool leader{};
      const auto positions=expand ? uint64_t{} : width;
      // Equal chart prices can hide different sets of legal reconnections.
      // Probe each retained literal at most once after a stall. A successful
      // donor returns control to the newly priced chart on the next call.
      if (continuation) {
        if (!numbered(donor_path, root, "offer-", continuation, ".pb", err)) return false;
        basis=donor_path;
      } else if (stalled && !expand) {
        if (small && pass + uint64_t(handoff.attempted) >= 3) break;
        if (generated_cursor < handoff.donors) {
          if (!numbered(donor_path, root, "search/spr-donor-", generated_cursor, ".pb", err, 6))
            return false;
          basis = donor_path;
          spr = ++generated_cursor;
        } else if (long_search() && !deep && !probed_leader && handoff.leader_saved) {
          if (!join(donor_path, root, "search/spr-leader.pb", err)) return false;
          basis=donor_path;
          leader=probed_leader=true;
        } else {
          while (supplied_cursor < opts.base.donor_count && !literal[supplied_cursor]) ++supplied_cursor;
          if (supplied_cursor == opts.base.donor_count) break;
          basis = donors[supplied_cursor];
          supplied = ++supplied_cursor;
        }
      }
      if (!numbered(offered, root, "offer-", pass+1, ".pb", err) ||
          !numbered(folder, root, "chart-", pass+1, "", err)) return false;
      tbr::report r{};
      const auto before = tbr_work.used;
      {
        // At a barrier the session has released its private producer space.
        const auto held = session.reserved_bytes();
        if (held >= bytes || bytes-held < 64*mib) return limited("tbr_memory");
        memory_budget scratch{bytes-held-32*mib};
        if (!tbr::propose(basis, offered, positions, true, r, scratch, tbr_work, err)) {
          if (tbr_work.stop == topology_bound_stop::none && err.code != errc::resource_limit)
            return false;
          return limited("tbr_limit");
        }
      }
      const bool owner=!spr && !supplied && !leader && !continuation;
      if ((owner || continuation) && r.literal != best.total)
        return fail(err, errc::invalid_graph, pass, "reconnection lost the chart price");
      auto& s = passes[count++];
      s = {r.literal, r.best, best.total, tbr_work.used-before, r.evaluated, r.refinements,
           r.available, r.available && r.best < r.literal && r.best < best.total, false, true,
           spr, supplied, positions, r.pairs, r.skipped, continuation, leader};
      stalled = !s.strict;
      // Relax the shortlist only if it discarded possibilities on this
      // settled owner. A donor that caught up from behind gets one paid
      // continuation on its own traceback before returning to the chart.
      const bool adaptive=long_search() && !deep && stalled;
      expand=adaptive && owner && positions && r.skipped;
      continuation=adaptive && !owner && r.available && r.best<r.literal && r.best==best.total ? pass+1 : 0;
      if (stalled) continue;
      // Only a checked whole donor can enter the chart. Retain the checked
      // tree even if settlement of a larger grammar exhausts its allowance.
      chart_exact = false;
      if (!session.admit(offered, folder, snap, err)) return limited("admission_limit");
      if (snap.best.checked && snap.best.total < best.total) best = snap.best;
      s.checked = best.total;
      s.admitted = snap.accepted;
      s.exact = snap.exact;
      if (!snap.exact || snap.total != best.total || best.total > r.best) return limited("admission_pending");
      chart_exact = true;
    }
    return true;
  }

  bool finish() noexcept {
#ifdef LARCH3_RESEARCH_CONTROLS
    if (experiment()) return run_experiment();
#endif
    if (deep && !compact && plateau.checked && !compact_exchange(true)) return false;
    return polish();
  }

  bool publish() noexcept {
    path witness{}, result{}, tmp{};
    if (!join(witness, root, "witness.pb", err) || !join(result, root, "RESULT.json", err) ||
        !join(tmp, root, ".RESULT.XXXXXX", err) || !copy_file(best.witness, witness, err)) return false;
    // Reopen the exact file to be published and independently check all
    // named observations, the fixed reference and the actual UA charge.
    memory_budget memory{bytes};
    joint_profile final{memory};
    const bool profiled = profile_joint_input(witness, source, false, memory, intake, final, err);
    if (!profiled) {
      // Only a resource stop may use this fallback. The selected owner
      // was independently checked at acquisition. Require an exact copy
      // of that file, without inventing a new semantic digest.
      if (!limited("readback_limit")) return false;
      bool identical{};
      uint8_t x[8192], y[8192];
      if (io::compare_regular_files(best.witness, witness, {x, sizeof(x)}, {y, sizeof(y)},
                                    512*mib, identical) || !identical)
        return fail(err, errc::io, 0, "could not confirm exact copy of the checked owner");
    } else if (final.total != best.total || final.ua != best.ua)
      return fail(err, errc::invalid_graph, 0, "exported tree disagrees with checked owner");
    const string_view name[]{witness};
    if (!ogi::try_build_c_string(best.witness, sizeof(best.witness), name, 1))
      return fail(err, errc::overflow, 0, "witness path too long");
    best.exact = chart_exact;
    best.qualified = false; // Menu qualification belongs only to search/RESULT.json.
    best.stop = stop;
    io::prepared_output file{};
    uint8_t buffer[8192];
    if (file.create_temporary(result, tmp) || file.bind_buffer({buffer, sizeof(buffer)}))
      return fail(err, errc::io, 0, "could not create optimization result");
    io::json_writer j{io::buffered_writer_sink(file)};
    const auto& p = opts.base;
    j.object().field("controller", "optimize").field("status", bounded ? "bounded" : "completed")
      .field("stop", stop).field("wall_ns", clock_ns()-began).field("upper_bound", best.total)
      .field("actual_UA", best.ua).field("globally_optimal", false).field("witness", "witness.pb")
      .field("source", "source.pb").field("source_kind", tree ? "TREE" : "DAG")
      .key("best_checked").object().field("path", "witness.pb").field("TOTAL", best.total)
      .field("actual_UA", best.ua);
    if (profiled) digest(j, "literal_sha256", final.literal);
    j.end().field("readback", profiled ? "semantic" : "identical_bytes")
      .field("publication_reserve_ns", deadline-finish_search);
    digest(j, "observations_sha256", observations);
    digest(j, "reference_sha256", reference);
    j.key("settings").object().field("refine", opts.refine).field("seconds", p.seconds)
      .field("memory_mib", p.memory_mib).field("threads", p.explicit_cpu_list ? 4 : p.threads)
      .field("pinned", p.explicit_cpu_list).field("seed", p.seed)
      .field("donors", p.donor_count).field("guide_sites", p.guide.sites)
      .field("plateau_seconds", plateau_seconds).field("spr_seconds", spr_seconds)
      .field("tbr_positions", width).field("tbr_passes", opts.tbr_passes)
      .field("tbr_work", opts.tbr_work).field("frontier_search", long_search())
      .field("leader_seconds", handoff.leader_seconds)
      .field("leader_pulses", handoff.leader_pulses).field("scout_waves", handoff.scout_waves)
      .end().field("plateau_ran", plateau.checked);
    if (plateau.checked) j.field("plateau_total", plateau.total).field("plateau_stop", plateau.stop)
      .field("plateau_qualified", plateau.qualified);
    if (!opts.refine) {
      const auto& h = handoff;
      j.key("leader").object().field("saved",h.leader_saved).field("total",h.leader_total)
        .field("actual_UA",h.leader_ua).field("full_passes",h.leader_passes)
        .field("drift",h.leader_drift).field("escapes",h.leader_escapes)
        .field("stalls",h.leader_stalls).field("scout_stalls",h.scout_stalls)
        .field("flat_waves",h.flat_waves).end()
        .key("handoff").object().field("donors",h.donors).field("generated",generated)
        .field("attempted",h.attempted).field("capped",h.capped).field("strict",h.strict)
        .field("opening",h.opening).field("proposed",h.proposed).field("checked",h.checked)
        .field("work",h.work).field("evaluations",h.evaluated).end();
    }
#ifdef LARCH3_RESEARCH_CONTROLS
    if (experiment()) report_experiment(j);
    else
#endif
    if (compact) {
      j.key("compact_exchange").object().field("stop", exchange.stop).field("verified", exchange.verified)
        .field("work", exchange.work).field("products", exchange.products);
      if (exchange.verified) j.field("total", exchange.total).field("actual_UA", exchange.ua);
      j.end().key("indexed_repair").object().field("stop", repair.stop)
        .field("verified", repair.verified).field("work", repair.work)
        .field("publication_work", repair.publication_work).field("quotes", repair.repair_quotes)
        .field("guided_paths", repair.guided_paths);
      if (repair.verified) j.field("total", repair.total).field("actual_UA", repair.ua);
      j.end();
    }
    j.field("profile_work", intake.used).field("tbr_work", tbr_work.used)
      .field("terminal_chart_exact", chart_exact);
    if (chart_exact || count) j.field("opening_total", opening);
    j.key("passes").array();
    for (size_t i = 0; i < count; ++i) {
      const auto& s = passes[i];
      j.object().field("literal", s.literal).field("available", s.available)
        .field("proposed", s.proposed).field("strict", s.strict).field("admitted", s.admitted)
        .field("checked", s.checked).field("exact", s.exact).field("work", s.work)
        .field("evaluations", s.evaluations).field("refinements", s.refinements)
        .field("spr_donor", s.spr_donor).field("supplied_donor", s.supplied_donor)
        .field("leader", s.leader).field("continued_offer", s.continued)
        .field("positions", s.positions).field("attachment_pairs", s.pairs).field("skipped", s.skipped).end();
    }
    j.end().end();
    if (!j.finish_line(false) || file.finish() || file.publish_no_replace())
      return fail(err, errc::io, 0, "could not publish optimization result");
    return true;
  }
};
} // namespace

int production_optimize(const production_optimize_options& options, plateau_outcome& result,
                        io::byte_sink output, io::byte_sink diagnostics) noexcept {
  optimizer run{options};
  if (!run.initialize() || (run.compact && !run.compact_exchange()) ||
      (!options.refine && !run.plateau_stage(diagnostics)) ||
      !run.finish() || !run.publish()) {
    result = {.resource_stop=run.err.code == errc::resource_limit};
    return diagnostic(diagnostics, *run.err.message ? run.err.message : "no checked publication");
  }
  result = run.best;
  if (output && output.write("optimize status=") && output.write(run.bounded ? "bounded" : "completed") &&
      output.write(" total=") && io::decimal_u64(output, result.total) &&
      output.write(" actual_ua=") && io::decimal_u64(output, result.ua) && output.write("\n"))
    (void)output.flush();
  return run.bounded ? 3 : 0;
}

int production_optimize_cli(int argc, char** argv, io::byte_sink output, io::byte_sink diagnostics) noexcept {
  production_optimize_options opts{};
  optimize_mode mode{optimize_mode::plateau};
  if (!parse(argc, argv, opts, mode)) {
    if (diagnostics.write(usage)) (void)diagnostics.flush();
    return 2;
  }
  if (mode == optimize_mode::help) {
    if (!output.write(usage)) return 2;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (!output.write(founder_arguments::help)) return 2;
#endif
    return output.flush() ? 0 : 2;
  }
  if (mode == optimize_mode::plateau)
    return optimize_plateau(opts.base, output, diagnostics);
  plateau_outcome result{};
  return production_optimize(opts, result, output, diagnostics);
}
} // namespace matsen::larch3
