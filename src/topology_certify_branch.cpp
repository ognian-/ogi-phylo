#include "topology_certify_branch.hpp"
#include "topology_certify_branch_basis.hpp"
#include "topology_certify_bank_pin.hpp"
#include "topology_certify_repack.hpp"
#include "topology_certify_verify_internal.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Only an exact copy of our own last checked traversal may save work.
// The header binds target, dimensions and bank pin. The entire preorder
// fixes the path to every box as well as every integer multiplier. Compare
// only after history::start has reconstructed and pinned the ordered old
// matrix. A changed column extent requires a new residual calculation.
struct branch_leaf_session {
  branch_leaf_cache* cache;
  topology_bound_meter& work;
  branch_report& report;
  size_t hits{};

  bool charge(size_t n) noexcept {
    // Drop optional storage before exhausting the search lease.
    if (n > (work.limit - work.used) / 4) {
      cache = nullptr;
      return false;
    }
    if (!work.take(n)) return false;
    report.cached_work += n;
    return true;
  }

  bool start(const bank_prefix& previous, size_t columns) noexcept {
    if (!cache) return true;
    auto& bytes = cache->checked;
    const auto n = bytes.size();
    if (previous.selected && previous.columns == columns && n && n == report.prior_size) {
      if (!charge(n)) return work.stop == topology_bound_stop::none;
      if (!__builtin_memcmp(bytes.data(), report.prior, n)) hits = cache->costs.size();
    }
    // Invalidate before any updates to the parallel costs array, even
    // when an interruption aborts this repair.
    bytes.clear();
    if (!hits) cache->costs.clear();
    return true;
  }

  bool record(uint64_t cost) noexcept {
    if (!cache) return true;
    auto& costs = cache->costs;
    if (!charge(1 + (costs.size() == costs.capacity() ? costs.size() : 0)))
      return work.stop == topology_bound_stop::none;
    error ignored{};
    if (!costs.push(cost, ignored)) cache = nullptr;
    return true;
  }

  void reuse(size_t index, size_t rows) noexcept {
    ++report.cached_leaves;
    // row_sum::initialize would clear one flag per current row.
    report.skipped_work += cache->costs[index] + rows;
  }

  bool finish() noexcept {
    if (!cache || report.proved || !report.checkpoint_leaves) return true;
    // The compact controller can request another traversal only after
    // a survivor. Do not copy the final prefix on a node or pivot stop.
    if (cache->repairs_only && !report.survived) return true;
    auto& costs = cache->costs;
    auto& bytes = cache->checked;
    const auto n = report.checkpoint.size();
    error ignored{};
    // Only the writer's contiguous prefix is eligible. A later fallback
    // to the caller's older checkpoint must never endorse unchecked bytes.
    if (report.checkpoint_leaves > costs.size() || !costs.resize(report.checkpoint_leaves, ignored))
      return true;
    if (!charge(2 * n)) return work.stop == topology_bound_stop::none;
    if (bytes.resize(n, ignored)) __builtin_memcpy(bytes.data(), report.checkpoint.data(), n);
    return true;
  }
};

namespace {

topology_bound_meter allowance(const topology_bound_meter& work, const branch_report& report) noexcept {
  auto local = work;
  const auto left = report.work_limit - report.work;
  if (left < local.limit - local.used) local.limit = local.used + left;
  if (report.deadline_ns && (!local.deadline_ns || report.deadline_ns < local.deadline_ns))
    local.deadline_ns = report.deadline_ns;
  return local;
}

bool private_stop(const topology_bound_meter& work, const topology_bound_meter& local,
                  branch_report& report) noexcept {
  if (local.stop == topology_bound_stop::deadline && local.deadline_ns != work.deadline_ns) {
    report.timed_out = true;
    return true;
  }
  return local.stop == topology_bound_stop::work_limit && local.limit < work.limit;
}

struct decision {
  size_t column;
  uint64_t cut;
  hybrid_range previous;
  bool right;
};

// A private checkpoint is just a prefix of the preorder traversal. A
// missing record denotes the next open box. Reconstruct the path from
// the root, never from saved ranges, simplex state or claimed endpoints.
// The bank may have grown by appending rows or by enlarging a subset.
struct history {
  const hybrid_bank& bank;
  topology_bound_meter& work;
  branch_report& report;
  static constexpr size_t limit = branch_report::large_limit;
  // All versions have the same fixed-width little-endian header.
  // Version 2 appends a scheduler flags byte before the first record.
  // L3BOX001 uses 64-bit pairs. L3BOX002 uses canonical unsigned
  // LEB128 pairs (column+1, cut) or (0, count) followed by count
  // (skipped rows, multiplier) pairs. Gaps restart at each leaf.
  // L3BOX003 replaces a repeated multiplier of at least three bytes
  // by (0, slot). Slots hold exact literal values, never exclusions.
  // A reference cannot refer to another reference. Both codecs retain
  // the complete preorder including every unresolved sibling.
  static constexpr uint64_t legacy = 0x313030584f42334cULL, magic = 0x323030584f42334cULL;
  static constexpr uint64_t dictionary = 0x333030584f42334cULL;
  static constexpr size_t flags = 7 * 8 + 32, header_size = flags + 1;
  static constexpr uint8_t saturated = 1, compact_bank = 2, row_mask = 4, prior_mask = 8;
  static bool valid_tags(uint8_t tags) noexcept {
    return tags <= (saturated | compact_bank | row_mask | prior_mask) &&
           (!(tags & row_mask) || (tags & compact_bank)) && (!(tags & prior_mask) || (tags & row_mask));
  }
  size_t primitives;
  uint64_t budget;
  bank_prefix previous{};
  ogi::sha256_digest current{};
  bool saving{}, packed{}, references{};
  size_t offset{};

  // One bounded, deterministic direct map per stream. Sizing and
  // writing advance identical tables only over complete records. The
  // reader follows its own input, even if a failed exclusion reopens
  // a box and generates a new subtree in the output.
  struct payments {
    static constexpr size_t slots = 128;
    uint64_t values[slots]{};
    size_t encode(uint64_t value) noexcept {
      if (value < 16384) return slots;
      const auto i = size_t((value * 0x9e3779b97f4a7c15ULL) >> 57);
      if (values[i] == value) return i;
      values[i] = value;
      return slots;
    }
  } input{}, sizing{}, output{};

  bool discard() noexcept {
    report.ignored_history = 1;
    offset = 0;
    return true;
  }

  bool bad_leaf() noexcept {
    ++report.discarded_leaves;
    return discard();
  }

  static void put(uint8_t*& p, uint64_t value) noexcept {
    for (unsigned j = 0; j < 8; ++j) *p++ = uint8_t(value >> (8 * j));
  }

  uint64_t read() noexcept {
    uint64_t value = 0;
    for (unsigned j = 0; j < 8; ++j) value |= uint64_t(report.prior[offset++]) << (8 * j);
    return value;
  }

  static size_t width(uint64_t value) noexcept {
    size_t n = 1;
    while (value >= 128) {
      value >>= 7;
      ++n;
    }
    return n;
  }

  static void pack(uint8_t*& p, uint64_t value) noexcept {
    while (value >= 128) {
      *p++ = uint8_t(value | 128);
      value >>= 7;
    }
    *p++ = uint8_t(value);
  }

  bool unpack(uint64_t& value) noexcept {
    if (!packed) {
      if (report.prior_size - offset < 8 || !work.take(8)) return false;
      value = read();
      return true;
    }
    value = 0;
    for (unsigned shift = 0; shift <= 63; shift += 7) {
      if (offset >= report.prior_size || !work.take()) return false;
      const auto b = report.prior[offset++];
      if (shift == 63 && b > 1) return false;
      value |= uint64_t(b & 127) << shift;
      if (!(b & 128)) return !shift || b;
    }
    return false;
  }

  bool multiplier(uint64_t& value, bool& repeated) noexcept {
    if (!unpack(value)) return false;
    if (!references) return value != 0;
    if (!work.take()) return false;
    if (value) return input.encode(value) == payments::slots;
    uint64_t slot{};
    if (!unpack(slot) || slot >= payments::slots || !input.values[slot]) return false;
    value = input.values[slot];
    repeated = true;
    return true;
  }

  bool identify(ogi::sha256_digest& hash, const bank_prefix* view = nullptr) noexcept {
    // Advice is optional. Do not spend the entire search hashing a bank.
    auto local = work;
    local.limit = local.used + (local.limit - local.used) / 4;
    error ignored{};
    const auto ok = bank_pin(bank, hash, local, ignored, view);
    work.used = local.used;
    work.next_clock_check = local.next_clock_check;
    if (local.stop != topology_bound_stop::work_limit) work.stop = local.stop;
    return ok;
  }

  bool start() noexcept {
    if (!report.save_checkpoint && !report.prior_size) return true;
    const auto before = work.used;
    saving = report.save_checkpoint && identify(current);
    if (saving && report.prefix_compact) {
      if (2 * payments::slots > work.limit - work.used) truncate();
      else if (!work.take(2 * payments::slots)) saving = false;
    }
    report.checkpoint_write_work += work.used - before;
    if (work.stop != topology_bound_stop::none) return false;
    if (!report.prior_size) return true;
    if (!report.prior || report.prior_size > limit || report.prior_size <= flags) return discard();
    if (!work.take(flags)) return false;
    const auto version = read();
    references = version == dictionary;
    if (references && !work.take(payments::slots)) return false;
    packed = references || version == magic;
    if (packed && !work.take()) return false;
    // The compact controller has already stripped its optional row
    // masks. A full-bank restart must never read a trailer as records.
    if ((!packed && (version != legacy || (report.prior_size - flags) % 16)) ||
        (packed && (report.prior_size <= header_size || !valid_tags(report.prior[flags]) ||
                    ((report.prior[flags] & row_mask) && !report.compact))) ||
        read() != bank.base || read() != budget || read() != bank.sites)
      return discard();
    const auto cols = read(), rows = read(), old = read();
    // A changed bank can still suggest legal splits. Leaf terms require
    // the original matrix as an exact prefix or ordered submatrix.
    bool match = cols >= bank.sites && cols <= bank.columns && rows && old <= rows && old <= primitives &&
                 rows - old <= bank.rows.size() - primitives;
    bank_prefix view{size_t(rows), size_t(cols), size_t(old), match ? primitives - size_t(old) : 0};
    if (match && report.revalidate && (report.revalidation_count || report.revalidation_rows)) {
      view.selected = report.revalidation_rows;
      match = view.selected && report.revalidation_count == rows;
      // Check even the identity case. A permutation must never bypass
      // the hash shortcut for a bank with unchanged dimensions.
      for (size_t i = 0; match && i < view.rows; ++i) {
        if (!work.take()) return false;
        const auto row = view.selected[i];
        match = row < bank.rows.size() && (!i || row > view.selected[i - 1]) &&
                ((i < view.primitives) == (row < primitives));
      }
    }
    auto digest = current;
    if (match) {
      // Avoid paying twice for the same over-budget identity.
      if (report.save_checkpoint && rows == bank.rows.size() && cols == bank.columns)
        match = saving;
      else
        match = identify(digest, &view);
    }
    if (work.stop != topology_bound_stop::none) return false;
    if (match && !__builtin_memcmp(report.prior + offset, digest.bytes, sizeof(digest.bytes)))
      previous = view;
    else
      report.ignored_history = 1;
    offset = packed ? header_size : flags;
    return work.stop == topology_bound_stop::none;
  }

  bool truncate(bool full = false) noexcept {
    saving = false;
    report.checkpoint_truncated = true;
    report.checkpoint_saturated = full;
    if (full && !report.checkpoint.empty()) report.checkpoint[flags] |= saturated;
    return true;
  }

  // Charge serialization while work is still available. Keep only a
  // contiguous prefix of complete records on local exhaustion.
  bool remember(const split_plan& plan, bool fresh) noexcept {
    const auto before = work.used;
    const bool ok = encode(plan, fresh);
    report.checkpoint_write_work += work.used - before;
    return ok;
  }

  bool encode(const split_plan& plan, bool fresh) noexcept {
    if (!saving) {
      report.checkpoint_truncated = report.save_checkpoint;
      return true;
    }
    auto& out = report.checkpoint;
    const auto& node = plan.nodes[plan.nodes.size() - 1];
    const auto first = out.empty() ? header_size : out.size();
    const auto cap = report.checkpoint_limit < limit ? report.checkpoint_limit : limit;
    if (first >= cap || node.count >= (cap - first) / 2) return truncate(true);
    const auto scan = node.count * (report.prefix_compact ? 3 : 1) + 1;
    if (scan > work.limit - work.used) return truncate();
    if (!work.take(scan)) {
      truncate();
      return false;
    }
    const uint64_t index = node.count ? 0 : node.column + 1;
    const uint64_t value = node.count ? node.count : node.cut;
    size_t end = first + width(index) + width(value);
    size_t next{}, repeats{}, saved{};
    for (size_t i = 0; i < node.count; ++i) {
      const auto& term = plan.terms[node.first + i];
      const auto bytes = width(term.multiplier);
      end += width(term.row - next);
      if (report.prefix_compact && sizing.encode(term.multiplier) < payments::slots) {
        ++repeats;
        saved += bytes - 2;
        end += 2;
      } else end += bytes;
      next = term.row + 1;
    }
    if (end > cap) return truncate(true);
    const auto tail = report.checkpoint_tail;
    if (tail > limit - cap) return truncate();
    const auto usable = out.capacity() > tail ? out.capacity() - tail : 0;
    const auto grow = end > usable;
    const auto cost = end - out.size() + (grow ? out.size() : 0);
    if (cost > work.limit - work.used) return truncate();
    if (!work.take(cost)) {
      truncate();
      return false;
    }
    const auto capacity = usable > cap / 2 ? cap : usable * 2;
    error local{};
    if ((grow && !out.reserve((capacity > end ? capacity : end) + tail, local)) || !out.resize(end, local))
      return truncate();
    auto* dst = out.data() + first;
    if (first == header_size) {
      auto* p = out.data();
      put(p, report.prefix_compact ? dictionary : magic);
      put(p, bank.base);
      put(p, budget);
      put(p, bank.sites);
      put(p, bank.columns);
      put(p, bank.rows.size());
      put(p, primitives);
      __builtin_memcpy(p, current.bytes, sizeof(current.bytes));
      out[flags] = report.compact ? compact_bank : 0;
    }
    pack(dst, index);
    pack(dst, value);
    next = 0;
    for (size_t i = 0; i < node.count; ++i) {
      const auto& term = plan.terms[node.first + i];
      pack(dst, term.row - next);
      const auto slot = report.prefix_compact ? output.encode(term.multiplier) : payments::slots;
      if (slot == payments::slots) pack(dst, term.multiplier);
      else {
        *dst++ = 0;
        *dst++ = uint8_t(slot);
      }
      next = term.row + 1;
    }
    ++report.checkpoint_nodes;
    report.checkpoint_repeats += repeats;
    report.checkpoint_savings += saved;
    report.checkpoint_leaves += node.count != 0;
    report.checkpoint_bytes = end;
    if (fresh) ++report.checkpoint_advanced;
    return true;
  }
};

// Minimize sum(site excesses) in a box by reusing the sparse packing
// simplex. A single artificial site t pays for upper-bound violations.
// t >= M*B and t - M*x_j >= M*(B-u_j) give a penalty of M times the
// largest violation. Lower bounds use x_j >= l_j. A finite penalty may
// leave an infeasible advisory point. No auxiliary column, row or mass
// is carried over to a certificate, even at a converged optimum.
struct boxes {
  const hybrid_bank& bank;
  topology_weight_slate_view warm;
  uint64_t budget;
  memory_budget& memory;
  topology_bound_meter& work;
  split_plan& plan;
  branch_report& report;
  error& err;
  size_t primitives;
  branch_leaf_session& session;
  branch_basis* growth;

  static constexpr uint64_t penalty = 128;
  static constexpr uint64_t denominator = 1000000000;
  hybrid_bank lp{memory};
  hybrid_carry carry{memory};
  buffer<hybrid_range> box{memory, true};
  buffer<size_t> shadow{memory, true};
  buffer<decision> path{memory, true};
  buffer<double> masses{memory, true};
  buffer<hybrid_multiplier> terms{memory, true};
  buffer<uint32_t> point{memory, true};
  history saved{bank, work, report, primitives, budget};
  size_t repairing{SIZE_MAX};
  // Depth-indexed slots bound memory independently of traversal depth.
  // Eviction loses a warm start only. The ordinary last-fit carry then
  // remains the candidate when crossing to that sibling.
  static constexpr size_t slots = 4;
  hybrid_carry parents[slots]{hybrid_carry{memory}, hybrid_carry{memory},
                              hybrid_carry{memory}, hybrid_carry{memory}};
  size_t pending[slots]{SIZE_MAX, SIZE_MAX, SIZE_MAX, SIZE_MAX};
  bool sibling{}, projected{};
  hybrid_carry previous{memory};

  branch_depth& depth() noexcept {
    const auto d = path.size();
    return report.profile[d < 4 ? d : d < 8 ? 4 : d < 16 ? 5 : d < 32 ? 6 : 7];
  }

  // The LP gains bound rows only at the end. Store only active pages,
  // retaining capacity for the last partially filled page. Charge both
  // initialization and copy before touching the payload.
  bool snapshot() noexcept {
    constexpr auto page = hybrid_carry::page_rows;
    const auto d = path.size(), i = d % slots;
    if (!work.take()) return false;
    pending[i] = SIZE_MAX;
    parents[i] = hybrid_carry{memory};
    hybrid_carry dst{memory};
    const auto p = carry.active.size(), stride = carry.stride;
    if (!p || p > stride || stride > hybrid_carry::max_active || carry.owner != &lp) return true;
    const auto rows = ((p + page - 1) / page) * page;
    const auto bytes = (rows < stride ? rows : stride) * stride * sizeof(double) +
                       p * sizeof(hybrid_basis_index);
    const auto cost = p * (2 + stride + p);
    if (cost > (work.limit - work.used) / 8 || bytes > (memory.limit() - memory.current()) / 8)
      return true;
    error ignored{};
    if (!work.take(2 * p)) return false;
    if (!dst.active.resize(p, ignored)) return true;
    __builtin_memcpy(dst.active.data(), carry.active.data(), p * sizeof(hybrid_basis_index));
    for (size_t j = 0; j < p; j += page) {
      const auto n = p - j < page ? p - j : page;
      const auto capacity = stride - j < page ? stride - j : page;
      const auto& from = carry.inverse[j / page];
      if (from.size() != n * stride) return true;
      auto& to = dst.inverse[j / page];
      to = buffer<double>{memory, true};
      if (!work.take(n * (stride + p))) return false;
      if (!to.reserve(capacity * stride, ignored) || !to.resize(n * stride, ignored)) return true;
      for (size_t k = 0; k < n; ++k)
        __builtin_memcpy(to.data() + k * stride, from.data() + k * stride, p * sizeof(double));
    }
    dst.owner = &lp;
    dst.sites = lp.sites;
    dst.columns = lp.columns;
    dst.rows = carry.rows;
    dst.primitives = carry.primitives;
    dst.stride = stride;
    parents[i] = static_cast<hybrid_carry&&>(dst);
    pending[i] = d;
    ++report.sibling_snapshots;
    return true;
  }

  bool project() noexcept {
    auto& state = *growth;
    const auto c = bank.columns;
    if (state.shadow.size() != c || !report.revalidation_rows ||
        state.carry.primitives != report.revalidation_count ||
        c > (work.limit - work.used) / 36)
      return true;
    if (!work.take(c)) return false;
    // Restore absent bound rows at this box's own endpoints. Never
    // inherit the previous box's feasible intervals.
    for (size_t j = 0; j < c; ++j)
      if (state.shadow[j] && !shadow[j] && !bounds(j, box[j])) return false;
    if (!remap_branch_basis(state, report.revalidation_rows, report.revalidation_count, lp,
                            shadow, bank.rows.size(), work))
      return work.stop == topology_bound_stop::none;
    carry = static_cast<hybrid_carry&&>(state.carry);
    projected = true;
    return true;
  }

  size_t mapped(size_t j) const noexcept { return j + (j >= bank.sites); }

  // The packing LP gains a site t and bound decisions, but every
  // previous basic decision retains its coefficients. Its inverse
  // therefore remains a candidate on the old representatives. Copy
  // the live pages so the enclosing search retains its own basis.
  // repack_hybrid rechecks B*Z and feasibility before using the copy.
  bool seed(const hybrid_carry& source) noexcept {
    constexpr auto page = hybrid_carry::page_rows, maximum = hybrid_carry::max_active;
    const auto p = source.active.size();
    if (source.owner != &bank || source.sites != bank.sites || source.columns != bank.columns ||
        source.rows != bank.rows.size() || !p || p > source.stride || p >= maximum ||
        source.stride > maximum || source.stride > bank.columns)
      return true;
    const auto stride = source.stride < maximum ? source.stride + 1 : maximum;
    const auto count = p * (stride + p + 2);
    if (count > (work.limit - work.used) / 4) return true;
    if (!work.take(2 * p)) return false;
    error ignored{};
    hybrid_carry next{memory};
    if (!next.active.reserve(p, ignored)) return true;
    for (auto k : source.active) {
      if (k.column >= bank.columns) return true;
      k.column = mapped(k.column);
      if (k.row >= source.rows) {
        if (k.row - source.rows >= bank.columns) return true;
        k.row = source.rows + mapped(k.row - source.rows);
      }
      if (!next.active.push(k, ignored)) return true;
    }
    for (size_t j = 0; j < p; j += page) {
      const auto n = p - j < page ? p - j : page;
      const auto capacity = stride - j < page ? stride - j : page;
      const auto& from = source.inverse[j / page];
      if (from.size() != n * source.stride) return true;
      if (!work.take(n * (stride + p))) return false;
      auto& to = next.inverse[j / page];
      to = buffer<double>{memory, true};
      if (!to.reserve(capacity * stride, ignored) || !to.resize(n * stride, ignored)) return true;
      for (size_t i = 0; i < n; ++i)
        __builtin_memcpy(to.data() + i * stride, from.data() + i * source.stride, p * sizeof(double));
    }
    next.owner = &lp;
    next.sites = lp.sites;
    next.columns = lp.columns;
    next.rows = next.primitives = source.rows;
    next.stride = stride;
    carry = static_cast<hybrid_carry&&>(next);
    return true;
  }

  bool prepare() noexcept {
    const auto n = bank.rows.size(), c = bank.columns, m = bank.coefficients.size();
    if (primitives > n || !bank.sites || bank.sites > c || c > (SIZE_MAX - 1) / 4 ||
        n > SIZE_MAX - 2 * c - 1 || m > SIZE_MAX - 3 * c - 1)
      return fail(err, errc::malformed, c, "invalid split matrix size");
    if (!work.take(3 * c) || !box.resize(c, err) || !shadow.resize(c, err) || !point.resize(c, err) ||
        !work.take(n) || !work.take(m) || !lp.rows.reserve(n + 2 * c + 1, err) ||
        !lp.coefficients.reserve(m + 3 * c + 1, err))
      return false;
    lp.sites = bank.sites + 1;
    lp.columns = bank.columns + 1;
    for (auto& r : box) r.high = budget;
    for (auto r : bank.rows) {
      if (r.first > m || r.count > m - r.first)
        return fail(err, errc::malformed, r.first, "split row out of range");
      if (!lp.rows.push(r, err)) return false;
    }
    for (const auto& a : bank.coefficients) {
      if (a.column >= c) return fail(err, errc::malformed, a.column, "split column out of range");
      if (!lp.coefficients.push({mapped(a.column), a.value}, err)) return false;
    }
    return lp.rows.push({m, 1, penalty * budget}, err) && lp.coefficients.push({bank.sites, 1}, err);
  }

  // Once a variable is split, its two bound rows stay in the model.
  // Updating only RHSs permits an append-only basis across either child.
  bool bounds(size_t j, hybrid_range range) noexcept {
    if (!work.take(8)) return false;
    if (!shadow[j]) {
      shadow[j] = lp.rows.size();
      const auto m = lp.coefficients.size();
      if (!lp.rows.push({m, 1}, err) || !lp.rows.push({m + 1, 2}, err) ||
          !lp.coefficients.push({mapped(j), 1}, err) || !lp.coefficients.push({bank.sites, 1}, err) ||
          !lp.coefficients.push({mapped(j), -int64_t(penalty)}, err))
        return false;
    }
    box[j] = range;
    lp.rows[shadow[j]].rhs = range.low;
    lp.rows[shadow[j] + 1].rhs = penalty * (budget - range.high);
    return true;
  }

  bool payments(const buffer<double>& raw, buffer<hybrid_multiplier>& out,
                topology_bound_meter& meter, error& reason) const noexcept {
    out.clear();
    if (!meter.take(bank.rows.size())) return false;
    for (size_t j = 0; j < bank.rows.size(); ++j) {
      // Raw masses multiply integer coefficients before any conversion
      // to recipe units. In particular do not apply the divisor twice.
      if (!(raw[j] > 0 && raw[j] <= 1e9)) continue;
      const auto units = uint64_t(raw[j] * double(denominator) + 0.5);
      if (units && !out.push({j, units}, reason)) return false;
    }
    return true;
  }

  bool leaf(bool& closed) noexcept {
    if (!payments(masses, terms, work, err)) return false;
    if (terms.empty()) return true;
    if (!exclude(closed)) return false;
    if (closed) ++report.leaves;
    return true;
  }

  bool exclude(bool& closed, bool replaying = false) noexcept {
    error local{};
    const bool hit = replaying && report.reused_leaves < session.hits;
    if (hit) {
      if (!work.take()) return false;
      ++report.cached_work;
    } else {
      session.hits = 0;
      const auto before = work.used;
      ++report.leaf_checks;
      const bool valid = exclude_hybrid_box(bank, terms.data(), terms.size(), denominator, box,
                                            budget, memory, work, local);
      report.leaf_check_work += work.used - before;
      if (!valid) {
        if (work.stop != topology_bound_stop::none) return false;
        // Rounded advice can fail a strict inequality. Never admit such a leaf.
        if (local.code == errc::malformed || local.code == errc::overflow) return true;
        err = local;
        return false;
      }
      if (saved.saving && !session.record(work.used - before - bank.rows.size())) return false;
    }
    if (!work.take(terms.size()) ||
        !plan.nodes.push({0, 0, plan.terms.size(), terms.size(), denominator}, err))
      return false;
    for (const auto& term : terms)
      if (!plan.terms.push(term, err)) return false;
    if (hit) session.reuse(report.reused_leaves, bank.rows.size());
    closed = true;
    return true;
  }

  bool replay(bool& closed, size_t& column, uint64_t& cut) noexcept {
    // A failed exclusion can require a whole new subtree. The next
    // saved record belongs to its sibling or to an ancestor's sibling.
    if (path.size() > repairing) return true;
    repairing = SIZE_MAX;
    if (!saved.offset || saved.offset == report.prior_size) return true;
    const auto before = work.used;
    uint64_t index{}, value{};
    if (!saved.unpack(index) || !saved.unpack(value))
      return work.stop == topology_bound_stop::none && saved.discard();
    if (index) {
      if (index > box.size()) return saved.discard();
      const auto j = size_t(index - 1);
      if (value < box[j].low || value >= box[j].high) return saved.discard();
      column = j;
      cut = value;
      ++report.reused_splits;
      return true;
    }
    const auto count = value;
    if (!count || count > saved.previous.rows ||
        count > (report.prior_size - saved.offset) / (saved.packed ? 2 : 16))
      return saved.bad_leaf();
    terms.clear();
    size_t next{};
    bool repeated{};
    for (size_t i = 0; i < count; ++i) {
      uint64_t old{}, mass{};
      if (!saved.unpack(old) || !saved.multiplier(mass, repeated))
        return work.stop == topology_bound_stop::none && saved.bad_leaf();
      if (saved.packed) {
        if (old >= saved.previous.rows - next) return saved.bad_leaf();
        old += next;
      }
      if (old < next || old >= saved.previous.rows || !mass) return saved.bad_leaf();
      next = size_t(old) + 1;
      const auto row = saved.previous.ordinal(size_t(old));
      if (!terms.push({row, mass}, err)) return false;
    }
    if (!exclude(closed, true)) return false;
    if (!closed) {
      if (!saved.previous.selected) return saved.bad_leaf();
      // The record is well delimited. Keep the remaining siblings
      // available for their own independent checks.
      ++report.discarded_leaves;
      report.ignored_history = 1;
      repairing = path.size();
      return true;
    }
    ++report.reused_leaves;
    report.repeated_leaves += repeated;
    report.replayed_leaf_work += work.used - before;
    if (saved.previous.selected) ++report.revalidated_leaves;
    return true;
  }

  bool branch(const hybrid_repack& fit, size_t& column, uint64_t& cut) noexcept {
    if (!work.take(bank.columns)) return false;
    double best = 1e-8;
    uint64_t remaining = budget;
    bool possible = true;
    for (size_t j = 0; j < bank.columns; ++j) {
      const auto r = box[j];
      double value = fit.dual[mapped(j)];
      if (!(value >= double(r.low))) value = double(r.low);
      if (value > double(r.high)) value = double(r.high);
      point[j] = uint32_t(value + 0.5);
      if (j < bank.sites) {
        if (point[j] > remaining)
          possible = false;
        else
          remaining -= point[j];
      }
      const auto part = value - double(uint64_t(value));
      const auto score = (part < 0.5 ? part : 1 - part) * (j < bank.sites ? 2 : 1);
      if (score > best) {
        column = j;
        cut = uint64_t(value);
        best = score;
      }
    }
    if (!possible) return true;
    // Rounding sometimes already gives an integer challenger, even with
    // many fractional coordinates. Recheck all unprojected inequalities.
    for (const auto& row : bank.rows) {
      if (!work.take(row.count) || !work.take()) return false;
      __int128_t sum{};
      for (size_t i = 0; i < row.count; ++i) {
        const auto& a = bank.coefficients[row.first + i];
        if (__builtin_add_overflow(sum, __int128_t(point[a.column]) * a.value, &sum)) return true;
      }
      if (sum < row.rhs) return true;
    }
    report.survived = true;
    report.survivor = static_cast<buffer<uint32_t>&&>(point);
    return true;
  }

  // Estimate the first simplex step for each child on the live basis.
  // Adding x_j >= k+1 consumes e_j. Adding t/M - x_j >= B-k consumes
  // e_t/M - e_j. Their transformed columns are therefore cheap to read
  // from Z. Only active ratios are considered, so missing slacks or
  // compressed columns can make this optimistic. Use it to choose a
  // split only. Both children still need exact independent closure.
  bool rank(const hybrid_repack& fit, size_t& column, uint64_t& cut) noexcept {
    const auto p = carry.active.size();
    // In all three profiling arms use the same eligibility signal from
    // the outer packing. A growth projection can replace that seed, so
    // conditioning on which inverse installed would also change policy.
    const bool eligible = report.profile_basis ? report.seed != nullptr : report.seeded;
    if (!eligible || !fit.converged || !p ||
        (2 * p + 3) * p > (work.limit - work.used) / 8)
      return true;
    constexpr auto page = hybrid_carry::page_rows;
    auto line = [&](size_t i) { return carry.inverse[i / page].data() + (i % page) * carry.stride; };
    size_t t = SIZE_MAX;
    if (!work.take(p)) return false;
    for (size_t i = 0; i < p; ++i)
      if (carry.active[i].column == bank.sites) t = i;
    if (t == SIZE_MAX) return true;
    if (!work.take(p)) return false;
    const double excess = fit.dual[bank.sites] / penalty - double(budget);
    buffer<double> mass{memory, true};
    error ignored{};
    if (!mass.resize(p, ignored)) return true;
    for (size_t i = 0; i < p; ++i) {
      if (!work.take(p)) return false;
      const auto* z = line(i);
      double x{};
      for (size_t k = 0; k < p; ++k)
        if (carry.active[k].column < lp.sites) x += z[k];
      if (!__builtin_isfinite(x) || x < -1e-5) return true;
      mass[i] = x > 1e-9 ? x : 0;
    }
    double best = 1e-9;
    if (!work.take(p)) return false;
    for (size_t j = 0; j < p; ++j) {
      const auto index = carry.active[j].column;
      if (index >= bank.sites) continue;
      const auto value = fit.dual[index];
      if (!(value > box[index].low && value < box[index].high)) continue;
      const auto k = uint64_t(value);
      const auto part = value - double(k);
      if (part < 1e-8 || part > 1 - 1e-8 || part - excess <= 1e-8) continue;
      if (!work.take(p)) return false;
      double left = 1e30, right = 1e30;
      for (size_t i = 0; i < p; ++i) {
        const auto* z = line(i);
        const auto r = z[j], l = z[t] / penalty - r;
        if (r > 1e-9 && mass[i] < right * r) right = mass[i] / r;
        if (l > 1e-9 && mass[i] < left * l) left = mass[i] / l;
      }
      if (left >= 1e30 || right >= 1e30) continue;
      left *= part - excess;
      right *= 1 - part;
      // Prioritize balanced first steps with a small bonus for the
      // left child visited first in the checkpoint.
      const double score = (left < right ? left : right) + left * 0.1;
      if (score > best) {
        best = score;
        column = index;
        cut = k;
      }
    }
    return true;
  }

  // Pin the union of representatives so that identical-column compression
  // creates the same LP for both fits. A failed allocation skips the pair.
  bool prepare_pair(buffer<hybrid_basis_index>& pins) noexcept {
    if (!sibling || !report.paired_basis || previous.owner != &lp || previous.active.empty() ||
        report.pivot_limit - report.pivots < 2) return true;
    const auto count = carry.active.size() + previous.active.size();
    if (count > (work.limit - work.used) / 8) return true;
    if (!work.take(count)) return false;
    report.paired_shadow_work += count;
    error ignored{};
    if (!pins.reserve(count, ignored)) return true;
    for (auto k : carry.active)
      if (!pins.push(k, err)) return false;
    for (auto k : previous.active)
      if (!pins.push(k, err)) return false;
    return true;
  }

  // The live parent fit has already been checked on this exact box.
  // Refit from the preceding LP's inverse before changing any bounds.
  // Its raw masses, exact integer check and basis stay private. Neither
  // a shadow exclusion nor a failed shadow check can enter the proof.
  bool compare_previous(const hybrid_repack& parent, bool restored, bool closed, uint64_t parent_work,
                        size_t cap, const buffer<hybrid_basis_index>& pins) noexcept {
    const auto left = work.limit - work.used;
    if (!left) return true;
    topology_bound_meter local{left - left / 8};
    local.cancellation = work.cancellation;
    local.deadline_ns = work.deadline_ns;
    hybrid_repack fit{memory};
    buffer<double> raw{memory, true};
    buffer<hybrid_multiplier> witness{memory, true};
    error reason{};
    const auto before = previous.restores;
    ++report.paired_attempts;
    const bool solved = repack_hybrid(lp, memory, local, fit, reason, {}, cap, &raw, true,
                                      nullptr, &previous, bank.rows.size(), true, &pins);
    const auto previous_work = local.used;
    report.paired_shadow_pivots += fit.pivots;
    report.pivots += fit.pivots;
    bool complete = solved && payments(raw, witness, local, reason);
    bool excluded{};
    if (complete && !witness.empty()) {
      excluded = exclude_hybrid_box(bank, witness.data(), witness.size(), denominator, box,
                                    budget, memory, local, reason);
      complete = excluded || (local.stop == topology_bound_stop::none &&
                              (reason.code == errc::malformed || reason.code == errc::overflow));
    }
    report.paired_shadow_work += local.used;
    work.used += local.used;
    if (!work.take(0)) return false;
    if (!complete) return true;
    ++report.paired_completed;
    report.paired_both_closed += closed && excluded;
    report.paired_parent_only += closed && !excluded;
    report.paired_previous_only += !closed && excluded;
    if (!restored || previous.restores == before) return true;
    ++report.paired_restored;
    if (closed && excluded) {
      ++report.paired_exclusions;
      report.closed_parent_work += parent_work;
      report.closed_previous_work += previous_work;
      report.closed_parent_pivots += parent.pivots;
      report.closed_previous_pivots += fit.pivots;
      report.closed_parent_cheaper += parent_work < previous_work;
      report.closed_work_ties += parent_work == previous_work;
    }
    const auto& a = parent.packing;
    const auto& b = fit.packing;
    if (!parent.converged || !fit.converged || !parent.available || !fit.available ||
        !a.denominator || !b.denominator ||
        __uint128_t(a.numerator) * b.denominator != __uint128_t(b.numerator) * a.denominator)
      return true;
    ++report.paired_equal;
    report.paired_parent_work += parent_work;
    report.paired_previous_work += previous_work;
    report.paired_parent_pivots += parent.pivots;
    report.paired_previous_pivots += fit.pivots;
    return true;
  }

  bool solve(bool& closed, size_t& j, uint64_t& cut) noexcept {
    if (report.nodes >= report.nodes_limit || report.pivots >= report.pivot_limit) {
      report.limited = true;
      return true;
    }
    const bool first = !report.nodes;
    if (first && growth && !growth->carry.active.empty()) {
      const auto before = work.used;
      const bool ok = project();
      report.growth_work += work.used - before;
      if (!projected) ++report.growth_fallbacks;
      *growth = branch_basis{memory};
      if (!ok) return false;
    }
    if (first && !projected && report.seed && !seed(*report.seed)) return false;
    buffer<hybrid_basis_index> pins{memory, true};
    if (!prepare_pair(pins)) return false;
    const bool paired = !pins.empty();
    if (!paired && previous.owner) previous = hybrid_carry{memory};
    ++report.nodes;
    hybrid_repack fit{memory};
    // Both fits see the same pivot allowance. Unused pivots are left
    // for subsequent boxes. The diagnostic never creates a tree node.
    const auto pivots = (report.pivot_limit - report.pivots) / (paired ? 2 : 1);
    const auto restores = carry.restores, cost = carry.work;
    const auto start = work.used;
    const bool ok = repack_hybrid(lp, memory, work, fit, err, first ? warm : topology_weight_slate_view{},
                                  size_t(pivots), &masses, true, nullptr, &carry, bank.rows.size(), true,
                                  paired ? &pins : (first || sibling) && carry.owner ? &carry.active : nullptr);
    const auto parent_work = work.used - start;
    const bool restored = carry.restores > restores;
    if (first && restored && !projected) report.seeded = true;
    report.pivots += fit.pivots;
    report.restored += restored;
    if (report.profile_basis) {
      auto& stats = depth();
      ++stats.solves;
      stats.pivots += fit.pivots;
      stats.changes += fit.pivots != 0;
      stats.restored += restored;
      stats.cold += !restored;
    }
    if (sibling) {
      report.sibling_work += carry.work - cost;
      report.sibling_restores += restored;
      report.sibling_fallbacks += !restored;
      sibling = false;
    }
    if (projected) {
      report.growth_work += carry.work - cost;
      report.growth_restores += restored;
      report.growth_fallbacks += !restored;
      projected = false;
    }
    if (!ok) return false;
    if (!leaf(closed)) return false;
    if (paired) {
      if (!compare_previous(fit, restored, closed, parent_work, size_t(pivots), pins)) return false;
      previous = hybrid_carry{memory};
    }
    if (!closed) {
      if (!branch(fit, j, cut)) return false;
      if (report.survived) {
        if (growth) {
          carry.owner = nullptr;
          growth->carry = static_cast<hybrid_carry&&>(carry);
          growth->shadow = static_cast<buffer<size_t>&&>(shadow);
        }
        return true;
      }
      if (j != SIZE_MAX && !rank(fit, j, cut)) return false;
      // A saved split may defer both children to a later call.
      if (j == SIZE_MAX || (!saved.saving && report.nodes_limit - report.nodes < 2)) report.limited = true;
    }
    return true;
  }

  bool remember(bool fresh) noexcept {
    const bool truncated = report.checkpoint_truncated;
    const bool ok = saved.remember(plan, fresh);
    if (report.profile_basis && !truncated && report.checkpoint_truncated) ++depth().truncated;
    return ok;
  }

  bool run() noexcept {
    if (!prepare() || !saved.start() || !session.start(saved.previous, bank.columns)) return false;
    for (;;) {
      if (path.size() > report.depth) report.depth = path.size();
      bool closed{};
      size_t j = SIZE_MAX;
      uint64_t cut{};
      if (!replay(closed, j, cut)) return false;
      const auto fresh = !closed && j == SIZE_MAX;
      if (report.profile_basis && !fresh) ++depth().replayed;
      if (fresh && !solve(closed, j, cut)) return false;
      if (report.survived || report.limited) return true;
      if (!closed) {
        if (!plan.nodes.push({j, cut}, err) || !remember(fresh)) return false;
        if (fresh && report.reuse_basis && report.nodes + 1 < report.nodes_limit &&
            report.pivots < report.pivot_limit) {
          const auto before = work.used;
          const bool ok = snapshot();
          report.sibling_work += work.used - before;
          if (!ok) return false;
        }
        if (!path.push({j, cut, box[j], false}, err) || !bounds(j, {box[j].low, cut}))
          return false;
        continue;
      }
      if (!remember(fresh)) return false;
      while (!path.empty()) {
        auto& step = path[path.size() - 1];
        if (!step.right) {
          step.right = true;
          if (!bounds(step.column, {step.cut + 1, step.previous.high})) return false;
          const auto d = path.size() - 1, i = d % slots;
          if (report.reuse_basis && pending[i] == d) {
            if (report.paired_basis) previous = static_cast<hybrid_carry&&>(carry);
            carry = static_cast<hybrid_carry&&>(parents[i]);
            pending[i] = SIZE_MAX;
            sibling = true;
          }
          break;
        }
        if (!bounds(step.column, step.previous)) return false;
        path.pop();
      }
      if (path.empty()) {
        if (saved.offset && saved.offset != report.prior_size) saved.discard();
        report.proved = true;
        report.lower = bank.base + budget + 1;
        return work.take(0);
      }
    }
  }
};

struct output {
  buffer<uint8_t>& bytes;
  topology_bound_meter& work;
  error& err;
  static bool append(void* context, string_view value) noexcept {
    auto& self = *static_cast<output*>(context);
    auto& dst = self.bytes;
    if (value.size() > SIZE_MAX - dst.size())
      return fail(self.err, errc::overflow, 0, "split receipt size overflows");
    const auto offset = dst.size(), end = offset + value.size();
    if (end > dst.capacity()) {
      const auto next = dst.capacity() <= SIZE_MAX / 2 ? dst.capacity() * 2 : end;
      if (!self.work.take(offset) || !dst.reserve(next > end ? next : end, self.err)) return false;
    }
    if (!dst.resize(end, self.err)) return false;
    __builtin_memcpy(dst.data() + offset, value.data(), value.size());
    return true;
  }
};

bool tagged(const buffer<uint8_t>& bytes, uint8_t flag) noexcept {
  if (bytes.size() < history::header_size + 2 || bytes.size() > history::limit ||
      (__builtin_memcmp(bytes.data(), "L3BOX002", 8) &&
       __builtin_memcmp(bytes.data(), "L3BOX003", 8)))
    return false;
  const auto tags = bytes[history::flags];
  return history::valid_tags(tags) && (tags & flag);
}

} // namespace

bool saturated_branch_checkpoint(const buffer<uint8_t>& bytes) noexcept {
  return tagged(bytes, history::saturated);
}

bool compact_branch_checkpoint(const buffer<uint8_t>& bytes) noexcept {
  return tagged(bytes, history::compact_bank);
}

bool branch_boxes(const hybrid_bank& bank, topology_weight_slate_view warm, uint64_t target,
                  memory_budget& memory, topology_bound_meter& work, split_plan& plan, branch_report& report,
                  error& err, size_t primitives) noexcept {
  const auto nodes = report.nodes_limit, pivots = report.pivot_limit, cap = report.work_limit;
  // Support resuming directly from this report's preceding checkpoint.
  branch_report fresh{memory};
  fresh.nodes_limit = nodes;
  fresh.pivot_limit = pivots;
  fresh.work_limit = cap;
  fresh.checkpoint_limit = report.checkpoint_limit;
  fresh.checkpoint_tail = report.checkpoint_tail;
  fresh.prefix_compact = report.prefix_compact;
  fresh.compact = report.compact;
  fresh.revalidate = report.revalidate;
  fresh.profile_basis = report.profile_basis || report.reuse_basis || report.reuse_growth || report.paired_basis;
  fresh.reuse_basis = report.reuse_basis || report.paired_basis;
  fresh.paired_basis = report.paired_basis;
  fresh.reuse_growth = report.reuse_growth;
  auto* growth = report.reuse_growth ? report.basis : nullptr;
  fresh.cache_leaves = report.cache_leaves;
  auto* cache = report.compact && report.revalidate && report.cache_leaves && report.save_checkpoint
                    ? report.leaf_cache
                    : nullptr;
  fresh.deadline_ns = report.deadline_ns;
  const auto* seed = report.seed;
  fresh.save_checkpoint = report.save_checkpoint;
  buffer<uint8_t> previous{memory, true};
  const auto* prior = report.prior;
  const auto prior_size = report.prior_size;
  const auto* mapping = report.revalidation_rows;
  const auto mapping_size = report.revalidation_count;
  if (prior) {
    // Keep even an interior view alive through validation.
    if (prior == report.checkpoint.data() && prior_size > report.checkpoint.size()) fresh.ignored_history = 1;
    previous = static_cast<buffer<uint8_t>&&>(report.checkpoint);
  }
  report = static_cast<branch_report&&>(fresh);
  plan = split_plan{memory};
  if (!work.take(0)) return false;
  if (!nodes || !pivots || !cap || bank.rows.empty() || target < bank.base || target == UINT64_MAX ||
      target - bank.base > 10000000 || pivots > SIZE_MAX) {
    report.limited = true;
    return true;
  }
  auto local = allowance(work, report);
  error reason{};
  report.prior = prior;
  report.prior_size = report.ignored_history ? 0 : prior_size;
  report.revalidation_rows = mapping;
  report.revalidation_count = mapping_size;
  report.seed = seed;
  if (primitives == SIZE_MAX) primitives = bank.rows.size();
  branch_leaf_session session{cache, local, report};
  const auto ok =
      local.take(0) &&
      boxes{bank, warm, target - bank.base, memory, local, plan, report, reason, primitives, session,
            growth}.run() &&
      session.finish() && local.take(0);
  report.seed = nullptr;
  report.prior = nullptr;
  report.prior_size = 0;
  report.revalidation_rows = nullptr;
  report.revalidation_count = 0;
  // A more advanced compressed prefix can be much smaller than its
  // predecessor. With intact history a fresh LP means all prior records
  // have replayed. Otherwise keep the original unless validation failed.
  if (report.save_checkpoint && prior_size && !report.ignored_history && (report.limited || !ok) &&
      !report.checkpoint_advanced &&
      (!report.nodes || report.checkpoint_nodes < report.reused_leaves + report.reused_splits)) {
    if (previous.data() == prior && previous.size() == prior_size)
      report.checkpoint = static_cast<buffer<uint8_t>&&>(previous);
    else
      report.checkpoint = buffer<uint8_t>{memory, true};
  }
  report.work = local.used - work.used;
  work.used = local.used;
  work.next_clock_check = local.next_clock_check;
  if (!ok) {
    plan = split_plan{memory};
    report.proved = false;
    report.survived = false;
    report.survivor.clear();
    report.lower = 0;
    if (local.stop != topology_bound_stop::none) {
      if (!private_stop(work, local, report)) {
        work.stop = local.stop;
        return false;
      }
      if (!work.take(0)) return false;
    } else if (reason.code != errc::resource_limit && reason.code != errc::overflow) {
      err = reason;
      return false;
    }
    report.limited = true;
  }
  if (!report.proved) plan = split_plan{memory};
  return true;
}

bool branch_hybrid(const frame& proof, const claim& old, const wide_recipe& recipe, const hybrid_bank& bank,
                   uint64_t target, memory_budget& memory, topology_bound_meter& work, branch_report& report,
                   error& err) noexcept {
  split_plan plan{memory};
  if (!branch_boxes(bank, {recipe.selection.data(), recipe.selection.size()}, target, memory, work, plan,
                    report, err, recipe.primitives.size()))
    return false;
  if (!report.proved) return true;
  hybrid_packing endpoint{memory};
  endpoint.numerator = report.lower;
  endpoint.denominator = 1;
  // Compaction, dependency remapping, and emission share the branch
  // allowance. If they cannot finish, the earlier packing stays usable.
  auto local = allowance(work, report);
  error reason{};
  output dst{report.candidate, local, reason};
  const auto ok = local.take(0) &&
                  write_widened({&dst, output::append}, proof, old, recipe, endpoint, 0, 0, memory, local,
                                reason, &plan) &&
                  local.take(0);
  if (ok) report.checkpoint = buffer<uint8_t>{memory, true};
  report.work += local.used - work.used;
  work.used = local.used;
  work.next_clock_check = local.next_clock_check;
  if (!ok) {
    report.proved = false;
    report.lower = 0;
    report.candidate = buffer<uint8_t>{memory, true};
    if (private_stop(work, local, report) ||
        (local.stop == topology_bound_stop::none && reason.code == errc::resource_limit)) {
      report.limited = true;
      return work.take(0);
    }
    work.stop = local.stop;
    err = reason;
  }
  return ok;
}
} // namespace matsen::larch3::topology_receipt_detail
