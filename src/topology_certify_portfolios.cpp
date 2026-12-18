#include "topology_certify_portfolios.hpp"
#include "topology_certify_bridge.hpp"
#include "topology_certify_counter.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

// Primitive ordinals are stable across appends. Cut ordinals move, so
// dereference them only on the current checked slate.
template <class Visit>
bool visit_paid(const wide_recipe& rows, topology_bound_meter& work, error& err, Visit visit) noexcept {
  const auto n = rows.primitives.size();
  for (const auto& k : rows.selection) {
    if (!work.take()) return false;
    if (!k.weight.numerator) continue;
    if (k.row < n) {
      if (!visit(k.row, false)) return false;
      continue;
    }
    if (k.row - n >= rows.cuts.size()) return fail(err, errc::invalid_graph, k.row, "unknown paid cut");
    const auto& c = rows.cuts[k.row - n];
    if (c.first > rows.inputs.size() || c.count > rows.inputs.size() - c.first)
      return fail(err, errc::invalid_graph, k.row, "invalid paid cut");
    if (!work.take(c.count)) return false;
    for (size_t j = 0; j < c.count; ++j) {
      const auto& v = rows.inputs[c.first + j];
      if (v.row >= n) return fail(err, errc::invalid_graph, v.row, "unknown cut operand");
      if (v.multiplier && !visit(v.row, true)) return false;
    }
  }
  return true;
}

bool append_shapes(wide_recipe& dst, const wide_recipe& src, topology_bound_meter& work, error& err) noexcept {
  const auto offset = dst.labels.size();
  if (src.labels.size() > SIZE_MAX - offset) return fail(err, errc::overflow, offset, "shape menu overflow");
  if (!work.take(src.labels.size()) || !work.take(src.primitives.size())) return false;
  for (auto v : src.labels)
    if (!dst.labels.push(v, err)) return false;
  for (auto p : src.primitives) {
    p.first += offset;
    if (!dst.primitives.push(p, err)) return false;
  }
  return true;
}

bool support_slot(buffer<portfolio_search::support>& table, const wide_recipe& rows, const hybrid_primitive& p,
                  portfolio_search::support*& slot, topology_bound_meter& work, error& err,
                  bool hint = false) noexcept {
  slot = nullptr;
  if (table.empty() || p.kind != hybrid_kind::shape) return true;
  if (p.index > p.count || p.first > rows.labels.size() || p.count > rows.labels.size() - p.first)
    return fail(err, errc::invalid_graph, p.first, "invalid projection support");
  const auto n = p.count - p.index;
  if (n != 2 && n != 3) return true;
  const auto* v = rows.labels.data() + p.first + p.index;
  portfolio_search::support key{v[0].block, v[1].block, n == 3 ? v[2].block : 0};
  for (size_t j = 0; j < n; ++j) {
    if (!v[j].block || (j && v[j - 1].block >= v[j].block) ||
        (v[j].tip != 1 && (v[j].tip != 2 || key.doubled)))
      return fail(err, errc::invalid_graph, p.first, "invalid projection factor");
    if (v[j].tip == 2) key.doubled = v[j].block;
  }
  auto k = (((key.a * 1000003 + key.b) * 1000033 + key.c) * 1000037 + key.doubled) % table.size();
  for (size_t j = 0; j < table.size(); ++j) {
    if (!work.take()) return false;
    auto& t = table[k];
    if (!t.a || (t.a == key.a && t.b == key.b && t.c == key.c && t.doubled == key.doubled)) {
      if (!t.a) {
        t = key;
        // Ordinary nominations precede the extra sweep, so a shared
        // vector keeps the ordinary attribution.
        t.hint = hint;
      }
      slot = &t;
      return true;
    }
    k = (k + 1) % table.size();
  }
  return fail(err, errc::invalid_graph, table.size(), "projection table full");
}
} // namespace

bool extend_portfolio(wide_recipe& dst, const wide_recipe& batch, memory_budget& memory,
                      topology_bound_meter& work, error& err) noexcept {
  const auto n = dst.primitives.size(), count = batch.primitives.size();
  if (&dst == &batch || !batch.cuts.empty() || !batch.inputs.empty() || !batch.selection.empty())
    return fail(err, errc::invalid_graph, n, "invalid portfolio extension");
  if (!count) return true;
  if (n > SIZE_MAX / 2 || count > SIZE_MAX / 2 - n || dst.cuts.size() > SIZE_MAX - n - count)
    return fail(err, errc::overflow, n, "portfolio index overflow");
  struct rollback {
    wide_recipe& dst;
    size_t rows{dst.primitives.size()}, labels{dst.labels.size()};
    bool done{};
    ~rollback() {
      if (done) return;
      error unused{};
      dst.primitives.resize(rows, unused);
      dst.labels.resize(labels, unused);
    }
  } restore{dst};

  // Match wide.cpp's ordered-label comparison. Shape and incidence rows
  // can share an index and extent, so include the primitive kind too.
  const size_t slots = 2 * (n + count);
  buffer<size_t> seen{memory, true};
  if (!work.take(slots) || !seen.resize(slots, err)) return false;
  for (size_t i = 0; i < n + count; ++i) {
    if (!work.take()) return false;
    const auto& src = i < n ? dst : batch;
    auto p = src.primitives[i < n ? i : i - n];
    if (p.kind != hybrid_kind::incidence && p.kind != hybrid_kind::shape) {
      if (i < n) continue;
      return fail(err, errc::invalid_graph, i, "unsupported portfolio primitive");
    }
    if (!p.count || p.first > src.labels.size() || p.count > src.labels.size() - p.first)
      return fail(err, errc::invalid_graph, i, "invalid portfolio extent");
    if (!work.take(p.count)) return false;
    const auto* labels = src.labels.data() + p.first;
    auto hash = p.index ^ uint64_t(p.kind);
    for (size_t j = 0; j < p.count; ++j)
      hash = ((hash * 1000003 + labels[j].block) * 1000033) ^ labels[j].tip;
    size_t k = hash % slots;
    while (seen[k]) {
      if (!work.take()) return false;
      const auto& prev = dst.primitives[seen[k] - 1];
      if (p.kind == prev.kind && p.index == prev.index && p.count == prev.count) {
        if (!work.take(p.count)) return false;
        size_t j{};
        for (; j < p.count; ++j) {
          const auto& v = dst.labels[prev.first + j];
          if (v.block != labels[j].block || v.tip != labels[j].tip) break;
        }
        if (j == p.count) break;
      }
      k = (k + 1) % slots;
    }
    if (seen[k]) continue;
    if (i < n) {
      seen[k] = i + 1;
      continue;
    }
    if (!work.take(p.count)) return false;
    p.first = dst.labels.size();
    for (size_t j = 0; j < p.count; ++j)
      if (!dst.labels.push(labels[j], err)) return false;
    if (!dst.primitives.push(p, err)) return false;
    seen[k] = dst.primitives.size();
  }
  if (!work.take(dst.selection.size()) || !work.take(dst.selection.size())) return false;
  for (const auto& k : dst.selection)
    if (k.row >= n + dst.cuts.size())
      return fail(err, errc::invalid_graph, k.row, "invalid portfolio selection");
  const auto delta = dst.primitives.size() - n;
  for (auto& k : dst.selection)
    if (k.row >= n) k.row += delta;
  restore.done = true;
  return true;
}

bool portfolio_search::generate(topology_bound_input input, const topology_structure_bank& structure,
                                const hybrid_bank& bank, const wide_recipe& rows, const buffer<double>& prices,
                                const buffer<double>& point, uint64_t pass, widen_limits limits,
                                wide_recipe& out, portfolio_report& stats, topology_bound_meter& work,
                                error& err, bool bootstrap, const counter_points* hints, bool contacts) noexcept {
  out = wide_recipe{memory};
  nominees.clear();
  if (contacts && !hints) return fail(err, errc::malformed, pass, "contacts require projection sweep");
  if (prices.size() < input.sites || (!point.empty() && point.size() < input.sites) ||
      (!previous.empty() && previous.size() != input.sites))
    return fail(err, errc::malformed, prices.size(), "missing portfolio prices");
  ++stats.rounds;
  const auto start = work.used;
  buffer<hybrid_primitive> active{memory, true};
  if (!visit_paid(rows, work, err, [&](size_t i, bool ingredient) noexcept {
        const auto& p = rows.primitives[i];
        if (p.kind != hybrid_kind::incidence) return true;
        stats.ingredients += ingredient;
        return active.push(p, err);
      })) return false;

  // Lease the generators independently. A large rank graph must not
  // consume the LP refit or either of the projection searches.
  const auto room = work.limit - work.used;
  const auto grant = [](uint64_t left, uint64_t maximum) { return left < maximum ? left : maximum; };
  const auto settle = [&](bool ok, const topology_bound_meter& meter, const error& local) noexcept {
    work.used += meter.used;
    if (!work.take(0)) return false;
    if (ok) return true;
    if (meter.stop == topology_bound_stop::work_limit || local.code == errc::resource_limit) {
      ++stats.limited;
      return true;
    }
    err = local;
    return false;
  };
  if (room >= 100'000) {
    topology_bound_meter meter{grant(room / 8, 900'000'000)};
    meter.cancellation = work.cancellation;
    meter.deadline_ns = work.deadline_ns;
    error local{};
    widen_batch batch{memory};
    frontier.bootstrap = bootstrap;
    limits.pass = pass;
    limits.stratified = limits.broad = true;
    const auto ok = discover_widen(input, structure, prices.data(), prices.size(), active.data(), active.size(),
                                   rows.labels.data(), rows.labels.size(), limits, memory, meter, batch,
                                   local, &frontier);
    if (!settle(ok, meter, local)) return false;
    stats.limited += batch.truncated;
    stats.parents = frontier.parents.size();
    stats.groups += batch.groups;
    stats.wide_groups += batch.wide_groups;
    stats.productive_groups += batch.productive_groups;
    stats.extensions += batch.extensions;
    stats.glues += batch.glues;
    stats.doubles += batch.doubles;
    stats.circuits += batch.circuits;
    stats.incidence_offered += batch.rows.size();
    out.primitives = static_cast<buffer<hybrid_primitive>&&>(batch.rows);
    out.labels = static_cast<buffer<hybrid_label>&&>(batch.labels);
  }
  const auto after = work.used;
  stats.incidence_work += after - start;

  // One independent menu uses the live LP. The second follows a checked
  // integer challenger when available, otherwise the previous fit. This
  // lets a new price vector expose a row missed on the preceding sweep.
  // Both are compared to the same bank before any new row enters the LP.
  const auto scan = [&](const buffer<double>& cover, uint64_t turn, uint64_t budget, uint64_t cap,
                        bool challenger) noexcept {
    if (budget < 65'536 || cover.empty()) return true;
    topology_bound_meter meter{budget};
    meter.cancellation = work.cancellation;
    meter.deadline_ns = work.deadline_ns;
    wide_recipe menu{memory};
    bridge_report report{};
    error local{};
    const auto ok = discover_bridge(input, cover.data(), cover.size(), cap, turn, memory, meter, menu,
                                    report, local, true, &bank);
    if (!settle(ok, meter, local)) return false;
    if (!ok) return true;
    if (challenger) ++stats.challenger_scans;
    else ++stats.fractional_scans;
    stats.limited += report.truncated;
    stats.contrasts += report.contrasts;
    stats.shape_offered += menu.primitives.size();
    stats.triples += report.triples;
    stats.weighted += report.weighted;
    stats.four += report.four;
    stats.near += report.near;
    return append_shapes(out, menu, work, err);
  };
  const auto cap = room >= 4'000'000'000 ? 512u : room >= 500'000'000 ? 160u : 48u;
  if (!scan(prices, pass, grant(room / 10, 800'000'000), cap, false) ||
      !scan(point.empty() ? previous : point, pass + 43, grant(room / 16, 500'000'000),
            cap / 2, !point.empty())) return false;
  if (hints) {
    const auto began = work.used;
    // Occurrence coordinates belong to the old partition. Retain only
    // site prices and never treat these vectors as surviving assignments.
    const auto n = input.sites;
    if (!inherited_count && hints->count) {
      if (hints->count > 64 || hints->sites != n || hints->stride < n ||
          hints->stride > SIZE_MAX / hints->count || hints->coordinates.size() != hints->stride * hints->count)
        return fail(err, errc::invalid_graph, hints->count, "invalid projection hints");
      if (!work.take(n * hints->count) || !inherited.resize(n * hints->count, err)) return false;
      for (size_t i = 0; i < hints->count; ++i)
        for (size_t j = 0; j < n; ++j) inherited[i * n + j] = hints->coordinates[i * hints->stride + j];
      stats.hint_vectors = inherited_count = hints->count;
    }
    if (inherited_count && n != inherited.size() / inherited_count)
      return fail(err, errc::invalid_graph, n, "projection site count changed");
    buffer<double> forecast{memory, true};
    if (!work.take(n) || !forecast.resize(n, err) || !work.take(inherited.size())) return false;
    const auto turn = stats.rounds - 1;
    for (size_t j = 0; j < n; ++j) {
      if (!inherited_count) {
        forecast[j] = previous.empty() ? prices[j] : (previous[j] + prices[j]) / 2;
        continue;
      }
      double sum{};
      for (size_t i = 0; i < inherited_count; ++i) sum += inherited[i * n + j];
      const auto mean = sum / inherited_count;
      // Start with a consensus. On later passes give one rotating
      // individual extra weight without discarding the other hints.
      forecast[j] = !turn ? mean : (mean + inherited[(turn - 1) % inherited_count * n + j]) / 2;
    }
    const auto budget = grant((work.limit - work.used) / 8, 1'600'000'000);
    topology_bound_meter meter{budget};
    meter.cancellation = work.cancellation;
    meter.deadline_ns = work.deadline_ns;
    wide_recipe menu{memory};
    bridge_report report{};
    error local{};
    const auto ok = discover_bridge(input, forecast.data(), n, 4 * cap, pass + 79, memory, meter, menu,
                                    report, local, true, &bank, true, contacts ? &prices : nullptr);
    if (!settle(ok, meter, local)) return false;
    if (contacts) {
      stats.contact_work += meter.used;
      stats.contact_edges += report.edges;
      stats.contact_rare += report.rare;
      stats.contact_anchors += report.anchors;
      stats.contact_wedges += report.wedges;
      stats.contact_facets += report.facets;
      stats.contact_alternate += report.alternate;
      stats.contact_consensus += report.consensus;
      stats.contact_finalists += report.finalists;
      stats.contact_emitted += report.triples;
    }
    stats.hint_limited += !ok || report.truncated;
    if (ok) {
      ++stats.hint_scans;
      stats.hint_offered += menu.primitives.size();
      stats.hint_triples += report.triples;
      stats.hint_weighted += report.weighted;
      stats.hint_pairs += report.pairs;
      stats.contrasts += report.contrasts;
      stats.shape_offered += menu.primitives.size();
      stats.triples += report.triples;
      stats.weighted += report.weighted;
      stats.limited += report.truncated;
      if (out.primitives.size() > SIZE_MAX / 2 || menu.primitives.size() > SIZE_MAX / 2 - out.primitives.size())
        return fail(err, errc::overflow, out.primitives.size(), "projection table overflow");
      const auto slots = 2 * (out.primitives.size() + menu.primitives.size());
      if (!work.take(slots) || !nominees.resize(slots, err)) return false;
      support* slot{};
      for (const auto& p : out.primitives)
        if (!work.take() || !support_slot(nominees, out, p, slot, work, err)) return false;
      for (const auto& p : menu.primitives)
        if (!work.take() || !support_slot(nominees, menu, p, slot, work, err, true)) return false;
      if (!work.take(slots)) return false;
      for (const auto& k : nominees) stats.hint_novel += k.hint;
      if (!append_shapes(out, menu, work, err)) return false;
    }
    stats.hint_work += work.used - began;
  }
  if (!work.take(input.sites) || !previous.resize(input.sites, err)) return false;
  for (size_t i = 0; i < input.sites; ++i) previous[i] = prices[i];
  stats.shape_work += work.used - after;
  return true;
}

bool portfolio_search::admitted(const wide_recipe& rows, size_t first, portfolio_report& stats,
                                topology_bound_meter& work, error& err) noexcept {
  const auto n = rows.primitives.size();
  if (first > n) return fail(err, errc::invalid_graph, first, "invalid portfolio admission");
  if (!work.take(n) || !history.resize(n, err)) return false;
  for (size_t i = first; i < n; ++i) {
    const auto& p = rows.primitives[i];
    auto& a = history[i];
    a = {stats.refits + 1};
    if (p.kind == hybrid_kind::shape) {
      support* slot{};
      if (!support_slot(nominees, rows, p, slot, work, err)) return false;
      a.hint = slot && slot->hint;
      ++stats.shape_added;
      continue;
    }
    // Generated incidence labels are ordered by block, then genotype.
    if (p.kind != hybrid_kind::incidence || p.first > rows.labels.size() ||
        p.count > rows.labels.size() - p.first)
      return fail(err, errc::invalid_graph, i, "unknown portfolio admission");
    if (!work.take(p.count)) return false;
    size_t width{};
    for (size_t j = 0; j < p.count; ++j)
      width += !j || rows.labels[p.first + j].block != rows.labels[p.first + j - 1].block;
    ++stats.incidence_added;
    a.wide = width >= 8;
    stats.wide_added += a.wide;
  }
  return true;
}

bool portfolio_search::observe(const wide_recipe& rows, portfolio_report& stats,
                               topology_bound_meter& work, error& err) noexcept {
  if (history.size() != rows.primitives.size())
    return fail(err, errc::invalid_graph, history.size(), "lost portfolio admission");
  ++stats.refits;
  return visit_paid(rows, work, err, [&](size_t i, bool) noexcept {
    auto& a = history[i];
    if (a.first && !a.paid) {
      stats.wide_paid += a.wide;
      stats.shape_paid += rows.primitives[i].kind == hybrid_kind::shape;
      stats.hint_paid += a.hint;
      stats.late_paid += a.first < stats.refits;
      a.paid = true;
    }
    return true;
  });
}

} // namespace matsen::larch3::topology_receipt_detail
