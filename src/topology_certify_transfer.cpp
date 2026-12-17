#include "topology_certify_transfer.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_shape_prices.hpp"
#include "topology_certify_verify_internal.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/read_fd.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr size_t max_width = topology_projected_block::capacity;
constexpr double epsilon = 1e-8;

bool read_donor(const char* path, buffer<uint8_t>& bytes, topology_bound_meter& work, error& err) noexcept {
  ogi::io::owned_readonly_file file;
  ogi::io::readonly_file_status s{};
  if (!work.take()) return false;
  if (!path || !*path || file.open_readonly(path, true) || file.inspect(s) || !s.regular ||
      s.negative_size || !s.bytes || s.bytes > (64u << 20))
    return fail(err, errc::io, 0, "projection donor unavailable (limit 64 MiB)");
  if (!work.take(2 * s.bytes) || !bytes.resize(s.bytes, err)) return false;
  for (size_t pos = 0; pos < bytes.size();) {
    if (!work.take(0)) return false;
    const auto left = bytes.size() - pos;
    const auto r = ogi::io::read_fd_some(file.descriptor(), {bytes.data() + pos, left < 16384 ? left : 16384});
    if (r.error_number || !r.bytes_read)
      return fail(err, errc::io, pos, "short projection donor read");
    pos += r.bytes_read;
  }
  return !file.finish() || fail(err, errc::io, 0, "closing projection donor failed");
}

struct candidate {
  size_t first{}, count{}, tips{};
  uint64_t existing{}, debit{};
  unsigned priority{};
  double margin{};
};

struct exchange {
  topology_bound_input input;
  const topology_weighted_bank& target;
  const hybrid_repack& opt;
  memory_budget& memory;
  topology_bound_meter& work;
  transfer_report& report;
  error& err;
  topology_weighted_bank basis{memory};
  buffer<hybrid_label> labels{memory, true};
  buffer<candidate> menu{memory, true};
  buffer<size_t> table{memory, true};
  buffer<uint64_t> order{memory, true};

  template <class T> bool add(buffer<T>& dst, const T& item) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(item, err);
  }

  // Deduplicate exact normalized supports. Include target unit rows in the
  // index for dominance checks only. They are never introduced as proposals.
  static constexpr unsigned target_only = 4;
  bool index(const hybrid_label* key, size_t count, size_t tips, unsigned priority,
             uint64_t existing = 0) noexcept {
    if (!work.take(count + 1)) return false;
    uint64_t hash = tips;
    for (size_t j = 0; j < count; ++j)
      hash = ((hash * 1000003 + key[j].block) * 1000033) ^ key[j].tip;
    auto k = hash % table.size();
    while (table[k]) {
      if (!work.take()) return false;
      auto& c = menu[table[k] - 1];
      if (count == c.count && tips == c.tips) {
        if (!work.take(count)) return false;
        size_t j{};
        for (; j < count; ++j) {
          const auto& a = labels[c.first + j];
          if (a.block != key[j].block || a.tip != key[j].tip) break;
        }
        if (j == count) {
          if (existing > c.existing) c.existing = existing;
          if (priority < c.priority) c.priority = priority;
          return true;
        }
      }
      if (++k == table.size()) k = 0;
    }
    if (!add(menu, {labels.size(), count, tips, existing, 0, priority})) return false;
    for (size_t j = 0; j < count; ++j)
      if (!add(labels, key[j])) return false;
    table[k] = menu.size();
    return true;
  }

  bool known() noexcept {
    for (const auto& r : target.rows) {
      if (!work.take()) return false;
      if (r.count < 2 || r.count > max_width) continue;
      if (r.first > target.coordinates.size() || r.count > target.coordinates.size() - r.first ||
          !r.excess.denominator)
        return fail(err, errc::invalid_graph, r.first, "invalid target weight range");
      hybrid_label key[max_width]{};
      if (!work.take(r.count)) return false;
      size_t j{};
      for (; j < r.count; ++j) {
        const auto& a = target.coordinates[r.first + j];
        if (!a.factor.denominator || a.factor.numerator != a.factor.denominator) break;
        key[j] = {a.site, 1};
      }
      if (j == r.count && !index(key, r.count, 0, target_only, r.excess.numerator / r.excess.denominator))
        return false;
    }
    return true;
  }

  // Block ordinals have only local meaning. Even for rank or threshold
  // weights, retain just the original site set as a fresh unit projection.
  bool groups(const frame& donor, bool structural) noexcept {
    const auto root = structural ? row_kind::structure : row_kind::weight;
    const auto member = structural ? row_kind::structure_site : row_kind::weight_site;
    fields row{memory};
    hybrid_label key[max_width]{};
    uint64_t next{}, width{}, used{}, kind{};
    for (const auto& r : donor.rows) {
      if (!work.take()) return false;
      if (r.kind != root && r.kind != member) continue;
      if (!row.parse(r.payload, r.offset, work, err)) return false;
      if (r.kind == root) {
        if (width != used || !row.number(structural ? "width" : "count", width, err) ||
            !width || width > input.sites || (structural && width > max_width) ||
            (!structural && !row.number("kind", kind, err)))
          return fail(err, errc::malformed, r.offset, "invalid donor support extent");
        ++next;
        used = 0;
        ++report.supports;
        continue;
      }
      uint64_t owner{}, ordinal{}, site{};
      if (!row.number(structural ? "block" : "row", owner, err) || !row.number("ordinal", ordinal, err) ||
          !row.number("site", site, err) || !next || owner != next - 1 || ordinal != used ||
          used >= width || !site || site > input.sites)
        return fail(err, errc::malformed, r.offset, "invalid donor support coordinate");
      ++used;
      if (width < 2 || width > max_width) continue;
      if (!work.take(used)) return false;
      size_t j = used - 1;
      while (j && key[j - 1].block > site) {
        key[j] = key[j - 1];
        --j;
      }
      if (j && key[j - 1].block == site)
        return fail(err, errc::malformed, r.offset, "repeated donor coordinate");
      key[j] = {site, 1};
      if (used == width && !index(key, width, 0, structural ? 2 : kind ? 3 : 1)) return false;
    }
    return used == width || fail(err, errc::malformed, next, "incomplete donor support");
  }

  bool collect(const char* path, const claim& old) noexcept {
    buffer<uint8_t> bytes{memory, true};
    if (!read_donor(path, bytes, work, err)) return false;
    report.bytes = bytes.size();
    frame donor{memory};
    claim source{};
    if (!donor.read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, {}, memory, work, err) ||
        !source.decode(donor, err)) return false;
    if (!old.identity || !source.identity || input.sites != source.sites || input.leaves != source.leaves ||
        !same_digest(source.observation, old.observation) || !same_digest(source.reference, old.reference))
      return fail(err, errc::malformed, 0, "projection donor observation or reference mismatch");
    if (target.rows.size() > SIZE_MAX / 2 - donor.rows.size() - 1)
      return fail(err, errc::overflow, 0, "projection donor index overflow");
    const auto size = 2 * (target.rows.size() + donor.rows.size()) + 1;
    if (!work.take(size) || !table.resize(size, err) || !known()) return false;
    if (source.version >= 5) {
      wide_recipe recipe{memory};
      if (!recipe.decode(donor, memory, work, err)) return false;
      for (const auto& p : recipe.primitives) {
        if (!work.take()) return false;
        if (p.kind != hybrid_kind::shape) continue;
        ++report.supports;
        if (p.index < 4 || p.index > 7 || p.count < p.index + 2 || p.count > p.index + 64)
          return fail(err, errc::malformed, p.first, "invalid donor shape extent");
        if (!index(recipe.labels.data() + p.first, p.count, p.index, 0)) return false;
      }
    }
    return groups(donor, false) && groups(donor, true);
  }

  bool price(candidate& c) noexcept {
    const auto* key = labels.data() + c.first;
    const auto width = c.count - c.tips;
    if (!work.take(c.count)) return false;
    uint64_t tips[7]{}, sites[64]{}, baseline{};
    for (size_t j = 0; j < c.tips; ++j) {
      if (key[j].block || key[j].tip >= input.leaves || (j && tips[j - 1] >= key[j].tip))
        return fail(err, errc::malformed, j, "invalid donor tip");
      tips[j] = key[j].tip;
    }
    key += c.tips;
    double payment{};
    for (size_t j = 0; j < width; ++j) {
      const auto [site, factor] = key[j];
      if (!site || site > input.sites || (j && sites[j - 1] >= site) || !factor || factor > 65535)
        return fail(err, errc::malformed, j, "invalid donor shape coordinate");
      sites[j] = site;
      baseline += basis.singleton[site - 1];
      payment += opt.dual[site - 1] * factor;
    }
    if (!__builtin_isfinite(payment))
      return fail(err, errc::malformed, c.first, "invalid target site price");
    uint64_t debit{};
    if (!c.tips) {
      topology_counted_block computed{memory};
      uint64_t metric{};
      if (!count_topology_block(input, sites, width, memory, work, computed, err) ||
          !topology_structure_detail::metric_floor(computed, width, memory, work, metric, err))
        return false;
      const auto floor = metric > computed.lower ? metric : computed.lower;
      if (floor > baseline) debit = floor - baseline;
    } else {
      buffer<uint8_t> costs{memory, true};
      if (!shape_site_prices(input, tips, c.tips, sites, width, memory, work, costs, err)) return false;
      const auto trees = shape_count(c.tips);
      debit = UINT64_MAX;
      for (size_t t = 0; t < trees; ++t) {
        if (!work.take(width)) return false;
        uint64_t value{};
        for (size_t j = 0; j < width; ++j) value += costs[j * trees + t] * key[j].tip;
        if (value < debit) debit = value;
      }
    }
    if (debit > c.existing && debit + epsilon >= payment) {
      c.debit = debit;
      c.margin = debit - payment;
    }
    return true;
  }

  bool sort(bool priced) noexcept {
    struct context {
      exchange& self;
      bool priced;
    } ctx{*this, priced};
    const auto less = [](void* raw, uint64_t i, uint64_t j, int& cmp) noexcept {
      auto& state = *static_cast<context*>(raw);
      if (!state.self.work.take()) return false;
      const auto& a = state.self.menu[i];
      const auto& b = state.self.menu[j];
      if (state.priced && a.margin != b.margin)
        cmp = a.margin > b.margin ? -1 : 1;
      else if (a.priority != b.priority)
        cmp = a.priority < b.priority ? -1 : 1;
      else
        cmp = i < j ? -1 : int(i != j);
      return true;
    };
    const auto charge = [](void* raw, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(raw)->take();
    };
    return ogi::controlled_fallible_sort_u64(order.data(), order.size(), less, &ctx, {&work, charge});
  }

  bool issue(uint64_t cap, wide_recipe& out) noexcept {
    if (!work.take(menu.size())) return false;
    for (size_t i = 0; i < menu.size(); ++i)
      if (menu[i].priority != target_only && !add(order, uint64_t(i))) return false;
    if (!sort(false)) return false;

    // Leave room for sorting and publication. Only work-limit stops on
    // this private slice are recoverable. Discard the unfinished candidate.
    const auto limit = work.limit;
    const auto remaining = limit - work.used;
    work.limit -= order.size() < remaining / 4 / 384 ? 384 * order.size() : remaining / 4;
    size_t accepted{};
    for (const auto i : order) {
      auto& c = menu[i];
      if (!price(c)) {
        work.limit = limit;
        if (work.stop != topology_bound_stop::work_limit || err.code != errc::none) return false;
        work.stop = topology_bound_stop::none;
        report.truncated = true;
        break;
      }
      if (c.debit) order[accepted++] = i;
    }
    work.limit = limit;
    if (!work.take(0) || !order.resize(accepted, err) || !sort(true)) return false;
    for (const auto i : order) {
      if (report.proposed == cap) break;
      const auto& c = menu[i];
      const auto first = out.labels.size();
      for (size_t j = 0; j < c.count; ++j)
        if (!add(out.labels, labels[c.first + j])) return false;
      const auto kind = c.tips ? hybrid_kind::shape : hybrid_kind::connector;
      if (!add(out.primitives, {kind, c.tips ? c.tips : c.debit, first, c.count})) return false;
      ++report.proposed;
      report.shapes += c.tips != 0;
      report.violated += c.margin > epsilon;
    }
    report.skipped = report.supports - report.proposed;
    return work.take(0);
  }
};
} // namespace

bool transfer_projections(topology_bound_input input, const claim& old, const char* path,
                          const topology_weighted_bank& target, const hybrid_repack& opt, uint64_t cap,
                          memory_budget& memory, topology_bound_meter& work, wide_recipe& out,
                          transfer_report& report, error& err) noexcept {
  report = {};
  out = wide_recipe{memory};
  if (!input.sites || input.sites != old.sites || input.leaves != old.leaves || opt.dual.size() < input.sites)
    return fail(err, errc::invalid_graph, 0, "invalid projection transfer target");
  exchange transfer{input, target, opt, memory, work, report, err};
  if (initialize_topology_weighted(input, transfer.basis, memory, work, err) &&
      transfer.collect(path, old) && transfer.issue(cap, out)) return true;
  out = wide_recipe{memory};
  report = {};
  return false;
}
} // namespace matsen::larch3::topology_receipt_detail
