#include "larch3_root.hpp"
#include "larch3_exchange_io.hpp"

#include <ogi/c_string_build.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/prepared_output.hpp>

namespace matsen::larch3::root_detail {
namespace {
namespace io = ogi::io;
namespace exchange_io = plateau::exchange_io;
using plateau_detail::meter;

// Only the bounded language is pooled. Tip occurrences are always those
// of the independently validated literal. Release donor graphs before DP.
bool build(problem& p, const char* const* paths, size_t count) noexcept {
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

// Advisory diagnostics. A capped run cannot claim that any reported
// conditional value applies to other roots or to the full tree space.
bool trace(problem& p, const char* path) noexcept {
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
  j.end().end();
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
    if (!step(build(p, paths, count), stats.grammar_work) ||
        !step(chart(p), stats.chart_work) ||
        !step(discover(p), stats.discovery_work) ||
        !step(repair(p, layouts, links), stats.repair_work)) return false;
    if (stats.total > stats.baseline || stats.baseline > source.total || layouts.empty() ||
        stats.priced + stats.rejected != p.offers.size())
      return p.invalid("root repair lost its incumbent or omitted a price");
    if (!trace(p, log)) return false;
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
  err = {};
  const auto unit = cap.memory_bytes / 5;
  memory_budget original{unit}, scratch{2*unit}, staging{unit}, destination{unit};
  meter work{cap.work_limit, 0, cap.deadline_ns, clock_ns(), nullptr, err, cap.cancellation};
  const bool ok = run(paths, count, output, log, cap, stats, work, original, scratch, staging, destination);
  stats.work = work.spent;
  stats.peak_bytes = original.peak() + scratch.peak() + staging.peak() + destination.peak();
  if (work.stop) stats.stop = work.stop;
  else if (!ok) {
    stats.stop = err.code == errc::resource_limit ? "resource_cap" :
                 err.code == errc::io ? "io" : err.code == errc::unsupported ? "unsupported" : "invalid";
  }
  return ok;
}
} // namespace matsen::larch3::root_detail
