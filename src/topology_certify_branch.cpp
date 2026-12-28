#include "topology_certify_branch.hpp"
#include "topology_certify_branch_basis.hpp"
#include "topology_certify_challengers.hpp"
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
  size_t first{}, left_count{}, right_count{};
  bool left_fixed{}, right_fixed{};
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

  branch_depth& depth(size_t extra = 0) noexcept {
    const auto d = path.size() + extra;
    return report.profile[d < 4 ? d : d < 8 ? 4 : d < 16 ? 5 : d < 32 ? 6 : 7];
  }

  // The LP gains bound rows only at the end. Store only active pages,
  // retaining capacity for the last partially filled page. Charge both
  // initialization and copy before touching the payload.
  bool copy_basis(hybrid_carry& dst, topology_bound_meter& meter) noexcept {
    constexpr auto page = hybrid_carry::page_rows;
    const auto p = carry.active.size(), stride = carry.stride;
    if (!p || p > stride || stride > hybrid_carry::max_active || carry.owner != &lp) return true;
    const auto rows = ((p + page - 1) / page) * page;
    const auto bytes = (rows < stride ? rows : stride) * stride * sizeof(double) +
                       p * sizeof(hybrid_basis_index);
    const auto cost = p * (2 + stride + p);
    if (cost > (meter.limit - meter.used) / 8 || bytes > (memory.limit() - memory.current()) / 8)
      return true;
    error ignored{};
    if (!meter.take(2 * p)) return false;
    if (!dst.active.resize(p, ignored)) return true;
    __builtin_memcpy(dst.active.data(), carry.active.data(), p * sizeof(hybrid_basis_index));
    for (size_t j = 0; j < p; j += page) {
      const auto n = p - j < page ? p - j : page;
      const auto capacity = stride - j < page ? stride - j : page;
      const auto& from = carry.inverse[j / page];
      if (from.size() != n * stride) return true;
      auto& to = dst.inverse[j / page];
      to = buffer<double>{memory, true};
      if (!meter.take(n * (stride + p))) return false;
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
    return true;
  }

  bool snapshot() noexcept {
    const auto d = path.size(), i = d % slots;
    if (!work.take()) return false;
    pending[i] = SIZE_MAX;
    parents[i] = hybrid_carry{memory};
    hybrid_carry dst{memory};
    if (!copy_basis(dst, work)) return false;
    if (!dst.owner) return true;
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
  // compressed columns can make this optimistic. Any predicted fixing
  // still needs exact independent closure in the original matrix.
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
    // At a fractional optimum both children often have positive first
    // steps, but only a step that beats the remaining gap can save a
    // child solve. Compute this estimate once for all candidates. Nothing
    // inferred from the floating point gap enters a proof.
    auto& stats = report.experiments.fixing;
    const auto cap = report.work_limit / 32;
    const bool price = report.propagate && !report.resolve_children && stats.work < cap &&
        cap - stats.work > bank.sites && (work.limit - work.used) / 12 > bank.sites + bank.columns;
    double gap{};
    if (price) {
      if (!work.take(bank.sites)) return false;
      stats.work += bank.sites;
      gap = double(budget) - (fit.dual[bank.sites] - double(penalty * budget));
      for (size_t i = 0; i < bank.sites; ++i) gap -= fit.dual[i];
    }
    double best = 1e-9, left_step{}, right_step{};
    unsigned best_priority{};
    size_t selected = SIZE_MAX;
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
      const auto a = left * (part - excess), b = right * (1 - part);
      const auto pay_left = price && a > gap + 1e-7;
      const auto pay_right = price && b > gap + 1e-7;
      // Ordinary branching favors immediate exclusions. Strong branching
      // already evaluates closure with fresh child fits. Preserve its
      // balanced left-first shortlist and reuse payments on that choice.
      const auto priority = report.strong ? 0u : unsigned(pay_left) + unsigned(pay_right);
      const double score = (a < b ? a : b) + (priority && b > a ? b : a) * 0.1;
      if (priority > best_priority || (priority == best_priority && score > best)) {
        best = score;
        best_priority = priority;
        column = index;
        cut = k;
        selected = j;
        left_step = pay_left ? left : 0;
        right_step = pay_right ? right : 0;
      }
    }
    if (!left_step && !right_step) return true;
    return price_split(selected, t, column, cut, left_step, right_step);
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

  struct child_trial {
    buffer<hybrid_multiplier> witness;
    double charge{};
    bool complete{}, fixed{};
    explicit child_trial(memory_budget& m) noexcept : witness{m, true} {}
  };
  struct split_trial {
    child_trial left, right;
    explicit split_trial(memory_budget& m) noexcept : left{m}, right{m} {}
    unsigned closed() const noexcept {
      return unsigned(!left.witness.empty()) + unsigned(!right.witness.empty());
    }
    double score() const noexcept {
      // Maximize the weaker measured bound, then prefer progress on
      // the left child which comes first in the preorder checkpoint.
      const double lo = left.charge < right.charge ? left.charge : right.charge;
      return lo + 0.05 * left.charge;
    }
  };
  split_trial chosen{memory};
  buffer<hybrid_multiplier> retained{memory, true};
  fixing_path fixes{memory};
  bool forced{};

  // The optimal dual often has zero residual on a fractional variable.
  // Move its payments to the first ratio breakpoint for a proposed
  // child, then remove the artificial rows. The resulting signed
  // reduced costs can already force the other child without an LP solve.
  bool price_split(size_t position, size_t t, size_t j, uint64_t cut,
                   double left, double right) noexcept {
    auto& stats = report.experiments.fixing;
    const auto cap = report.work_limit / 32;
    if (stats.work >= cap) return true;
    auto grant = (work.limit - work.used) / 12;
    if (grant > cap - stats.work) grant = cap - stats.work;
    if (grant < bank.sites + bank.columns) return true;
    auto local = work;
    local.limit = local.used + grant;
    error ignored{};
    const auto try_side = [&](bool low, double step, child_trial& dst) noexcept {
      ++stats.priced;
      buffer<double> raw{memory, true};
      if (!local.take(bank.rows.size()) || !raw.resize(bank.rows.size(), ignored)) return false;
      if (!local.take(carry.active.size())) return false;
      for (size_t i = 0; i < carry.active.size(); ++i) {
        const auto row = carry.active[i].row;
        if (row >= bank.rows.size()) continue;
        const auto& r = bank.rows[row];
        if (!local.take(r.count)) return false;
        double scale{};
        for (size_t k = 0; k < r.count; ++k) {
          const auto v = __builtin_fabs(double(bank.coefficients[r.first + k].value));
          if (v > scale) scale = v;
        }
        constexpr auto page = hybrid_carry::page_rows;
        const auto* z = carry.inverse[i / page].data() + (i % page) * carry.stride;
        const auto direction = low ? z[t] / penalty - z[position] : z[position];
        if (scale > 0) raw[row] = masses[row] - direction * step / scale;
      }
      buffer<hybrid_multiplier> witness{memory, true};
      if (!payments(raw, witness, local, ignored) || witness.empty()) return false;
      const auto prior = box[j];
      (low ? box[j].high : box[j].low) = low ? cut : cut + 1;
      const auto ok = exclude_hybrid_box(bank, witness.data(), witness.size(), denominator, box,
                                         budget, memory, local, ignored);
      box[j] = prior;
      if (!ok) return false;
      dst.witness = static_cast<buffer<hybrid_multiplier>&&>(witness);
      dst.charge = double(budget + 1);
      dst.complete = dst.fixed = true;
      ++stats.payments;
      return true;
    };
    if (left > 0) try_side(true, left, chosen.left);
    ignored = {};
    if (right > 0 && local.stop == topology_bound_stop::none)
      try_side(false, right, chosen.right);
    stats.work += local.used - work.used;
    work.used = local.used;
    work.next_clock_check = local.next_clock_check;
    if (local.stop == topology_bound_stop::work_limit) ++stats.limited;
    else if (local.stop != topology_bound_stop::none) { work.stop = local.stop; return false; }
    return true;
  }

  bool copy_payment(fixing_path::leaf leaf, buffer<hybrid_multiplier>& dst) noexcept {
    if (!work.take(leaf.count)) return false;
    dst.clear();
    for (size_t i = 0; i < leaf.count; ++i)
      if (!dst.push(fixes.terms[leaf.first + i], err)) return false;
    return true;
  }

  bool forced_split(size_t& j, uint64_t& cut) noexcept {
    const auto& s = fixes.steps[fixes.next++];
    j = s.column;
    cut = s.cut;
    forced = true;
    auto& discarded = s.upper ? chosen.right : chosen.left;
    discarded.fixed = true;
    if (!copy_payment(s.discarded, discarded.witness)) return false;
    if (fixes.next != fixes.count || !fixes.terminal.count) return true;
    auto& other = s.upper ? chosen.left : chosen.right;
    other.fixed = true;
    return copy_payment(fixes.terminal, other.witness);
  }

  bool fixing(const hybrid_repack& fit, bool& closed, size_t& j, uint64_t& cut) noexcept {
    // Keep an independent ceiling for optional propagation. Once a long
    // traversal has started, sample deeper nodes instead of paying for a
    // complete matrix scan at every fractional solution.
    auto& stats = report.experiments.fixing;
    if (report.nodes > 8 && report.nodes % 16) return true;
    const auto cap = report.work_limit / 32;
    if (stats.work >= cap) return true;
    auto left = (work.limit - work.used) / 12;
    if (left > cap - stats.work) left = cap - stats.work;
    if (left > 4000000) left = 4000000;
    if (left < bank.columns || left < bank.coefficients.size()) return true;
    auto local = work;
    local.limit = local.used + left;
    error ignored{};
    buffer<hybrid_range> ranges{memory, true};
    const auto root = path.empty() ? warm : topology_weight_slate_view{};
    const auto ok = fix_hybrid_box(bank, root, terms, denominator, box, budget, fit.dual.data(),
                                   report.fixing_input, memory, local, ranges, fixes, stats, ignored);
    stats.work += local.used - work.used;
    work.used = local.used;
    work.next_clock_check = local.next_clock_check;
    if (!ok) {
      fixes = fixing_path{memory};
      ++stats.limited;
      if (local.stop == topology_bound_stop::none || local.stop == topology_bound_stop::work_limit)
        return work.take(0);
      work.stop = local.stop;
      return false;
    }
    // On wide banks a long open chain adds bound rows to every later
    // LP. Reserve it for a complete refutation of this box.
    if (bank.columns > 1024 && fixes.count > 1 && !fixes.terminal.count)
      fixes = fixing_path{memory};
    if (fixes.count) return forced_split(j, cut);
    if (fixes.terminal.count) {
      if (!copy_payment(fixes.terminal, terms) || !exclude(closed)) return false;
      if (closed) { ++stats.closed; ++report.leaves; }
    }
    return true;
  }

  bool trial(child_trial& out, size_t j, hybrid_range range, size_t cap, uint64_t start) noexcept {
    auto& exp = report.experiments;
    const auto left = work.limit - work.used;
    if (left < 128) return true;
    topology_bound_meter local{left / 8};
    if (report.trial_limit != UINT64_MAX) {
      // The LP and the exact payment test use local. Installing and
      // undoing the temporary bounds each cost eight on the parent.
      const auto remaining = report.trial_limit - exp.trial_work;
      const auto used = work.used - start;
      if (used >= remaining || remaining - used <= 16) return true;
      const auto allowance = remaining - used - 16;
      if (local.limit > allowance) local.limit = allowance;
    }
    local.cancellation = work.cancellation;
    local.deadline_ns = work.deadline_ns;
    hybrid_carry copy{memory};
    hybrid_repack fit{memory};
    buffer<double> raw{memory, true};
    error reason{};
    const auto old = box[j];
    const auto prior = shadow[j];
    const bool ready = copy_basis(copy, local) && copy.owner;
    if (ready) {
      if (!bounds(j, range)) {
        work.used += local.used;
        return false;
      }
      ++report.nodes;
      ++exp.trials;
      const bool solved = repack_hybrid(lp, memory, local, fit, reason, {}, cap, &raw, true,
                                        nullptr, &copy, bank.rows.size(), true, &copy.active);
      report.pivots += fit.pivots;
      exp.trial_pivots += fit.pivots;
      report.restored += copy.restores;
      if (report.profile_basis) {
        auto& stats = depth(1);
        ++stats.solves;
        stats.pivots += fit.pivots;
        stats.restored += copy.restores;
        stats.cold += !copy.restores;
        stats.changes += fit.pivots != 0;
      }
      if (solved && payments(raw, out.witness, local, reason)) {
        // The extra penalty site's minimum payment is common to both
        // children. Its LP value is useful only for split selection.
        if (fit.available && fit.packing.denominator)
          out.charge = double(fit.packing.numerator) / double(fit.packing.denominator) -
                       double(penalty * budget);
        out.complete = true;
        if (!out.witness.empty()) {
          ++report.leaf_checks;
          const auto start = local.used;
          const bool valid = exclude_hybrid_box(bank, out.witness.data(), out.witness.size(),
                                                denominator, box, budget, memory, local, reason);
          report.leaf_check_work += local.used - start;
          if (valid) {
            ++exp.trial_closed;
            out.charge = double(budget + 1);
          } else {
            out.witness.clear();
            out.complete = local.stop == topology_bound_stop::none &&
                           (reason.code == errc::malformed || reason.code == errc::overflow);
          }
        }
      }
    }
    work.used += local.used;
    if (ready && !prior) {
      // Only a committed split may extend the live LP. A trial on a
      // fresh column appended two temporary bound rows. Keeping even
      // their inactive forms changes the simplex tie order, and can
      // change the next integer point without changing the split.
      if (!work.take(8)) return false;
      box[j] = old;
      shadow[j] = 0;
      lp.rows.pop();
      lp.rows.pop();
      lp.coefficients.pop();
      lp.coefficients.pop();
      lp.coefficients.pop();
    } else if (ready && !bounds(j, old)) return false;
    return work.take(0);
  }

  bool strong_split(const hybrid_repack& fit, size_t& column, uint64_t& cut) noexcept {
    auto& exp = report.experiments;
    const auto start = work.used;
    const auto original = column;
    const bool pooled = report.trial_limit != UINT64_MAX;
    const auto limit = pooled ? report.trial_limit : report.work_limit / 3;
    if (!fit.converged || !carry.owner || exp.trial_work >= limit ||
        (pooled && bank.columns > (limit - exp.trial_work) / 3) ||
        bank.columns > (work.limit - start) / 32 ||
        report.nodes_limit - report.nodes < 4 || report.pivot_limit - report.pivots < 4) return true;
    // Include the ordinary choice. Challenge it with at most two other
    // fractional columns, preferring sites over occurrence variables.
    size_t cols[]{column, SIZE_MAX, SIZE_MAX};
    uint64_t cuts[]{cut, 0, 0};
    double scores[]{0, 1e-8, 1e-8};
    if (!work.take(3 * bank.columns)) return false;
    for (size_t j = 0; j < bank.columns; ++j) {
      const auto x = fit.dual[mapped(j)];
      if (j == column || !(x > box[j].low && x < box[j].high)) continue;
      const auto floor = uint64_t(x);
      const auto fraction = x - double(floor);
      const auto score = (fraction < .5 ? fraction : 1 - fraction) * (j < bank.sites ? 2 : 1);
      if (score <= scores[2]) continue;
      const auto pos = score > scores[1] ? 1 : 2;
      if (pos == 1) {
        scores[2] = scores[1];
        cols[2] = cols[1];
        cuts[2] = cuts[1];
      }
      scores[pos] = score;
      cols[pos] = j;
      cuts[pos] = floor;
    }
    bool have{};
    for (unsigned i = 0; i < 3 && cols[i] != SIZE_MAX; ++i) {
      if (report.nodes_limit - report.nodes < 4 || report.pivot_limit - report.pivots < 4 ||
          exp.trial_work + (work.used - start) >= limit) break;
      const auto cap = (report.pivot_limit - report.pivots - 2) / 2;
      const auto pivots = cap < 128 ? cap : 128;
      const auto j = cols[i], k = cuts[i];
      split_trial test{memory};
      // Reuse a checked breakpoint payment on the ordinary candidate.
      // A discarded candidate has no effect on a later sibling.
      if (!i && chosen.closed()) test = static_cast<split_trial&&>(chosen);
      ++exp.candidates;
      if ((!test.left.complete && !trial(test.left, j, {box[j].low, k}, pivots, start)) ||
          (test.left.complete && !test.right.complete &&
           !trial(test.right, j, {k + 1, box[j].high}, pivots, start))) return false;
      if (!test.left.complete || !test.right.complete) {
        if (!i && test.closed()) chosen = static_cast<split_trial&&>(test);
        break;
      }
      if (!have || test.closed() > chosen.closed() ||
          (test.closed() == chosen.closed() && test.score() > chosen.score() + 1e-8)) {
        have = true;
        column = j;
        cut = k;
        chosen = static_cast<split_trial&&>(test);
        if (chosen.closed() == 2) break;
      }
    }
    exp.changed_splits += column != original;
    return true;
  }

  // Keep the selected children's original multipliers on the live path,
  // including pending right siblings. Discarding this optional buffer
  // always leaves a normal two-child split in the traversal.
  bool deposit(decision& step) noexcept {
    step.first = retained.size();
    const auto n = chosen.left.witness.size(), m = chosen.right.witness.size();
    if (!n && !m) return true;
    const auto need = step.first + n + m;
    if (need <= (8U << 20) / sizeof(hybrid_multiplier)) {
      const auto cost = n + m + (need > retained.capacity() ? step.first : 0);
      if (cost < (work.limit - work.used) / 8) {
        if (!work.take(cost)) return false;
        error ignored{};
        if (retained.reserve(need, ignored)) {
          for (auto v : chosen.left.witness) if (!retained.push(v, err)) return false;
          for (auto v : chosen.right.witness) if (!retained.push(v, err)) return false;
          step.left_count = n;
          step.right_count = m;
          step.left_fixed = chosen.left.fixed;
          step.right_fixed = chosen.right.fixed;
          if (step.left_fixed || step.right_fixed) ++report.experiments.fixing.splits;
        }
      }
    }
    chosen = split_trial{memory};
    // The following implication is useful only on the continuing side
    // of this split. If retention fails, resume the ordinary LP instead.
    if (forced && !step.left_fixed && !step.right_fixed) fixes = fixing_path{memory};
    forced = false;
    return true;
  }

  bool read_trial(bool& closed) noexcept {
    if (path.empty()) return true;
    const auto& step = path[path.size() - 1];
    const auto count = step.right ? step.right_count : step.left_count;
    if (!count) return true;
    const auto first = step.first + (step.right ? step.left_count : 0);
    if (!work.take(count)) return false;
    terms.clear();
    for (size_t i = 0; i < count; ++i)
      if (!terms.push(retained[first + i], err)) return false;
    // No LP claim or inherited box can close a child. Recheck using
    // its actual path and append all terms for independent receipt replay.
    if (!exclude(closed)) return false;
    const auto fixed = step.right ? step.right_fixed : step.left_fixed;
    if (closed) {
      if (fixed) ++report.experiments.fixing.closed;
      else ++report.experiments.retained_closed;
      ++report.leaves;
    } else if (fixed) fixes = fixing_path{memory};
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
      if (report.propagate && !report.resolve_children && !fixing(fit, closed, j, cut)) return false;
      if (closed || forced) return true;
      if (j != SIZE_MAX && !rank(fit, j, cut)) return false;
      if (chosen.closed() == 2) return true;
      if (j != SIZE_MAX && report.strong && (!report.root_only || path.empty())) {
        const auto before = work.used;
        const auto trials = report.experiments.trials;
        const auto original = j;
        const bool ok = strong_split(fit, j, cut);
        report.experiments.trial_work += work.used - before;
        if (path.empty()) {
          report.experiments.root_trials += report.experiments.trials - trials;
          report.experiments.root_overrides += ok && j != original;
        }
        // The split decision still sees all trials. In this control,
        // neither selected child may use the trial's exclusion payment.
        if (report.resolve_children) chosen = split_trial{memory};
        if (!ok) return false;
      }
      // A saved split may defer both children to a later call.
      if (j == SIZE_MAX || (!saved.saving && report.nodes_limit - report.nodes < 2 - chosen.closed()))
        report.limited = true;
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
      if (fresh && !read_trial(closed)) return false;
      if (fresh && !closed) {
        if (fixes.next < fixes.count) {
          if (!forced_split(j, cut)) return false;
        } else if (!solve(closed, j, cut)) return false;
      }
      if (report.survived || report.limited) return true;
      if (!closed) {
        if (path.empty()) {
          report.experiments.root_column = j;
          report.experiments.root_cut = cut;
        }
        if (!plan.nodes.push({j, cut}, err) || !remember(fresh)) return false;
        if (fresh && report.reuse_basis && report.nodes + 1 < report.nodes_limit &&
            report.pivots < report.pivot_limit) {
          const auto before = work.used;
          const bool ok = snapshot();
          report.sibling_work += work.used - before;
          if (!ok) return false;
        }
        decision next{j, cut, box[j], false};
        if (!deposit(next)) return false;
        if (!path.push(next, err) || !bounds(j, {box[j].low, cut}))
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
            if (step.right_count) {
              parents[i] = hybrid_carry{memory};
            } else {
              if (report.paired_basis) previous = static_cast<hybrid_carry&&>(carry);
              carry = static_cast<hybrid_carry&&>(parents[i]);
              sibling = true;
            }
            pending[i] = SIZE_MAX;
          }
          break;
        }
        if (!bounds(step.column, step.previous)) return false;
        if (!retained.resize(step.first, err)) return false;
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

bool expand_challengers(const hybrid_bank& bank, uint64_t target, counter_points& points,
                        buffer<uint32_t>& survivor, memory_budget& memory, topology_bound_meter& work,
                        branch_experiment& stats, error& err) noexcept {
  if (!work.take(0)) return false;
  if (target < bank.base || target - bank.base > 10000000 ||
      (!survivor.empty() && survivor.size() != bank.columns))
    return fail(err, errc::malformed, target, "invalid challenger extent or target");
  if (survivor.empty() && (!points.full || !points.count)) return true;
  const auto left = (work.limit - work.used) / 8;
  topology_bound_meter local{left < 200'000'000 ? left : 200'000'000};
  local.deadline_ns = work.deadline_ns;
  local.cancellation = work.cancellation;
  branch_experiment attempt{};
  challenger_detail::neighborhood query{bank, target - bank.base, memory, local, attempt};
  const bool complete = query.search(points, survivor);
  work.used += local.used;
  stats.neighborhood_work += local.used;
  stats.neighbor_attempts += attempt.neighbor_attempts;
  if (!work.take(0)) return false;
  if (query.invalid_primary)
    return fail(err, errc::malformed, target, "branch challenger did not survive the full bank");
  if (query.pool.count && (complete || !survivor.empty() || !points.viable)) {
    points = static_cast<counter_points&&>(query.pool);
    stats.neighbors += attempt.neighbors;
    stats.repaired += attempt.repaired;
    survivor.clear();
  } else if (!survivor.empty()) {
    // The branch controller already checked this full-bank point.
    // Failure of optional exploration cannot suppress its admission.
    points = counter_points{memory};
    points.full = true;
    points.count = points.viable = 1;
    points.sites = bank.sites;
    points.stride = bank.columns;
    points.coordinates = static_cast<buffer<uint32_t>&&>(survivor);
  }
  stats.challengers += __builtin_popcountll(points.viable);
  return true;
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
  fresh.trial_limit = report.trial_limit;
  fresh.checkpoint_limit = report.checkpoint_limit;
  fresh.checkpoint_tail = report.checkpoint_tail;
  fresh.prefix_compact = report.prefix_compact;
  fresh.compact = report.compact;
  fresh.revalidate = report.revalidate;
  fresh.profile_basis = report.profile_basis || report.reuse_basis || report.reuse_growth || report.paired_basis;
  fresh.reuse_basis = report.reuse_basis || report.paired_basis;
  fresh.paired_basis = report.paired_basis;
  fresh.strong = report.strong;
  fresh.propagate = report.propagate;
  fresh.root_only = report.root_only;
  fresh.resolve_children = report.resolve_children;
  fresh.reuse_growth = report.reuse_growth;
  auto* growth = report.reuse_growth ? report.basis : nullptr;
  fresh.cache_leaves = report.cache_leaves;
  auto* cache = report.compact && report.revalidate && report.cache_leaves && report.save_checkpoint
                    ? report.leaf_cache
                    : nullptr;
  fresh.deadline_ns = report.deadline_ns;
  const auto* seed = report.seed;
  const auto* fixing_input = report.fixing_input;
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
  report.fixing_input = fixing_input;
  if (primitives == SIZE_MAX) primitives = bank.rows.size();
  branch_leaf_session session{cache, local, report};
  const auto ok =
      local.take(0) &&
      boxes{bank, warm, target - bank.base, memory, local, plan, report, reason, primitives, session,
            growth}.run() &&
      session.finish() && local.take(0);
  report.seed = nullptr;
  report.fixing_input = nullptr;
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
                                reason, &plan, report.compact && report.save_checkpoint) &&
                  local.take(0);
  if (ok) {
    report.checkpoint = buffer<uint8_t>{memory, true};
    report.proof_leaves = plan.nodes.size() / 2 + 1;
  }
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
