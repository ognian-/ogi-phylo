#include "topology_family_partition_choices.hpp"
#include "topology_family_multiset.hpp"
#include "topology_family_sample.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3::family_commands {
namespace partition_detail {

struct response {
  uint64_t base[4]{}, score{};
  void assign(sequence value, uint64_t full) noexcept {
    base[0] = full & ~value.low & ~value.high;
    base[1] = value.low & ~value.high;
    base[2] = ~value.low & value.high;
    base[3] = value.low & value.high;
  }
  void combine(const response& x, const response& y, uint64_t full) noexcept {
    auto change = full;
    for (size_t j = 0; j < 4; ++j) {
      base[j] = x.base[j] & y.base[j];
      change &= ~base[j];
    }
    for (size_t j = 0; j < 4; ++j) base[j] |= (x.base[j] | y.base[j]) & change;
    score = x.score + y.score + uint64_t(__builtin_popcountll(change));
  }
};

// Explicitly enumerate a small residual hierarchy. Each new child joins
// just above one current vertex, including the root. Removing that last
// named child and suppressing its parent uniquely reverses the insertion.
struct residual_chart {
  evidence& data;
  family_math& math;
  memory_budget& memory{data.memory};
  topology_bound_meter& work{data.work};
  error& err{data.err};
  size_t n{data.n};
  sampled_tree witness{memory};
  buffer<response> values{memory, true};
  response reference{};
  buffer<size_t> roots{memory, true};
  buffer<uint64_t> scores{memory, true};
  symbolic_result initial{memory}, final{memory};
  multiset_result dp{};
  size_t width{}, final_width{}, materialized{};
  bool use_initial{};
  uint64_t first{UINT64_MAX}, optima{};
  static constexpr uint64_t max_trees = 16384;

  struct resolution {
    size_t left[16]{}, right[16]{}, parent[16]{};
    size_t root{};
    void insert(size_t k, uint64_t& index) noexcept {
      for (size_t i = 1; i < k; ++i) {
        size_t target = size_t(index % (2*i - 1));
        index /= 2*i - 1;
        if (target >= i) target += k - i;
        const auto v = k + i - 1;
        left[v] = target;
        right[v] = i;
        if (target == root) {
          root = v;
        } else {
          const auto old = parent[target];
          parent[v] = old;
          (left[old] == target ? left[old] : right[old]) = v;
        }
        parent[i] = parent[target] = v;
      }
    }
  };

  size_t build(const resolution& r, size_t x, size_t count, const size_t* children) noexcept {
    if (x < count) return roots[children[x]];
    const auto a = build(r, r.left[x], count, children);
    const auto b = build(r, r.right[x], count, children);
    const auto id = materialized++;
    witness.children[id] = {a, b};
    values[id].combine(values[a], values[b], data.search.full);
    return id;
  }

  bool realize(const symbolic_result& hierarchy, uint64_t id) noexcept {
    materialized = n;
    if (!work.take(4*n)) return false;
    for (size_t i = 0; i < hierarchy.regions.size(); ++i) {
      const auto [begin, count] = hierarchy.regions[i];
      if (count < 2 || count > 8 || materialized + count > 2*n)
        return fail(err, errc::invalid_graph, i, "residual hierarchy has inconsistent arity");
      resolution r{};
      r.insert(count, id);
      roots[n + i] = build(r, r.root, count, hierarchy.children.data() + begin);
    }
    if (id || materialized != 2*n - 1)
      return fail(err, errc::invalid_graph, id, "invalid resolution index");
    response top{};
    top.combine(reference, values[materialized - 1], data.search.full);
    witness.score = top.score;
    return true;
  }

  bool price() noexcept {
    const symbolic_masks bridges{data.required.data(), data.bridge_count};
    const symbolic_masks all{data.required.data(), data.required.size() / data.words};
    if (!symbolic(n, &bridges, 1, {}, math, memory, work, initial, err) ||
        !symbolic(n, &all, 1, {}, math, memory, work, final, err)) return false;
    for (auto r : initial.regions) if (r.count > width) width = r.count;
    for (auto r : final.regions) if (r.count > final_width) final_width = r.count;
    // From here on the common floor is still conditional. Attainment is
    // established by a whole-alignment chart with the literal reference.
    const auto lower = data.search.floor;
    if (!multiset_chart(data.search.input, all, lower, math, memory, work, dp, err)) return false;
    if (!dp.count.count || dp.score != lower)
      return fail(err, errc::unsupported, lower, "partition floor unattained, use the general optimizer");
    natural limit{};
    int cmp{};
    if (!math.literal(max_trees, limit) || !math.compare(initial.total, limit, cmp)) return false;
    use_initial = cmp <= 0;
    const auto& tree = use_initial ? initial : final;
    if (!math.compare(tree.total, limit, cmp)) return false;
    if (cmp > 0) return true;  // A larger chart emits a checkable residual plan.
    if (!work.take(6*n) || !roots.resize(2*n - 1, err) || !witness.children.resize(2*n - 1, err) ||
        !values.resize(2*n - 1, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      values[i].assign(data.search.tips[i], data.search.full);
      roots[i] = i;
    }
    reference.assign(data.search.tips[n], data.search.full);
    uint64_t count = 1;
    for (auto r : tree.regions)
      for (size_t j = 3; j <= r.count; ++j)
        if (!checked_mul(count, 2*j - 3, count) || count > max_trees)
          return fail(err, errc::invalid_graph, count, "inconsistent residual count");
    if (!scores.reserve(size_t(count), err)) return false;
    for (uint64_t id = 0; id < count; ++id) {
      if (!realize(tree, id) || !scores.push(witness.score, err)) return false;
      if (witness.score < lower)
        return fail(err, errc::invalid_graph, id, "score contradicts the block floor");
      if (witness.score == lower) {
        if (!optima) first = id;
        ++optima;
      }
    }
    natural total{}, winners{};
    if (!math.literal(count, total) || !math.compare(tree.total, total, cmp) || cmp ||
        !math.literal(optima, winners) || !math.compare(dp.count, winners, cmp) || cmp || !optima)
      return err.code != errc::none ? false : fail(err, errc::invalid_graph, first, "residual count disagreement");
    return realize(tree, first);
  }
};

bool write_evidence(run& job, const evidence& data, const residual_chart& chart) noexcept {
  if (!job.artifact("/partitions.tsv", [&](byte_sink s) noexcept {
        if (!s.write("id\tleft_hex\tright_hex\tleft_distinct\tright_distinct\tlower\tclades\tgain\tcumulative\n"))
          return false;
        size_t id{};
        for (auto row : data.search.menu) {
          if (!job.work.take() || !write_uint(s, id++) || !s.write("\t0x") || !write_mask(s, &row.left, 1) ||
              !s.write("\t0x") || !write_mask(s, &row.right, 1)) return false;
          const size_t stats[]{row.distinct[0], row.distinct[1], row.distinct[0] + row.distinct[1] - 2,
                               row.cuts, row.gained, row.cumulative};
          for (auto value : stats) if (!s.write("\t") || !write_uint(s, value)) return false;
          if (!s.write("\n")) return false;
        }
        return s.flush();
      })) return false;

  if (!job.artifact("/partition-core.tsv", [&](byte_sink s) noexcept {
        if (!s.write("left_hex\tright_hex\n")) return false;
        for (size_t i = 0; i < data.search.menu.size(); ++i) {
          if (!job.work.take()) return false;
          if (!data.selected(i)) continue;
          const auto row = data.search.menu[i];
          if (!s.write("0x") || !write_mask(s, &row.left, 1) || !s.write("\t0x") ||
              !write_mask(s, &row.right, 1) || !s.write("\n")) return false;
        }
        return s.flush();
      })) return false;

  if (!job.artifact("/bridges.tsv", [&](byte_sink s) noexcept {
        if (!s.write("round\tblock\tmask\n")) return false;
        for (size_t i = 0; i < data.cuts.size(); ++i) {
          if (!job.work.take()) return false;
          const auto c = data.cuts[i];
          if (!c.forced) continue;
          if (!job.work.take(data.words) || !write_uint(s, c.round) || !s.write("\t") ||
              !write_uint(s, c.source) || !s.write("\t") || !write_mask(s, data.mask(i), data.words) ||
              !s.write("\n")) return false;
        }
        return s.flush();
      })) return false;

  if (!job.artifact("/projections.tsv", [&](byte_sink s) noexcept {
        if (!s.write("block\tvertices\tbridges\ttree_count\tenumerated\tlive\textra_clades\n")) return false;
        size_t id{};
        for (auto row : data.blocks) {
          if (!job.work.take() || !write_uint(s, id++) || !s.write("\t") || !write_uint(s, row.vertices) ||
              !s.write("\t") || !write_uint(s, row.bridges) || !s.write("\t") ||
              !(row.trees ? write_uint(s, row.trees) : s.write("-")) ||
              !s.write("\t") || !write_uint(s, row.count) || !s.write("\t") ||
              !(row.count ? write_uint(s, row.surviving) : s.write("-")) ||
              !s.write("\t") || !write_uint(s, row.extra) || !s.write("\n")) return false;
        }
        return s.flush();
      })) return false;

  if (!job.artifact("/options.tsv", [&](byte_sink s) noexcept {
        if (!s.write("block\toption\tlive\tclades\n")) return false;
        size_t id{};
        for (auto row : data.blocks) {
          for (size_t j = 0; j < row.count; ++j) {
            const auto& c = data.options[row.begin + j];
            if (!job.work.take(c.count*data.words + 1) || !write_uint(s, id) || !s.write("\t") ||
                !write_uint(s, j) || !s.write(c.live ? "\t1\t" : "\t0\t")) return false;
            if (!c.count && !s.write("-")) return false;
            for (size_t x = 0; x < c.count; ++x)
              if ((x && !s.write(",")) || !write_mask(s, data.mask(c.cuts[x]), data.words)) return false;
            if (!s.write("\n")) return false;
          }
          ++id;
        }
        return s.flush();
      })) return false;

  return job.artifact("/resolutions.tsv", [&](byte_sink s) noexcept {
    if (!s.write("index\tscore\toptimal\n")) return false;
    size_t i{};
    for (auto score : chart.scores) {
      if (!job.work.take() || !write_uint(s, i++) || !s.write("\t") || !write_uint(s, score) ||
          !s.write(score == data.search.floor ? "\t1\n" : "\t0\n")) return false;
    }
    return s.flush();
  });
}

}  // namespace partition_detail

bool run::equal_partitions() noexcept {
  using namespace partition_detail;
  buffer<uint64_t> tips{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  topology_bound_report basis{};
  uint64_t deviations{};
  if (!topology_intake::collect_leaves(source, false, tips, work, err) ||
      !topology_intake::check_routes(source, memory, work, nullptr, nullptr, err) ||
      !topology_intake::census(source, tips, columns, deviations, memory, work, basis, err) ||
      !topology_intake::gather_columns(source, tips, columns, deviations, memory, entries, work, err))
    return false;
  const topology_bound_input input{columns.data(), columns.size(), tips.size()};
  family_math math{memory, work, opts.max_limbs, opts.seed, err};
  partition_search search{*this, input};
  evidence data{search};
  residual_chart chart{data, math};
  if (!search.prepare() || !search.search() || !data.collect() || !data.compress() || !data.propagate() || !chart.price() ||
      !write_evidence(*this, data, chart)) return false;
  if (!chart.scores.empty() && !artifact("/sample.pb", [&](byte_sink sink) noexcept {
        return write_sample(sink, source, tips, input, chart.witness, memory, work, err);
      })) return false;
  hash_text ref{}, obs{};
  format_hash(basis.reference_sha256, ref);
  format_hash(basis.observations_sha256, obs);
  return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    buffer<char> digits{memory, true};
    const auto decimal_count = [&](natural count) noexcept {
      digits.clear();
      if (!math.decimal(count, digits)) return false;
      j.string({digits.data(), digits.size()});
      return true;
    };
    j.object()
        .field("schema", "larch3.equal-partitions.v1")
        .field("scope", "named_rooted_binary")
        .field("scoring", "unit_free_internal_fixed_reference_ua")
        .field("complete", true)
        .field("global_coverage", true)
        .field("source_sha256", pin)
        .field("observations_sha256", obs)
        .field("reference_sha256", ref)
        .field("supplied", opts.partitions != nullptr)
        .field("partitions_sha256", search.proposals)
        .field("seed", opts.seed)
        .field("leaves", input.leaves)
        .field("sites", input.sites)
        .field("restarts", search.trials)
        .field("moves", search.moves)
        .field("evaluations", search.evaluations)
        .field("hits", search.hits)
        .field("partitions", search.menu.size())
        .field("core_partitions", data.kept)
        .field("core_search_nodes", data.visits)
        .field("minimum_bridge_cover", data.exact)
        .field("lower_bound", search.floor)
        .field("minimum_changes", chart.dp.score)
        .field("bridge_clades", data.bridge_count)
        .field("forced_clades", data.required.size() / data.words)
        .field("spanning_options", data.options.size())
        .field("rejected_options", data.rejected)
        .field("pair_filter", data.arc)
        .field("rounds", data.rounds)
        .field("comparisons", data.comparisons)
        .field("bridge_arity", chart.width)
        .field("final_arity", chart.final_width)
        .field("profiles", chart.dp.profiles)
        .field("joins", chart.dp.joins)
        .field("scored", chart.scores.size())
        .field("physical_witness", !chart.scores.empty())
        .field("scored_domain", chart.scores.empty() ? "none" : chart.use_initial ? "bridges" : "propagated")
        .key("bridge_resolutions");
    if (!decimal_count(chart.initial.total)) return false;
    j.key("final_resolutions");
    if (!decimal_count(chart.final.total)) return false;
    j.key("represented_trees");
    if (!decimal_count(chart.dp.count)) return false;
    if (opts.pivot_partitions) {
      j.field("pivot_proposals", data.proposed)
          .field("pivot_anchors", data.anchors)
          .field("pivot_flips", data.flips)
          .field("pivot_stop", data.early)
          .key("pivots").array();
      for (auto v : data.pivots)
        j.object().field("index", v.index).field("anchor", v.anchor).field("column", v.column).end();
      j.end();
    }
    return ranks(j, tips) && j.end().finish_line();
  });
}
}  // namespace matsen::larch3::family_commands

#include "topology_family_partition_exchange.hpp"
