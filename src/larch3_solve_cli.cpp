#include "larch3_solve_cli.hpp"

#include "larch3_joint_profile.hpp"
#include "larch3_production_optimize.hpp"
#include "larch3_solve_guidance.hpp"
#include "topology_certify_verify_internal.hpp"
#include <errno.h>
#include <ogi/c_string_build.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/io/read_fd.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <sys/stat.h>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using ogi::string_view;
using path = char[4096];
constexpr uint64_t mib = 1u << 20, second = 1'000'000'000;
constexpr uint64_t smaller(uint64_t a, uint64_t b) noexcept {
  return a < b ? a : b;
}
constexpr char usage[]{"usage: larch3 solve --source TREE_OR_DAG.pb --out NEW_DIR [options]\n"
                       "       larch3 verify --solution DIR [--seconds N --verify-work N --memory-mib N]\n"
                       "  --seconds N       overall time budget in seconds (420, minimum 4)\n"
                       "  --memory-mib N    memory allowance (4096, minimum 1024)\n"
                       "  --threads N       limit SPR workers (4)\n"
                       "  --seed N          search seed (799403361)\n"
                       "  --work N          combined certificate production work (12000000000)\n"
                       "  --verify-work N   combined proof replay work (24000000000)\n"
                       "  --prior DIR       independently verify and retain a previous certificate\n"
                       "  --donor PATH      compatible TREE or DAG for exchange (up to six)\n"
                       "  --refine          start from the supplied grammar and skip SPR\n"
                       "  --tbr-work N      cumulative K32 reconnection work (500000000)\n"
                       "  --tbr-passes N    K32 passes including donor probes (7, 0 to 64)\n"
                       "  Exit 0 optimal or verified, 3 verified interval, 2 error.\n"};

struct options {
  production_optimize_options optimizer{};
  certificate_options proof{};
  const char* prior{};
  uint64_t seconds{420};
  bool check{};

  bool parse(int argc, char** argv) noexcept {
    check = string_view{argv[1]} == "verify";
    auto& p = optimizer.base;
    struct argument {
      const char* key;
      uint64_t* value;
      bool seen{};
    };
    argument numbers[]{{"--seconds", &seconds},
                       {"--memory-mib", &p.memory_mib},
                       {"--verify-work", &proof.verify_work},
                       {"--work", &proof.work},
                       {"--seed", &p.seed},
                       {"--threads", &p.threads},
                       {"--tbr-passes", &optimizer.tbr_passes},
                       {"--tbr-work", &optimizer.tbr_work}};
    for (int i = 2; i < argc; ++i) {
      const string_view key{argv[i]};
      if (!check && key == "--refine" && !optimizer.refine) {
        optimizer.refine = true;
        continue;
      }
      if (++i == argc || !*argv[i])
        return false;
      if (!p.out && key == (check ? "--solution" : "--out"))
        p.out = argv[i];
      else if (!check && key == "--source" && !p.source)
        p.source = argv[i];
      else if (!check && key == "--prior" && !prior)
        prior = argv[i];
      else if (!check && key == "--donor" && p.donor_count < plateau_options::donor_capacity)
        p.donors[p.donor_count++] = argv[i];
      else {
        argument* target{};
        for (auto& n : numbers)
          if (key == n.key)
            target = &n;
        if (!target || target->seen || (check && target > numbers + 2) ||
            !ogi::parse_decimal_u64(argv[i], *target->value))
          return false;
        target->seen = true;
      }
    }
    proof.memory_mib = p.memory_mib;
    if (!p.out || (!check && !p.source) || seconds < (check ? 1u : 4u) || p.memory_mib < 1024 ||
        p.memory_mib > UINT64_MAX / 2 / mib || !p.threads || !proof.work || proof.work == UINT64_MAX ||
        !proof.verify_work || proof.verify_work == UINT64_MAX || !optimizer.tbr_work ||
        optimizer.tbr_work == UINT64_MAX || optimizer.tbr_passes > 64)
      return false;
    p.clade_exchange = p.donor_count != 0;
    return check || (!plateau_options_error(p) && io::valid_utf8_string(p.source));
  }
};

bool join(path& dest, const char* dir, const char* file, error& err) noexcept {
  const string_view parts[]{dir, "/", file};
  return bool(ogi::try_build_c_string(dest, sizeof(dest), parts, 3)) ||
         fail(err, errc::overflow, 0, "solution path too long");
}
bool exists(const char* name, bool& found, error& err) noexcept {
  struct stat st{};
  found = !::lstat(name, &st);
  return found || errno == ENOENT || fail(err, errc::io, 0, "cannot inspect solution input");
}
bool copy(const char* from, const char* to, error& err) noexcept {
  io::readonly_file_status s{};
  io::prepared_output file{};
  path tmp{};
  const string_view parts[]{to, ".XXXXXX"};
  uint8_t bytes[64 * 1024];
  return (!io::inspect_path(from, s) && s.regular && s.bytes && !s.negative_size && s.bytes <= 512 * mib &&
          ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) &&
          !file.copy_temporary_from_path(to, tmp, from, s.bytes, {bytes, sizeof(bytes)}, 0600) &&
          !file.publish_no_replace()) ||
         fail(err, errc::io, 0, "cannot copy solution input");
}
bool freeze_receipt(const char* from, const char* to, error& err) noexcept {
  if (io::create_directory_exclusive(to))
    return fail(err, errc::io, 0, "cannot stage prior");
  const char* names[]{"source.pb", "proof.txt", "plan.txt", "witness.pb"};
  for (unsigned i = 0; i < 4; ++i) {
    path src{}, dst{};
    bool present{};
    if (!join(src, from, names[i], err) || !join(dst, to, names[i], err) || !exists(src, present, err))
      return false;
    if (!present && i >= 2)
      continue;
    if (!copy(src, dst, err))
      return false;
  }
  return true;
}

bool match(const ogi::sha256_digest& hash, string_view pin) noexcept {
  constexpr char hex[] = "0123456789abcdef";
  if (pin.size() != 64)
    return false;
  for (size_t i = 0; i < 32; ++i)
    if (pin[2 * i] != hex[hash.bytes[i] >> 4] || pin[2 * i + 1] != hex[hash.bytes[i] & 15])
      return false;
  return true;
}

// The reproducible interval is kept separate from machine-specific timing.
// A verifier reconstructs the entire small JSON record from the checked files.
struct record {
  char data[4096]{};
  size_t size{};
  io::byte_sink sink() noexcept {
    return {this, [](void* context, string_view text) noexcept {
              auto& self = *static_cast<record*>(context);
              if (text.size() > sizeof(self.data) - self.size)
                return false;
              for (auto c : text)
                self.data[self.size++] = c;
              return true;
            }};
  }
  string_view text() const noexcept { return {data, size}; }
  bool publish(const char* name, error& err) const noexcept {
    path tmp{};
    const string_view parts[]{name, ".XXXXXX"};
    io::prepared_output file{};
    uint8_t bytes[4096];
    return (ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) && !file.create_temporary(name, tmp) &&
            !file.bind_buffer({bytes, sizeof(bytes)}) && io::buffered_writer_sink(file).write(text()) &&
            !file.finish() && !file.publish_no_replace()) ||
           fail(err, errc::io, 0, "cannot publish solution record");
  }
  bool compare(const char* name, error& err) const noexcept {
    io::owned_readonly_file file;
    io::readonly_file_status s{};
    if (file.open_readonly(name, true) || file.inspect(s) || !s.regular || s.negative_size || s.bytes != size)
      return fail(err, errc::malformed, 0, "missing or changed solution record");
    uint8_t bytes[sizeof(data)];
    size_t read{};
    while (read < size) {
      const auto got = io::read_fd_some(file.descriptor(), {bytes + read, size - read});
      if (got.error_number || !got.bytes_read)
        return fail(err, errc::io, read, "cannot read solution record");
      read += got.bytes_read;
    }
    return (!file.finish() && text() == string_view{reinterpret_cast<const char*>(bytes), size}) ||
           fail(err, errc::malformed, 0, "the saved interval differs from replay");
  }
};

struct solution {
  options opt{};
  error err{};
  path founder{}, witness{}, evidence{}, certificate{}, optimized{}, result{}, run{}, prior_tree{};
  const char* retained{};
  uint64_t retained_total{}, intake_ns{};
  bool extra{}, closed_early{}, searched{}, refine{}, pilot_limited{}, projection_first{};
  uint64_t start{}, deadline{}, optimization_seconds{}, optimization_ns{}, guide_sites{}, guide_work{};
  uint64_t proof_spent{}, verify_spent{}, literal{}, ua{}, lower{}, upper{};
  topology_bound_meter profile{120'000'000'000ULL};
  const char* method{"none"};
  certificate_result first{}, last{};
  record summary{};

  uint64_t left() const noexcept {
    const auto now = clock_ns();
    if (!now || now >= deadline)
      return 0;
    const auto whole = (deadline - now) / second;
    return whole ? whole : 1;
  }
  bool init() noexcept {
    start = clock_ns();
    uint64_t duration{};
    const auto root = opt.optimizer.base.out;
    if (!start || !checked_mul(opt.seconds, second, duration) || !checked_add(start, duration, deadline))
      return fail(err, errc::overflow, 0, "invalid time allowance");
    profile.deadline_ns = deadline;
    if (!join(founder, root, "source.pb", err) || !join(witness, root, "witness.pb", err) ||
        !join(evidence, root, "evidence", err) || !join(certificate, root, "certificate", err) ||
        !join(optimized, root, "optimization", err) || !join(result, root, "RESULT.json", err) ||
        !join(run, root, "RUN.json", err))
      return false;
    if (opt.check)
      return exists(evidence, extra, err);
    // At least one byte must be copied and hashed for a proof and its graph.
    if (opt.proof.work < 2 || opt.proof.verify_work < 4)
      return fail(err, errc::resource_limit, 0, "work allowance cannot cover input and proof");
    if (io::create_directory_exclusive(root))
      return fail(err, errc::io, 0, "solve needs a new directory");
    return copy(opt.optimizer.base.source, founder, err);
  }

  bool charge(uint64_t production, uint64_t checking) noexcept {
    if (production > opt.proof.work - proof_spent || checking > opt.proof.verify_work - verify_spent)
      return fail(err, errc::resource_limit, 0, "solution work limit exceeded");
    proof_spent += production;
    verify_spent += checking;
    return true;
  }
  bool verify(const char* directory, certificate_result& receipt) noexcept {
    auto q = opt.proof;
    q.out = directory;
    q.seconds = left();
    q.verify_work -= verify_spent;
    return verify_certificate(q, receipt, err) && charge(0, receipt.verify_work);
  }

  // The cheap probe is expendable. Reserve its entire allowance on failure
  // since a failed producer never returns partially verified accounting.
  bool probe() noexcept {
    if (opt.prior) {
      extra = true;
      return freeze_receipt(opt.prior, evidence, err) && verify(evidence, first);
    }
    auto q = opt.proof;
    q.work = smaller(q.work / 8, 600'000'000);
    q.verify_work /= 8;
    q.seconds = smaller(left() / 10, 10);
    if (!q.seconds || q.work < 10'000'000 || q.verify_work < 10'000'000)
      return true;
    q.out = evidence;
    q.source = founder;
    q.improve = false;
    if (!certify_directory(q, first, err)) {
      if (err.code != errc::resource_limit)
        return false;
      pilot_limited = true;
      err = {};
      return charge(q.work, q.verify_work);
    }
    extra = true;
    return charge(first.certify_work + first.improvement_work, first.verify_work);
  }

  bool identity(const joint_profile& assessed, const certificate_result& receipt) noexcept {
    return (match(assessed.observations, receipt.observations_sha256) &&
            match(assessed.reference, receipt.reference_sha256)) ||
           fail(err, errc::invalid_graph, 0, "receipt and founder differ in observations or reference");
  }

  bool search(io::byte_sink diagnostics) noexcept {
    const auto& v = first.verified;
    {
      memory_budget memory{opt.proof.memory_mib * mib};
      joint_profile input{memory};
      const auto began = clock_ns();
      if (!profile_joint_input(founder, nullptr, true, memory, profile, input, err) ||
          (extra && !identity(input, first)))
        return false;
      intake_ns = clock_ns() - began;
      // The projection-first producer for large panels emits a shell
      // certificate. Hybrid repacking cannot extend that proof format.
      projection_first = input.leaves > 4096;
      if (input.tree) {
        retained = founder;
        retained_total = input.total;
      }
      if (opt.prior) {
        if (!join(prior_tree, evidence, first.witness_sha256[0] ? "witness.pb" : "source.pb", err) ||
            !profile_joint_input(prior_tree, founder, true, memory, profile, input, err))
          return false;
        if (input.tree && (!retained || input.total < retained_total)) {
          retained = prior_tree;
          retained_total = input.total;
        }
      }
      if (retained && v.lower_available && v.lower_bound > retained_total)
        return fail(err, errc::invalid_graph, 0, "receipt floor exceeds a checked literal");
      if (retained && v.lower_available && v.lower_bound == retained_total &&
          !opt.optimizer.base.donor_count) {
        closed_early = true;
        return copy(retained, witness, err);
      }
    }

    auto job = opt.optimizer;
    auto& p = job.base;
    p.source = founder;
    p.out = optimized;
    memory_budget memory{opt.proof.memory_mib * mib};
    solve_guidance guidance{memory};
    if (extra && v.lower_available && left() >= 12 && p.memory_mib > 1024) {
      auto q = opt.proof;
      q.out = evidence;
      q.verify_work = (q.verify_work - verify_spent) / 4;
      q.seconds = smaller(left() / 6, 20);
      topology_bound_meter meter{q.verify_work};
      meter.deadline_ns = clock_ns() + q.seconds * second;
      error optional{};
      const bool ready = build_solve_guidance(q, meter, guidance, optional);
      guide_work = ready ? meter.used : q.verify_work;
      if (!charge(0, guide_work))
        return false;
      if (ready && guidance.positive) {
        const auto& r = guidance.replay;
        if (string_view{r.proof_sha256} != first.proof_sha256 ||
            string_view{r.source_sha256} != first.source_sha256 ||
            string_view{r.witness_sha256} != first.witness_sha256)
          return fail(err, errc::invalid_graph, 0, "guidance receipt changed after verification");
        guide_sites = guidance.positive;
        method = guidance.method;
        p.guide = guidance.view();
      }
      p.memory_mib -= (memory.current() + mib - 1) / mib;
    }

    // Reserve more time for a narrow interval and for costly input passes.
    // Both the producer and the independent checker must read the winner.
    // All unused search time returns to certification.
    const auto time = left();
    if (time < 2)
      return fail(err, errc::resource_limit, 0, "no time remains for search and proof");
    const bool near = v.lower_available && v.upper_available && v.upper_bound >= v.lower_bound &&
                      v.upper_bound - v.lower_bound <= v.upper_bound / 50 + 1;
    const auto reserve = smaller(time / 2, 1 + intake_ns / (second / 8));
    const bool expensive = projection_first && !opt.prior && opt.proof.work >= 24'000'000'000ULL;
    p.seconds = smaller(time - reserve, time - time / (expensive ? 2 : near ? 3 : 5));
    job.refine |= p.seconds < 26;
    refine = job.refine;
    optimization_seconds = p.seconds;
    const auto before = clock_ns();
    plateau_outcome tree{};
    const int status = production_optimize(job, tree, {}, diagnostics);
    optimization_ns = clock_ns() - before;
    if ((status != 0 && status != 3) || !tree.checked)
      return fail(err, errc::invalid_graph, 0, "optimizer returned no checked witness");
    searched = true;
    return copy(retained && retained_total < tree.total ? retained : tree.witness, witness, err);
  }

  bool prove() noexcept {
    auto q = opt.proof;
    q.source = witness;
    q.out = certificate;
    if (projection_first) q.improve = false;
    q.work -= proof_spent;
    q.verify_work -= verify_spent;
    const auto time = left();
    // Leave room to compare the exported tree to the original founder.
    q.seconds = time - smaller(time / 4, intake_ns / (second / 3));
    if (!q.seconds || !q.work || !q.verify_work)
      return fail(err, errc::resource_limit, 0, "no allowance remains for the winning tree");
    return certify_directory(q, last, err) &&
           charge(last.certify_work + last.improvement_work, last.verify_work);
  }

  bool combine() noexcept {
    memory_budget memory{opt.proof.memory_mib * mib};
    char source_hash[65]{};
    {
      buffer<uint8_t> bytes{memory, true};
      ogi::sha256_digest hash{};
      if (!topology_receipt_detail::load_bytes(founder, bytes, profile, err) || !profile.take(bytes.size()) ||
          !ogi::sha256({bytes.data(), bytes.size()}, hash))
        return false;
      constexpr char hex[] = "0123456789abcdef";
      for (size_t i = 0; i < 32; ++i) {
        source_hash[2 * i] = hex[hash.bytes[i] >> 4];
        source_hash[2 * i + 1] = hex[hash.bytes[i] & 15];
      }
    }
    joint_profile paid{memory};
    if (!profile_joint_input(witness, founder, false, memory, profile, paid, err) || !identity(paid, last) ||
        (extra && !identity(paid, first)))
      return false;
    path bound_tree{};
    uint8_t a[16384], b[16384];
    bool equal{};
    if (!join(bound_tree, certificate, "source.pb", err) ||
        io::compare_regular_files(witness, bound_tree, {a, sizeof(a)}, {b, sizeof(b)}, 512 * mib, equal) ||
        !equal)
      return fail(err, errc::malformed, 0, "winner differs from certificate source");

    literal = upper = paid.total;
    ua = paid.ua;
    bool upper_ua_available = true;
    uint64_t upper_ua = ua;
    const char* lo = nullptr;
    const char* hi = "witness.pb";
    const auto include = [&](const certificate_result& r, const char* owner) noexcept {
      const auto& v = r.verified;
      if (v.lower_available && (!lo || v.lower_bound > lower)) {
        lower = v.lower_bound;
        lo = owner;
      }
      if (v.upper_available && v.upper_bound < upper) {
        upper = v.upper_bound;
        hi = owner;
        upper_ua_available = v.ua_available;
        upper_ua = v.actual_ua;
      }
    };
    include(last, "certificate");
    if (extra)
      include(first, "evidence");
    if (!lo)
      return fail(err, errc::resource_limit, 0, "no verified lower endpoint");
    if (lower > upper)
      return fail(err, errc::invalid_graph, 0, "contradictory verified endpoints");

    io::json_writer json{summary.sink()};
    json.object()
        .field("controller", "solve")
        .field("status", lower == upper ? "optimal" : "bounded")
        .field("verified", true)
        .field("globally_optimal", lower == upper)
        .field("lower_bound", lower)
        .field("upper_bound", upper)
        .field("gap", upper - lower)
        .field("lower_owner", lo)
        .field("upper_owner", hi)
        .field("source_sha256", source_hash)
        .field("upper_ua_available", upper_ua_available)
        .key("upper_actual_ua");
    if (upper_ua_available)
      json.number(upper_ua);
    else
      json.null();
    json.field("witness", "witness.pb")
        .field("witness_total", literal)
        .field("actual_UA", ua)
        .field("witness_sha256", last.source_sha256)
        .field("observations_sha256", last.observations_sha256)
        .field("reference_sha256", last.reference_sha256)
        .field("proof_sha256", last.proof_sha256);
    if (extra)
      json.field("evidence_proof_sha256", first.proof_sha256)
          .field("evidence_source_sha256", first.source_sha256)
          .field("evidence_witness_sha256", first.witness_sha256);
    return json.end().finish_line() || fail(err, errc::io, 0, "cannot render solution");
  }
  bool publish() noexcept {
    record info{};
    io::json_writer j{info.sink()};
    j.object()
        .field("elapsed_ns", clock_ns() - start)
        .field("seconds", opt.seconds)
        .field("memory_mib", opt.proof.memory_mib)
        .field("prior", bool(opt.prior))
        .field("closed_early", closed_early)
        .field("pilot_limited", pilot_limited)
        .field("projection_first", projection_first)
        .field("optimized", searched)
        .field("refine", refine)
        .field("optimization_seconds", optimization_seconds)
        .field("optimization_ns", optimization_ns)
        .field("guidance", method)
        .field("guide_sites", guide_sites)
        .field("guidance_work", guide_work)
        .field("work_limit", opt.proof.work)
        .field("work", proof_spent)
        .field("verify_work_limit", opt.proof.verify_work)
        .field("verify_work", verify_spent)
        .field("profile_work", profile.used)
        .field("intake_ns", intake_ns)
        .end();
    return j.finish_line() && info.publish(run, err) && summary.publish(result, err);
  }

  bool execute(io::byte_sink diagnostics) noexcept {
    if (!init())
      return false;
    if (opt.check)
      return (!extra || verify(evidence, first)) && verify(certificate, last) && combine() &&
             summary.compare(result, err);
    return probe() && search(diagnostics) && prove() && combine() && publish();
  }
};
} // namespace

int solve_cli(int argc, char** argv, io::byte_sink output, io::byte_sink diagnostics) noexcept {
  if (argc == 3 && string_view{argv[2]} == "--help")
    return output.write(usage) && output.flush() ? 0 : 2;
  solution controller{};
  if (!controller.opt.parse(argc, argv)) {
    if (diagnostics.write(usage))
      (void)diagnostics.flush();
    return 2;
  }
  if (!controller.execute(diagnostics)) {
    const char* reason = controller.err.message;
    if (diagnostics.write("larch3: ") && diagnostics.write(reason && *reason ? reason : "solution failed") &&
        diagnostics.write("\n"))
      (void)diagnostics.flush();
    return 2;
  }
  if (!output.write(controller.summary.text()) || !output.flush())
    return 2;
  return controller.opt.check || controller.lower == controller.upper ? 0 : 3;
}
} // namespace matsen::larch3
