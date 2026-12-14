#include "larch3_joint_trace.hpp"
#include "larch3_native_chart_session_owner.hpp"

#include <larch3/input.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/sha256.hpp>

namespace matsen::larch3 {
namespace {
constexpr auto none = joint_trace_choice::none;
constexpr uint64_t max_nodes = 120000, max_edges = 240000;
constexpr uint64_t max_file = uint64_t{128} << 20;

const char* kind_name(joint_trace_kind kind) noexcept {
  switch (kind) {
    case joint_trace_kind::founder: return "founder";
    case joint_trace_kind::donor: return "donor";
    case joint_trace_kind::chart: return "chart";
    case joint_trace_kind::seed: return "seed";
  }
  return "unknown";
}

void source_key(ogi::io::json_writer& out, const ogi::sha256_digest& hash) noexcept {
  constexpr char hex[] = "0123456789abcdef";
  char digits[64]{};
  for (size_t i = 0; i < sizeof(hash.bytes); ++i) {
    digits[2*i] = hex[hash.bytes[i] >> 4];
    digits[2*i+1] = hex[hash.bytes[i] & 15];
  }
  out.key("source_sha256").string({digits, sizeof(digits)});
}
} // namespace

joint_trace_report joint_trace::report() const noexcept {
  auto value = stats_;
  value.peak_bytes = memory_.peak();
  return value;
}

bool joint_trace::take(uint64_t amount) noexcept {
  if (!limit_ || limit_ == __UINT64_MAX__ || amount > limit_ - stats_.work) return false;
  stats_.work += amount;
  return true;
}

void joint_trace::open(object_handle source, const graph& g) noexcept {
  for (auto& r : records_) r = {};
  stats_ = {};
  stats_.source_slot = source.slot;
  stats_.source_generation = source.generation;
  stats_.nodes = g.nodes.size();
  stats_.edges = g.edges.size();
  joint_trace_record initial;
  stage_tree(initial, source, g, g, nullptr, joint_trace_kind::founder);
  commit(initial, false);
}

// IDs supplied by either the exact embedded input or the chart traceback.
// Rebuild whole stars from this ONE edge set. A marginal count on each edge
// would create fictitious combinations, particularly after node folds.
bool joint_trace::collect(joint_trace_record& row, const graph& g, const uint64_t* edges,
                          size_t count) noexcept {
  const auto n = g.nodes.size();
  if (!count || count >= n || n > max_nodes || g.edges.size() > max_edges ||
      !take(2*n + 3*count)) return false;
  struct selection { uint32_t incoming{none}, begin{}, count{}; };
  buffer<selection> per_node{memory_, true};
  buffer<joint_trace_choice> choices{memory_};
  error ignored{};
  if (!per_node.resize(n, ignored) || !choices.resize(count, ignored)) return false;
  for (size_t i = 0; i < count; ++i) {
    const auto id = edges ? edges[i] : i;
    if (id >= g.edges.size()) return false;
    const auto& edge = g.edges[id];
    auto& incoming = per_node[edge.child].incoming;
    if (incoming != none || edge.child == g.root) return false;
    incoming = uint32_t(id);
    ++per_node[edge.parent].count;
  }
  uint32_t begin{};
  for (size_t i = 0; i < n; ++i) {
    auto& s = per_node[i];
    if (i != g.root && s.incoming == none) {
      if (s.count || g.nodes[i].kind == node_kind::leaf) return false;
      continue;
    }
    const auto& node = g.nodes[i];
    const auto groups = node.outgoing_count ?
        1 + g.edges[g.outgoing[node.outgoing_begin + node.outgoing_count - 1]].clade : 0;
    if (s.count != groups) return false;
    s.begin = begin;
    begin += s.count;
  }
  for (size_t i = 0; i < count; ++i) {
    const auto id = edges ? edges[i] : i;
    const auto& edge = g.edges[id];
    const auto& s = per_node[edge.parent];
    if (edge.clade >= s.count) return false;
    auto& choice = choices[s.begin + edge.clade];
    if (choice.edge != none) return false;
    const auto original = row.kind == joint_trace_kind::chart ? id : i;
    choice = {s.incoming, uint32_t(edge.parent), uint32_t(edge.clade), uint32_t(id),
              uint32_t(edge.child), uint32_t(original)};
  }
  row.choices = static_cast<buffer<joint_trace_choice>&&>(choices);
  return true;
}

void joint_trace::stage_tree(joint_trace_record& row, object_handle input, const graph& tree,
                             const graph& g, const dag_fitch_chart_extension_view* map,
                             joint_trace_kind kind) noexcept {
  row.kind = kind;
  row.input_slot = input.slot;
  row.input_generation = input.generation;
  if (tree.edges.size() + 1 != tree.nodes.size()) {
    row.unknown_dag = true;
    return;
  }
  if (map && (map->old_edges != tree.edges.size() || map->new_edges != g.edges.size())) return;
  (void)collect(row, g, map ? map->edges : nullptr, tree.edges.size());
}

void joint_trace::stage_chart(joint_trace_record& row, workspace& space,
                              native_chart_session_handle session, object_handle source,
                              ogi::stop_token stop) noexcept {
  row.kind = joint_trace_kind::chart;
  row.input_slot = source.slot;
  row.input_generation = source.generation;
  error ignored{};
  if (!take(1) || stats_.work == limit_ || !space.valid_native_chart_session(session, ignored)) return;
  const auto* g = space.graph_view(source, ignored);
  if (!g || g->nodes.size() > max_nodes || g->edges.size() > max_edges) return;
  buffer<uint64_t> selected;
  uint64_t work{};
  const auto& chart = space.native_chart_session_->value;
  const bool ready = chart.select_source_witness(*g, memory_, limit_ - stats_.work,
                                                  selected, work, ignored, stop);
  if (!take(work) || !ready) return;
  (void)collect(row, *g, selected.data(), selected.size());
}

uint64_t joint_trace::commit(joint_trace_record& row, bool changed) noexcept {
  if (row.unknown_dag) {
    ++stats_.unknown_dags;
    return 0;
  }
  if (row.choices.empty()) {
    ++stats_.dropped;
    return 0;
  }
  if (stats_.retained == capacity) {
    // Preserve the actual physical parse of the owner's cached witness.
    const size_t first = records_[0].id == stats_.witness_id ? 1 : 0;
    for (size_t i = first; i+1 < capacity; ++i)
      records_[i] = static_cast<joint_trace_record&&>(records_[i+1]);
    --stats_.retained;
    ++stats_.evicted;
  }
  row.id = ++stats_.captured;
  row.origin_generation = stats_.generation;
  row.changed = changed;
  stats_.charted += row.kind == joint_trace_kind::chart;
  stats_.donors += row.kind == joint_trace_kind::donor || row.kind == joint_trace_kind::seed;
  records_[stats_.retained++] = static_cast<joint_trace_record&&>(row);
  return stats_.captured;
}

// Called exactly once after the chart's checked atomic adoption. The same
// edge translation applied to the chart backpointers transports every star.
// Different historical rows stay distinct even if their nodes have folded.
void joint_trace::advance(object_handle source, const graph& g,
                          const dag_fitch_chart_extension_view& map) noexcept {
  const bool bound = stats_.nodes == map.old_nodes && stats_.edges == map.old_edges &&
      g.nodes.size() == map.new_nodes && g.edges.size() == map.new_edges &&
      map.new_nodes <= max_nodes && map.new_edges <= max_edges;
  ++stats_.generation;
  stats_.source_slot = source.slot;
  stats_.source_generation = source.generation;
  stats_.nodes = g.nodes.size();
  stats_.edges = g.edges.size();
  stats_.settled = false;
  uint64_t cost = map.new_nodes;
  for (size_t i = 0; i < stats_.retained; ++i) cost += records_[i].choices.size();
  if (!bound || !take(cost)) {
    stats_.dropped += stats_.retained;
    stats_.retained = stats_.witness_id = 0;
    for (auto& r : records_) r = {};
    return;
  }
  ++stats_.remaps;
  for (size_t i = 0; i < map.new_nodes; ++i)
    stats_.folds += map.new_node_preimages[i] > 1;
  for (size_t i = 0; i < stats_.retained; ++i) {
    for (auto& c : records_[i].choices) {
      if (c.incoming != none) c.incoming = uint32_t(map.edges[c.incoming]);
      c.edge = uint32_t(map.edges[c.edge]);
      const auto& edge = g.edges[c.edge];
      c.parent = uint32_t(edge.parent);
      c.slot = uint32_t(edge.clade);
      c.child = uint32_t(edge.child);
    }
  }
}

bool joint_trace::save(const char* path, error& err, const char* source_path) const noexcept {
  err = {};
  if (!path || !*path || !stats_.nodes)
    return fail(err, errc::invalid_graph, 0, "physical trace needs a bound Source and fresh path");
  ogi::sha256_digest hash{};
  if (source_path) {
    input_source input;
    if (!input.open(source_path, {.max_input_bytes=max_file, .max_spool_bytes=max_file}, memory_, err))
      return false;
    const auto view = input.view();
    if (!view.size || !ogi::sha256({view.data, view.size}, hash))
      return fail(err, errc::invalid_graph, 0, "physical trace cannot digest the Source snapshot");
  }
  char tmp[4096]{};
  const ogi::string_view parts[]{path, ".XXXXXX"};
  uint8_t bytes[16384]{};
  ogi::io::prepared_output file{};
  const auto failed = [&]() noexcept {
    return fail(err, errc::io, 0, "could not publish physical derivation trace");
  };
  if (!ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) ||
      file.create_temporary(path, tmp) || file.bind_buffer({bytes, sizeof(bytes)})) return failed();
  const auto sink = ogi::io::buffered_writer_sink(file);
  ogi::io::json_writer header{sink};
  const auto s = report();
  header.object().field("schema", "larch3-physical-trace-v1").field("event", "snapshot")
      .field("generation", s.generation).field("source_slot", s.source_slot)
      .field("source_generation", s.source_generation).field("nodes", s.nodes).field("edges", s.edges)
      .field("settled", s.settled).field("witness_trace", s.witness_id)
      .field("retained", s.retained).field("capacity", capacity).field("captured", s.captured)
      .field("charted", s.charted).field("donors", s.donors).field("unknown_dags", s.unknown_dags)
      .field("dropped", s.dropped).field("evicted", s.evicted).field("remaps", s.remaps)
      .field("folds", s.folds).field("work", s.work).field("work_limit", limit_)
      .field("peak_bytes", s.peak_bytes).field("unobserved_support", "unknown")
      .field("star_fields", "parent,incoming,choices")
      .field("choice_fields", "slot,edge,child,original_edge");
  if (source_path) source_key(header, hash);
  else header.key("source_sha256").null();
  header.end();
  if (!header.finish_line(false)) return failed();
  for (size_t i = 0; i < s.retained; ++i) {
    const auto& r = records_[i];
    ogi::io::json_writer j{sink};
    j.object().field("event", "derivation").field("id", r.id).field("kind", kind_name(r.kind))
        .field("generation", s.generation).field("origin_generation", r.origin_generation)
        .field("input_slot", r.input_slot).field("input_generation", r.input_generation)
        .field("changed", r.changed).field("score_basis", !r.score_known ? "none" :
            r.kind == joint_trace_kind::chart ? "reassigned_verified" : "literal_endpoints");
    if (r.score_known) j.field("TOTAL", r.total).field("actual_UA", r.ua);
    j.field("selected", r.choices.size()).key("stars").array();
    size_t at{};
    while (at < r.choices.size()) {
      const auto& first = r.choices[at];
      j.array().number(first.parent);
      if (first.incoming == none) j.null();
      else j.number(first.incoming);
      j.array();
      do {
        const auto& c = r.choices[at++];
        j.array().number(c.slot).number(c.edge).number(c.child).number(c.original_edge).end();
      } while (at < r.choices.size() && r.choices[at].parent == first.parent);
      j.end().end();
    }
    j.end().end();
    if (!j.finish_line(false)) return failed();
  }
  return (!file.finish() && !file.publish_no_replace()) || failed();
}

} // namespace matsen::larch3
