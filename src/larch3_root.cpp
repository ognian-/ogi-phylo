#include "larch3_root_access.hpp"
#include "larch3_joint_rank.hpp"
#include "larch3_root_sheaf.hpp"
#include "larch3_exchange_io.hpp"

#include <ogi/c_string_build.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/prepared_output.hpp>

namespace matsen::larch3::root_detail {
const char* order_name(expansion_order mode) noexcept {
  switch (mode) {
    case expansion_order::direct: return "direct";
    case expansion_order::random: return "random";
    case expansion_order::contraction: return "contraction";
    case expansion_order::spectral: return "spectral";
    case expansion_order::residual: return "residual";
    case expansion_order::temporal: return "temporal";
  }
  ogi::trap();
}

void expansion_fields(ogi::io::json_writer& j, const limits& cap, const expansion_stats& s) noexcept {
  const auto number = [&](const char* key, uint64_t value) {
    j.key(key);
    if (value == none) j.null();
    else j.number(value);
  };
  j.field("stop", s.stop).field("order", order_name(cap.order)).field("cold", cap.cold)
   .field("degree", cap.contacts - 1).field("positive_pairs", s.positive_pairs)
   .field("seeds", s.seeds).field("neighbors", s.neighbors).field("added", s.added)
   .field("triples", s.triples).field("iterations", s.iterations)
   .field("residual_used", s.residual_used)
   .field("products", s.products).field("rows", s.rows).field("width", s.width)
   .field("active", s.active).field("reused", s.reused).field("supports", s.supports)
   .field("selection_work", s.selection_work).field("mode_work", s.mode_work)
   .field("index_work", s.index_work).field("chart_work", s.chart_work)
   .field("frontier_work", s.frontier_work);
  number("pivot", s.pivot);
  number("before", s.before);
  number("winner", s.winner);
  number("best", s.best);
}

namespace {
namespace io = ogi::io;
namespace exchange_io = plateau::exchange_io;
using plateau_detail::meter;

} // namespace

// Only the bounded language is pooled. Tip occurrences are always those
// of the independently validated literal. Release donor graphs before DP.
bool build_root_grammar(problem& p, const char* const* paths, size_t count) noexcept {
  graph donors[input_limit-1];
  buffer<uint64_t> ids[input_limit-1];
  const graph* graphs[input_limit]{p.source.input};
  const buffer<uint64_t>* ranks[input_limit]{&p.leaves};
  for (size_t i = 1; i < count; ++i) {
    auto& names = ids[i-1];
    names = buffer<uint64_t>{p.memory, true};
    auto& g = donors[i-1];
    if (!exchange_io::read(paths[i], g, p.memory, p.work) ||
        !exchange_io::matching(*p.source.input, p.leaves, g, names, p.memory, p.work)) return false;
    graphs[i] = &g;
    ranks[i] = &names;
  }
  return grammar(p, graphs, ranks, count);
}

// Dirty partitions are exactly those with an enabled outgoing contact or
// an unmarked edge to a dirty child. Marked edges that remain closed do
// not propagate a dependency. Base responses are sorted by mark count.
// A clean partition can therefore lend its whole unmarked prefix, without
// moving masks or copying a single backpointer.
bool expansion_dependencies(problem& p, expansion& x) noexcept {
  const auto n = p.nodes.size();
  if (x.enabled.size() != p.stats.marks || x.stats.pivot >= x.enabled.size() ||
      !x.enabled[x.stats.pivot]) return p.invalid("incomplete expansion selection");
  if (!p.work.take(3*n) || !x.active.resize(n, p.err) || !x.replies.resize(n, p.err)) return false;
  for (auto v : p.order) {
    const auto& node = p.nodes[v];
    bool dirty = p.cap.cold;
    for (size_t j = 0; !dirty && j < node.slots.count; ++j) {
      const auto slot = p.slots[node.slots.begin+j];
      if (!p.work.take(1 + slot.count)) return false;
      for (size_t k = 0; k < slot.count; ++k) {
        const auto choice = p.alternatives[slot.begin+k];
        if (choice.mark == none ? x.active[choice.child] : x.enabled[choice.mark]) {
          dirty = true;
          break;
        }
      }
    }
    x.active[v] = dirty;
    if (node.rank == none) {
      if (dirty) ++x.stats.active;
      else ++x.stats.reused;
    }
    if (!dirty) {
      const auto base = node.replies;
      size_t count{};
      while (count < base.count) {
        if (!p.work.take()) return false;
        if (p.rows[base.begin+count].marks[0] != none) break;
        ++count;
      }
      if (!count) return p.invalid("missing clean expansion profile");
      x.replies[v] = {base.begin, count};
    }
  }
  return p.work.take(0);
}

namespace {
// A local cap leaves the first layout intact. The global wall, memory and
// work limits still apply to tracing, reassignment and atomic publication.
bool expand(problem& p, expansion& x, buffer<plateau_detail::layout_node>& layouts,
            buffer<uint64_t>& links) noexcept {
  auto& s = x.stats;
  auto& w = p.work;
  s.before = p.stats.total;
  x.degree = p.cap.contacts - 1;
  const auto limit = w.limit;
  if (limit - w.spent > p.cap.expansion_work) w.limit = w.spent + p.cap.expansion_work;
  auto start = w.spent;
  const auto step = [&](bool ok, uint64_t& used) {
    used = w.spent - start;
    start = w.spent;
    return ok;
  };
  const bool ok = step(select_expansion(p, x), s.selection_work) &&
      (x.seeds.empty() || (step(expansion_dependencies(p, x), s.index_work) &&
                           step(expanded_chart(p, x), s.chart_work) &&
                           step(frontier(p, x, layouts, links), s.frontier_work)));
  const bool local = w.limit < limit;
  w.limit = limit;
  if (ok) {
    s.stop = x.seeds.empty() ? "no_seeds" : "complete";
    return w.take(0);
  }
  s.stop = w.stop ? w.stop : p.err.code == errc::resource_limit ? "resource_cap" : "invalid";
  if (p.err.code != errc::resource_limit ||
      (!local && ogi::string_view{s.stop} == "work_cap")) return false;
  w.stop = nullptr;
  p.err = {};
  return w.take(0);
}

bool details(problem& p, const expansion& x, io::json_writer& j) noexcept {
  j.key("expansion").object();
  expansion_fields(j, p.cap, x.stats);
  if (!p.work.take(24 + x.seeds.size() + 3*x.menu.size() + 8*x.frontier.size())) return false;
  j.key("seed_ids").array();
  for (auto id : x.seeds) j.number(id);
  j.end().key("menu").array();
  for (const auto& m : x.menu) {
    j.object().field("id", m.id).field("direct", m.direct).field("score", m.score).end();
  }
  j.end().key("frontier").array();
  for (auto id : x.frontier) {
    const auto& row = p.rows[id];
    j.object().field("root", row.node).field("total", row.total).field("ua", row.total-row.cost)
     .key("marks").array();
    auto pivot = row.pivot_used ? x.stats.pivot : none;
    for (auto mark : row.marks) {
      if (mark == none) break;
      if (pivot < mark) { j.number(pivot); pivot = none; }
      j.number(mark);
    }
    if (pivot != none) j.number(pivot);
    j.end().end();
  }
  j.end().end();
  return true;
}

// Advisory diagnostics. A capped run cannot claim that any reported
// conditional value applies to other roots or to the full tree space.
bool trace(problem& p, const expansion& x, const char* path) noexcept {
  if (!path) return true;
  char tmp[4096]{};
  const ogi::string_view parts[]{path, ".XXXXXX"};
  uint8_t bytes[8192];
  io::prepared_output file{};
  if (!ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) ||
      file.create_temporary(path, tmp) || file.bind_buffer({bytes, sizeof(bytes)}))
    return fail(p.err, errc::io, 0, "could not prepare root repair trace");
  io::json_writer j{io::buffered_writer_sink(file)};
  const auto number = [&](const char* key, uint64_t value) {
    j.key(key);
    if (value == none) j.null();
    else j.number(value);
  };
  j.object().field("scope", "advisory").field("degree", p.cap.degree)
   .field("contacts", p.cap.contacts).field("baseline", p.stats.baseline)
   .field("truncated", p.stats.truncated);
  number("winner", p.stats.winner);
  const auto exact = p.stats.exact_row;
  number("exact_row", exact);
  number("exact_root", exact == none ? none : p.rows[exact].node);
  j.key("exact_marks").array();
  if (exact != none)
    for (auto mark : p.rows[exact].marks) if (mark != none) j.number(mark);
  j.end().key("roots").array();
  for (auto v : p.roots) {
    const auto span = p.nodes[v].replies;
    if (!p.work.take(1 + span.count)) return false;
    auto base = none;
    for (size_t i = 0; i < span.count; ++i) {
      const auto& row = p.rows[span.begin+i];
      if (row.marks[0] == none && row.total < base) base = row.total;
    }
    if (base == none) return p.invalid("missing unmarked root response");
    j.object().field("root", v).field("baseline", base).field("rows", span.count).end();
  }
  j.end().key("offers").array();
  for (const auto& offer : p.offers) {
    if (!p.work.take(10 + offer.count + 3*offer.patches.count)) return false;
    const auto& row = p.rows[offer.baseline];
    j.object().field("root", row.node).field("baseline", row.total)
     .field("forecast", offer.forecast).field("nested", offer.nested);
    number("total", offer.total);
    number("ua", offer.ua);
    j.key("marks").array();
    for (size_t i = 0; i < offer.count; ++i) j.number(offer.marks[i]);
    j.end().key("patches").array();
    for (size_t i = 0; i < offer.patches.count; ++i) {
      const auto& x = p.patches[offer.patches.begin+i];
      j.array().number(x.parent).number(x.slot).number(p.rows[x.replacement].node).end();
    }
    j.end().end();
  }
  j.end();
  if (p.cap.expand && !details(p, x, j)) return false;
  if (p.cap.neutral.mode != neutral_mode::off) {
    if (!p.work.take(96+5*p.stats.neutral.count+neutral_trace_work(p.stats.neutral))) return false;
    j.key("neutral").object();
    neutral_fields(j,p.stats.neutral);
    j.end();
  }
  if (p.cap.temporal) {
    if (!p.work.take(100) || !lineage_trace(p, j) || !history_trace(p, j) ||
        (p.cap.probes && !probe_trace(p, j))) return false;
    j.key("temporal").object();
    temporal_fields(j, p.cap, p.stats);
    j.end();
  }
  j.end();
  if (!p.work.take(0)) return false;
  return (j.finish_line(false) && !file.finish() && !file.publish_no_replace()) ||
         fail(p.err, errc::io, 0, "could not publish root repair trace");
}

bool run(const char* const* paths, size_t count, const char* output, const char* log,
         const limits& cap, result& stats, meter& work, memory_budget& original,
         memory_budget& scratch, memory_budget& staging, memory_budget& destination) noexcept {
  auto& err = work.problem;
  if (!paths || !count || count > input_limit || !output || !*output ||
      (log && (!*log || ogi::string_view{log} == output)) ||
      !cap.degree || cap.degree > 2 || !cap.contacts || cap.contacts > 4 ||
      (cap.neutral.mode != neutral_mode::off &&
       (cap.forced || cap.expand || cap.temporal || cap.probe || cap.degree != 2 || cap.contacts != 4 ||
        cap.neutral.panel < 2 || cap.neutral.panel > 12 || cap.neutral.triples > 64)) ||
      (cap.expand && (cap.contacts < 2 || !cap.expansion_work || cap.additions > 65536)) ||
      (cap.forced && (!cap.panel || cap.panel > 128 || cap.force_degree < 2 || cap.force_degree > 3 ||
                      cap.temporal || cap.expand || cap.history)) ||
      !cap.trials || !cap.combinations || !cap.work_limit)
    return fail(err, errc::invalid_graph, count, "invalid root repair inputs or limits");
  graph incumbent;
  plateau_detail::tree source{original};
  buffer<uint64_t> leaves{scratch, true}, links{scratch, true};
  buffer<plateau_detail::layout_node> layouts{scratch,true};
  if (!exchange_io::read(paths[0], incumbent, original, work) ||
      !source.initialize(incumbent, work) || !exchange_io::ranked(incumbent, leaves, work)) return false;
  if (leaves.size() < 2) return fail(err, errc::unsupported, 0, "root repair requires at least two leaves");
  {
    problem p{source, leaves, cap, stats, scratch, work};
    auto start = work.spent;
    const auto step = [&](bool ok, uint64_t& used) {
      used = work.spent - start;
      start = work.spent;
      return ok && work.take(0);
    };
    if (!step(build_root_grammar(p, paths, count), stats.grammar_work)) return false;
    if (cap.forced) {
      if (!retain(p, layouts, links, log)) return false;
      if (stats.retention.skipped) return work.take(0);
    } else {
      if (!step(chart(p), stats.chart_work)) return false;
      if (cap.probe) {
        if (!cap.probe->measure(p)) return false;
        if (!cap.probe->resumed) {
          stats.stop = "diagnostic";
          return true;
        }
        // The probe has released its temporary expansion. Continue from
        // the identical ordinary chart and lift only the local work limit.
        work.limit = cap.work_limit;
        start = work.spent;
      }
      if (cap.neutral.mode != neutral_mode::off) {
        // With no patch offers repair() emits the best paid degree-two
        // response, preserving the original zero-contact incumbent on ties.
        if (!step(repair(p, layouts, links), stats.repair_work) ||
            !step(neutral_search(p, layouts, links), stats.discovery_work)) return false;
      } else if (!step(discover(p), stats.discovery_work) ||
                 !step(repair(p, layouts, links), stats.repair_work)) return false;
      expansion x{p};
      if (cap.temporal) {
        auto& t = stats.temporal;
        if (!step(lineage(p), t.lineage_work) ||
            (cap.probes && !step(probe_prices(p), t.probe_work)) ||
            !step(history_lookup(p), t.lookup_work)) return false;
        stats.measured = p.measured;
      }
      if (cap.expand && !expand(p, x, layouts, links)) return false;
      if (cap.temporal && cap.history) {
        start = work.spent;
        if (!step(history_update(p, x), stats.temporal.update_work)) return false;
      }
      if (stats.total > stats.baseline || stats.baseline > source.total || layouts.empty() ||
          stats.priced + stats.rejected != p.offers.size())
        return p.invalid("root repair lost its incumbent or omitted a price");
      if (!trace(p, x, log)) return false;
    }
  }
  if (stats.total >= cap.improve_on) {
    stats.stop = "no_strict_gain";
    return work.take(0);
  }
  return exchange_io::save(source, leaves, layouts, links, output, stats.total, stats.ua, stats,
                           work, scratch, staging, destination);
}
} // namespace

bool solve(const char* const* paths, size_t count, const char* output, const char* log,
           const limits& cap, result& stats, error& err) noexcept {
  stats = {};
  stats.uphill.order = cap.uphill.order;
  stats.neutral.mode = cap.neutral.mode;
  stats.uphill.closure.enabled = cap.uphill.close;
  err = {};
  const auto unit = cap.memory_bytes / 5;
  memory_budget original{unit}, scratch{2*unit}, staging{unit}, destination{unit};
  meter work{cap.probe ? cap.probe->allowance : cap.work_limit, 0, cap.deadline_ns, clock_ns(), nullptr, err, cap.cancellation};
  if (cap.sheaf) cap.sheaf->begin();
  if (cap.history) cap.history->begin();
  const bool ok = run(paths, count, output, log, cap, stats, work, original, scratch, staging, destination);
  if (cap.history) cap.history->finish(ok);
  if (cap.sheaf) cap.sheaf->finish(ok);
  stats.work = work.spent;
  stats.peak_bytes = original.peak() + scratch.peak() + staging.peak() + destination.peak();
  if (work.stop) stats.stop = work.stop;
  else if (!ok) {
    stats.stop = err.code == errc::resource_limit ? "resource_cap" :
                 err.code == errc::io ? "io" : err.code == errc::unsupported ? "unsupported" : "invalid";
  }
  if (cap.probe && !cap.probe->s.complete) {
    auto& probe = *cap.probe;
    if (!probe.prefix) {
      // Loading, grammar construction or the degree-two chart itself
      // exhausted its allowance before the matrix routine was entered.
      probe.prefix = stats.work;
      probe.grammar = stats.grammar_work;
      probe.chart = stats.chart_work;
      probe.marks = stats.marks;
      probe.partitions = stats.partitions;
      probe.roots = stats.roots;
    }
    probe.failed(stats.stop,stats.work);
  }
  return ok;
}
} // namespace matsen::larch3::root_detail
