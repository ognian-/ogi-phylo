#include "topology_certify_discovery_state.hpp"
#include "topology_certify_bank_pin.hpp"
#include "topology_certify_paid.hpp"
#include "topology_certify_verify_internal.hpp"

#include <fcntl.h>
#include <ogi/c_string_build.hpp>
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/io/read_fd.hpp>
#include <sys/syscall.h>
#include <unistd.h>

namespace matsen::larch3::topology_receipt_detail {
namespace {

// Private L3DISC01 wire format. Every length and ordinal is an unsigned
// little-endian 64-bit value. Prices use binary64 bits, point coordinates
// use 32 bits and the active mask and optional branch log are byte streams.
// L3DISC02 adds five advisory counters after the log, before the digest.
// Ordinary searches continue to write the original format.
constexpr uint8_t magic[]{'L', '3', 'D', 'I', 'S', 'C', '0', '1'};
constexpr uint8_t temporal_magic[]{'L', '3', 'D', 'I', 'S', 'C', '0', '2'};
static_assert(sizeof(temporal_magic) == sizeof(magic));
constexpr size_t limit = discovery_byte_limit, branch_limit = 32U << 20;
constexpr size_t digest_size = 32, header_size = sizeof(magic) + 3 * digest_size + (5 + 7 + 12) * 8;

void put(uint8_t*& p, uint64_t value, unsigned width = 8) noexcept {
  for (unsigned j = 0; j < width; ++j)
    *p++ = uint8_t(value >> (8 * j));
}

uint64_t get(const uint8_t*& p, unsigned width = 8) noexcept {
  uint64_t result{};
  for (unsigned j = 0; j < width; ++j)
    result |= uint64_t(*p++) << (8 * j);
  return result;
}

bool reject(error& err) noexcept {
  return fail(err, errc::malformed, 0, "invalid or incompatible discovery state");
}

// The same size calculation guards writer and reader, including every
// allocation on the read path. Terms and cuts own flat, disjoint slices.
// Offsets are rebuilt from lengths, never accepted from the input.
struct extent {
  uint64_t np{}, nl{}, nc{}, ni{}, ns{}, keep{}, keys{}, history{}, cursor{}, points{}, full{}, branch{};
  bool bytes(uint64_t sites, uint64_t columns, size_t& n, bool temporal, bool* oversize = nullptr) const noexcept {
    if (!sites || sites > columns || !np || np > limit || nc > limit || ns > np + nc ||
        (keep && keep != np + nc) || keys > hybrid_carry::max_active || keys > columns || keys > np + nc ||
        history > spread_bank::capacity || history % 2 || cursor >= spread_bank::capacity || cursor % 2 ||
        (history < spread_bank::capacity && cursor != history) || points > 64 || full > 1 ||
        (!points && full) || branch > branch_limit)
      return false;
    n = header_size + digest_size;
    const auto add = [&](uint64_t count, size_t width) noexcept {
      if (count > (limit - n) / width) {
        if (oversize) *oversize = true;
        return false;
      }
      n += size_t(count) * width;
      return true;
    };
    return add(np, 24) && add(nl, 16) && add(nc, 16) && add(ni, 16) && add(ns, 24) && add(keep, 1) &&
           add(keys, 16) && (!history || add(sites, 8 * history)) &&
           (!points || add(full ? columns : sites, 4 * points)) && add(branch, 1) &&
           (!temporal || add(5, 8));
  }
};

bool valid(const temporal_memory& t) noexcept {
  return t.point_live <= 1 && (t.point_live || !t.point_age);
}

bool valid(const discovery_progress& d) noexcept {
  return d.pass <= UINT32_MAX && d.stale <= UINT32_MAX && d.growth_scans <= UINT32_MAX &&
         d.exchange_scans <= UINT32_MAX && d.growth_kept <= UINT32_MAX && (!d.pack_n || d.pack_d) &&
         valid(d.temporal);
}

bool read_file(const char* path, buffer<uint8_t>& bytes, topology_bound_meter& work, error& err) noexcept {
  ogi::io::owned_readonly_file file;
  ogi::io::readonly_file_status s{};
  if (!work.take())
    return false;
  if (!path || !*path || file.open_readonly(path, true) || file.inspect(s) || !s.regular || s.negative_size)
    return fail(err, errc::io, 0, "discovery checkpoint unavailable");
  if (s.bytes < header_size + digest_size || s.bytes > limit)
    return reject(err);
  if (!work.take(3 * s.bytes) || !bytes.resize(s.bytes, err))
    return false;
  for (size_t pos = 0; pos < bytes.size();) {
    if (!work.take(0))
      return false;
    const auto left = bytes.size() - pos;
    auto r = ogi::io::read_fd_some(file.descriptor(), {bytes.data() + pos, left < 16384 ? left : 16384});
    if (r.error_number || !r.bytes_read)
      return fail(err, errc::io, pos, "short discovery checkpoint");
    pos += r.bytes_read;
  }
  if (file.finish())
    return fail(err, errc::io, 0, "cannot close discovery checkpoint");
  const auto n = bytes.size() - digest_size;
  ogi::sha256_digest actual{};
  return (ogi::sha256({bytes.data(), n}, actual) &&
          !__builtin_memcmp(bytes.data() + n, actual.bytes, digest_size) &&
          (!__builtin_memcmp(bytes.data(), magic, sizeof(magic)) ||
           !__builtin_memcmp(bytes.data(), temporal_magic, sizeof(temporal_magic)))) ||
         reject(err);
}

bool publish(const char* path, const buffer<uint8_t>& bytes, topology_bound_meter& work,
             error& err) noexcept {
  char tmp[4096];
  const ogi::string_view parts[]{path, ".XXXXXX"};
  uint8_t scratch[16384];
  ogi::io::prepared_output file{};
  if (!work.take(bytes.size()))
    return false;
  if (!ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) || file.create_temporary(path, tmp) ||
      file.bind_buffer({scratch, sizeof(scratch)}))
    return fail(err, errc::io, 0, "cannot stage discovery checkpoint");
  for (size_t i = 0; i < bytes.size();) {
    if (!work.take(0))
      return false;
    const auto left = bytes.size() - i, n = left < sizeof(scratch) ? left : sizeof(scratch);
    if (file.raw({bytes.data() + i, n}))
      return fail(err, errc::io, i, "cannot write discovery checkpoint");
    i += n;
  }
  if (file.finish())
    return fail(err, errc::io, 0, "cannot close discovery checkpoint");
  // Only for the private staging directory. A failed or interrupted copy
  // leaves the last completed turn available for publication by its owner.
  if (!work.take(0))
    return false;
  return !::syscall(SYS_renameat2, AT_FDCWD, tmp, AT_FDCWD, path, 0) ||
         fail(err, errc::io, 0, "cannot publish discovery checkpoint");
}

} // namespace

// Convert a process-local basis into the two independent sorted lists
// accepted by repack_hybrid. Remove *the column of the slack*, not the
// column currently occupying its basis slot. The next solver still checks
// tightness and independence and can decline an ill-conditioned restart.
bool discovery_keys(const hybrid_bank& bank, const hybrid_carry& carry, size_t primitives,
               buffer<hybrid_basis_index>& out, memory_budget& memory, topology_bound_meter& work,
               error& err) noexcept {
  if (carry.owner != &bank || carry.active.empty() || carry.rows != bank.rows.size() ||
      carry.columns != bank.columns || carry.primitives != primitives)
    return true;
  if (carry.active.size() > hybrid_carry::max_active)
    return reject(err);
  buffer<uint8_t> rows{memory, true}, cols{memory, true};
  if (!work.take(carry.rows) || !work.take(carry.columns) || !work.take(2 * carry.active.size()) ||
      !rows.resize(carry.rows, err) || !cols.resize(carry.columns, err))
    return false;
  for (const auto& k : carry.active) {
    if (k.column >= carry.columns || cols[k.column])
      return reject(err);
    cols[k.column] = 1;
  }
  size_t count{};
  for (const auto& k : carry.active) {
    if (k.row < carry.rows) {
      if (rows[k.row])
        return reject(err);
      rows[k.row] = 1;
      ++count;
    } else {
      const auto slack = k.row - carry.rows;
      if (slack >= carry.columns || !cols[slack])
        return reject(err);
      cols[slack] = 0;
    }
  }
  if (!work.take(carry.rows) || !work.take(carry.columns) || !out.resize(count, err))
    return false;
  size_t a{}, b{};
  for (size_t i = 0; i < rows.size(); ++i)
    if (rows[i])
      out[a++].row = i;
  for (size_t i = 0; i < cols.size(); ++i)
    if (cols[i])
      out[b++].column = i;
  return true;
}

static bool write_discovery(const char* path, const claim& old, const wide_recipe& rows,
                            const hybrid_bank& bank, const bank_prefix& view,
                            const buffer<hybrid_basis_index>& keys, const buffer<uint8_t>& keep,
                            const spread_bank& history, const counter_points& points,
                            const buffer<uint8_t>* branch, const discovery_progress& d,
                            memory_budget& memory, topology_bound_meter& work, error& err,
                            size_t weight_count, bool* oversize) noexcept {
  extent z{rows.primitives.size(),
           0,
           rows.cuts.size(),
           0,
           rows.selection.size(),
           keep.size(),
           keys.size(),
           history.count,
           history.cursor,
           points.count,
           points.count && points.full,
           branch ? branch->size() : 0};
  if (!work.take(z.np) || !work.take(z.nc))
    return false;
  for (const auto& x : rows.primitives) {
    if (x.first > rows.labels.size() || x.count > rows.labels.size() - x.first || x.count > limit - z.nl)
      return reject(err);
    z.nl += x.count;
  }
  for (const auto& x : rows.cuts) {
    if (x.first > rows.inputs.size() || x.count > rows.inputs.size() - x.first || x.count > limit - z.ni)
      return reject(err);
    z.ni += x.count;
  }
  size_t n{};
  const auto& t = d.temporal;
  const bool temporal = t.prior_repair_work || t.prior_repairs || t.point_live || t.prior_point_age;
  if (view.rows != z.np + z.nc ||
      (z.history && (history.sites != bank.sites || history.points.size() < z.history * bank.sites)) ||
      (z.points && (points.sites != bank.sites || points.stride != (z.full ? bank.columns : bank.sites) ||
                    points.coordinates.size() != z.points * points.stride)))
    return reject(err);
  if (!z.bytes(bank.sites, bank.columns, n, temporal, oversize))
    return (oversize && *oversize) || reject(err);
  buffer<uint8_t> bytes{memory, true};
  ogi::sha256_digest bank_hash{};
  if (!work.take(2 * n) || !bytes.resize(n, err) || !bank_pin(bank, bank_hash, work, err, &view))
    return false;
  auto* p = bytes.data();
  const auto copy = [&](const uint8_t* src, size_t size) noexcept {
    if (size)
      __builtin_memcpy(p, src, size);
    p += size;
  };
  copy(temporal ? temporal_magic : magic, sizeof(magic));
  copy(old.observation.bytes, digest_size);
  copy(old.reference.bytes, digest_size);
  copy(bank_hash.bytes, digest_size);
  const uint64_t head[]{old.leaves,    bank.sites,     bank.columns,
                        bank.base,     weight_count,   d.pass,
                        d.stale,       d.growth_scans, d.exchange_scans,
                        d.growth_kept, d.pack_n,       d.pack_d,
                        z.np,          z.nl,           z.nc,
                        z.ni,          z.ns,           z.keep,
                        z.keys,        z.history,      z.cursor,
                        z.points,      z.full,         z.branch};
  static_assert(sizeof(head) + sizeof(magic) + 3 * digest_size == header_size);
  for (auto v : head)
    put(p, v);
  for (const auto& x : rows.primitives) {
    put(p, uint64_t(x.kind));
    put(p, x.index);
    put(p, x.count);
    for (size_t j = 0; j < x.count; ++j) {
      const auto a = rows.labels[x.first + j];
      put(p, a.block);
      put(p, a.tip);
    }
  }
  for (const auto& x : rows.cuts) {
    put(p, x.divisor);
    put(p, x.count);
    for (size_t j = 0; j < x.count; ++j) {
      const auto a = rows.inputs[x.first + j];
      put(p, a.row);
      put(p, a.multiplier);
    }
  }
  for (const auto& x : rows.selection) {
    put(p, x.row);
    put(p, x.weight.numerator);
    put(p, x.weight.denominator);
  }
  copy(keep.data(), keep.size());
  for (const auto& k : keys) {
    put(p, k.row);
    put(p, k.column);
  }
  for (size_t i = 0; i < z.history * bank.sites; ++i)
    put(p, __builtin_bit_cast(uint64_t, history.points[i]));
  if (z.points)
    for (auto x : points.coordinates)
      put(p, x, 4);
  if (branch)
    copy(branch->data(), branch->size());
  if (temporal) {
    put(p, t.prior_repair_work);
    put(p, t.prior_repairs);
    put(p, t.point_age);
    put(p, t.prior_point_age);
    put(p, t.point_live);
  }
  ogi::sha256_digest digest{};
  if (p != bytes.data() + n - digest_size || !work.take(0) ||
      !ogi::sha256({bytes.data(), n - digest_size}, digest))
    return false;
  copy(digest.bytes, digest_size);
  return publish(path, bytes, work, err);
}

bool save_discovery(const char* path, const claim& old, const wide_recipe& rows, const hybrid_bank& bank,
                    const hybrid_carry& carry, const buffer<uint8_t>& keep, const spread_bank& history,
                    const counter_points& points, const buffer<uint8_t>* branch, const discovery_progress& d,
                    memory_budget& memory, topology_bound_meter& work, error& err,
                    size_t weight_count, bool* oversize) noexcept {
  if (oversize) *oversize = false;
  if (!path || !*path || !old.identity || old.sites != bank.sites || old.base != bank.base || !valid(d))
    return reject(err);
  buffer<hybrid_basis_index> keys{memory, true};
  if (!discovery_keys(bank, carry, rows.primitives.size(), keys, memory, work, err))
    return false;
  const bank_prefix view{bank.rows.size(), bank.columns, rows.primitives.size(), 0};
  return write_discovery(path, old, rows, bank, view, keys, keep, history, points, branch, d,
                         memory, work, err, weight_count, oversize);
}

bool save_active_discovery(const char* path, const claim& old, const wide_recipe& rows,
                           const hybrid_bank& bank, const hybrid_carry& carry, const buffer<uint8_t>& keep,
                           const spread_bank& history, const counter_points& points, const discovery_progress& d,
                           memory_budget& memory, topology_bound_meter& work, error& err,
                           size_t weight_count, size_t& saved_rows) noexcept {
  const size_t total = bank.rows.size();
  if (!path || !*path || !old.identity || old.sites != bank.sites || old.base != bank.base || !valid(d) ||
      keep.size() != total || rows.primitives.size() > total || rows.cuts.size() != total - rows.primitives.size())
    return reject(err);
  hybrid_packing checked{memory};
  if (!check_hybrid_packing(bank, {rows.selection.data(), rows.selection.size()}, memory, work, checked, err))
    return false;
  if (checked.numerator != d.pack_n || checked.denominator != d.pack_d) return reject(err);

  // Named basis rows can have zero payment. Preserve their original
  // active bits separately from the additional dependency closure.
  buffer<hybrid_basis_index> keys{memory, true};
  buffer<uint8_t> extra{memory, true}, active{memory, true};
  if (!discovery_keys(bank, carry, rows.primitives.size(), keys, memory, work, err) ||
      !work.take(total) || !extra.resize(total, err) || !work.take(keys.size())) return false;
  for (size_t i = 0; i < total; ++i) {
    if (keep[i] > 1) return reject(err);
    extra[i] = keep[i];
  }
  for (auto k : keys) extra[k.row] = 1;
  wide_recipe compact{memory};
  buffer<size_t> map{memory, true}, selected{memory, true};
  if (!retained_closure(rows, weight_count, extra, memory, work, compact, map, err)) return false;

  // The pin traverses the original checked matrix in retained order.
  // Restart must reconstruct exactly these rows from the remapped recipe.
  const size_t count = compact.primitives.size() + compact.cuts.size();
  if (!work.take(total) || !work.take(count) || !work.take(keys.size()) ||
      !selected.resize(count, err) || !active.resize(count, err)) return false;
  for (size_t i = 0; i < total; ++i) if (map[i]) {
    selected[map[i] - 1] = i;
    active[map[i] - 1] = keep[i];
  }
  for (auto& k : keys) k.row = map[k.row] - 1;
  const bank_prefix view{count, bank.columns, compact.primitives.size(), 0, selected.data()};
  if (!write_discovery(path, old, compact, bank, view, keys, active, history, points, nullptr, d,
                       memory, work, err, weight_count, nullptr)) return false;
  saved_rows = count;
  return true;
}

static bool read_discovery(const char* path, const claim& old, topology_bound_input input,
                    const topology_structure_bank& structure, const topology_weighted_bank& weights,
                    discovery_state& out, memory_budget& memory, topology_bound_meter& work,
                    error& err, const char* retain_path, bool keep_rounded_basis, wide_recipe* menu,
                    bool prefer_fast_restore = false) noexcept {
  buffer<uint8_t> bytes{memory, true};
  if (!read_file(path, bytes, work, err))
    return false;
  const bool temporal = !__builtin_memcmp(bytes.data(), temporal_magic, sizeof(temporal_magic));
  const uint8_t* p = bytes.data() + sizeof(magic);
  if (!old.identity || old.sites != input.sites || old.leaves != input.leaves ||
      __builtin_memcmp(p, old.observation.bytes, digest_size) ||
      __builtin_memcmp(p + digest_size, old.reference.bytes, digest_size))
    return reject(err);
  ogi::sha256_digest expected{};
  __builtin_memcpy(expected.bytes, p + 2 * digest_size, digest_size);
  p += 3 * digest_size;
  const auto leaves = get(p), sites = get(p), columns = get(p), base = get(p), weight_count = get(p);
  discovery_state s{memory};
  s.progress = {get(p), get(p), get(p), get(p), get(p), get(p), get(p)};
  const extent z{get(p), get(p), get(p), get(p), get(p), get(p),
                 get(p), get(p), get(p), get(p), get(p), get(p)};
  size_t n{};
  if (p != bytes.data() + header_size || leaves != old.leaves || sites != old.sites || base != old.base ||
      weight_count > weights.rows.size() || !valid(s.progress) || !z.bytes(sites, columns, n, temporal) ||
      n != bytes.size())
    return reject(err);
  auto& r = s.rows;
  if (!r.primitives.resize(z.np, err) || !r.labels.resize(z.nl, err) || !r.cuts.resize(z.nc, err) ||
      !r.inputs.resize(z.ni, err) || !r.selection.resize(z.ns, err) || !s.keep.resize(z.keep, err) ||
      !s.binding.resize(z.keys, err) || !s.branch.resize(z.branch, err))
    return false;

  size_t used{};
  for (size_t i = 0; i < r.primitives.size(); ++i) {
    if (!(i % 1024) && !work.take(0))
      return false;
    const auto kind = get(p), index = get(p), count = get(p);
    if (kind > uint64_t(hybrid_kind::paths) || count > z.nl - used)
      return reject(err);
    auto& x = r.primitives[i];
    // Unlabelled premises (e.g. a bridge following a projection in a
    // proof-only restart) require a canonical zero offset even mid-bank.
    x = {hybrid_kind(kind), index, count ? used : 0, size_t(count)};
    if (x.kind == hybrid_kind::weight && index >= weight_count)
      return reject(err);
    // Appending projections to a winning receipt increases the ordinary
    // weighted catalog. Virtual IDs in the prior search were relative to
    // the OLD catalog. The dense row builder checks both operands anew.
    const auto rebase = [&](uint64_t& id) noexcept {
      if (id < weight_count)
        return true;
      const auto ordinal = id - weight_count;
      if (ordinal >= i || !is_projection(r.primitives[ordinal].kind) ||
          !checked_add(ordinal, weights.rows.size(), id))
        return false;
      return true;
    };
    for (size_t j = 0; j < x.count; ++j) {
      auto& a = r.labels[used++];
      a = {get(p), get(p)};
      if ((x.kind == hybrid_kind::cycle || x.kind == hybrid_kind::triple) &&
          (!rebase(a.block) || !rebase(a.tip)))
        return reject(err);
    }
  }
  if (used != z.nl)
    return reject(err);
  used = 0;
  for (auto& c : r.cuts) {
    const auto divisor = get(p), count = get(p);
    if (!count || count > z.ni - used || count > z.np || divisor < 2)
      return reject(err);
    c = {used, size_t(count), divisor};
    for (size_t j = 0; j < c.count; ++j) {
      const auto row = get(p), amount = get(p);
      if (row >= z.np || !amount || amount >= divisor)
        return reject(err);
      r.inputs[used++] = {size_t(row), amount};
    }
  }
  if (used != z.ni)
    return reject(err);
  for (auto& pick : r.selection) {
    const auto row = get(p), num = get(p), den = get(p);
    if (row >= z.np + z.nc || !num || !den)
      return reject(err);
    pick = {size_t(row), {num, den}};
  }
  for (auto& bit : s.keep) {
    bit = *p++;
    if (bit > 1)
      return reject(err);
  }
  for (size_t i = 0; i < s.binding.size(); ++i) {
    const auto row = get(p), column = get(p);
    if (row >= z.np + z.nc || column >= columns ||
        (i && (row <= s.binding[i - 1].row || column <= s.binding[i - 1].column)))
      return reject(err);
    s.binding[i] = {size_t(row), size_t(column)};
  }
  if (z.history) {
    auto& h = s.history;
    h.sites = sites;
    h.cursor = z.cursor;
    h.count = z.history;
    if (!work.take(sites * (spread_bank::capacity + 1)) ||
        !h.points.resize(sites * spread_bank::capacity, err) || !h.reply.resize(sites, err))
      return false;
    for (size_t i = 0; i < sites * z.history; ++i) {
      const auto v = __builtin_bit_cast(double, get(p));
      if (!(v >= -1e-6 && v <= double(UINT32_MAX)))
        return reject(err);
      h.points[i] = v;
    }
  }
  if (z.points) {
    auto& q = s.points;
    q.count = z.points;
    q.full = z.full;
    q.stride = q.full ? columns : sites;
    q.sites = sites;
    // The dependency-closed active set can change on restart. Reprice ALL
    // point hints there, recover dormant rows, then call filter on the full
    // bank. Replaying a previous survivor mask would suppress these hits.
    q.viable = UINT64_MAX >> (64 - q.count);
    if (!q.coordinates.resize(q.stride * q.count, err))
      return false;
    for (auto& v : q.coordinates)
      v = uint32_t(get(p, 4));
  }
  if (z.branch)
    __builtin_memcpy(s.branch.data(), p, z.branch);
  p += z.branch;
  if (temporal) {
    s.progress.temporal = {get(p), get(p), get(p), get(p), get(p)};
    if (!valid(s.progress.temporal)) return reject(err);
  }
  if (p != bytes.data() + n - digest_size)
    return reject(err);
  if (!retain_path)
    bytes = buffer<uint8_t>{memory, true};

  if (menu) {
    if (!work.take(0)) return false;
    *menu = static_cast<wide_recipe&&>(r);
    return true;
  }

  // End of decoding. Neither the file checksum nor the bank pin supplies
  // evidence. Reconstruct every primitive and every cut from verified inputs.
  // A refit can inherit a large bank even with paid projections off.
  // At 4096 cuts, exact growth can copy over eight million coefficients
  // even for single-column cuts. Preserve the usual work charges on
  // smaller banks unless the caller requests the fast path.
  const bool fast_restore = prefer_fast_restore || r.cuts.size() >= 4096;
  bool grow_cuts = fast_restore && r.cuts.size() >= 16;
  auto& bank = s.bank;
  if (!work.take(0) || !build_hybrid_rows(input, structure, weights, r.primitives.data(), r.primitives.size(),
                                          r.labels.data(), r.labels.size(), memory, work, bank, err, nullptr,
                                          nullptr, r.primitives.data(), r.primitives.size(), fast_restore))
    return false;
  if (bank.sites != sites || bank.columns != columns || bank.base != base)
    return reject(err);
  // append_hybrid_cut reserves its exact output width. On long
  // restarts that can copy the entire coefficient array once per cut.
  // Leave room for another quarter of the used prefix when the next
  // cut might need a copy. Reserve no more than half of free memory,
  // including the old buffer in tracked usage. Fall back to the usual
  // exact reserve on tight budgets. The cut checker and pin are unchanged.
  for (const auto& c : r.cuts) {
    auto& cells = bank.coefficients;
    const auto n = cells.size();
    if (grow_cuts && cells.capacity() - n < bank.columns &&
        n / 4 >= bank.columns && n <= SIZE_MAX - n / 4) {
      const auto target = n + n / 4;
      if (target <= (memory.limit() - memory.current()) / (2 * sizeof(hybrid_coefficient))) {
        if (!work.take(n)) return false;
        error local{};
        if (!cells.reserve(target, local)) grow_cuts = false;
      }
    }
    if (!append_hybrid_cut(bank, r.inputs.data() + c.first, c.count, c.divisor, memory, work, err, fast_restore))
      return false;
  }
  ogi::sha256_digest actual{};
  if (!bank_pin(bank, actual, work, err))
    return false;
  if (!same_digest(actual, expected))
    return reject(err);
  if (!r.selection.empty() &&
      !check_hybrid_packing(bank, {r.selection.data(), r.selection.size()}, memory, work, s.packing, err))
    return false;
  // Rounding may have changed the binding constraints, for example on a
  // degenerate face. Keep the checked selection and try an ordinary warm fit.
  bool tight = !r.selection.empty() && r.selection.size() <= s.binding.size();
  for (const auto& k : s.binding)
    if (!tight || s.packing.prices[k.column]) {
      tight = false;
      break;
    }
  if (!tight && !keep_rounded_basis)
    s.binding.clear();
  if (!work.take(0))
    return false;
  if (retain_path && bytes.size() <= work.limit - work.used) {
    error optional{};
    s.retained = publish(retain_path, bytes, work, optional);
  }
  out = static_cast<discovery_state&&>(s);
  return true;
}

bool read_discovery_menu(const char* path, const claim& old, topology_bound_input input,
                         const topology_structure_bank& structure, const topology_weighted_bank& weights,
                         wide_recipe& menu, memory_budget& memory, topology_bound_meter& work,
                         error& err) noexcept {
  discovery_state empty{memory};
  return read_discovery(path, old, input, structure, weights, empty, memory, work, err, nullptr, false, &menu);
}

bool load_discovery(const char* path, const claim& old, topology_bound_input input,
                    const topology_structure_bank& structure, const topology_weighted_bank& weights,
                    discovery_state& out, memory_budget& memory, topology_bound_meter& work,
                    error& err, const char* retain_path, bool keep_rounded_basis, bool prefer_fast_restore) noexcept {
  return read_discovery(path, old, input, structure, weights, out, memory, work, err,
                        retain_path, keep_rounded_basis, nullptr, prefer_fast_restore);
}

} // namespace matsen::larch3::topology_receipt_detail
