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
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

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
                       "  --profile frontier  staged cold search (2400 s, 8192 MiB, 768B proof, 120B replay)\n"
                       "  --resume CERT     continue a checked literal certificate under --profile frontier\n"
                       "  --seconds N       overall time budget in seconds (420, minimum 4)\n"
                       "  --memory-mib N    memory allowance (4096, minimum 1024)\n"
                       "  --threads N       limit SPR workers (4)\n"
                       "  --seed N          search seed (799403361)\n"
                       "  --work N          combined certificate production work (12000000000)\n"
                       "  --verify-work N   combined proof replay work (24000000000)\n"
                       "  --prior DIR       independently verify and retain a previous certificate\n"
                       "  --donor PATH      compatible TREE or DAG for exchange (up to six)\n"
                       "  --refine          start from the supplied grammar and skip SPR\n"
                       "  --tbr-work N      cumulative reconnection work (500000000)\n"
                       "  --tbr-passes N    passes including donor probes (7, 0 to 64)\n"
                       "  Automatic frontier search can use 10 passes and 1000000000 work.\n"
                       "  Supplying either TBR option selects standard reconnection.\n"
                       "  Exit 0 optimal or verified, 3 verified interval, 2 error.\n"};

struct options {
  production_optimize_options optimizer{};
  certificate_options proof{};
  const char* prior{};
  uint64_t seconds{420};
  bool check{}, frontier{}, resume{}, explicit_tbr{};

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
      else if (!check && key == "--profile" && !frontier && string_view{argv[i]} == "frontier")
        frontier = true;
      else if (!check && key == "--resume" && !prior) {
        resume = true;
        prior = argv[i];
      } else if (!check && key == "--prior" && !prior)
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
    explicit_tbr = numbers[6].seen || numbers[7].seen;
    if (resume && (!frontier || p.donor_count || optimizer.refine || explicit_tbr ||
                   numbers[4].seen || numbers[5].seen))
      return false;
    if (frontier) {
      if (!numbers[0].seen) seconds = 2400;
      if (!numbers[1].seen) p.memory_mib = 8192;
      if (!numbers[2].seen) proof.verify_work = 120'000'000'000ULL;
      if (!numbers[3].seen) proof.work = 768'000'000'000ULL;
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
  char data[16384]{};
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
  uint64_t retained_total{}, intake_ns{}, search_total{};
  bool horizon{}, large_tree{}, resume_bank{}, retained_prior{};
  struct attempt {
    const char* policy{};
    uint64_t lower{}, producer{}, verify{}, cap{}, pack_n{}, pack_d{}, rows{};
    bool frontier_stop{};
    bool restored{}, saved{}, limited{};
  };
  static constexpr unsigned max_steps = 16;
  attempt steps[max_steps]{};
  unsigned attempts{}, winner{};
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
      if (!freeze_receipt(opt.prior, evidence, err) || !verify(evidence, first)) return false;
      if (opt.resume) {
        if (first.plan_sha256[0] || first.witness_sha256[0] || !first.verified.lower_available)
          return fail(err, errc::malformed, 0, "resume requires an automatic literal-tree certificate");
        path from{}, to{};
        bool present{};
        if (!join(from, opt.prior, "discovery.bin", err) || !exists(from, present, err) ||
            (present && (!join(to, evidence, "discovery.bin", err) || !copy(from, to, err)))) return false;
        resume_bank = present;
      }
      return true;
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
      large_tree = input.tree && input.leaves > 12000;
      if (input.tree) {
        retained = founder;
        retained_total = input.total;
      }
      if (opt.prior) {
        if (!join(prior_tree, evidence, first.witness_sha256[0] ? "witness.pb" : "source.pb", err) ||
            !profile_joint_input(prior_tree, founder, true, memory, profile, input, err))
          return false;
        if (opt.resume) {
          if (!input.tree || input.total < v.lower_bound)
            return fail(err, errc::invalid_graph, 0, "resume requires a checked literal source");
          return copy(prior_tree, witness, err);
        }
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
    if (opt.frontier && time >= 180 && !projection_first) {
      // A cold SPR trajectory can use otherwise idle proof time. Leave
      // room for several exact restarts even if all workers run to cap.
      p.seconds = smaller(p.seconds, time - time / (near ? 2 : 3));
    }
    if (opt.frontier && large_tree && time >= 300)
      p.seconds = smaller(time - reserve, time - time / 3);
    job.refine |= p.seconds < 26;
    job.frontier = opt.frontier && !job.refine && !opt.explicit_tbr && !p.donor_count;
    if (opt.frontier && large_tree && !p.donor_count && !job.refine && !opt.explicit_tbr && p.seconds >= 300) {
      job.founders = true;
      job.arm = founder_arm::horizon;
      job.tbr_passes = 0;
      horizon = true;
    }
    refine = job.refine;
    optimization_seconds = p.seconds;
    const auto before = clock_ns();
    plateau_outcome tree{};
    const int status = production_optimize(job, tree, {}, diagnostics);
    optimization_ns = clock_ns() - before;
    if ((status != 0 && status != 3) || !tree.checked)
      return fail(err, errc::invalid_graph, 0, "optimizer returned no checked witness");
    searched = true;
    search_total = retained ? smaller(retained_total, tree.total) : tree.total;
    return copy(retained && retained_total < tree.total ? retained : tree.witness, witness, err);
  }

  // A checked literal already owns both endpoints on resume. Keep it
  // restartable even when there is too little budget for another fit.
  bool retain_prior() noexcept {
    if (::syscall(SYS_renameat2, AT_FDCWD, evidence, AT_FDCWD, certificate, RENAME_NOREPLACE))
      return fail(err, errc::io, 0, "cannot retain resumed frontier certificate");
    extra = false;
    last = first;
    retained_prior = true;
    return true;
  }

  bool prove() noexcept {
    if (opt.resume) return retain_prior();
    auto q = opt.proof;
    q.source = witness;
    q.out = certificate;
    if (projection_first) q.improve = false;
    q.work -= proof_spent;
    q.verify_work -= verify_spent;
    const auto time = left();
    // Leave room to compare the exported tree to the original founder.
    q.seconds = opt.frontier ? proof_time() : time - smaller(time / 4, intake_ns / (second / 3));
    if (!q.seconds || !q.work || !q.verify_work)
      return fail(err, errc::resource_limit, 0, "no allowance remains for the winning tree");
    return certify_directory(q, last, err) &&
           charge(last.certify_work + last.improvement_work, last.verify_work);
  }

  uint64_t proof_time() const noexcept {
    const auto t = left();
    // Account for hashing the founder and checking both named trees. Keep
    // a margin for frequency changes after a fast initial profile.
    const auto margin = 2 + smaller(opt.seconds / 16, 20) + intake_ns / (second / 6);
    return t - smaller(t / 2, margin);
  }

  // Every checkpoint is a complete, independently verified certificate.
  // Search history is advice only. A resumed solve must recheck the original
  // source, witness and receipt even if no state could be recovered.
  bool campaign() noexcept {
    namespace td = topology_receipt_detail;
    constexpr uint64_t billion = 1'000'000'000;

    path paths[max_steps]{};
    const char* parent = opt.resume ? evidence : nullptr;
    auto remaining = opt.proof.work - proof_spent;
    if (projection_first || closed_early || proof_time() < 12 || remaining < 500'000'000 ||
        opt.proof.verify_work - verify_spent < 100'000'000)
      return prove();
    bool viable{}, bank = resume_bank;
    unsigned flat{}, quiet{}, growth_calls{};
    bool compressed{};
    uint64_t cursor{};
    for (unsigned i = 0; i < max_steps; ++i) {
      const auto time = proof_time();
      const auto checks = opt.proof.verify_work - verify_spent;
      remaining = opt.proof.work - proof_spent;
      const auto reserve_check = last.verify_work;
      if (i && (time < 6 || remaining < 200'000'000 || checks <= reserve_check)) break;
      char stage[8]{"step-"};
      if (i >= 10) stage[5] = '1';
      stage[i < 10 ? 5 : 6] = char('0' + i % 10);
      if (!join(paths[i], opt.optimizer.base.out, stage, err)) return false;
      auto q = opt.proof;
      q.out = paths[i];
      // An interrupted structural starter can leave a perfectly valid
      // floor but no priced rows to resume. Retry the opening once with
      // the remaining budget. The checked floor still owns the endpoint
      // unless the new bank preserves it.
      const bool restart = i == 1 && !opt.resume && !bank && !last.discovery.solves;
      if (parent && !restart) q.resume = parent;
      else q.source = witness;
      const bool opening = !parent;
      const auto& prior = i ? last : first;
      const auto& v = prior.verified;
      // Only a checked upper bound is useful for deciding which side of
      // the interval needs work. The probe may still name the original
      // founder, before tree optimization.
      const auto ub = !opening || !search_total ? v.upper_bound :
                      v.upper_available ? smaller(search_total, v.upper_bound) : search_total;
      const bool known = v.lower_available && (v.upper_available || (opening && search_total)) &&
                         ub >= v.lower_bound;
      const auto gap = known ? ub - v.lower_bound : UINT64_MAX;
      const bool narrow = known && gap <= ub / 20 + 1;
      const bool intermediate = narrow && (gap > ub / 40 + 1 || (growth_calls && gap > 2));
      const bool deep = !restart && remaining >= 24 * billion && time >= 80 && i + 1 < max_steps;
      // Use work, rather than a succession of short wall-clock deadlines,
      // to delimit productive phases. Reserve a final independent check.
      q.seconds = deep ? time - time / 4 : time;
      q.verify_work = deep && checks >= 4 * billion ? checks - checks / 4 : checks;
      q.work = remaining;
      auto& c = q.campaign;
      auto& a = steps[attempts++];
      a.policy = restart ? "reopen" : parent ? "restore" : "opening";
      if (restart) q.starter_seconds = time / 2;
      if (deep && opening) {
        const bool compact = narrow && !intermediate && prior.starter_blocks && prior.starter_blocks <= 64;
        q.work = smaller(remaining / 2, (compact ? 64 : narrow ? 12 : 40) * billion);
        q.starter_work = narrow ? 2'400'000'000ULL : smaller(q.work / 2, 19'200'000'000ULL);
        q.starter_seconds = q.seconds / 2;
        q.branch_percent = 0;
        if (intermediate) {
          c.probe = td::probe_policy::harvest;
          a.policy = "harvest";
        }
      }
      if (bank) {
        q.branch_percent = 0;
        if (deep) q.work = smaller(remaining, 120 * billion);
        if (!narrow) {
          c.portfolios = true;
          c.depth_sweeps = flat ? 4 : 2;
          c.release = flat && quiet;
          if (deep) q.work = smaller(remaining, (c.release ? 96 : 44) * billion);
          a.policy = c.release ? "release" : flat ? "depth4" : "depth2";
        } else if (compressed || prior.discovery.details.paid.promoted) {
          compressed = true;
          c.operands = c.stagger_widths = true;
          c.pilot_rounds = 16;
          if (deep) q.work = smaller(remaining, 48 * billion);
          a.policy = "grow-paid";
          if (growth_calls >= 3 && quiet >= 2) {
            // Reserve a few parents which participated in interactions
            // without appearing in the latest payment slate.
            c.operand_reserve = 2;
            c.mutation_cursor = cursor;
            a.policy = "reserve";
          }
          ++growth_calls;
        } else if (intermediate && (i == 1 || !flat) && !opt.resume && !growth_calls) {
          c.operands = c.early_challenger = true;
          c.branch_bank = td::branch_bank_policy::compact;
          q.branch_percent = 40;
          if (deep) q.work = smaller(remaining, 20 * billion);
          a.policy = "operands";
          ++growth_calls;
        } else if (intermediate && growth_calls && i % 3 != 2) {
          c.operands = c.stagger_widths = true;
          c.pilot_rounds = 16;
          if (deep) q.work = smaller(remaining, 48 * billion);
          if (flat >= 2) c.operand_reserve = 2;
          a.policy = "stagger";
          ++growth_calls;
        } else if (viable && !flat) {
          c.guards = true;
          a.policy = "guard";
        } else if (intermediate || (quiet >= 2 && i % 3 == 2) || (opt.resume && !i)) {
          c.paid_projections = true;
          c.strong = c.cumulative_trials = c.revalidate = true;
          c.branch_bank = td::branch_bank_policy::compact;
          c.admission = td::admission_policy::diverse;
          c.branch_scale = 4;
          q.branch_percent = intermediate ? 40 : 100;
          a.policy = "price-split";
          if (intermediate) ++growth_calls;
        } else if (gap <= 2 || quiet) {
          // A fractional refit can close the gap even if the integer
          // search has yet to find a surviving assignment.
          c.probe = td::probe_policy::refit;
          a.policy = "refit";
        } else {
          // Preserve enough room for successive checked bank growth.
          // An integer traversal on an immature bank is often wasted.
          if (deep && i <= 2) {
            const auto target = i == 1 ? 58 * billion : 69 * billion;
            q.work = smaller(remaining, target);
          }
          a.policy = "grow";
        }
      }
      a.cap = q.work;
      certificate_result next{};
      if (!certify_directory(q, next, err)) {
        if (err.code != errc::resource_limit) return false;
        // A failed call does not expose a trustworthy partial work counter.
        a.producer = q.work;
        a.verify = q.verify_work;
        a.limited = true;
        if (!charge(q.work, q.verify_work)) return false;
        err = {};
        if (i) break;
        // No partial result is promoted. Retry a cheaper terminal producer
        // only if the failed opening left room for another verified proof.
        return prove();
      }
      a.producer = next.certify_work + next.improvement_work;
      a.verify = next.verify_work;
      a.pack_n = next.discovery.pack_n;
      a.pack_d = next.discovery.pack_d;
      a.rows = next.discovery.state_rows;
      if (c.stagger_widths) cursor += next.discovery.passes;
      a.saved = next.discovery.checkpointed;
      a.restored = next.discovery.restored;
      a.limited = next.discovery.limited;
      if (!charge(a.producer, a.verify)) return false;
      if (!next.verified.lower_available || (parent &&
          (string_view{next.source_sha256} != prior.source_sha256 ||
           (!restart && (string_view{next.prior_proof_sha256} != prior.proof_sha256 ||
                         next.verified.lower_bound < v.lower_bound)))))
        return fail(err, errc::invalid_graph, i, "continuation changed the source, parent proof or bound");
      a.lower = next.verified.lower_bound;
      if (restart && a.lower < v.lower_bound) break;
      flat = parent && a.lower == v.lower_bound ? flat + 1 : 0;
      // Do not mistake a rising fractional packing for a stalled search
      // simply because rounding kept the integer certificate unchanged.
      const auto& d = prior.discovery;
      using wide = __uint128_t;
      const auto now = wide(a.pack_n) * d.pack_d;
      const auto before = wide(d.pack_n) * a.pack_d;
      const bool moving = d.pack_d && a.pack_d && now > before &&
                          now - before > wide(d.pack_d) * a.pack_d / 100;
      quiet = flat && !moving ? quiet + 1 : 0;
      a.frontier_stop = quiet != 0;
      // On equal bounds retain the last useful checkpoint if a short
      // continuation ran out of resources before saving its own state.
      if (bank && !a.saved && flat) {
        if (i) break;
        if (opt.resume) return retain_prior();
      }
      parent = paths[i];
      bank = a.saved;
      viable = next.discovery.survivors > 0;
      winner = i;
      last = next;
      if (last.verified.globally_optimal || (extra && first.verified.lower_available &&
          last.verified.upper_available && first.verified.lower_bound >= last.verified.upper_bound) ||
          (!bank && (i || !deep)) || (quiet >= 3 && !last.discovery.passes) ||
          (quiet >= 5 && !narrow && c.release)) break;
    }
    // Preserve all other stage directories for restarts. Only certificate/
    // is required for verification of the winning proof.
    if (::syscall(SYS_renameat2, AT_FDCWD, paths[winner], AT_FDCWD, certificate, RENAME_NOREPLACE))
      return fail(err, errc::io, winner, "cannot promote frontier certificate");
    return true;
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

    if (!profile.take(0))
      return fail(err, errc::resource_limit, 0, "solution comparison exceeded time allowance");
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
        .field("profile", opt.frontier ? "frontier" : "standard")
        .field("resume", opt.resume)
        .field("horizon", horizon)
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
        .field("intake_ns", intake_ns);
    if (opt.frontier) {
      j.field("proof_stages", attempts).field("retained_prior", retained_prior)
          .field("winner", winner).key("campaign").array();
      for (unsigned i = 0; i < attempts; ++i) {
        const auto& a = steps[i];
        j.object().field("stage", i).field("policy", a.policy).field("lower", a.lower)
            .field("work", a.producer).field("verify_work", a.verify).field("cap", a.cap)
            .field("pack_n", a.pack_n).field("pack_d", a.pack_d).field("rows", a.rows)
            .field("stalled", a.frontier_stop)
            .field("restored", a.restored).field("saved", a.saved).field("limited", a.limited).end();
      }
      j.end();
    }
    j.end();
    if (!profile.take(0))
      return fail(err, errc::resource_limit, 0, "solution exceeded time allowance before publication");
    return j.finish_line() && info.publish(run, err) && summary.publish(result, err);
  }

  bool execute(io::byte_sink diagnostics) noexcept {
    if (!init())
      return false;
    if (opt.check)
      return (!extra || verify(evidence, first)) && verify(certificate, last) && combine() &&
             summary.compare(result, err);
    return probe() && search(diagnostics) && (opt.frontier ? campaign() : prove()) && combine() && publish();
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
