#include "larch3_solve_guidance.hpp"

#include "larch3_joint_guidance.hpp"
#include "topology_certify_intake.hpp"
#include "topology_certify_attainment.hpp"
#include "topology_certify_verify_internal.hpp"
#include <ogi/c_string_build.hpp>
#include <errno.h>
#include <sys/stat.h>

namespace matsen::larch3 {
namespace {

bool same_hash(const ogi::sha256_digest& hash, const char* text) noexcept {
  constexpr char hex[] = "0123456789abcdef";
  for (size_t i = 0; i < sizeof(hash.bytes); ++i)
    if (text[2*i] != hex[hash.bytes[i] >> 4] || text[2*i+1] != hex[hash.bytes[i] & 15]) return false;
  return !text[64];
}

bool graph_path(const char* root, bool witness, char (&path)[4096], error& err) noexcept {
  const ogi::string_view parts[]{root, witness ? "/witness.pb" : "/source.pb"};
  return bool(ogi::try_build_c_string(path, sizeof(path), parts, 2)) ||
         fail(err, errc::overflow, 0, "solve guidance receipt path too long");
}

struct basis {
  ogi::sha256_digest hash{};
  size_t sites{};
  uint64_t total{};
  bool witness{}, literal{};
};

// One physical production per reached child group, stable on ties. The
// record count is only a cheap selector. The independent parse replay below
// validates leaf cover and assigns free ancestral states in every column.
bool select(const graph& g, buffer<topology_attainment_choice>& choices,
            memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  buffer<uint64_t> best{memory, true}, selected{memory, true};
  if (!work.take(g.nodes.size()) || !best.resize(g.nodes.size(), err) ||
      !work.take(g.edges.size()) || !selected.resize(g.edges.size(), err) ||
      !work.take(g.nodes.size()) || !choices.reserve(g.nodes.size(), err)) return false;
  for (size_t i = g.topological.size(); i; --i) {
    if (!work.take()) return false;
    const auto id = g.topological[i - 1];
    const auto& node = g.nodes[id];
    for (uint64_t at = 0; at < node.outgoing_count;) {
      const auto slot = node.outgoing_begin + at;
      const auto clade = g.edges[g.outgoing[slot]].clade;
      uint64_t minimum = UINT64_MAX;
      do {
        if (!work.take()) return false;
        const auto edge_id = g.outgoing[node.outgoing_begin + at++];
        const auto& e = g.edges[edge_id];
        uint64_t value{};
        if (!checked_add(best[e.child], e.mutation_count, value) || value == UINT64_MAX)
          return fail(err, errc::overflow, edge_id, "guidance production price overflows");
        if (value < minimum) {
          minimum = value;
          selected[slot] = edge_id;
        }
      } while (at < node.outgoing_count && g.edges[g.outgoing[node.outgoing_begin + at]].clade == clade);
      if (!checked_add(best[id], minimum, best[id]))
        return fail(err, errc::overflow, id, "guidance derivation price overflows");
    }
  }
  uint64_t records{};
  for (size_t head = 0; head <= choices.size(); ++head) {
    if (!work.take()) return false;
    const auto id = head ? g.edges[choices[head - 1].edge].child : g.root;
    const auto& node = g.nodes[id];
    for (uint64_t at = 0; at < node.outgoing_count;) {
      const auto edge_id = selected[node.outgoing_begin + at];
      const auto& e = g.edges[edge_id];
      if (choices.size() >= g.nodes.size() - 1 || !checked_add(records, e.mutation_count, records))
        return fail(err, errc::invalid_graph, id, "guidance derivation repeats a node");
      if (!choices.push({id, e.clade, edge_id}, err)) return false;
      do {
        if (!work.take()) return false;
        ++at;
      } while (at < node.outgoing_count && g.edges[g.outgoing[node.outgoing_begin + at]].clade == e.clade);
    }
  }
  return records == best[g.root] ||
         fail(err, errc::invalid_graph, records, "guidance derivation record cost mismatch");
}

bool derivation(const graph& g, basis& b, joint_guidance& guide, memory_budget& memory,
                topology_bound_meter& work, error& err) noexcept {
  buffer<topology_attainment_choice> choices{memory, true};
  buffer<uint64_t> leaves{memory, true}, scores{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> deviations{memory, true};
  topology_bound_report bracket{};
  uint64_t entries{};
  if (!topology_intake::collect_leaves(g, false, leaves, work, err) ||
      !topology_intake::census(g, leaves, columns, entries, memory, work, bracket, err) ||
      !topology_intake::gather_columns(g, leaves, columns, entries, memory, deviations, work, err) ||
      !select(g, choices, memory, work, err) || !work.take(b.sites) ||
      !scores.resize(b.sites, err)) return false;
  const topology_bound_input input{columns.data(), b.sites, leaves.size()};
  ogi::sha256_digest pin{};
  uint64_t ua{}, sum{};
  if (!pin_topology_source(g, input, leaves.data(), memory, work, pin, err) ||
      !replay_topology_attainment(g, input, leaves.data(), choices.data(), choices.size(), pin,
                                  memory, work, b.total, ua, err, scores.data()) ||
      !work.take(b.sites) || !guide.priorities.resize(b.sites, err)) return false;
  for (size_t i = 0; i < b.sites; ++i) {
    if (!work.take()) return false;
    unsigned mask = columns[i].reference_mask;
    for (size_t j = 0; j < columns[i].size; ++j) {
      if (!work.take()) return false;
      mask |= columns[i].deviations[j].mask;
    }
    const auto floor = uint64_t(__builtin_popcount(mask)-1);
    if (scores[i] < floor || !checked_add(sum, scores[i], sum))
      return fail(err, errc::invalid_graph, i + 1, "invalid guidance derivation column");
    const auto excess = scores[i] - floor;
    guide.priorities[i] = excess > UINT32_MAX / 1024 ? UINT32_MAX : uint32_t(excess * 1024);
    guide.positive += excess != 0;
  }
  guide.covered = b.sites;
  return sum == b.total || fail(err, errc::invalid_graph, sum, "guidance derivation TOTAL mismatch");
}

// Read only the graph whose original coordinates will be used. Its byte
// identity is checked against the verifier's own file read before publication.
bool prepare(const char* root, basis& b, joint_guidance& guide, memory_budget& memory,
             topology_bound_meter& work, error& err) noexcept {
  char path[4096]{};
  if (!graph_path(root, true, path, err)) return false;
  struct stat status{};
  b.witness = !::lstat(path, &status);
  if (!b.witness) {
    if (errno != ENOENT) return fail(err, errc::io, 0, "cannot inspect receipt witness");
    if (!graph_path(root, false, path, err)) return false;
  }
  graph g{};
  {
    buffer<uint8_t> bytes{memory, true};
    if (!topology_receipt_detail::load_bytes(path, bytes, work, err) ||
        !work.take(bytes.size())) return false;
    if (!ogi::sha256({bytes.data(), bytes.size()}, b.hash))
      return fail(err, errc::overflow, bytes.size(), "solve guidance hash input too long");
    if (!decode_certificate_graph(bytes, memory, work, err)) return false;
    const load_options loader{.memory = &memory, .max_native_clade_work = work.limit - work.used,
                              .native_clade_cancellation = work.cancellation};
    const bool loaded = load_native({bytes.data(), bytes.size()}, loader, g, err);
    if (!work.take(g.metrics.native_clade_repair_work) || !loaded || !work.take(0) ||
        !finalize_graph(g, loader, err) || !work.take(0)) return false;
  }
  if (!g.reference_sequence.size || g.reference_sequence.size > __SIZE_MAX__ ||
      !g.nodes.size() || g.root >= g.nodes.size())
    return fail(err, errc::invalid_graph, 0, "missing original guidance coordinates");
  b.sites = size_t(g.reference_sequence.size);
  b.literal = g.edges.size() == g.nodes.size()-1 && g.nodes[g.root].outgoing_count == 1;
  if (!b.literal) {
    if (b.witness) return fail(err, errc::invalid_graph, 0, "receipt witness must be a tree");
    return derivation(g, b, guide, memory, work, err);
  }

  // The text receipt is not a producer-side partition. Use only a checked
  // literal's excess over the reference-inclusive singleton floor. Route
  // validation recounts TOTAL before the different per-column recount.
  if (!topology_intake::check_routes(g, memory, work, &b.total, nullptr, err)) return false;
  const topology_certify_certificate singleton{memory};
  return build_joint_guidance(g, b.total, singleton, {}, memory, work, guide, err);
}

bool replay(const certificate_options& receipt, const basis& b, buffer<uint64_t>& prices,
            topology_site_prices& raw, memory_budget& memory, topology_bound_meter& work,
            solve_guidance& out, error& err) noexcept {
  if (!work.take(b.sites) || !prices.resize(b.sites, err)) return false;
  topology_bound_meter extraction{b.sites};
  extraction.cancellation = work.cancellation;
  extraction.deadline_ns = work.deadline_ns;
  raw = {prices.data(), prices.size(), 0, &extraction};
  // Give the verifier the remaining resources after reserving the optional
  // copy. Its memory and work meters are independent of the caller's.
  certificate_options q = receipt;
  q.source = q.proof = q.witness = q.plan = nullptr;
  q.prices = &raw;
  q.memory_mib = (memory.limit() - memory.current()) >> 20;
  const auto left = work.limit - work.used;
  if (!q.memory_mib || left <= b.sites)
    return fail(err, errc::resource_limit, work.used, "insufficient guidance replay allowance");
  if (q.verify_work > left - b.sites) q.verify_work = left - b.sites;
  if (work.deadline_ns) {
    const auto now = clock_ns();
    if (!now || now >= work.deadline_ns || work.deadline_ns - now < 1'000'000'000ULL)
      return fail(err, errc::resource_limit, work.used, "insufficient guidance replay time");
    const auto seconds = (work.deadline_ns - now) / 1'000'000'000ULL;
    if (q.seconds > seconds) q.seconds = seconds;
  }
  const bool verified = verify_certificate(q, out.replay, err);
  raw.extraction = nullptr;
  // Charge even a failed or expired replay. Both counts were reserved above.
  if (out.replay.verify_work > q.verify_work || extraction.used > b.sites)
    return fail(err, errc::overflow, work.used, "guidance replay exceeded its work lease");
  work.used += out.replay.verify_work + extraction.used;
  out.peak_bytes = memory.current() + out.replay.peak_bytes;
  if (!verified || !work.take(0)) return false;
  const auto& result = out.replay;
  const auto& v = result.verified;
  if (v.status != topology_receipt_status::verified || (v.lower_available && v.lower_bound > b.total) ||
      b.witness != bool(result.witness_sha256[0]) ||
      !same_hash(b.hash, b.witness ? result.witness_sha256 : result.source_sha256))
    return fail(err, errc::malformed, 0, "guidance graph differs from verified receipt");
  if (raw.denominator && (!topology_receipt_detail::hybrid_version(v.proof_version) ||
                          !v.lower_available || extraction.used != b.sites))
    return fail(err, errc::malformed, 0, "incomplete verified site prices");
  return true;
}

bool produce(const certificate_options& receipt, memory_budget& memory, topology_bound_meter& work,
             solve_guidance& out, error& err) noexcept {
  basis b{};
  joint_guidance guide{memory};
  if (!prepare(receipt.out, b, guide, memory, work, err)) return false;
  buffer<uint64_t> prices{memory, true};
  topology_site_prices raw{};
  if (!replay(receipt, b, prices, raw, memory, work, out, err)) return false;
  if (raw.denominator &&
      !apply_joint_prices(guide, prices.data(), b.sites, raw.denominator, work, err)) return false;
  if (!guide.positive) return true;

  // Return only the compact ranking. Include both owners during the handoff.
  uint64_t bytes{};
  if (!checked_mul(b.sites, sizeof(uint32_t), bytes) || !checked_add(bytes, 16, bytes))
    return fail(err, errc::overflow, b.sites, "guidance handoff size overflows");
  buffer<uint32_t> result{out.memory};
  if (!work.take(b.sites) || !memory.charge(bytes, err) || !result.resize(b.sites, err)) return false;
  for (size_t i = 0; i < b.sites; ++i) {
    if (!work.take()) return false;
    result[i] = guide.priorities[i];
  }
  if (!work.take(0)) return false;
  out.priorities = static_cast<buffer<uint32_t>&&>(result);
  out.covered = b.sites;
  out.positive = guide.positive;
  out.denominator = raw.denominator;
  if (b.literal) out.method = raw.denominator ? "singleton-prices" : "singleton";
  else out.method = raw.denominator ? "derivation-prices" : "derivation";
  return true;
}

} // namespace

bool build_solve_guidance(const certificate_options& receipt, topology_bound_meter& work,
                          solve_guidance& out, error& err) noexcept {
  out.priorities = buffer<uint32_t>{out.memory};
  out.covered = out.positive = out.denominator = out.peak_bytes = 0;
  out.method = "none";
  out.replay = {};
  err = {};
  uint64_t cap{};
  if (!receipt.out || !*receipt.out || !receipt.memory_mib ||
      !checked_mul(receipt.memory_mib, 1ULL << 20, cap) ||
      !receipt.verify_work || receipt.verify_work == UINT64_MAX ||
      !work.limit || work.limit == UINT64_MAX)
    return fail(err, errc::malformed, 0, "guidance needs a receipt directory and finite budgets");
  const auto available = out.memory.limit() - out.memory.current();
  memory_budget memory{cap < available ? cap : available};
  const bool okay = work.take(0) && produce(receipt, memory, work, out, err);
  if (memory.peak() > out.peak_bytes) out.peak_bytes = memory.peak();
  if (!okay && err.code == errc::none)
    return fail(err, errc::resource_limit, work.used, "guidance resource limit reached");
  return okay;
}

} // namespace matsen::larch3
