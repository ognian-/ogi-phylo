#include "larch3_joint.hpp"
#include "larch3_joint_guidance.hpp"
#include "larch3_joint_profile.hpp"
#include "larch3_joint_proof.hpp"
#include <larch3/larch3_plateau.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_buffered_fd_sink.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/owned_object_array.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <errno.h>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using io::json_writer;
using ogi::string_view;
using path = char[4096];
constexpr uint64_t mib = 1ULL << 20, second = 1'000'000'000;
constexpr size_t max_inputs = plateau_options::donor_capacity, max_rounds = 8;
// Each prior may contain both a literal Source and a different witness.
constexpr size_t max_profiles = 1 + 3 * max_inputs + 2 * max_rounds;
constexpr size_t max_proofs = max_inputs + max_profiles;
constexpr uint64_t profile_bytes = 128 * mib;

constexpr char usage[]{
    "usage: larch3 joint --source TREE.pb --out NEW_DIR [options]\n"
    "  --donor PATH          additional TREE or DAG (up to 6)\n"
    "  --prior DIR           replay source.pb, optional witness.pb and proof.txt (up to 6)\n"
    "  --seconds N           shared wall budget, including replay (default 300)\n"
    "  --memory-mib N        memory allowance per worker phase (default 4096, minimum 1024)\n"
    "  --rounds N            up to 8 search rounds (default 2, 0 for certification only)\n"
    "  --search-seconds N    cap per search round (default 120, minimum 16)\n"
    "  --spr-seconds N       initial SPR allowance (default 0, otherwise at least 10)\n"
    "  --proof-work N        per automatic proof (default 12000000000)\n"
    "  --verify-work N       per independent verification (default 120000000000)\n"
    "  --proof-candidates N  extra distinct profiles for proof search (0 to 6, default 1)\n"
    "  --path-work N         per indexed repair pass (default 500000000)\n"
    "  --seed N              initial search seed (default 799403361)\n"
    "  --diverse-proofs      prioritize site distance over score on extra proofs\n"
    "  --unguided            disable site guidance and default distance tie-break\n"
    "  Exit status: 0 verified optimum, 3 bounded or unresolved, 2 invalid or failed.\n"};

struct settings {
  const char* source{};
  const char* out{};
  const char* donors[max_inputs]{};
  const char* priors[max_inputs]{};
  size_t donor_count{}, prior_count{};
  uint64_t seconds{300}, memory{4096}, rounds{2}, search{120}, spr{};
  uint64_t proof_work{12'000'000'000}, verify_work{120'000'000'000}, candidates{1};
  uint64_t path_work{500'000'000}, seed{799403361};
  bool unguided{}, diverse{};

  bool parse(int argc, char** argv) noexcept {
    struct option { const char* name; uint64_t& value; bool seen{}; };
    option options[]{{"--seconds", seconds}, {"--memory-mib", memory}, {"--rounds", rounds},
                     {"--search-seconds", search}, {"--spr-seconds", spr}, {"--proof-work", proof_work},
                     {"--verify-work", verify_work}, {"--proof-candidates", candidates},
                     {"--path-work", path_work}, {"--seed", seed}};
    for (int i = 2; i < argc; ++i) {
      string_view opt{argv[i]};
      if (opt == "--unguided" && !unguided) { unguided = true; continue; }
      if (opt == "--diverse-proofs" && !diverse) { diverse = true; continue; }
      if (++i == argc || !*argv[i]) return false;
      const auto* arg = argv[i];
      if (opt == "--source" && !source) source = arg;
      else if (opt == "--out" && !out) out = arg;
      else if (opt == "--donor" && donor_count < max_inputs) donors[donor_count++] = arg;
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
    return source && out && seconds && seconds <= UINT64_MAX / second &&
           memory >= 1024 && memory < UINT64_MAX / mib && rounds <= max_rounds &&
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

uint64_t smaller(uint64_t a, uint64_t b) noexcept { return a < b ? a : b; }

struct controller {
  const settings& options;
  io::byte_sink diagnostics;
  error& err;
  path root{};
  uint64_t start{}, deadline{}, proof_budget{};
  uint8_t storage[16384]{};
  io::owned_buffered_fd_sink ledger{};
  memory_budget retained{profile_bytes};
  ogi::owned_object_array<candidate> pool{};
  joint_guidance guide{retained};
  buffer<uint64_t> prices{retained, true};
  uint64_t denominator{}, price_floor{};
  size_t price_proof{SIZE_MAX};
  topology_bound_meter intake{120'000'000'000};
  topology_bound_meter price_work{2'000'000'000};
  size_t best{}, guide_owner{SIZE_MAX}, guide_proof{SIZE_MAX};
  size_t attempts{}, searches{}, extras{}, proof_count{};
  size_t verified_ids[max_proofs]{};
  uint64_t last_proof_ns{}, last_verify_ns{}, last_gain{};
  interval bounds{};
  const char* stop{"round_limit"};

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
      if (p.total < pool[best].profile.total) best = id;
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
    start = clock_ns();
    if (!start || !checked_add(start, options.seconds*second, deadline))
      return fail(err, errc::overflow, 0, "joint deadline cannot be represented");
    // Reserve a small terminal window for the summary, even on a short run.
    deadline -= smaller(second, options.seconds*second/50);
    intake.deadline_ns = deadline;
    price_work.deadline_ns = deadline;
    proof_budget = options.memory*mib - profile_bytes - 512*mib;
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
    if (!pool.try_allocate(max_profiles, {&retained, acquire, buffer_detail::release}))
      return fail(err, errc::resource_limit, 0, "joint profile allocation failed");
    size_t index{};
    if (!join(name, root, "source.pb", err) || !add(name, "founder", false, index, options.source)) return false;
    for (size_t i = 0; i < options.donor_count; ++i) {
      label donor{"donor-", i, ".pb"};
      if (!join(name, root, donor.name, err) || !add(name, "donor", true, index, options.donors[i])) return false;
    }
    return true;
  }

  // Give verification its own clock window, adjusting to the most recent
  // completed replay. A bounded attempt cannot replace a sealed endpoint.
  bool prove(size_t id, const char* reason, uint64_t distance = 0, const char* prior = nullptr) noexcept {
    if (!left()) return true;
    if (attempts == max_proofs) return fail(err, errc::overflow, attempts, "joint evidence limit");
    const auto ordinal = attempts;
    const label dir{"proof-", ordinal};
    path folder{}, source{}, witness{}, receipt{};
    if (!join(folder, root, dir.name, err)) return false;
    joint_proof_request req{};
    req.dir = folder;
    req.work = options.proof_work;
    req.verify_work = options.verify_work;
    req.bytes = proof_budget;
    req.guide_work = 2'000'000'000;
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
      req.source = pool[0].file;
      req.witness = pool[id].file;
      pool[id].probed = true;
    }
    // A prior can supply a v5 price vector. Cache it only after the
    // independent replay, exact observation match and successful admission.
    buffer<uint64_t> provisional{retained, true};
    topology_site_prices extraction{};
    if (prior && !options.unguided && options.rounds) {
      const auto count = pool[0].profile.scores.size();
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
    const bool propose = !options.unguided && !prior && id == best && searches < options.rounds;
    if (propose) guide_owner = SIZE_MAX;
    if (!run_joint_proof(req, propose ? &guide : nullptr, proof, err)) return false;
    const auto& v = proof.replay;
    const bool verified = v.status == topology_receipt_status::verified;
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
    if (extras >= options.candidates || !left()) return true;
    size_t index{};
    uint64_t spread{};
    if (!alternative(index, spread) || index == SIZE_MAX) return err.code == errc::none;
    changed = true;
    ++extras;
    const auto* reason = options.diverse ? "diversity" : options.unguided ? "score" : "score_then_distance";
    return prove(index, reason, spread);
  }

  // Keep the expanded owner on disk, but use the best checked literal as
  // a fresh founder if that owner's combination cap prevented settlement.
  bool search(bool restart, uint64_t seconds, bool& improved, bool& capped) noexcept {
    const auto current = best;
    const label dir{"search-", searches};
    path folder{};
    if (!join(folder, root, dir.name, err)) return false;
    plateau_options p{};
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
    for (size_t i = 0; i < options.prior_count && left(); ++i)
      if (!prove(0, "prior", 0, options.priors[i])) return false;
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
    digest(j, "observations_sha256", pool[0].profile.observations);
    digest(j, "reference_sha256", pool[0].profile.reference);
    optional(j, "lower_bound", bounds.have_lower, bounds.lower);
    optional(j, "upper_bound", bounds.have_upper, bounds.upper);
    optional(j, "gap", bracket, bracket ? bounds.upper-bounds.lower : 0);
    if (bounds.have_lower) j.field("lower_proof", label{"proof-", bounds.lower_id}.name);
    if (bounds.have_upper) j.field("upper_proof", label{"proof-", bounds.upper_id}.name);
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
      .field("path_work", options.path_work).end().end();
    return (j.finish_line(false) && !file.finish() && !file.publish_no_replace()) ||
           fail(err, errc::io, 0, "could not publish joint result");
  }
};
} // namespace

int joint_cli(int argc, char** argv, io::byte_sink output, io::byte_sink diagnostics) noexcept {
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
