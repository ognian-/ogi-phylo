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
constexpr const char* names[]{"classic", "early", "challenger", "resume"};
constexpr topology_starter starts[]{topology_starter::classic, topology_starter::early, topology_starter::challenger};
constexpr size_t continuation = 3;
constexpr uint64_t second = 1'000'000'000;

bool join(path& out, ogi::string_view base, const char* suffix, error& err) noexcept {
  const ogi::string_view parts[]{base, suffix};
  return bool(ogi::try_build_c_string(out, sizeof(out), parts, 2)) ||
         fail(err, errc::overflow, 0, "portfolio path exceeds 4095 bytes");
}

// Keep every verified bundle private until the final no-replace rename.
// Only completed child runs create directories inside this scratch area.
struct scratch {
  path destination{}, root{}, dirs[4]{};
  io::owned_temporary_directory temp{};
  bool owned[4]{};

  ~scratch() {
    const char* files[]{"source.pb", "witness.pb", "proof.txt", "discovery.bin", "RESULT.json"};
    for (size_t i = 0; i < 4; ++i) {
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
    for (size_t i = 0; i < 4; ++i) {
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
bool prefer(const certificate_portfolio_stage& a, const certificate_portfolio_stage& b) noexcept {
  if (a.lower_available != b.lower_available) return a.lower_available;
  if (a.lower != b.lower) return a.lower > b.lower;
  if (a.globally_optimal != b.globally_optimal) return a.globally_optimal;
  if (a.upper_available != b.upper_available) return a.upper_available;
  if (a.upper_available && a.upper != b.upper) return a.upper < b.upper;
  const auto left = __uint128_t{gain(a)} * (b.certify_work + b.improvement_work);
  const auto right = __uint128_t{gain(b)} * (a.certify_work + a.improvement_work);
  if (left != right) return left > right;
  return __uint128_t{a.pack_d ? a.pack_n : 0} * (b.pack_d ? b.pack_d : 1) >
         __uint128_t{b.pack_d ? b.pack_n : 0} * (a.pack_d ? a.pack_d : 1);
}

bool valid(const certificate_options& q, error& err) noexcept {
  if (!q.source || !*q.source || !q.out || !*q.out || ogi::string_view{q.out} == "-" || !q.improve ||
      q.plan || q.resume || q.proof || q.prior_state || q.next_state || q.prices ||
      q.starter != topology_starter::automatic || q.branch_percent == 100 ||
      q.campaign.attribute || q.campaign.donor || q.campaign.donor_batch != UINT64_MAX)
    return fail(err, errc::malformed, 0, "portfolio needs fresh discovery with automatic starters and donor");
  if (q.work == UINT64_MAX || q.verify_work == UINT64_MAX || q.work < 5 || q.verify_work < 5 ||
      q.seconds < 5 || q.starter_work > q.work / 5 || q.starter_seconds > (q.seconds / 5) * 2 / 3)
    return fail(err, errc::malformed, 0, "portfolio needs five shares with each starter inside one share");
  return true;
}
} // namespace

bool certify_portfolio(const certificate_options& options, certificate_result& result, error& err) noexcept {
  const auto start = clock_ns();
  uint64_t duration{}, deadline{};
  if (!valid(options, err)) return false;
  if (!start || !checked_mul(options.seconds, second, duration) || !checked_add(start, duration, deadline))
    return fail(err, errc::malformed, 0, "portfolio deadline is unrepresentable");
  scratch files{};
  if (!files.start(options.out, err)) return false;
  certificate_portfolio_report report{};
  report.work_limit = options.work;
  report.verify_limit = options.verify_work;
  report.seconds = options.seconds;
  uint64_t certify{}, improve{}, verify{}, peak{};
  size_t recipient = SIZE_MAX;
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
      if (recipient == SIZE_MAX && last.code != errc::resource_limit) {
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
    stage.certify_work = child.certify_work;
    stage.improvement_work = child.improvement_work;
    stage.verify_work = child.verify_work;
    stage.elapsed_ns = child.elapsed_ns;
    for (size_t j = 0; j < sizeof(stage.proof_sha256); ++j) stage.proof_sha256[j] = child.proof_sha256[j];
    certify += child.certify_work;
    improve += child.improvement_work;
    verify += child.verify_work;
    if (peak < child.peak_bytes) peak = child.peak_bytes;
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
      if (recipient != SIZE_MAX && !prefer(stage, report.stages[recipient])) return true;
      recipient = i;
    }
    result = child;
    report.published = names[i];
    return true;
  };

  for (size_t i = 0; i < continuation; ++i) {
    auto call = options;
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
  for (size_t i = 0; i < continuation; ++i) {
    const auto& stage = report.stages[i];
    if (i == recipient || !stage.verified || !stage.lower_available) continue;
    const auto same = [&](size_t j) noexcept {
      return ogi::string_view{report.stages[j].proof_sha256} == result.proof_sha256;
    };
    if (donor == SIZE_MAX || (same(donor) != same(i) ? same(donor) : prefer(stage, report.stages[donor])))
      donor = i;
  }
  if (donor != SIZE_MAX) report.donor = names[donor];
  if (!result.verified.globally_optimal && result.verified.lower_available) {
    auto call = options;
    call.source = call.witness = nullptr;
    call.starter_work = call.starter_seconds = 0;
    call.resume = files.dirs[recipient];
    if (donor != SIZE_MAX) {
      call.campaign.donor = files.dirs[donor];
      call.campaign.donor_batch = 0;
    }
    call.work -= certify + improve;
    call.verify_work -= verify;
    if (!run(continuation, call)) return false;
  }
  result.portfolio = report;
  result.certify_work = certify;
  result.improvement_work = improve;
  result.verify_work = verify;
  result.peak_bytes = peak;
  result.elapsed_ns = clock_ns() - start;
  return files.publish(report.stages[continuation].verified ? continuation : recipient, result, err);
}

void describe_portfolio(io::json_writer& json, const certificate_portfolio_report& p) noexcept {
  if (!p.recipient) return;
  json.key("portfolio").object()
      .field("recipient", p.recipient).field("donor", p.donor ? p.donor : "none")
      .field("published", p.published).field("work_limit", p.work_limit)
      .field("verify_work_limit", p.verify_limit).field("seconds", p.seconds);
  for (size_t i = 0; i < 4; ++i) {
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
    }
    json.end();
  }
  json.end();
}

} // namespace matsen::larch3
