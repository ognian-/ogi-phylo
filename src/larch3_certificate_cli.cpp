#include "larch3_certificate_cli.hpp"
#include "larch3_certificate_improve.hpp"
#include "larch3_topology_certify_combined.hpp"
#include "larch3_topology_certify_response.hpp"
#include "topology_certify_verify_internal.hpp"

#include <errno.h>
#include <fcntl.h>
#include <larch3/larch3_workspace.hpp>
#include <linux/fs.h>
#include <ogi/c_string_build.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/gzip_reader.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_temporary_directory.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using io::byte_sink;
using path = char[4096];
using hash_text = char[65];

bool positive(uint64_t n) noexcept { return n && n != UINT64_MAX; }
bool valid(const char* p) noexcept { return p && *p && ogi::string_view{p} != "-"; }
void peak(certificate_result& r, uint64_t bytes) noexcept {
  if (bytes > r.peak_bytes)
    r.peak_bytes = bytes;
}

bool join(path& out, ogi::string_view base, const char* suffix, error& err) noexcept {
  const ogi::string_view parts[]{base, suffix};
  return bool(ogi::try_build_c_string(out, sizeof(out), parts, 2)) ||
         fail(err, errc::overflow, 0, "certificate path exceeds 4095 bytes");
}

bool ready(topology_bound_meter& w, error& err) noexcept {
  if (err.code != errc::none)
    return false;
  return w.take(0) || fail(err, errc::resource_limit, w.used,
                           w.stop == topology_bound_stop::deadline ? "certificate time limit reached"
                                                                   : "certificate work limit reached");
}

struct limits {
  uint64_t start{}, end{}, bytes{};
  bool init(const certificate_options& q, error& err) noexcept {
    uint64_t duration{};
    start = clock_ns();
    if (!positive(q.work) || !positive(q.verify_work) || !positive(q.memory_mib) || !positive(q.seconds) ||
        !checked_mul(q.memory_mib, 1u << 20, bytes) || bytes > UINT64_MAX / 2 || bytes > SIZE_MAX || !start ||
        !checked_mul(q.seconds, 1'000'000'000ULL, duration) || !checked_add(start, duration, end))
      return fail(err, errc::malformed, 0, "certificate limits must be positive, finite and representable");
    return true;
  }
};

void format_hash(const ogi::sha256_digest& hash, hash_text& text) noexcept {
  constexpr char hex[] = "0123456789abcdef";
  for (size_t i = 0; i < 32; ++i) {
    text[2 * i] = hex[hash.bytes[i] >> 4];
    text[2 * i + 1] = hex[hash.bytes[i] & 15];
  }
  text[64] = 0;
}

bool write_hash(const buffer<uint8_t>& b, hash_text& text, topology_bound_meter& w, error& err) noexcept {
  if (!w.take(b.size()))
    return ready(w, err);
  ogi::sha256_digest hash{};
  if (!ogi::sha256({b.data(), b.size()}, hash))
    return fail(err, errc::overflow, 0, "certificate hash input too long");
  format_hash(hash, text);
  return ready(w, err);
}

bool read(const char* name, buffer<uint8_t>& b, topology_bound_meter& w, error& err) noexcept {
  return topology_receipt_detail::load_bytes(name, b, w, err) ||
         (err.code == errc::none && ready(w, err) && fail(err, errc::io, 0, "cannot read certificate input"));
}

template <class Writer> bool create_file(const char* name, Writer writer, error& err) noexcept {
  uint8_t bytes[32768];
  io::prepared_output file{};
  if (file.open_exclusive(name, 0600) || file.bind_buffer({bytes, sizeof(bytes)}) ||
      !writer(io::buffered_writer_sink(file)) || file.finish())
    return err.code == errc::none ? fail(err, errc::io, 0, "cannot write certificate file") : false;
  return true;
}

bool copy_input(const char* from, const char* to, memory_budget& memory, topology_bound_meter& work,
                error& err) noexcept {
  buffer<uint8_t> b{memory, true};
  if (!read(from, b, work, err))
    return false;
  if (!work.take(b.size()))
    return ready(work, err);
  return create_file(
      to,
      [&](byte_sink sink) noexcept {
        for (size_t offset = 0; offset < b.size();) {
          size_t n = b.size() - offset;
          if (n > 65536)
            n = 65536;
          if (!ready(work, err) || !sink.write({reinterpret_cast<const char*>(b.data() + offset), n}))
            return false;
          offset += n;
        }
        return true;
      },
      err);
}

struct layout {
  path source{}, witness{}, plan{}, proof{};
  bool paths(const char* dir, error& err) noexcept {
    return join(source, dir, "/source.pb", err) && join(witness, dir, "/witness.pb", err) &&
           join(plan, dir, "/plan.txt", err) && join(proof, dir, "/proof.txt", err);
  }
  static bool discover(const char* p, const char*& field, error& err) noexcept {
    if (field)
      return true;
    struct stat status{};
    if (!::lstat(p, &status)) {
      field = p;
      return true;
    }
    return errno == ENOENT || fail(err, errc::io, 0, "cannot inspect certificate directory");
  }
  bool resolve(certificate_options& q, error& err) noexcept {
    if (q.out) {
      if (!valid(q.out) || q.source || q.proof)
        return fail(err, errc::malformed, 0, "use either a certificate directory or source and proof paths");
      if (!paths(q.out, err) || !discover(witness, q.witness, err) || !discover(plan, q.plan, err))
        return false;
      q.source = source;
      q.proof = proof;
    }
    return (valid(q.source) && valid(q.proof) && (!q.witness || valid(q.witness)) &&
            (!q.plan || valid(q.plan))) ||
           fail(err, errc::malformed, 0,
                "verification requires a certificate directory or source and "
                "proof paths");
  }
};

// Publish a complete verified directory in one no-replace rename. On failure
// clean only entries created in this process's fresh private directory.
struct staging : layout {
  path destination{}, dir{}, candidate{}, result{}, next_state{}, prior_state{};
  io::owned_temporary_directory temp{};
  bool published{};
  ~staging() {
    if (published || temp.descriptor() < 0)
      return;
    const char* names[]{"source.pb", "proof.txt", "plan.txt", "witness.pb", "candidate.txt", "RESULT.json",
                        "discovery.bin"};
    for (auto name : names)
      (void)io::remove_child(temp.descriptor(), name);
  }
  bool start(const certificate_options& q, certificate_options& staged, error& err) noexcept {
    if (!valid(q.out) || !valid(q.source) || (q.proof && !q.resume) || (q.witness && !valid(q.witness)) ||
        (q.plan && !valid(q.plan)))
      return fail(err, errc::malformed, 0, "certification requires a source and a fresh output directory");
    ogi::string_view base{q.out};
    while (base.size() > 1 && base[base.size() - 1] == '/')
      base = base.substr(0, base.size() - 1);
    if (!join(destination, base, "", err) || !join(dir, base, ".tmp.XXXXXX", err))
      return false;
    struct stat st{};
    if (!::lstat(destination, &st) || errno != ENOENT || temp.create(dir))
      return fail(err, errc::io, 0,
                  "certificate requires a new output directory with an "
                  "existing parent");
    if (!paths(dir, err) || !join(candidate, dir, "/candidate.txt", err) ||
        !join(result, dir, "/RESULT.json", err))
      return false;
    staged = q;
    staged.source = source;
    staged.out = dir;
    staged.proof = proof;
    if (q.improve && !q.plan) {
      if (!join(next_state, dir, "/discovery.bin", err)) return false;
      staged.next_state = next_state;
      if (q.resume && q.campaign.restore != topology_receipt_detail::restore_policy::proof) {
        if (!join(prior_state, q.resume, "/discovery.bin", err)) return false;
        struct stat info{};
        if (!::lstat(prior_state, &info) && S_ISREG(info.st_mode)) staged.prior_state = prior_state;
      }
    }
    if (q.witness)
      staged.witness = witness;
    if (q.plan)
      staged.plan = plan;
    return true;
  }
  bool publish(error& err) noexcept {
    if (::syscall(SYS_renameat2, AT_FDCWD, dir, AT_FDCWD, destination, RENAME_NOREPLACE))
      return fail(err, errc::io, 0, "cannot publish certificate directory without replacement");
    published = true;
    temp.retain();
    return true;
  }
};

// Keep the producer and checker independent. Only read staged files in
// production. Load and hash the same raw bytes during standalone replay.
bool replay_graph(const char* file, graph& g, hash_text& hash, memory_budget& m, topology_bound_meter& w,
                  error& err) noexcept {
  buffer<uint8_t> raw{m, true};
  if (!read(file, raw, w, err) || !write_hash(raw, hash, w, err))
    return false;
  if (!decode_certificate_graph(raw, m, w, err))
    return false;
  const load_options loader{.memory = &m, .max_native_clade_work = w.limit - w.used};
  if (!load_native({raw.data(), raw.size()}, loader, g, err) || !w.take(g.metrics.native_clade_repair_work) ||
      !finalize_graph(g, loader, err))
    return false;
  return ready(w, err);
}

// A caller-supplied plan must match an explicit receipt pin. The lower
// endpoint itself always comes from native proof replay, including when
// verifying archived receipts without the optional plan file.
bool join_hash(ogi::string_view text, hash_text& dest) noexcept {
  return text.size() == 64 && bool(ogi::try_build_c_string(dest, sizeof(dest), &text, 1));
}
bool pins(ogi::string_view text, const certificate_options& q, certificate_result& r, memory_budget& m,
          topology_bound_meter& w, error& err) noexcept {
  namespace td = topology_receipt_detail;
  td::fields fields{m};
  bool found{};
  if (!w.take(text.size()))
    return ready(w, err);
  while (!text.empty()) {
    size_t n = text.find('\n');
    if (n == ogi::string_view::npos)
      n = text.size();
    auto line = text.substr(0, n);
    text = text.substr(n + (n < text.size()));
    if (td::token(line) != "topology_certify")
      continue;
    if (found)
      return fail(err, errc::malformed, 0, "expected a single certification receipt");
    found = true;
    (void)td::token(line);
    if (!fields.parse(line, 0, w, err))
      return false;
  }
  if (!found)
    return fail(err, errc::malformed, 0, "missing certificate header");
  if (!join_hash(fields.find("observations_sha256"), r.observations_sha256) ||
      !join_hash(fields.find("reference_sha256"), r.reference_sha256))
    return fail(err, errc::malformed, 0, "missing receipt identity");
  if (q.plan) {
    buffer<uint8_t> raw{m, true};
    if (!read(q.plan, raw, w, err) || !write_hash(raw, r.plan_sha256, w, err))
      return false;
    uint64_t bytes{};
    if (fields.find("plan_available") != "1" || fields.find("plan_sha256") != r.plan_sha256 ||
        !fields.number("plan_bytes", bytes, err) || bytes != raw.size())
      return fail(err, errc::malformed, 0, "supplied plan differs from the receipt pin or has no pin");
  }
  if (q.witness && fields.find("witness_pin_available") != "1")
    return fail(err, errc::malformed, 0, "supplied witness has no receipt pin");
  return true;
}

bool verify_files(const certificate_options& q, certificate_result& r, memory_budget& m,
                  topology_bound_meter& w, error& err) noexcept {
  graph source{}, witness{};
  buffer<uint8_t> raw{m, true};
  if (!read(q.proof, raw, w, err) || !write_hash(raw, r.proof_sha256, w, err) ||
      !pins({reinterpret_cast<const char*>(raw.data()), raw.size()}, q, r, m, w, err) ||
      !replay_graph(q.source, source, r.source_sha256, m, w, err) ||
      (q.witness && !replay_graph(q.witness, witness, r.witness_sha256, m, w, err)))
    return false;
  if (!verify_topology_receipt(source, q.witness ? &witness : nullptr, {raw.data(), raw.size()}, {}, nullptr,
                               m, w, r.verified, err, q.prices))
    return false;
  if (!ready(w, err))
    return false;
  return (r.verified.status == topology_receipt_status::verified &&
          (r.verified.lower_available || r.verified.upper_available)) ||
         fail(err, errc::resource_limit, w.used, "certificate replay unresolved, check limits and witness");
}

bool replay(const certificate_options& q, const limits& budget, certificate_result& r, error& err) noexcept {
  memory_budget memory{budget.bytes};
  topology_bound_meter work{q.verify_work};
  work.deadline_ns = budget.end;
  const auto start = clock_ns();
  const bool ok = verify_files(q, r, memory, work, err);
  const auto finish = clock_ns();
  if (start && finish >= start) r.replay_ns += finish - start;
  peak(r, memory.peak());
  r.verify_work = work.used;
  return ok || (err.code == errc::none && ready(work, err) &&
                fail(err, errc::invalid_graph, 0, "certificate verification failed"));
}

bool produce(const certificate_options& q, const certificate_options& staged, const limits& budget,
             certificate_result& result, error& err) noexcept {
  memory_budget memory{budget.bytes};
  topology_bound_meter intake{q.work};
  const bool strengthen = q.improve && !q.plan;
  const auto third = (budget.end - budget.start) / 3;
  intake.deadline_ns = strengthen ? budget.start + third : budget.end - third;
  if (q.starter_seconds) intake.deadline_ns = budget.start + q.starter_seconds * 1'000'000'000ULL;
  if (!copy_input(q.source, staged.source, memory, intake, err) ||
      (q.witness && !copy_input(q.witness, staged.witness, memory, intake, err)) ||
      (q.plan && !copy_input(q.plan, staged.plan, memory, intake, err)))
    return false;
  // Snapshot all evidence before replay. The discovery phase can read
  // only this staged proof and never relies on an earlier RESULT.json.
  if (q.resume) {
    if (!copy_input(q.proof, staged.proof, memory, intake, err))
      return false;
    result.certify_work = intake.used;
    peak(result, memory.peak());
    return true;
  }
  // The graph loader's temporary storage has retired when proof starts.
  // Reserve scratch only from the difference to keep both within the cap.
  workspace space{memory,
                  {.input = {.max_input_bytes = budget.bytes, .max_spool_bytes = budget.bytes},
                   .aggregate_bytes = budget.bytes * 2}};
  object_handle s{}, w{};
  if (!space.load("S", staged.source, s, err) || (q.witness && !space.load("W", staged.witness, w, err)))
    return false;
  const auto now = clock_ns();
  if (!now || now >= intake.deadline_ns || intake.deadline_ns - now < 1'000'000 ||
      intake.used == intake.limit || memory.current() >= budget.bytes)
    return fail(err, errc::resource_limit, intake.used, "certificate intake exhausted its budget");
  memory_budget scratch{budget.bytes - memory.current()};
  // Reserve most of a large allowance for discovery on an already
  // verified bank. For short runs retain at least the first 100M units,
  // up to what is still available after input copying.
  auto allocation = intake.limit - intake.used;
  if (q.starter_work) {
    if (allocation > q.starter_work) allocation = q.starter_work;
  } else if (strengthen) {
    auto share = q.work / 5;
    if (share < 100'000'000)
      share = 100'000'000;
    if (allocation > share)
      allocation = share;
  }
  topology_bound_meter work{allocation};
  result.starter_limit = allocation;
  result.starter_time_ns = intake.deadline_ns - budget.start;
  topology_certify_report report{};
  topology_certify_certificate proof{scratch};
  proof.starter = result.starter = q.starter;
  topology_certify_combined combined{scratch};
  proof.combined = &combined;
  if (!space.topology_certify(s, w, staged.plan, (intake.deadline_ns - now) / 1'000'000, scratch, work, proof,
                              report, err))
    return false;
  const auto& b = report.bracket;
  if (combined.structure_sealed) {
    result.starter_blocks = combined.structure.blocks.size();
    result.starter_structure = combined.structure.intrinsic;
  }
  result.certify_work = intake.used + work.used;
  peak(result, memory.peak());
  peak(result, memory.current() + scratch.peak());
  if (!b.identity_available || (!b.lower_available && !b.upper_available) ||
      (q.witness && !report.witness_pin_available) || (q.plan && !report.plan_available))
    return fail(err, errc::resource_limit, work.used,
                "certificate budget ended before inputs and an endpoint were checked");
  return create_file(
      staged.proof,
      [&](byte_sink sink) noexcept {
        return write_topology_certify_response(sink, "S", q.witness ? "W" : nullptr, report, proof, true,
                                               err);
      },
      err);
}

bool improve(const certificate_options& q, const staging& files, const limits& budget, certificate_result& r,
             error& err) noexcept {
  const auto now = clock_ns();
  if (!q.improve || q.plan || r.verified.globally_optimal || !r.verified.lower_available || !now ||
      now >= budget.end || r.certify_work >= q.work || r.verify_work >= q.verify_work)
    return true;
  topology_bound_meter residual{q.work - r.certify_work};
  residual.deadline_ns = budget.end - (budget.end - now) / 3;
  error optional{};
  bool produced{};
  bool okay{};
  {
    memory_budget memory{budget.bytes};
    okay = improve_certificate(q, r.verified, files.candidate, residual, memory, produced, optional,
                               r.discovery);
    peak(r, memory.peak());
    r.improvement_work = residual.used;
    r.discovery.limited |=
        residual.stop != topology_bound_stop::none || optional.code == errc::resource_limit;
  }
  r.improvement_status = r.discovery.limited ? "limited" : okay ? "unchanged" : "failed";
  if (!okay && optional.message) r.discovery.diagnostic = optional.message;
  if (okay && produced) {
    auto proposed = q;
    proposed.proof = files.candidate;
    proposed.verify_work -= r.verify_work;
    auto replay_limits = budget;
    replay_limits.end -= (budget.end - now) / 32;
    certificate_result fresh{};
    const auto checked = replay(proposed, replay_limits, fresh, optional);
    r.replay_ns += fresh.replay_ns;
    peak(r, fresh.peak_bytes);
    r.verify_work += fresh.verify_work;
    const auto& next = fresh.verified;
    if (checked && next.lower_available && next.lower_bound > r.verified.lower_bound &&
        (!r.verified.upper_available ||
         (next.upper_available && next.upper_bound <= r.verified.upper_bound))) {
      // Both files live inside the fresh staging directory.
      if (::syscall(SYS_renameat2, AT_FDCWD, files.candidate, AT_FDCWD, q.proof, 0))
        return fail(err, errc::io, 0, "cannot promote verified certificate");
      r.verified = next;
      for (size_t i = 0; i < sizeof(r.proof_sha256); ++i)
        r.proof_sha256[i] = fresh.proof_sha256[i];
      r.improved = true;
      r.improvement_status = "verified";
      return true;
    }
    if (q.prices)
      q.prices->denominator = 0;
    r.discovery.limited |= optional.code == errc::resource_limit;
    r.improvement_status = optional.code == errc::resource_limit ? "replay_limited" : "rejected";
    if (optional.message) r.discovery.diagnostic = optional.message;
  }
  // An exhausted strengthening search never displaces a checked receipt.
  const int status = io::remove_file(files.candidate);
  return !status || status == ENOENT || fail(err, errc::io, 0, "cannot discard tentative certificate");
}

void describe_attribution(io::json_writer& json,
                          const topology_receipt_detail::attribution_report& a) noexcept {
  const auto fit = [&](const char* name, const topology_receipt_detail::attribution_fit& f) noexcept {
    json.key(name).object()
        .field("available", f.available).field("converged", f.converged)
        .field("limited", f.limited).field("restored", f.restored)
        .field("numerator", f.numerator).field("denominator", f.denominator)
        .field("lower", f.lower).field("pivots", f.pivots).field("work", f.work).field("paid", f.paid)
        .end();
  };
  json.key("attribution").object().field("complete", a.complete).field("work", a.work)
      .field("reactivated", a.reactivated)
      .field("unique", a.unique).field("shared", a.shared).field("paid", a.paid);
  fit("base", a.base);
  fit("all", a.all);
  constexpr const char* names[]{"network", "wedges", "exchange", "growth", "targeted", "transfer", "compose", "anchor"};
  static_assert(sizeof(names) / sizeof(*names) == size_t(topology_receipt_detail::attribution_generator::count));
  for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i) {
    if (!(a.families & (1ULL << i))) continue;
    const auto& g = a.family[i];
    json.key(names[i]).object().field("offered", g.offered)
        .field("unique", g.unique).field("shared", g.shared).field("violated", g.violated)
        .field("paid", g.paid).field("paid_shared", g.paid_shared);
    fit("without", g.without);
    json.end();
  }
  json.end();
}

void describe_temporal(io::json_writer& json, const topology_receipt_detail::temporal_report& t) noexcept {
  if (t.policy == topology_receipt_detail::probe_policy::off) return;
  json.key("temporal").object().field("policy", probe_name(t.policy))
      .field("count", t.count).field("dropped", t.dropped)
      .field("feature_work", t.feature_work).field("refit_work", t.refit_work)
      .field("action_work", t.action_work).field("action_lower", t.action_lower)
      .key("frames").array();
  for (size_t i = 0; i < t.count; ++i) {
    const auto& f = t.frames[i];
    json.object()
        .field("pass", f.pass)
        .field("work", f.work)
        .field("lower", f.lower)
        .field("bonus", f.bonus)
        .field("stale", f.stale)
        .field("full", f.full)
        .field("near", f.near)
        .field("restored", f.restored)
        .field("paid", f.paid)
        .field("prior_paid", f.prior_paid)
        .field("paid_added", f.paid_added)
        .field("paid_removed", f.paid_removed)
        .field("binding", f.binding)
        .field("prior_binding", f.prior_binding)
        .field("binding_added", f.binding_added)
        .field("binding_removed", f.binding_removed)
        .field("columns", f.columns)
        .field("charge_n", f.charge_n)
        .field("charge_d", f.charge_d)
        .field("prior_charge_n", f.prior_charge_n)
        .field("prior_charge_d", f.prior_charge_d)
        .field("prior_repair_work", f.prior_repair_work)
        .field("prior_repairs", f.prior_repairs)
        .field("point_age", f.point_age)
        .field("prior_point_age", f.prior_point_age)
        .field("point_live", f.point_live)
        .field("action", probe_action_name(f.action)).end();
  }
  json.end().end();
}

void describe_activation(io::json_writer& json, const topology_receipt_detail::activation_audit& a) noexcept {
  using policy = topology_receipt_detail::activation_policy;
  if (a.mode == policy::off) return;
  const auto* name = a.mode == policy::none ? "none" : a.mode == policy::same ? "same" :
                     a.mode == policy::frozen ? "frozen" : a.mode == policy::refit ? "refit" : "integer";
  json.key("activation").object().field("mode", name)
      .field("triggered", a.triggered)
      .field("trigger_pass", a.trigger_pass)
      .field("trigger_work", a.trigger_work)
      .field("trigger_lower", a.trigger_lower)
      .field("trigger_rows", a.trigger_rows)
      .field("trigger_columns", a.trigger_columns)
      .field("intervention_work", a.intervention_work)
      .field("intervention_lower", a.intervention_lower)
      .field("intervention_complete", a.intervention_complete)
      .field("frozen", a.frozen)
      .field("observed", a.observed)
      .field("fingerprint", a.fingerprint)
      .field("dormant", a.dormant)
      .field("checked", a.checked)
      .field("rounded", a.rounded)
      .field("violated", a.violated)
      .field("checked_violated", a.checked_violated)
      .field("rounded_violated", a.rounded_violated)
      .field("top_k", a.top_k)
      .field("overlap", a.overlap)
      .field("direct_mean", a.direct_mean)
      .field("residual_mean", a.residual_mean)
      .field("spectral_share", a.spectral_share)
      .field("evaluated", a.evaluated)
      .field("limited", a.limited)
      .field("work", a.work)
      .field("activated", a.activated)
      .field("activated_mass", a.activated_mass)
      .field("direct_hits", a.direct_hits)
      .field("direct_mass", a.direct_mass)
      .field("residual_hits", a.residual_hits)
      .field("residual_mass", a.residual_mass).end();
}

void describe_profile(io::json_writer& json, const topology_receipt_detail::campaign_report& m) noexcept {
  if (!m.profile_basis) return;
  const auto& p = m.profile;
  using topology_receipt_detail::prefix_policy;
  json.field("basis_reuse", m.paired_basis ? "paired" : m.reuse_growth ? "both" : m.reuse_basis ? "siblings" : "measure")
      .field("prefix", m.prefix == prefix_policy::large ? "large" :
                       m.prefix == prefix_policy::compact ? "compact" : "standard")
      .field("checkpoint_open", m.log_nodes && m.log_nodes + 1 >= 2 * m.log_leaves
                                   ? m.log_nodes + 1 - 2 * m.log_leaves : uint64_t{})
      .field("checkpoint_repeats", m.checkpoint_repeats)
      .field("checkpoint_savings", m.checkpoint_savings)
      .field("checkpoint_write_work", m.checkpoint_write_work)
      .field("repeated_leaves", m.repeated_leaves)
      .field("initial_splits", m.initial_splits)
      .field("initial_leaves", m.initial_leaves)
      .field("survivor_work", m.survivor_work)
      .field("paired_attempts", p.paired_attempts)
      .field("paired_completed", p.paired_completed)
      .field("paired_restored", p.paired_restored)
      .field("paired_equal", p.paired_equal)
      .field("paired_both_closed", p.paired_both_closed)
      .field("paired_parent_only", p.paired_parent_only)
      .field("paired_previous_only", p.paired_previous_only)
      .field("paired_shadow_work", p.paired_shadow_work)
      .field("paired_shadow_pivots", p.paired_shadow_pivots)
      .field("paired_parent_work", p.paired_parent_work)
      .field("paired_previous_work", p.paired_previous_work)
      .field("paired_parent_pivots", p.paired_parent_pivots)
      .field("paired_previous_pivots", p.paired_previous_pivots)
      .field("paired_exclusions", p.paired_exclusions)
      .field("closed_parent_work", p.closed_parent_work)
      .field("closed_previous_work", p.closed_previous_work)
      .field("closed_parent_pivots", p.closed_parent_pivots)
      .field("closed_previous_pivots", p.closed_previous_pivots)
      .field("closed_parent_cheaper", p.closed_parent_cheaper)
      .field("closed_work_ties", p.closed_work_ties)
      .field("sibling_snapshots", p.sibling_snapshots)
      .field("sibling_restores", p.sibling_restores)
      .field("sibling_fallbacks", p.sibling_fallbacks)
      .field("sibling_work", p.sibling_work)
      .field("growth_restores", p.growth_restores)
      .field("growth_fallbacks", p.growth_fallbacks)
      .field("growth_work", p.growth_work)
      .key("depth_profile").array();
  constexpr uint64_t depth[]{0, 1, 2, 3, 4, 8, 16, 32};
  static_assert(sizeof(depth) / sizeof(*depth) == topology_receipt_detail::branch_profile::depth_bins);
  for (size_t i = 0; i < p.depth_bins; ++i) {
    const auto& d = p.profile[i];
    json.object().field("depth", depth[i])
        .field("solves", d.solves)
        .field("pivots", d.pivots)
        .field("restored", d.restored)
        .field("cold", d.cold)
        .field("changes", d.changes)
        .field("replayed", d.replayed)
        .field("truncated", d.truncated)
        .end();
  }
  json.end();
}

void describe_repairs(io::json_writer& json, const topology_receipt_detail::repair_trace& trace,
                      bool admissions = false) noexcept {
  json.field("admitted", trace.admitted).field("selection_work", trace.selection_work)
      .field("mapping_work", trace.mapping_work)
      .field("active_sum", trace.active_sum).field("first_hit_sum", trace.first_sum)
      .field("events_recorded", trace.recorded)
      .key("rejections").array();
  for (size_t i = 0; i < trace.recorded; ++i) {
    const auto& e = trace.events[i];
    json.object().field("active", e.active).field("first_hit", e.first_hit)
        .field("violations", e.violations).field("work", e.work)
        .field("trial_work", e.trial_work).field("leaves", e.leaves)
        .field("replayed", e.replayed);
    if (admissions) json.field("admitted", e.admitted);
    json.end();
  }
  json.end();
}

void describe_splits(io::json_writer& json, const topology_receipt_detail::split_comparison& panel) noexcept {
  if (!panel.requested) return;
  json.key("comparison").object()
      .field("attempted", panel.attempted)
      .field("winner", panel.winner < panel.size() ? panel.name(panel.winner) : "none")
      .field("total_work", panel.total)
      .field("copy_work", panel.copy_work).field("scratch_limit", panel.scratch_limit)
      .field("branch_limit", panel.branch_limit).field("check_limit", panel.check_limit)
      .field("nodes_limit", panel.nodes_limit).field("pivot_limit", panel.pivot_limit)
      .key("arms").object();
  for (size_t i = 0; i < panel.attempted; ++i) {
    const auto& a = panel.arms[i];
    const auto& e = a.experiment;
    hash_text hash{};
    json.key(panel.name(i)).object()
        .field("started", a.started).field("limited", a.limited).field("timed_out", a.timed_out)
        .field("initial_rows", a.initial_rows).field("rows", a.rows)
        .field("work", a.work).field("check_work", a.check_work).field("pin_work", a.pin_work)
        .field("elapsed_ns", a.elapsed_ns).field("peak_bytes", a.peak).field("solves", a.solves)
        .field("tree_solves", a.solves - e.trials)
        .field("tree_nodes", a.solves - e.trials + e.retained_closed)
        .field("leaves", a.leaves).field("pivots", a.pivots)
        .field("root_trials", e.root_trials).field("root_overrides", e.root_overrides)
        .field("candidates", e.candidates).field("trials", e.trials)
        .field("trial_work", e.trial_work).field("trial_pivots", e.trial_pivots)
        .field("trial_closed", e.trial_closed).field("retained_closed", e.retained_closed)
        .field("changed_splits", e.changed_splits)
        .field("separated", a.separated).field("excluded", a.excluded)
        .field("repairs", a.repairs).field("violations", a.violations)
        .field("separation_work", a.separation_work).field("sampled", a.sampled)
        .field("survived", a.survived).field("candidate", a.candidate)
        .field("verified", a.verified).field("lower", a.lower).field("bytes", a.bytes);
    if (panel.repairs) {
      json.field("cumulative_trials", a.cumulative).field("trial_limit", a.trial_limit)
          .field("revalidate", a.revalidate).field("offered", a.offered)
          .field("reused_splits", a.reused_splits).field("reused_leaves", a.reused_leaves)
          .field("revalidated_leaves", a.revalidated).field("discarded_leaves", a.discarded)
          .field("replayed_leaf_work", a.replay_work).field("checkpoint_write_work", a.write_work)
          .field("proof_leaves", a.proof_leaves);
      describe_repairs(json, a.trace, panel.admissions);
    }
    if (e.root_column != UINT64_MAX)
      json.field("root_column", e.root_column).field("root_cut", e.root_cut);
    if (a.started) {
      format_hash(a.initial, hash);
      json.field("initial_sha256", hash);
    }
    if (a.sample_hashed) {
      format_hash(a.sample, hash);
      json.field("excluded_sha256", hash);
    }
    if (a.survivor_hashed) {
      format_hash(a.survivor, hash);
      json.field("survivor_sha256", hash);
    }
    if (a.verified) {
      format_hash(a.proof, hash);
      json.field("proof_sha256", hash);
    }
    json.end();
  }
  json.end().end();
}

void describe_searches(io::json_writer& json, const topology_receipt_detail::campaign_report& m) noexcept {
  describe_splits(json, m.comparison);
  if (m.paid.attempted) {
    const auto& p = m.paid;
    json.key("paid").object()
        .field("attempted", p.attempted)
        .field("opened", p.opened)
        .field("limited", p.limited)
        .field("verified", p.verified)
        .field("promoted", p.promoted)
        .field("rows", p.rows)
        .field("payments", p.payments)
        .field("references", p.references)
        .field("supports", p.supports)
        .field("charts", p.charts)
        .field("caps", p.caps)
        .field("offers", p.offers)
        .field("accepted", p.accepted)
        .field("rejected", p.rejected)
        .field("before_n", p.before_n)
        .field("before_d", p.before_d)
        .field("before_lower", p.before_lower)
        .field("after_n", p.after_n)
        .field("after_d", p.after_d)
        .field("after_lower", p.after_lower)
        .field("decode_work", p.decode_work)
        .field("closure_work", p.closure_work)
        .field("chart_work", p.chart_work)
        .field("validation_work", p.validation_work)
        .field("verify_work", p.verify_work)
        .field("work", p.work)
        .end();
  }
  if (m.requested_operands) {
    const auto& w = m.widths;
    json.key("widths").object().field("staggered", w.staggered)
        .field("reserve", w.reserve).field("cursor_set", w.cursor != UINT64_MAX).field("period", w.period)
        .field("cursor", w.cursor == UINT64_MAX ? 0 : w.cursor)
        .field("reserved_parents", w.reserved_parents).field("reserve_candidates", w.reserve_candidates)
        .field("reserve_work", w.reserve_work).field("reserve_unpaid", w.reserve_unpaid)
        .field("bundle_slots", w.bundle_slots).field("bundle_rounds", w.bundle_rounds)
        .field("bundle_overfull", w.bundle_overfull).field("bundle_work", w.bundle_work)
        .field("bundle_paid", w.bundle_paid).field("bundle_paid_peak", w.bundle_paid_peak)
        .field("bundle_kept", w.bundle_kept).field("bundle_peak", w.bundle_peak)
        .field("bundle_reused", w.bundle_reused).field("bundle_pairs", w.bundle_pairs)
        .field("bundle_triples", w.bundle_triples).field("bundle_singles", w.bundle_singles)
        .field("calls", w.calls).field("work", w.work)
        .field("checked_all", w.checked_all).field("offered_all", w.offered_all).field("kept_all", w.kept_all);
    if (w.edited_partners || w.refresh_challengers) {
      json.field("edited_partners", w.edited_partners).field("refresh_challengers", w.refresh_challengers)
          .field("opening_n", w.opening_n).field("opening_d", w.opening_d)
          .field("peak_n", w.peak_n).field("peak_d", w.peak_d)
          .field("partner_seeds", w.partner_seeds).field("partner_checks", w.partner_checks)
          .field("partner_kept", w.partner_kept).field("partner_prefixes", w.partner_prefixes)
          .field("partner_charts", w.partner_charts).field("partner_raises", w.partner_raises)
          .field("refresh_calls", w.refresh_calls).field("refresh_limits", w.refresh_limits)
          .field("refresh_work", w.refresh_work).field("refresh_before", w.refresh_before)
          .field("refresh_after", w.refresh_after).field("refresh_repairs", w.refresh_repairs)
          .field("refresh_triples", w.refresh_triples);
    }
    const auto counts = [&](const char* name, const uint64_t (&values)[6]) noexcept {
      json.key(name).array();
      for (auto v : values) json.number(v);
      json.end();
    };
    counts("checked", w.checked);
    counts("offered", w.offered);
    counts("kept", w.kept);
    json.end();
  }
  if (m.fixed.requested) {
    const auto& f = m.fixed;
    hash_text hash{};
    json.key("fixed_bank").object()
        .field("mode", m.comparison.admissions ? "comparison" :
                         topology_receipt_detail::admission_name(m.selected_admission))
        .field("ready", f.ready).field("started", f.started)
        .field("target", f.target).field("rows", f.rows).field("columns", f.columns)
        .field("initial_rows", f.initial_rows)
        .field("discarded_prefix_bytes", f.discarded_prefix_bytes)
        .field("separated", f.separated).field("excluded", f.excluded)
        .field("separation_work", f.separation_work).field("pin_work", f.pin_work)
        .field("sampled", f.sampled);
    if (!m.comparison.requested) describe_repairs(json, f.repairs);
    if (f.ready) {
      format_hash(f.full, hash);
      json.field("full_sha256", hash);
    }
    if (f.started) {
      format_hash(f.initial, hash);
      json.field("initial_sha256", hash);
    }
    json.key("excluded_sha256").array();
    for (size_t i = 0; i < f.sampled; ++i) {
      format_hash(f.sample[i], hash);
      json.string(hash);
    }
    json.end().end();
  }
  if (m.requested_portfolios) {
    const auto& p = m.portfolios;
    json.key("portfolios").object()
        .field("release_calls", p.release_calls)
        .field("release_work", p.release_work)
        .field("release_pairs", p.release_pairs)
        .field("release_zero", p.release_zero)
        .field("release_neutral", p.release_neutral)
        .field("release_gains", p.release_gains)
        .field("release_added", p.release_added)
        .field("release_paid", p.release_paid)
        .field("release_limited", p.release_limited)
        .field("release_saved", p.release_saved)
        .field("rounds", p.rounds)
        .field("refits", p.refits)
        .field("incidence_work", p.incidence_work)
        .field("shape_work", p.shape_work)
        .field("parents", p.parents)
        .field("ingredients", p.ingredients)
        .field("groups", p.groups)
        .field("wide_groups", p.wide_groups)
        .field("productive_groups", p.productive_groups)
        .field("extensions", p.extensions)
        .field("glues", p.glues)
        .field("doubles", p.doubles)
        .field("circuits", p.circuits)
        .field("incidence_offered", p.incidence_offered)
        .field("incidence_added", p.incidence_added)
        .field("wide_added", p.wide_added)
        .field("contrasts", p.contrasts)
        .field("fractional_scans", p.fractional_scans)
        .field("challenger_scans", p.challenger_scans)
        .field("shape_offered", p.shape_offered)
        .field("dual_candidates", p.dual_candidates)
        .field("dual_guards", p.dual_guards)
        .field("dual_scans", p.dual_scans)
        .field("shape_added", p.shape_added)
        .field("triples", p.triples)
        .field("weighted", p.weighted)
        .field("four", p.four)
        .field("five", p.five)
        .field("six", p.six)
        .field("near", p.near)
        .field("wide_paid", p.wide_paid)
        .field("shape_paid", p.shape_paid)
        .field("late_paid", p.late_paid)
        .field("limited", p.limited)
        .end();
  }
  const auto& e = m.experiments;
  if (m.requested_operands) {
    json.key("operands").object()
        .field("parents", m.parents)
        .field("mutations", m.mutations)
        .field("near_kept", m.near_kept)
        .field("survivor_wedges", m.survivor_wedges)
        .field("integer_kept", m.integer_kept)
        .field("edited_pairs", m.edited_pairs)
        .field("challengers", e.challengers)
        .field("neighbor_attempts", e.neighbor_attempts)
        .field("neighbors", e.neighbors)
        .field("repaired", e.repaired)
        .field("neighborhood_work", e.neighborhood_work)
        .end();
  }
  if (m.requested_strong) {
    json.key("strong").object();
    if (m.cumulative_trials) json.field("cumulative_trials", true).field("trial_limit", m.trial_budget);
    json.field("candidates", e.candidates)
        .field("trials", e.trials)
        .field("trial_pivots", e.trial_pivots)
        .field("trial_work", e.trial_work)
        .field("trial_closed", e.trial_closed)
        .field("retained_closed", e.retained_closed)
        .field("changed_splits", e.changed_splits)
        .end();
  }
}

bool describe(byte_sink output, const certificate_result& r, bool producing) noexcept {
  io::json_writer json{output};
  const auto& a = r.verified;
  json.object()
      .field("status", !producing           ? "verified"
                       : a.globally_optimal ? "optimal"
                                            : "bounded")
      .field("verified", true)
      .field("proof_version", a.proof_version)
      .field("lower_available", a.lower_available)
      .field("upper_available", a.upper_available)
      .field("globally_optimal", a.globally_optimal)
      .field("ua_available", a.ua_available);
  const auto number = [&](const char* key, bool available, uint64_t value) noexcept {
    json.key(key);
    if (available)
      json.number(value);
    else
      json.null();
  };
  number("lower_bound", a.lower_available, a.lower_bound);
  number("upper_bound", a.upper_available, a.upper_bound);
  number("actual_ua", a.ua_available, a.actual_ua);
  number("gap", a.lower_available && a.upper_available, a.upper_bound - a.lower_bound);
  json.field("observations_sha256", r.observations_sha256)
      .field("reference_sha256", r.reference_sha256)
      .field("source_sha256", r.source_sha256)
      .field("proof_sha256", r.proof_sha256);
  if (r.witness_sha256[0])
    json.field("witness_sha256", r.witness_sha256);
  if (r.plan_sha256[0])
    json.field("plan_sha256", r.plan_sha256);
  json.field("work", producing ? r.certify_work + r.improvement_work : r.verify_work)
      .field("verify_work", r.verify_work)
      .field("peak_bytes", r.peak_bytes)
      .field("elapsed_ns", r.elapsed_ns);
  if (producing) {
    const auto& d = r.discovery;
    const auto& m = d.details;
    if (m.diagnostic) describe_attribution(json, m.attribution);
    if (r.portfolio.published) describe_portfolio(json, r.portfolio);
    const auto starter = r.portfolio.completion_restart ?
                         (r.portfolio.keep_incumbent ? "completion-keep" : "completion-restart") :
                         r.portfolio.adaptive_restart ? "adaptive-restart" :
                         r.portfolio.restart_race ? "restart-race" :
                         r.portfolio.published ? "portfolio" : r.prior_proof_sha256[0] ? "resume" :
                         r.plan_sha256[0] ? "plan" :
                         r.starter == topology_starter::classic ? "classic" :
                         r.starter == topology_starter::early ? "early" :
                         r.starter == topology_starter::challenger ? "challenger" : "automatic";
    json.field("starter_policy", starter);
    json.field("source", "source.pb").field("proof", "proof.txt");
    if (r.prior_proof_sha256[0])
      json.field("prior_proof_sha256", r.prior_proof_sha256);
    if (r.donor_proof_sha256[0])
      json.field("donor_proof_sha256", r.donor_proof_sha256);
    if (r.witness_sha256[0])
      json.field("witness", "witness.pb");
    if (r.plan_sha256[0])
      json.field("plan", "plan.txt");
    json.field("certify_work", r.certify_work)
        .field("starter_work_limit", r.starter_limit)
        .field("starter_time_ns", r.starter_time_ns)
        .field("starter_lower", r.starter_lower)
        .field("starter_blocks", r.starter_blocks)
        .field("starter_intrinsic", r.starter_structure)
        .field("improvement_work", r.improvement_work)
        .field("improved", r.improved)
        .key("discovery")
        .object()
        .field("status", r.improvement_status)
        .field("diagnostic", d.diagnostic)
        .field("solves", d.solves)
        .field("pivots", d.pivots)
        .field("growth", d.growth)
        .field("projections", d.projections)
        .field("shapes", d.shapes)
        .field("conflicts", d.conflicts)
        .field("cuts", d.cuts)
        .field("exchanges", d.exchanges)
        .field("restored", d.restored)
        .field("checkpointed", d.checkpointed)
        .field("state_skipped", d.skipped_state)
        .field("start_pass", d.start_pass)
        .field("passes", d.passes)
        .field("state_rows", d.state_rows)
        .field("state_work", d.state_work)
        .field("last_active", d.active)
        .field("basis_restores", d.carry)
        .field("zero_basics", d.zero_basic)
        .field("growth_starts", d.growth_starts)
        .field("recovered_anchors", d.recovered)
        .field("component_checks", d.components)
        .field("component_offers", d.component_offers)
        .field("dormant_scans", d.dormant)
        .field("price_restores", d.lp_restored)
        .field("integer_restores", d.exact_restored)
        .field("incidence", d.incidence)
        .field("widest", d.widest)
        .field("pair_probes", d.pair_probes)
        .field("triple_probes", d.triple_probes)
        .field("pairs", d.pairs)
        .field("triples", d.triples)
        .field("survivor_hits", d.survivors_cut)
        .field("survivors", d.survivors)
        .field("networks", d.network_probes)
        .field("network_raised", d.network_raised)
        .field("network_work", d.network_work)
        .field("network_repriced", d.repriced)
        .field("wedge_checks", d.wedge_checks)
        .field("wedges", d.wedges)
        .field("network_stronger", d.stronger)
        .field("network_aliases", d.aliases)
        .field("regrown_checked", d.regrown_checked)
        .field("regrown_probed", d.regrown_probed)
        .field("regrown_offered", d.regrown_offered)
        .field("donor_status", m.donor_status)
        .field("donor_work", m.donor_work)
        .field("donor_supports", m.donor_supports)
        .field("donor_proposed", m.donor_proposed)
        .field("donor_violated", m.donor_violated)
        .field("donor_added", m.donor_added)
        .field("donor_batch", m.donor_batch)
        .field("donor_batches", m.donor_batches)
        .field("donor_refits", m.donor_refits)
        .field("donor_paid", m.donor_paid)
        .field("donor_refit_work", m.donor_refit_work)
        .field("donor_first_work", m.donor_first_work)
        .field("donor_first_lower", m.donor_first_lower)
        .field("donor_last_lower", m.donor_last_lower)
        .field("donor_cached", m.donor_cached)
        .field("startup_work", m.startup_work)
        .field("startup_rows", m.startup_rows)
        .field("startup_columns", m.startup_columns)
        .field("startup_pivots", m.startup_pivots)
        .field("first_round_pivots", m.first_round_pivots)
        .field("first_attempt_work", m.first_attempt_work)
        .field("kept_live", m.kept_live)
        .field("root_attempted", m.root_attempted)
        .field("root_proved", m.root_proved)
        .field("root_target", m.root_target)
        .field("root_work", m.root_work)
        .field("root_pivots", m.root_pivots)
        .field("root_nodes", m.root_nodes)
        .field("root_pass", m.root_pass)
        .field("snapshot_pass", m.snapshot_pass)
        .field("first_round_work", m.first_round_work)
        .field("first_round_lower", m.first_round_lower)
        .field("restore_policy", topology_receipt_detail::restore_name(m.restore))
        .field("restore_percent", m.restore_percent)
        .field("restore_remaining", m.restore_remaining)
        .field("restore_limit", m.restore_limit)
        .field("restore_work", m.restore_work)
        .field("restore_ns", m.restore_ns)
        .field("restore_limited", m.restore_limited)
        .field("pilot_rounds", m.pilot_rounds)
        .field("branch_scale", m.branch_scale)
        .field("early_attempted", m.early_attempted)
        .field("early_limited", m.early_limited)
        .field("early_proved", m.early_proved)
        .field("second_round_work", m.second_round_work)
        .field("second_round_lower", m.second_round_lower)
        .field("first_pack_n", m.first_pack_n).field("first_pack_d", m.first_pack_d)
        .field("second_pack_n", m.second_pack_n).field("second_pack_d", m.second_pack_d)
        .field("restore_bank", m.restore_bank)
        .field("restore_active", m.restore_active)
        .field("restore_selection", m.restore_selection)
        .field("restore_keys", m.restore_keys)
        .field("restore_restarted", m.restore_restarted)
        .field("restore_fit_work", m.restore_fit_work)
        .field("early_pass", m.early_pass)
        .field("early_target", m.early_target)
        .field("early_work", m.early_work)
        .field("early_ns", m.early_ns)
        .field("early_nodes", m.early_nodes)
        .field("early_rows", m.early_rows)
        .field("early_repairs", m.early_repairs)
        .field("early_violations", m.early_violations)
        .field("early_added", m.early_added)
        .field("early_point_work", m.early_point_work)
        .field("early_point_ns", m.early_point_ns)
        .field("early_gain_work", m.early_gain_work)
        .field("early_gain_ns", m.early_gain_ns)
        .field("early_gain_lower", m.early_gain_lower)
        .field("leaf_checks", m.leaf_checks)
        .field("leaf_check_work", m.leaf_check_work)
        .field("cached_leaves", m.cached_leaves)
        .field("cached_work", m.cached_work)
        .field("skipped_work", m.skipped_work)
        .field("distinct_leaves", m.distinct_leaves)
        .field("duplicate_leaves", m.duplicate_leaves)
        .field("duplicate_work", m.duplicate_work)
        .field("repair_leaves", m.repair_leaves)
        .field("branch_pivots", m.branch_pivots)
        .field("replayed_leaf_work", m.replayed_leaf_work)
        .field("guard_work", m.guard_work)
        .field("guard_splits", m.guard_splits)
        .field("guard_cores", m.guard_cores)
        .field("guard_hits", m.guard_hits)
        .field("guard_offered", m.guard_offered)
        .field("guard_added", m.guard_added)
        .field("guard_states", m.guard_states)
        .field("guard_truncated", m.guard_truncated)
        .field("guard_points", m.guard_points)
        .field("guard_anchors", m.guard_anchors)
        .field("guard_pairs", m.guard_pairs)
        .field("compose_work", m.composed.work)
        .field("compose_scanned", m.composed.scanned)
        .field("compose_refined", m.composed.refined)
        .field("compose_triples", m.composed.triples)
        .field("compose_sixes", m.composed.sixes)
        .field("compose_negative", m.composed.negative)
        .field("compose_offered", m.composed.offered)
        .field("compose_added", m.composed.added)
        .field("compose_limited", m.composed.limited)
        .field("anchor_work", m.anchor.work)
        .field("anchor_scanned", m.anchor.scanned)
        .field("anchor_refined", m.anchor.refined)
        .field("anchor_triples", m.anchor.triples)
        .field("anchor_sixes", m.anchor.sixes)
        .field("anchor_negative", m.anchor.negative)
        .field("anchor_offered", m.anchor.offered)
        .field("anchor_added", m.anchor.added)
        .field("anchor_limited", m.anchor.limited)
        .field("focus_work", m.focus_work)
        .field("focus_checked", m.focus_checked)
        .field("focus_probed", m.focus_probed)
        .field("focus_offered", m.focus_offered)
        .field("focus_added", m.focus_added)
        .field("panel_work", m.panel_work)
        .field("panel_added", m.panel_added)
        .field("last_pack_n", d.pack_n)
        .field("last_pack_d", d.pack_d)
        .field("last_residue", d.pack_extra)
        .field("branch_nodes", d.branch_nodes)
        .field("branch_leaves", d.branch_leaves)
        .field("branch_work", d.branch_work)
        .field("branch_percent", d.branch_percent)
        .field("branch_reserved_work", d.branch_reserved_work)
        .field("branch_reserved_ns", d.branch_reserved_ns)
        .field("branch_ns", d.branch_ns)
        .field("branch_seeded", d.seeded)
        .field("branch_timeout", d.branch_timeout)
        .field("branch_compact", m.compact_branch)
        .field("branch_switched", m.adaptive_switch)
        .field("branch_rows", m.branch_rows)
        .field("branch_neighbors", m.branch_neighbors)
        .field("branch_dependencies", m.branch_dependencies)
        .field("branch_recalled", m.branch_recalled)
        .field("branch_violations", m.branch_violations)
        .field("branch_repairs", m.branch_repairs)
        .field("checkpoint_nodes", m.log_nodes)
        .field("checkpoint_leaves", m.log_leaves)
        .field("checkpoint_bytes", m.log_bytes)
        .field("checkpoint_advanced", m.log_advanced)
        .field("checkpoint_current", m.log_current)
        .field("checkpoint_saturated", m.log_saturated)
        .field("checkpoint_truncated", m.log_truncated)
        .field("interrupted_round", d.interrupted_round)
        .field("reused_splits", d.reused_splits)
        .field("reused_leaves", d.reused_leaves)
        .field("revalidated_leaves", m.revalidated_leaves)
        .field("discarded_leaves", m.discarded_leaves)
        .field("branch_proved", d.branch_proved)
        .field("limited", d.limited);
    describe_temporal(json, m.temporal);
    describe_profile(json, m);
    describe_activation(json, m.activation);
    describe_searches(json, m);
    json.end();
  }
  return json.end().finish_line();
}

bool build(const certificate_options& options, certificate_result& r, error& err) noexcept {
  limits budget{};
  staging files{};
  certificate_options staged{};
  if (!budget.init(options, err))
    return false;
  if ((options.starter_work || options.starter_seconds || options.starter != topology_starter::automatic) &&
      (options.resume || options.plan || options.starter_work > options.work ||
       options.starter_seconds > options.seconds * 2 / 3))
    return fail(err, errc::malformed, 0, "starter needs a fresh automatic proof within work and two thirds of time");
  if (options.branch_percent != UINT64_MAX &&
      (options.branch_percent > 100 || !options.improve || options.plan))
    return fail(err, errc::malformed, 0, "branch percentage requires discovery and a value from 0 to 100");
  auto inputs = options;
  const auto& c = options.campaign;
  using topology_receipt_detail::branch_bank_policy;
  using topology_receipt_detail::probe_policy;
  const bool trace = c.probe != probe_policy::off;
  const bool schedule = trace && c.probe != probe_policy::observe;
  const bool bank = c.branch_bank != branch_bank_policy::adaptive;
  const bool compose = c.composition != topology_receipt_detail::composition_policy::off;
  const bool selective = c.restore_set || c.restore_percent || c.restore != topology_receipt_detail::restore_policy::full;
  if (c.restore_percent > 100 || (c.restore_percent && c.restore == topology_receipt_detail::restore_policy::proof))
    return fail(err, errc::malformed, 0, "--restore-percent requires a checkpoint policy and a value from 1 to 100");
  const bool activation = c.activation != topology_receipt_detail::activation_policy::off;
  const bool compare = c.compare_splits || c.compare_repairs || c.compare_admission;
  const bool fixed = c.fixed_bank || compare;
  const bool searches = c.portfolios || c.operands || c.strong || fixed || c.paid_projections;
  if (c.depth_sweeps && (!c.portfolios || (c.depth_sweeps != 1 && c.depth_sweeps != 2 && c.depth_sweeps != 4)))
    return fail(err, errc::malformed, 0, "depth sweeps require a portfolio with 1, 2 or 4 sweeps");
  if (c.release && !c.depth_sweeps)
    return fail(err, errc::malformed, 0, "--release requires --depth-sweeps");
  if (c.dual_shapes && (!c.portfolios || c.depth_sweeps))
    return fail(err, errc::malformed, 0, "--dual-shapes requires a portfolio without depth sweeps");
  if (c.operand_reserve && (!c.operands || c.operand_reserve > 3))
    return fail(err, errc::malformed, 0, "--operand-reserve requires --operands and a policy from 1 to 3");
  if (c.bundle_slots && (!c.operands || c.operand_reserve || c.bundle_slots > 4096 || c.paid_projections))
    return fail(err, errc::malformed, 0, "--bundle-slots needs --operands, 1..4096 slots and no other reserve or paid preflight");
  if (c.mutation_cursor != UINT64_MAX && (!c.stagger_widths || c.mutation_cursor > UINT32_MAX))
    return fail(err, errc::malformed, 0, "--mutation-cursor requires --stagger-widths and a 32-bit offset");
  if (c.mutation_period && (c.mutation_cursor == UINT64_MAX || c.mutation_period > UINT32_MAX))
    return fail(err, errc::malformed, 0, "--mutation-period requires --mutation-cursor and a 32-bit period");
  if (c.stagger_widths && !c.operands)
    return fail(err, errc::malformed, 0, "--stagger-widths requires --operands");
  if (c.edited_partners && (!c.stagger_widths || !c.bundle_slots))
    return fail(err, errc::malformed, 0, "--edited-partners requires --stagger-widths and --bundle-slots");
  if (c.refresh_challengers && (!c.operands || !c.pilot_rounds))
    return fail(err, errc::malformed, 0, "--refresh-challengers requires --operands and --pilot-rounds");
  if (c.paid_projections && (!options.resume || fixed || trace || c.pilot_rounds || c.stagger_widths ||
                            c.restore != topology_receipt_detail::restore_policy::full))
    return fail(err, errc::malformed, 0, "--paid-projections requires ordinary full checkpoint resume");
  if (c.admission_set && (!c.fixed_bank || compare || c.branch_bank == branch_bank_policy::full))
    return fail(err, errc::malformed, 0, "--admission requires a single compact --fixed-bank");
  const bool advanced = searches || activation || c.root_integral || c.prefix_set ||
                        selective || c.pilot_rounds || c.early_challenger || c.cache_leaves ||
                        c.branch_scale != 1 || trace || c.profile_basis;
  const bool controls = c.targeted || c.donor || c.attribute || bank || c.revalidate || compose ||
                        c.guards || advanced || options.branch_percent != UINT64_MAX;
  if (controls && (!options.improve || options.plan))
    return fail(err, errc::malformed, 0, "search controls require automatic discovery");
  if (!fixed && (c.root_only || c.resolve_children || c.split_work))
    return fail(err, errc::malformed, 0, "split experiments require a fixed bank");
  if ((c.root_only && c.strong) || (c.resolve_children && !c.root_only && !c.strong) ||
      (c.compare_splits && c.compare_repairs) ||
      (c.compare_admission && (c.compare_splits || c.compare_repairs || c.fixed_bank)) ||
      (compare && (c.root_only || c.strong || c.resolve_children || c.cumulative_trials ||
                   c.profile_basis || c.cache_leaves || c.revalidate)))
    return fail(err, errc::malformed, 0, "conflicting split trial controls");
  if ((c.cumulative_trials && !c.strong) ||
      ((c.cumulative_trials || c.compare_repairs || c.compare_admission) && c.branch_bank == branch_bank_policy::full))
    return fail(err, errc::malformed, 0, "repair trials require strong branching on a compact bank");
  if (c.cumulative_trials) inputs.campaign.branch_bank = branch_bank_policy::compact;
  if (fixed) {
    if (!options.resume || (options.branch_percent != UINT64_MAX && options.branch_percent != 100) ||
        c.operands || c.portfolios || c.targeted || compose || c.guards || c.early_challenger ||
        c.root_integral || c.pilot_rounds || c.donor || c.attribute || trace || activation ||
        c.restore != topology_receipt_detail::restore_policy::full || c.prefix_set)
      return fail(err, errc::malformed, 0, "--fixed-bank requires resume and a branch-only search");
    inputs.branch_percent = 100;
    inputs.campaign.fixed_bank = true;
    inputs.campaign.strong = c.strong || c.root_only;
    if (!bank) inputs.campaign.branch_bank = branch_bank_policy::compact;
  }
  if (searches && (c.attribute || activation || schedule || c.donor))
    return fail(err, errc::malformed, 0, "experimental searches require ordinary discovery without a donor or schedule");
  if (c.portfolios && (c.operands || compose || c.targeted))
    return fail(err, errc::malformed, 0, "--portfolios conflicts with --compose, --targeted and --operands");
  if (c.strong && (!options.branch_percent || c.pilot_rounds))
    return fail(err, errc::malformed, 0, "strong branching requires integer search");
  if (selective && !options.resume)
    return fail(err, errc::malformed, 0, "restore policy requires a certificate to resume");
  if (activation) {
    if (trace || c.guards || c.early_challenger || c.attribute || c.donor || c.pilot_rounds ||
        c.root_integral || options.branch_percent == 100 || c.branch_bank == branch_bank_policy::full)
      return fail(err, errc::malformed, 0, "activation supplies its own guard and probe policy");
    inputs.campaign.probe = probe_policy::observe;
    inputs.campaign.guards = true;
  }
  if (c.root_integral && (c.attribute || c.pilot_rounds || trace || c.early_challenger || c.donor ||
                          options.branch_percent == 100))
    return fail(err, errc::malformed, 0, "integral root check requires ordinary pricing");
  if (c.prefix_set && (!options.branch_percent || c.attribute || c.pilot_rounds))
    return fail(err, errc::malformed, 0, "prefix policy requires integer branching");
  if (c.prefix_set) inputs.campaign.profile_basis = true;
  if (trace && (c.attribute || c.pilot_rounds || c.donor ||
                (schedule && (c.guards || c.early_challenger || options.branch_percent == 100 ||
                              c.branch_bank == branch_bank_policy::full))))
    return fail(err, errc::malformed, 0, "probe scheduling requires ordinary pricing without donor or guard overrides");
  if (c.profile_basis && (!options.branch_percent || c.attribute || c.pilot_rounds ||
                          (c.reuse_growth && c.branch_bank == branch_bank_policy::full)))
    return fail(err, errc::malformed, 0, "basis reuse requires integer search and compact repairs for growth");
  if (c.reuse_growth) inputs.campaign.branch_bank = branch_bank_policy::compact;
  if (c.pilot_rounds && (!options.resume || c.pilot_rounds > 64 || c.attribute || c.donor || bank ||
      c.cache_leaves || c.revalidate || c.branch_scale != 1 || c.early_challenger ||
      (options.branch_percent != UINT64_MAX && options.branch_percent)))
    return fail(err, errc::malformed, 0, "pilots require a resumed unbranched search of at most 64 rounds");
  if (c.early_challenger && (c.attribute || c.branch_bank == branch_bank_policy::full ||
      options.branch_percent == 100))
    return fail(err, errc::malformed, 0, "early challengers need a pricing phase and compact search");
  if (!c.branch_scale || c.branch_scale > 64 ||
      (c.branch_scale != 1 && (!options.branch_percent || c.attribute)))
    return fail(err, errc::malformed, 0, "branch scale requires branching and a value from 1 to 64");
  if (c.early_challenger) inputs.campaign.guards = true;
  if (c.attribute && (compose || c.guards))
    return fail(err, errc::malformed, 0, "attribution uses its own fixed comparison menu");
  if (c.donor_batch != UINT64_MAX && (!c.donor || c.attribute ||
      (c.donor_batch && c.donor_batch != 32 && c.donor_batch != 128 && c.donor_batch != 512)))
    return fail(err, errc::malformed, 0, "donor batches require a resumed donor search");
  if ((c.revalidate || c.cache_leaves) &&
      (c.attribute || !options.branch_percent || c.branch_bank == branch_bank_policy::full))
    return fail(err, errc::malformed, 0, "leaf revalidation requires compact or adaptive branching");
  if ((bank && !options.branch_percent) || (c.attribute && (bank ||
      (options.branch_percent != UINT64_MAX && options.branch_percent))))
    return fail(err, errc::malformed, 0, "branch policy conflicts with disabled branching or attribution");
  path donor{};
  if (c.donor) {
    if (!options.resume || !valid(c.donor) || options.branch_percent == 100)
      return fail(err, errc::malformed, 0, "donor requires a resumed discovery search");
    if (!join(donor, c.donor, "/proof.txt", err)) return false;
    struct stat status{};
    if (::lstat(donor, &status) || !S_ISREG(status.st_mode))
      return fail(err, errc::io, 0, "donor requires a regular proof.txt");
    inputs.campaign.donor = donor;
  }
  layout prior{};
  if (options.resume) {
    if (options.source || options.proof || options.witness || options.plan)
      return fail(err, errc::malformed, 0, "resume requires all inputs from a single certificate directory");
    inputs.out = options.resume;
    if (!prior.resolve(inputs, err))
      return false;
    if (controls && inputs.plan)
      return fail(err, errc::malformed, 0, "resume search controls require a certificate without a plan");
    inputs.out = options.out;
  }
  if (!files.start(inputs, staged, err)) return false;
  if (c.paid_projections && !staged.prior_state)
    return fail(err, errc::malformed, 0, "--paid-projections requires discovery.bin");
  if (!produce(inputs, staged, budget, r, err) ||
      !replay(staged, budget, r, err))
    return false;
  if (r.verified.lower_available) r.starter_lower = r.verified.lower_bound;
  if (options.resume)
    for (size_t i = 0; i < sizeof(r.proof_sha256); ++i)
      r.prior_proof_sha256[i] = r.proof_sha256[i];
  if (!improve(staged, files, budget, r, err))
    return false;
  if (fixed && !r.discovery.restored)
    return fail(err, errc::malformed, 0, "--fixed-bank requires a replayable discovery checkpoint within budget");
  // Preserve the request even when a closed interval or exhausted
  // intake budget left discovery with no opportunity to run.
  r.discovery.details.restore = staged.campaign.restore;
  r.discovery.details.restore_percent = staged.campaign.restore_percent;
  r.discovery.details.pilot_rounds = staged.campaign.pilot_rounds;
  r.discovery.details.branch_scale = staged.campaign.branch_scale;
  r.discovery.details.temporal.policy = staged.campaign.probe;
  r.discovery.details.profile_basis = staged.campaign.profile_basis;
  r.discovery.details.reuse_basis = staged.campaign.reuse_basis;
  r.discovery.details.reuse_growth = staged.campaign.reuse_growth;
  r.discovery.details.paired_basis = staged.campaign.paired_basis;
  r.discovery.details.activation.mode = staged.campaign.activation;
  r.discovery.details.prefix = staged.campaign.prefix;
  r.discovery.details.requested_portfolios = staged.campaign.portfolios;
  r.discovery.details.requested_operands = staged.campaign.operands;
  r.discovery.details.requested_strong = staged.campaign.strong;
  r.discovery.details.cumulative_trials = staged.campaign.cumulative_trials;
  r.discovery.details.fixed.requested = staged.campaign.fixed_bank;
  r.discovery.details.comparison.requested = compare;
  r.discovery.details.comparison.repairs = staged.campaign.compare_repairs || c.compare_admission;
  r.discovery.details.comparison.admissions = c.compare_admission;
  r.discovery.details.selected_admission = c.admission;
  r.elapsed_ns = clock_ns() - budget.start;
  return create_file(
             files.result, [&](byte_sink sink) noexcept { return describe(sink, r, true); }, err) &&
         files.publish(err);
}

int problem(byte_sink diagnostics, const char* message) noexcept {
  if (diagnostics.write("larch3: ") && diagnostics.write(message) && diagnostics.write("\n"))
    (void)diagnostics.flush();
  return 2;
}

bool parse(int argc, char** argv, certificate_options& q, bool certify) noexcept {
  bool seen_work{}, seen_verify{}, seen_memory{}, seen_seconds{}, seen_starter{}, seen_time{}, seen_branch{};
  bool seen_rounds{}, seen_scale{}, seen_split_work{};
  for (int i = 2; i < argc; ++i) {
    const ogi::string_view key{argv[i]};
    if (certify && key == "--root-integral" && !q.campaign.root_integral) {
      q.campaign.root_integral = true;
      continue;
    }
    if (certify && key == "--adaptive-restart" && !q.adaptive_restart) {
      q.adaptive_restart = true;
      continue;
    }
    if (certify && key == "--restart-race" && !q.restart_race) {
      q.restart_race = true;
      continue;
    }
    if (certify && key == "--early-challenger" && !q.campaign.early_challenger) {
      q.campaign.early_challenger = true;
      continue;
    }
    if (certify && key == "--leaf-cache" && !q.campaign.cache_leaves) {
      q.campaign.cache_leaves = true;
      continue;
    }
    if (certify && key == "--guards" && !q.campaign.guards) {
      q.campaign.guards = true;
      continue;
    }
    if (certify && key == "--portfolio" && !q.portfolio) {
      q.portfolio = true;
      continue;
    }
    if (certify && key == "--release" && !q.campaign.release) {
      q.campaign.release = true;
      continue;
    }
    if (certify && key == "--portfolios" && !q.campaign.portfolios) {
      q.campaign.portfolios = true;
      continue;
    }
    if (certify && key == "--dual-shapes" && !q.campaign.dual_shapes) {
      q.campaign.dual_shapes = true;
      continue;
    }
    if (certify && key == "--edited-partners" && !q.campaign.edited_partners) {
      q.campaign.edited_partners = true;
      continue;
    }
    if (certify && key == "--refresh-challengers" && !q.campaign.refresh_challengers) {
      q.campaign.refresh_challengers = true;
      continue;
    }
    if (certify && key == "--compare-admission" && !q.campaign.compare_admission) {
      q.campaign.compare_admission = true;
      continue;
    }
    if (certify && key == "--paid-projections" && !q.campaign.paid_projections) {
      q.campaign.paid_projections = true;
      continue;
    }
    if (certify && key == "--stagger-widths" && !q.campaign.stagger_widths) {
      q.campaign.stagger_widths = true;
      continue;
    }
    if (certify && key == "--operands" && !q.campaign.operands) {
      q.campaign.operands = true;
      continue;
    }
    if (certify && key == "--compare-splits" && !q.campaign.compare_splits) {
      q.campaign.compare_splits = true;
      continue;
    }
    if (certify && key == "--compare-repairs" && !q.campaign.compare_repairs) {
      q.campaign.compare_repairs = true;
      continue;
    }
    if (certify && key == "--cumulative-trials" && !q.campaign.cumulative_trials) {
      q.campaign.cumulative_trials = true;
      continue;
    }
    if (certify && key == "--root-trials" && !q.campaign.root_only) {
      q.campaign.root_only = true;
      continue;
    }
    if (certify && key == "--resolve-children" && !q.campaign.resolve_children) {
      q.campaign.resolve_children = true;
      continue;
    }
    if (certify && key == "--fixed-bank" && !q.campaign.fixed_bank) {
      q.campaign.fixed_bank = true;
      continue;
    }
    if (certify && key == "--strong" && !q.campaign.strong) {
      q.campaign.strong = true;
      continue;
    }
    if (certify && key == "--revalidate" && !q.campaign.revalidate) {
      q.campaign.revalidate = true;
      continue;
    }
    if (certify && key == "--no-improve" && q.improve) {
      q.improve = false;
      continue;
    }
    if (certify && key == "--targeted" && !q.campaign.targeted) {
      q.campaign.targeted = true;
      continue;
    }
    if (certify && key == "--attribute" && !q.campaign.attribute) {
      q.campaign.attribute = true;
      continue;
    }
    if (++i == argc)
      return false;
    const char* value = argv[i];
    if (!value || !*value)
      return false;
    const auto number = [&](uint64_t& field, bool& seen) noexcept {
      if (seen)
        return false;
      seen = true;
      return ogi::parse_decimal_u64(value, field) && positive(field);
    };
    if (key == "--source" && !q.source)
      q.source = value;
    else if (certify && key == "--admission" && !q.campaign.admission_set) {
      using topology_receipt_detail::admission_policy;
      const ogi::string_view mode{value};
      if (mode == "first") q.campaign.admission = admission_policy::first;
      else if (mode == "light") q.campaign.admission = admission_policy::light;
      else if (mode == "diverse") q.campaign.admission = admission_policy::diverse;
      else if (mode != "all") return false;
      q.campaign.admission_set = true;
    } else if (certify && key == "--operand-reserve" && !q.campaign.operand_reserve) {
      auto& n = q.campaign.operand_reserve;
      if (!ogi::parse_decimal_u64(value, n) || !n || n > 3) return false;
    } else if (certify && key == "--bundle-slots" && !q.campaign.bundle_slots) {
      auto& n = q.campaign.bundle_slots;
      if (!ogi::parse_decimal_u64(value, n) || !n || n > 4096) return false;
    } else if (certify && key == "--mutation-cursor" && q.campaign.mutation_cursor == UINT64_MAX) {
      auto& n = q.campaign.mutation_cursor;
      if (!ogi::parse_decimal_u64(value, n) || n > UINT32_MAX) return false;
    } else if (certify && key == "--mutation-period" && !q.campaign.mutation_period) {
      auto& n = q.campaign.mutation_period;
      if (!ogi::parse_decimal_u64(value, n) || !n || n > UINT32_MAX) return false;
    } else if (certify && key == "--depth-sweeps" && !q.campaign.depth_sweeps) {
      uint64_t n{};
      if (!ogi::parse_decimal_u64(value, n) || (n != 1 && n != 2 && n != 4)) return false;
      q.campaign.depth_sweeps = uint8_t(n);
    } else if (certify && key == "--resume" && !q.resume)
      q.resume = value;
    else if (key == "--witness" && !q.witness)
      q.witness = value;
    else if (key == "--plan" && !q.plan)
      q.plan = value;
    else if (key == (certify ? "--out" : "--certificate") && !q.out)
      q.out = value;
    else if (!certify && key == "--proof" && !q.proof)
      q.proof = value;
    else if (key == "--work" && certify) {
      if (!number(q.work, seen_work))
        return false;
    } else if (certify && key == "--probe" && q.campaign.probe == topology_receipt_detail::probe_policy::off) {
      using topology_receipt_detail::probe_policy;
      const ogi::string_view mode{value};
      if (mode == "observe") q.campaign.probe = probe_policy::observe;
      else if (mode == "harvest") q.campaign.probe = probe_policy::harvest;
      else if (mode == "refit") q.campaign.probe = probe_policy::refit;
      else if (mode == "deferred") q.campaign.probe = probe_policy::deferred;
      else if (mode == "temporal") q.campaign.probe = probe_policy::temporal;
      else return false;
    } else if (certify && key == "--completion-restart" && !q.completion_restart) {
      const ogi::string_view mode{value};
      if (mode != "keep" && mode != "restart") return false;
      q.completion_restart = true;
      q.keep_incumbent = mode == "keep";
    } else if (certify && key == "--prefix" && !q.campaign.prefix_set) {
      using topology_receipt_detail::prefix_policy;
      const ogi::string_view mode{value};
      if (mode == "standard") q.campaign.prefix = prefix_policy::standard;
      else if (mode == "large") q.campaign.prefix = prefix_policy::large;
      else if (mode == "compact") q.campaign.prefix = prefix_policy::compact;
      else return false;
      q.campaign.prefix_set = true;
    } else if (certify && key == "--activation" &&
               q.campaign.activation == topology_receipt_detail::activation_policy::off) {
      using topology_receipt_detail::activation_policy;
      const ogi::string_view mode{value};
      if (mode == "none") q.campaign.activation = activation_policy::none;
      else if (mode == "same") q.campaign.activation = activation_policy::same;
      else if (mode == "frozen") q.campaign.activation = activation_policy::frozen;
      else if (mode == "refit") q.campaign.activation = activation_policy::refit;
      else if (mode == "integer") q.campaign.activation = activation_policy::integer;
      else return false;
    } else if (certify && key == "--basis-reuse" && !q.campaign.profile_basis) {
      const ogi::string_view mode{value};
      if (mode != "measure" && mode != "siblings" && mode != "both" && mode != "paired") return false;
      q.campaign.paired_basis = mode == "paired";
      q.campaign.profile_basis = true;
      q.campaign.reuse_basis = mode != "measure";
      q.campaign.reuse_growth = mode == "both";
    } else if (certify && key == "--starter" && q.starter == topology_starter::automatic) {
      const ogi::string_view mode{value};
      if (mode == "classic") q.starter = topology_starter::classic;
      else if (mode == "early") q.starter = topology_starter::early;
      else if (mode == "challenger") q.starter = topology_starter::challenger;
      else return false;
    } else if (certify && key == "--donor" && !q.campaign.donor) {
      q.campaign.donor = value;
    } else if (certify && key == "--donor-batch" && q.campaign.donor_batch == UINT64_MAX) {
      if (ogi::string_view{value} == "adaptive") q.campaign.donor_batch = 0;
      else if (!ogi::parse_decimal_u64(value, q.campaign.donor_batch) ||
               (q.campaign.donor_batch != 32 && q.campaign.donor_batch != 128 && q.campaign.donor_batch != 512))
        return false;
    } else if (certify && key == "--compose" &&
               q.campaign.composition == topology_receipt_detail::composition_policy::off) {
      using topology_receipt_detail::composition_policy;
      if (ogi::string_view{value} == "unions") q.campaign.composition = composition_policy::unions;
      else if (ogi::string_view{value} == "anchor") q.campaign.composition = composition_policy::anchor;
      else return false;
    } else if (certify && key == "--restore" && !q.campaign.restore_set) {
      using topology_receipt_detail::restore_policy;
      const ogi::string_view mode{value};
      if (mode == "proof") q.campaign.restore = restore_policy::proof;
      else if (mode == "rows") q.campaign.restore = restore_policy::rows;
      else if (mode == "basis") q.campaign.restore = restore_policy::basis;
      else if (mode == "full") q.campaign.restore = restore_policy::full;
      else return false;
      q.campaign.restore_set = true;
    } else if (certify && key == "--restore-percent" && !q.campaign.restore_percent) {
      if (!ogi::parse_decimal_u64(value, q.campaign.restore_percent) ||
          !q.campaign.restore_percent || q.campaign.restore_percent > 100) return false;
    } else if (certify && key == "--pilot-rounds") {
      if (!number(q.campaign.pilot_rounds, seen_rounds) || q.campaign.pilot_rounds > 64) return false;
    } else if (certify && key == "--split-work") {
      if (!number(q.campaign.split_work, seen_split_work)) return false;
    } else if (certify && key == "--branch-scale") {
      if (!number(q.campaign.branch_scale, seen_scale) || q.campaign.branch_scale > 64) return false;
    } else if (certify && key == "--branch-bank" &&
               q.campaign.branch_bank == topology_receipt_detail::branch_bank_policy::adaptive) {
      using topology_receipt_detail::branch_bank_policy;
      const ogi::string_view mode{value};
      if (mode == "full") q.campaign.branch_bank = branch_bank_policy::full;
      else if (mode == "compact") q.campaign.branch_bank = branch_bank_policy::compact;
      else return false;
    } else if (certify && key == "--starter-work") {
      if (!number(q.starter_work, seen_starter)) return false;
    } else if (certify && key == "--starter-seconds") {
      if (!number(q.starter_seconds, seen_time)) return false;
    } else if (certify && key == "--branch-percent") {
      if (seen_branch || !ogi::parse_decimal_u64(value, q.branch_percent) || q.branch_percent > 100)
        return false;
      seen_branch = true;
    } else if (key == "--verify-work" || (key == "--work" && !certify)) {
      if (!number(q.verify_work, seen_verify))
        return false;
    } else if (key == "--memory-mib") {
      if (!number(q.memory_mib, seen_memory))
        return false;
    } else if (key == "--seconds") {
      if (!number(q.seconds, seen_seconds))
        return false;
    } else
      return false;
  }
  if (q.campaign.depth_sweeps || q.campaign.dual_shapes) q.campaign.portfolios = true;
  return true;
}
} // namespace

bool open_refit_input(const char* root, topology_receipt_detail::verified_opening& out,
                      bool& witness, bool& plan, memory_budget& memory,
                      topology_bound_meter& work, error& err) noexcept {
  layout files{};
  certificate_options q{};
  certificate_result r{};
  q.out = root;
  graph source{}, tree{};
  if (!files.resolve(q, err) ||
      !replay_graph(q.source, source, r.source_sha256, memory, work, err) ||
      (q.witness && !replay_graph(q.witness, tree, r.witness_sha256, memory, work, err)) ||
      !topology_receipt_detail::capture_opening(source, q.witness ? &tree : nullptr, q.proof,
                                               memory, work, out, err) ||
      !pins({reinterpret_cast<const char*>(out.receipt.data()), out.receipt.size()}, q, r, memory, work, err))
    return false;
  witness = q.witness != nullptr;
  plan = q.plan != nullptr;
  return true;
}

bool decode_certificate_graph(buffer<uint8_t>& raw, memory_budget& memory, topology_bound_meter& work,
                              error& err) noexcept {
  if (raw.size() < 2 || raw[0] != 0x1f || raw[1] != 0x8b)
    return true;
  struct decoder {
    buffer<uint8_t> decoded;
    topology_bound_meter& meter;
    error& problem;
  };
  decoder d{buffer<uint8_t>{memory, true}, work, err};
  buffer<io::gzip_workspace> tables{memory, true};
  if (!tables.resize(1, err))
    return false;
  const io::gzip_stream stream{
      &d,
      [](void*, ogi::span<uint8_t>, size_t& count) noexcept {
        count = 0;
        return true;
      },
      [](void* opaque, ogi::span<const uint8_t> output) noexcept {
        auto& state = *static_cast<decoder*>(opaque);
        if (!state.meter.take(output.size()))
          return false;
        for (size_t i = 0; i < output.size(); ++i)
          if (!state.decoded.push(output[i], state.problem))
            return false;
        return true;
      },
      [](void* opaque) noexcept { return !static_cast<decoder*>(opaque)->meter.take(0); }};
  uint8_t eof{}, chunk[16384];
  io::gzip_metrics decoded{};
  const auto status = io::read_gzip(stream, {raw.size(), memory.limit()}, {raw.data(), raw.size()}, {&eof, 1},
                                    {chunk, sizeof(chunk)}, tables[0], decoded);
  if (!ready(work, err))
    return false;
  if (status != io::gzip_error::none)
    return fail(err, status == io::gzip_error::output_limit ? errc::resource_limit : errc::malformed,
                decoded.consumed_bytes, "invalid or oversized gzip graph");
  raw = static_cast<buffer<uint8_t>&&>(d.decoded);
  return true;
}

bool write_portfolio_result(const char* path, const certificate_result& r, error& err) noexcept {
  return create_file(path, [&](byte_sink sink) noexcept { return describe(sink, r, true); }, err);
}

bool certify_directory(const certificate_options& options, certificate_result& r, error& err) noexcept {
  r = {};
  err = {};
  if (options.prices)
    options.prices->denominator = 0;
  const bool restart = options.restart_race || options.adaptive_restart || options.completion_restart;
  if ((restart || options.portfolio) &&
      (options.campaign.release || options.campaign.operand_reserve || options.campaign.bundle_slots ||
       options.campaign.mutation_cursor != UINT64_MAX ||
       options.campaign.mutation_period || options.campaign.portfolios || options.campaign.operands || options.campaign.strong ||
       options.campaign.fixed_bank || options.campaign.compare_splits || options.campaign.root_only ||
       options.campaign.compare_repairs || options.campaign.compare_admission || options.campaign.admission_set ||
       options.campaign.paid_projections || options.campaign.stagger_widths || options.campaign.cumulative_trials ||
       options.campaign.resolve_children || options.campaign.split_work))
    return fail(err, errc::malformed, 0, "experimental searches require a single search");
  if ((restart || options.portfolio) &&
      (options.campaign.restore_percent ||
       options.campaign.probe != topology_receipt_detail::probe_policy::off || options.campaign.profile_basis ||
       options.campaign.root_integral || options.campaign.prefix_set ||
       options.campaign.activation != topology_receipt_detail::activation_policy::off))
    return fail(err, errc::malformed, 0, "probe, basis and restore controls require a single search");
  if (restart ? certify_restart_race(options, r, err) :
      options.portfolio ? certify_portfolio(options, r, err) : build(options, r, err))
    return true;
  if (options.prices)
    options.prices->denominator = 0;
  r = {};
  return false;
}

bool verify_certificate(const certificate_options& options, certificate_result& r, error& err) noexcept {
  r = {};
  err = {};
  if (options.prices)
    options.prices->denominator = 0;
  auto files = options;
  limits budget{};
  layout paths{};
  if (options.resume)
    return fail(err, errc::malformed, 0, "resume is available for certification only");
  if (budget.init(options, err) && paths.resolve(files, err) && replay(files, budget, r, err)) {
    r.elapsed_ns = clock_ns() - budget.start;
    return true;
  }
  if (options.prices)
    options.prices->denominator = 0;
  r = {.peak_bytes = r.peak_bytes, .verify_work = r.verify_work};
  return false;
}

int certificate_cli(int argc, char** argv, byte_sink output, byte_sink diagnostics) noexcept {
  const bool certify = argc > 1 && ogi::string_view{argv[1]} == "certify";
  if (!certify && (argc < 2 || ogi::string_view{argv[1]} != "verify"))
    return problem(diagnostics, "expected certify or verify");
  if (argc == 3 && ogi::string_view{argv[2]} == "--help") {
    const char* usage =
        certify ? "larch3 certify (--source PATH [--witness PATH] [--plan PATH] | --resume DIR)\n"
                  "  --out NEW_DIR [--no-improve]\n"
                  "  [--starter-work N] [--starter-seconds N] [--branch-percent 0..100]\n"
                  "  [--starter classic|early|challenger | --portfolio] [--targeted]\n"
                  "  [--donor DIR [--donor-batch 32|128|512|adaptive]] [--compose unions|anchor] [--guards]\n"
                  "  [--branch-bank full|compact] [--revalidate] [--attribute]\n"
                  "  [--early-challenger] [--branch-scale 1..64] [--leaf-cache]\n"
                  "  [--restore proof|rows|basis|full] [--restore-percent 1..100]\n"
                  "  [--pilot-rounds 1..64] [--restart-race]\n"
                  "  [--adaptive-restart] [--probe observe|refit|deferred|temporal|harvest]\n"
                  "  [--basis-reuse measure|siblings|both|paired] [--prefix standard|large|compact]\n"
                  "  [--completion-restart restart|keep] [--root-integral]\n"
                  "  [--activation none|same|frozen|refit|integer]\n"
                  "  [--portfolios | --operands | --fixed-bank | --compare-splits | --compare-repairs | --compare-admission]\n"
                  "  [--admission all|first|light|diverse] [--stagger-widths] [--paid-projections] [--depth-sweeps 1|2|4]\n"
                  "  [--release] [--operand-reserve 1|2|3 | --bundle-slots N] [--mutation-cursor OFFSET [--mutation-period N]]\n"
                  "  [--dual-shapes] [--edited-partners] [--refresh-challengers]\n"
                  "  [--strong | --root-trials] [--resolve-children] [--split-work N]\n"
                  "  [--cumulative-trials]\n"
                  "  [--work N] [--verify-work N] [--memory-mib N] [--seconds N]\n"
                  "Starter caps apply only to fresh automatic proofs. Reserve up to two thirds of time.\n"
                  "Branch share applies to remaining discovery time and work after a checked fit.\n"
                  "--restore-percent caps resumed checkpoint loading within remaining discovery work (default one third).\n"
                  "Resume with --donor to reprice another proof's supports. --targeted adds focused projections.\n"
                  "Fresh --portfolio runs three openings then continues the winner with an adaptive donor.\n"
                  "--portfolios prices incidence and shared-topology projections in one automatic search.\n"
                  "--dual-shapes adds contrast and four-site searches to the portfolio.\n"
                  "--edited-partners uses --stagger-widths and --bundle-slots to grow pairs together.\n"
                  "--refresh-challengers checks integer assignments during operand pilots.\n"
                  "--operands expands complementary rows and neighborhoods of surviving assignments.\n"
                  "--strong compares candidate splits by solving trial child relaxations.\n"
                  "--fixed-bank branches from a restored bank without discovery or prior splits.\n"
                  "--compare-splits checks five independent split policies on one restored fixed bank.\n"
                  "--compare-repairs compares cumulative trials and revalidation on one compact bank.\n"
                  "--cumulative-trials shares a hard third of compact branch work across --strong repairs.\n"
                  "--root-trials tests split alternatives only at each root of a fixed search.\n"
                  "--resolve-children solves chosen children again without retaining trial payments.\n"
                  "--split-work caps branch work per fixed policy within the overall budget.\n"
                  "--compose compares group unions with single-site growth. --guards prices compatible splits.\n"
                  "--revalidate rechecks prior leaf payments during compact branching.\n"
                  "--early-challenger tries one integer probe before guard pricing.\n"
                  "--leaf-cache reuses checked leaves within a compact repair sequence.\n"
                  "--restart-race compares four restore policies on resume, then continues the winner.\n"
                  "--adaptive-restart challenges a restored checkpoint with proof-only pricing.\n"
                  "--probe traces fits or schedules an early refit. --basis-reuse profiles integer search.\n"
                  "--attribute measures a single frozen-price round instead of continuing separation.\n"
                  "Defaults are 12000000000 work, 24000000000 verify work, 1024 MiB and 60 seconds.\n"
                : "larch3 verify (--certificate DIR | --source PATH --proof PATH) "
                  "[--witness PATH] [--plan PATH]\n"
                  "  [--verify-work N] [--memory-mib N] [--seconds N]\n"
                  "larch3 verify --solution DIR [--verify-work N] [--memory-mib N] [--seconds N]\n"
                  "larch3 verify --joint DIR [--verify-work N] [--memory-mib N] [--seconds N]\n"
                  "Defaults are 24000000000 verify work, 1024 MiB and 60 seconds.\n";
    return output.write(usage) && output.flush() ? 0 : 2;
  }
  certificate_options opts{};
  if (!parse(argc, argv, opts, certify))
    return problem(diagnostics, "invalid certificate option, see --help");
  certificate_result r{};
  error err{};
  if (!(certify ? certify_directory(opts, r, err) : verify_certificate(opts, r, err)))
    return problem(diagnostics, err.message && *err.message ? err.message : "certificate failed");
  if (!describe(output, r, certify))
    return problem(diagnostics, "cannot write certificate report");
  return certify && !r.verified.globally_optimal ? 3 : 0;
}
} // namespace matsen::larch3
