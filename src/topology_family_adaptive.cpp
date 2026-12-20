#include "topology_family_adaptive.hpp"
#include "topology_family_projection.hpp"
#include "topology_family_residual.hpp"

namespace matsen::larch3::family_commands {

bool adaptive_inputs::save(size_t leaf, size_t width, symbolic_masks required, symbolic_masks forbidden,
                           natural mass, topology_bound_meter& work, error& err) noexcept {
  if (!work.take() || (roots.size() == roots.capacity() && !work.take(roots.size())) ||
      !roots.push({leaf, masks.size(), required.count, forbidden.count, mass}, err)) return false;
  const auto copy = [&](symbolic_masks src) noexcept {
    if (!work.take(src.count * width)) return false;
    for (size_t j = 0; j < src.count * width; ++j)
      if ((masks.size() == masks.capacity() && !work.take(masks.size())) ||
          !masks.push(src.data[j], err)) return false;
    return true;
  };
  return copy(required) && copy(forbidden);
}

namespace {

struct node {
  size_t parent{}, site{}, split{};
  bool absent{}, lp{}, projection{}, exhausted{};
  size_t arity{}, types{}, active{};
  uint64_t constant{};
  natural cells{};
  bool rejected() const noexcept { return lp || projection; }
};

struct choice {
  size_t site{};
  natural high{}, low{};
};

struct search {
  run& job;
  topology_bound_input input;
  uint64_t ceiling;
  const hierarchy_plan& plan;
  const plan_prices& price;
  const joint_state& state;
  adaptive_inputs& data;
  family_math& totals;
  natural remaining;
  const multiset_result& optimum;
  const size_t roots{data.roots.size()}, width{plan.words};
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_math math{memory, work, job.opts.max_limbs, 0, err};
  buffer<node> nodes{memory, true};
  buffer<uint64_t> required{memory, true}, banned{memory, true}, mask{memory, true};
  byte_sink bounds{}, projections{}, lookahead{};
  size_t splits{}, tests{}, rejected{}, open{}, lp{}, projected{}, max_types{}, max_arity{};
  natural largest{}, residual{}, excluded{};
  multiset_result scored{};
  uint64_t pricing_work{}, projection_work{}, ranking_work{}, scoring_work{};

  bool invalid(size_t id, const char* text) noexcept { return fail(err, errc::invalid_graph, id, text); }

  bool digits(byte_sink sink, family_math& arena, natural value) noexcept {
    buffer<char> text{memory, true};
    return arena.decimal(value, text) && sink.write("\t") && sink.write({text.data(), text.size()});
  }

  static bool number(byte_sink sink, uint64_t v) noexcept {
    return sink.write("\t") && write_uint(sink, v);
  }

  bool list(byte_sink sink, symbolic_masks rows) noexcept {
    if (!sink.write("\t")) return false;
    if (!rows.count) return sink.write("-");
    for (size_t j = 0; j < rows.count; ++j)
      if (!work.take(width) || (j && !sink.write(",")) ||
          !write_mask(sink, rows.data + j * width, width)) return false;
    return true;
  }

  symbolic_masks need() const noexcept { return {required.data(), required.size() / width}; }
  symbolic_masks avoid() const noexcept { return {banned.data(), banned.size() / width}; }

  // Load into scratch space before appending either child. Appending a
  // record can relocate the pool backing every mask in the queue.
  bool load(size_t i) noexcept {
    const auto& row = data.roots[i];
    auto k = row.begin;
    const auto copy = [&](buffer<uint64_t>& out, size_t n) noexcept {
      out.clear();
      if (!work.take(n) || !out.reserve(n, err)) return false;
      for (size_t j = 0; j < n; ++j)
        if (!out.push(data.masks[k++], err)) return false;
      return true;
    };
    return copy(required, row.required * width) && copy(banned, row.forbidden * width);
  }

  bool append(buffer<uint64_t>& out) noexcept {
    if (!work.take(width)) return false;
    for (auto v : mask)
      if ((out.size() == out.capacity() && !work.take(out.size())) || !out.push(v, err)) return false;
    return true;
  }

  bool support(size_t site, bool& ok) noexcept {
    const auto& col = input.columns[site - 1];
    ok = false;
    if (col.size < 2 || col.size >= input.leaves) return true;
    if (!work.take(col.size) || !work.take(width)) return false;
    for (auto& v : mask) v = 0;
    for (size_t j = 0; j < col.size; ++j) {
      const auto [tip, bits] = col.deviations[j];
      if (bits != col.deviations[0].mask) return true;
      mask[tip / 64] |= uint64_t{1} << (tip % 64);
    }
    ok = true;
    return true;
  }

  bool hierarchy(symbolic_result& tree, bool extra = false) noexcept {
    const auto rows = need();
    return symbolic(input.leaves, &rows, 1, {mask.data(), size_t(extra)}, math, memory, work, tree, err);
  }

  bool project(size_t id, const symbolic_result& tree, const profile_report& p, bool& reject) noexcept {
    projection_result result{memory};
    const auto start = work.used;
    if (!project_partition(input, tree, avoid(), p, ceiling, math, memory, work, result, err)) return false;
    projection_work += work.used - start;
    reject = result.eliminated;
    for (const auto& step : result.steps) {
      if (!work.take(step.count) || !write_uint(projections, id) || !projections.write("\t")) return false;
      for (size_t j = 0; j < step.count; ++j)
        if ((j && !projections.write(",")) || !write_uint(projections, result.sites[step.begin + j]))
          return false;
      if (!number(projections, step.floor) || !number(projections, step.lower) ||
          !number(projections, step.work) || !number(projections, step.joins) ||
          !projections.write("\n")) return false;
    }
    return write_uint(projections, id) && projections.write("\t-") &&
           number(projections, result.constant + result.singles) && number(projections, result.bound) &&
           number(projections, result.work) && number(projections, result.joins) && projections.write("\n");
  }

  // Rebuild every selected child and price the entire conditional hierarchy.
  // Rows for the roots already have an independent mass from the clause solver.
  bool evaluate(size_t i, node n) noexcept {
    symbolic_result tree{memory};
    profile_report p{memory};
    auto& row = data.roots[i];
    if (!math.rewind(0) || !load(i) || !hierarchy(tree) ||
        !profile_hierarchy(input, tree, avoid(), math, memory, work, p, err)) return false;
    if (!p.residual.count) return invalid(i, "empty adaptive branch");
    if (n.parent) {
      if (!totals.import_count(math, p.residual, row.mass)) return false;
    } else {
      int cmp{};
      natural source{};
      if (!math.import_count(totals, row.mass, source) || !math.compare(p.residual, source, cmp)) return false;
      if (cmp) return invalid(i, "changed adaptive root count");
      if (!project(i + 1, tree, p, n.projection)) return false;
    }
    n.arity = p.max_arity;
    n.types = p.max_types;
    n.active = p.active_sites;
    n.constant = p.constant;
    if (!totals.import_count(math, p.max_cells, n.cells)) return false;
    const auto start = work.used;
    if (!price_hierarchy(input, ceiling, plan, price, state, need(), avoid(), memory, work,
                         bounds, n.lp, err)) return false;
    pricing_work += work.used - start;
    if (n.lp) ++lp;
    if (n.projection) ++projected;
    if (n.rejected()) {
      ++rejected;
      if (!totals.add(excluded, row.mass, excluded)) return false;
    }
    return work.take() && (nodes.size() < nodes.capacity() || work.take(nodes.size())) &&
           nodes.push(n, err);
  }

  // Prefer reducing the maximum live chart. Between equal maxima, visit
  // the largest collection of named trees first, then the earliest node.
  bool choose(size_t& best) noexcept {
    best = nodes.size();
    if (!work.take(nodes.size())) return false;
    for (size_t i = 0; i < nodes.size(); ++i) {
      const auto& n = nodes[i];
      if (n.split || n.rejected() || n.exhausted) continue;
      int cmp{1};
      if (best < nodes.size() &&
          (!totals.compare(n.cells, nodes[best].cells, cmp) ||
           (!cmp && !totals.compare(data.roots[i].mass, data.roots[best].mass, cmp)))) return false;
      if (cmp > 0) best = i;
    }
    return true;
  }

  bool consider(size_t i, size_t site, const symbolic_result& base, natural total, choice& best) noexcept {
    bool ok{};
    if (!support(site, ok)) return false;
    if (!ok) return true;
    // Count just the positive support. Whenever this number is strictly
    // between zero and total, both children are nonempty by complementarity.
    symbolic_result tree{memory};
    if (!hierarchy(tree, true)) return false;
    if (!tree.total.count) return true;
    natural mass{};
    int order{};
    if (!residual_count(tree, avoid(), math, memory, work, mass, err) ||
        !math.compare(mass, total, order)) return false;
    if (order > 0) return invalid(site, "child larger than parent");
    if (!mass.count || !order) return true;
    profile_report yes{memory}, no{memory};
    const auto mark = banned.size();
    if (!profile_boxes(input, tree, avoid(), math, memory, work, yes, err) || !append(banned) ||
        !profile_boxes(input, base, avoid(), math, memory, work, no, err) ||
        !banned.resize(mark, err)) return false;
    ++tests;
    if (!write_uint(lookahead, i + 1) || !number(lookahead, site) ||
        !digits(lookahead, math, yes.max_cells) || !digits(lookahead, math, no.max_cells) ||
        !lookahead.write("\n") || !math.compare(yes.max_cells, no.max_cells, order)) return false;
    // Minimize (larger box, smaller box, coordinate). Banning a clade
    // can separate previously identical units, so measure both sides.
    const auto high = order > 0 ? yes.max_cells : no.max_cells;
    const auto low = order > 0 ? no.max_cells : yes.max_cells;
    int cmp{-1};
    if (best.site) {
      natural x{}, y{};
      if (!math.import_count(totals, best.high, x) || !math.compare(high, x, cmp)) return false;
      if (!cmp && (!math.import_count(totals, best.low, y) || !math.compare(low, y, cmp))) return false;
    }
    if (cmp < 0 || (!cmp && site < best.site)) {
      best.site = site;
      if (!totals.import_count(math, high, best.high) || !totals.import_count(math, low, best.low)) return false;
    }
    return true;
  }

  bool branch(size_t i) noexcept {
    const auto start = work.used;
    choice best{};
    {
      symbolic_result base{memory};
      natural total{};
      if (!math.rewind(0) || !load(i) || !hierarchy(base) ||
          !math.import_count(totals, data.roots[i].mass, total)) return false;
      const auto mark = math.checkpoint();
      for (auto id : state.unresolved)
        if (!work.take() || !consider(i, id, base, total, best) || !math.rewind(mark)) return false;
    }
    ranking_work += work.used - start;
    if (!best.site) {
      nodes[i].exhausted = true;
      return true;
    }
    bool ok{};
    if (!support(best.site, ok) || !ok) return false;
    ++splits;
    nodes[i].split = best.site;
    const auto left = nodes.size(), leaf = data.roots[i].leaf, mark = required.size();
    if (!append(required) || !data.save(leaf, width, need(), avoid(), {}, work, err) ||
        !required.resize(mark, err) || !append(banned) ||
        !data.save(leaf, width, need(), avoid(), {}, work, err) ||
        !evaluate(left, {i + 1, best.site}) || !evaluate(left + 1, {i + 1, best.site, 0, true}))
      return false;
    natural combined{};
    int cmp{};
    if (!totals.add(data.roots[left].mass, data.roots[left + 1].mass, combined) ||
        !totals.compare(combined, data.roots[i].mass, cmp)) return false;
    return !cmp || invalid(i, "adaptive split does not conserve mass");
  }

  bool control(size_t i, byte_sink sink) noexcept {
    const auto start = work.used;
    symbolic_result tree{memory};
    profile_report p{memory};
    multiset_result local{};
    if (!math.rewind(0) || !hierarchy(tree) ||
        !profile_boxes(input, tree, avoid(), math, memory, work, p, err) ||
        !score_block(input, p, ceiling, need(), avoid(), math, memory, work, local, err)) return false;
    scoring_work += work.used - start;
    if (local.count.count) {
      if (nodes[i].rejected()) return invalid(i, "bound excluded a feasible adaptive family");
      if (local.score <= scored.score) {
        natural n{};
        if (!totals.import_count(math, local.count, n)) return false;
        if (local.score < scored.score) {
          scored.score = local.score;
          scored.count = n;
        } else if (!totals.add(scored.count, n, scored.count)) return false;
      }
    }
    return (local.count.count ? number(sink, local.score) : sink.write("\t-")) &&
           digits(sink, math, local.count) && sink.write("\n");
  }

  bool table(byte_sink sink) noexcept {
    if (!sink.write("node\tleaf\tparent\tsite\tbranch\trequired\tforbidden\tmass\tarity\ttypes\tmax_cells"
                    "\tactive\tconstant\tlp_rejected\tprojection_rejected\tsplit\tstatus\tscore\ttrees\n"))
      return false;
    for (size_t i = 0; i < nodes.size(); ++i) {
      const auto& n = nodes[i];
      const auto& row = data.roots[i];
      if (!work.take() || !load(i) || !write_uint(sink, i + 1) || !number(sink, row.leaf) ||
          !number(sink, n.parent) || !number(sink, n.site) ||
          !sink.write(!n.parent ? "\troot" : n.absent ? "\tpositive" : "\tperfect") ||
          !list(sink, need()) || !list(sink, avoid()) || !digits(sink, totals, row.mass) ||
          !number(sink, n.arity) || !number(sink, n.types) || !digits(sink, totals, n.cells) ||
          !number(sink, n.active) || !number(sink, n.constant) || !number(sink, n.lp) ||
          !number(sink, n.projection) || !number(sink, n.split) ||
          !sink.write(n.split ? "\tsplit" : n.rejected() ? "\trejected" : "\topen")) return false;
      if (!n.split && !n.rejected()) {
        ++open;
        int cmp{};
        if (!totals.add(residual, row.mass, residual) || !totals.compare(n.cells, largest, cmp))
          return false;
        if (cmp > 0) largest = n.cells;
        if (n.arity > max_arity) max_arity = n.arity;
        if (n.types > max_types) max_types = n.types;
      }
      if (!n.split && job.opts.partitioned) {
        if (!control(i, sink)) return false;
      } else if (!sink.write("\t-\t-\n")) return false;
    }
    int cmp{};
    natural sum{};
    if (!totals.add(residual, excluded, sum) || !totals.compare(sum, remaining, cmp)) return false;
    if (cmp || (!job.opts.if_better && !residual.count))
      return invalid(open, "adaptive residual inconsistent with input");
    if (job.opts.partitioned) {
      if (!totals.compare(scored.count, optimum.count, cmp)) return false;
      if (cmp || scored.score != optimum.score) return invalid(open, "adaptive chart disagrees with partition");
    }
    return sink.flush();
  }

  bool solve() noexcept {
    if (!work.take(width) || !mask.resize(width, err) ||
        !bounds.write("record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n"
                      "\tpacked_d\trejected\twork\tpacking\n") ||
        !projections.write("node\tsites\tfloor\tlower\twork\tjoins\n") ||
        !lookahead.write("node\tsite\tperfect\tpositive\n")) return false;
    for (size_t i = 0; i < roots; ++i)
      if (!evaluate(i, {})) return false;
    while (splits < job.opts.adaptive) {
      size_t next{};
      if (!choose(next)) return false;
      if (next == nodes.size()) break;
      if (!branch(next)) return false;
    }
    return bounds.flush() && projections.flush() && lookahead.flush();
  }

  bool report(byte_sink sink) noexcept {
    buffer<char> mass{memory, true}, cells{memory, true}, winners{memory, true};
    if (!totals.decimal(residual, mass) || !totals.decimal(largest, cells)) return false;
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.adaptive.v1").field("source_sha256", job.pin)
        .field("ceiling", ceiling).field("conditional", job.opts.if_better)
        .field("split_budget", job.opts.adaptive).field("splits", splits)
        .field("candidates", tests).field("roots", roots).field("nodes", nodes.size())
        .field("open", open).field("rejected", rejected)
        .field("lp_rejected", lp).field("projection_rejected", projected)
        .field("max_arity", max_arity).field("max_types", max_types)
        .field("max_cells", string_view{cells.data(), cells.size()})
        .field("residual", string_view{mass.data(), mass.size()})
        .field("pricing_work", pricing_work).field("projection_work", projection_work)
        .field("ranking_work", ranking_work);
    if (job.opts.partitioned) {
      if (!totals.decimal(scored.count, winners)) return false;
      if (scored.count.count) j.field("score", scored.score);
      j.field("trees", string_view{winners.data(), winners.size()}).field("scoring_work", scoring_work);
    }
    return j.end().finish_line();
  }
};

}  // namespace

bool refine_partitions(run& job, topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                       const plan_prices& price, const joint_state& state, adaptive_inputs& data,
                       family_math& totals, natural remaining, const multiset_result& optimum) noexcept {
  search s{job, input, ceiling, plan, price, state, data, totals, remaining, optimum};
  return job.artifact("/bounds.tsv", [&](byte_sink bounds) noexcept {
    s.bounds = bounds;
    return job.artifact("/projections.tsv", [&](byte_sink projections) noexcept {
      s.projections = projections;
      return job.artifact("/lookahead.tsv", [&](byte_sink lookahead) noexcept {
        s.lookahead = lookahead;
        return s.solve();
      });
    });
  }) && job.artifact("/adaptive.tsv", [&](byte_sink sink) noexcept { return s.table(sink); }) &&
      job.artifact("/adaptive.json", [&](byte_sink sink) noexcept { return s.report(sink); });
}

}  // namespace matsen::larch3::family_commands
