#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/newick.hpp>
#include <ogi/ranges.hpp>

namespace ogi_phylo {
namespace {

struct write_positions {
  uint64_t mutation{}, allele{}, string{}, sample{}, annotation{};
};
struct condensed_group {
  wire::slice message{}, name{};
  uint64_t samples{}, target{__UINT64_MAX__};
};
struct label_index { uint64_t hash{}, node{}; };

bool wire_error(const wire::reader& reader, error& err) {
  return fail(err, errc::malformed, reader.error_offset(), wire::describe(reader.problem()));
}
bool add(uint64_t& value, uint64_t amount, error& err, uint64_t where) {
  if (!checked_add(value, amount, value))
    return fail(err, errc::overflow, where, "UShER storage count overflow");
  return true;
}
bool message(wire::reader& reader, const wire::field& field,
             wire::slice& out, const load_options& options, error& err) {
  if (!reader.expect(field, 2) || !reader.bytes(out)) return wire_error(reader, err);
  if (out.size > options.max_record_bytes)
    return fail(err, errc::resource_limit, out.offset, "protobuf record exceeds configured limit");
  return true;
}
text_ref copy_text(graph& out, write_positions& positions, wire::slice value) {
  text_ref result{positions.string, value.size};
  if (value.size) {
    ogi::copy(ogi::span<const uint8_t>{value.data,value.size}, out.strings.iter_at(positions.string));
    positions.string += value.size;
  }
  return result;
}
text_ref copy_label(graph& out, write_positions& positions, const newick_entry& entry) {
  text_ref result{positions.string, entry.label_size};
  auto destination = out.strings.iter_at(positions.string);
  for (uint64_t i = 0; i < entry.label.size; ++i) {
    const auto value = entry.label.data[i];
    *destination = value; ++destination; ++positions.string;
    if (entry.quoted && value == '\'') ++i;
  }
  return result;
}

bool mutation_record(wire::slice input, const load_options& options,
                     graph_plan& plan, graph* out, write_positions& positions,
                     error& err) {
  mutation result{};
  result.has_reference = true;
  result.alleles_begin = positions.allele;
  wire::slice chromosome{};
  wire::reader reader(input);
  wire::field field;
  while (reader.next(field)) {
    if (field.number >= 1 && field.number <= 3) {
      uint64_t value;
      if (!reader.expect(field, 0) || !reader.varint(value)) return wire_error(reader, err);
      const auto signed_value = wire::as_int32(value);
      if (field.number == 1) result.position = signed_value;
      else if (field.number == 2) result.reference = signed_value;
      else result.parent = signed_value;
    } else if (field.number == 4) {
      if (field.type == 2) {
        wire::slice packed;
        if (!message(reader, field, packed, options, err)) return false;
        wire::reader scalars(packed);
        while (!scalars.done()) {
          uint64_t value;
          if (!scalars.varint(value)) return wire_error(scalars, err);
          if (out) out->alleles[positions.allele] = wire::as_int32(value);
          ++positions.allele;
          if (!add(result.allele_count, 1, err, field.offset)) return false;
        }
      } else {
        uint64_t value;
        if (!reader.expect(field, 0) || !reader.varint(value)) return wire_error(reader, err);
        if (out) out->alleles[positions.allele] = wire::as_int32(value);
        ++positions.allele;
        if (!add(result.allele_count, 1, err, field.offset)) return false;
      }
    } else if (field.number == 5) {
      if (!message(reader, field, chromosome, options, err)) return false;
    } else if (!reader.skip(field)) return wire_error(reader, err);
  }
  if (!reader.good()) return wire_error(reader, err);
  if (out) {
    result.chromosome = copy_text(*out, positions, chromosome);
    out->mutations[positions.mutation++] = result;
  } else {
    if (!add(plan.mutations, 1, err, input.offset) ||
        !add(plan.alleles, result.allele_count, err, input.offset) ||
        !add(plan.strings, chromosome.size, err, input.offset)) return false;
  }
  return true;
}

bool mutation_list(wire::slice input, const load_options& options,
                   graph_plan& plan, graph* out, write_positions& positions,
                   error& err) {
  wire::reader reader(input);
  wire::field field;
  while (reader.next(field)) {
    if (field.number == 1) {
      wire::slice nested;
      if (!message(reader, field, nested, options, err) ||
          !mutation_record(nested, options, plan, out, positions, err)) return false;
    } else if (!reader.skip(field)) return wire_error(reader, err);
  }
  return reader.good() || wire_error(reader, err);
}

bool metadata(wire::slice input, const load_options& options, graph_plan& plan,
              graph* out, write_positions& positions, error& err) {
  wire::reader reader(input);
  wire::field field;
  while (reader.next(field)) {
    if (field.number == 1) {
      wire::slice annotation;
      if (!message(reader, field, annotation, options, err)) return false;
      if (out) out->annotations[positions.annotation++] = copy_text(*out, positions, annotation);
      else if (!add(plan.annotations, 1, err, field.offset) ||
               !add(plan.strings, annotation.size, err, field.offset)) return false;
    } else if (!reader.skip(field)) return wire_error(reader, err);
  }
  return reader.good() || wire_error(reader, err);
}

bool condensed(wire::slice input, const load_options& options, graph_plan& plan,
               condensed_group& group, graph* out, write_positions& positions,
               error& err) {
  group.message = input;
  wire::reader reader(input);
  wire::field field;
  while (reader.next(field)) {
    if (field.number == 1) {
      if (!message(reader, field, group.name, options, err)) return false;
    } else if (field.number == 2) {
      wire::slice sample;
      if (!message(reader, field, sample, options, err)) return false;
      if (out) out->samples[positions.sample++] = copy_text(*out, positions, sample);
      else if (!add(group.samples, 1, err, field.offset) ||
               !add(plan.samples, 1, err, field.offset) ||
               !add(plan.strings, sample.size, err, field.offset)) return false;
    } else if (!reader.skip(field)) return wire_error(reader, err);
  }
  return reader.good() || wire_error(reader, err);
}

uint64_t label_hash(const newick_entry& entry) {
  uint64_t hash = 1469598103934665603ULL;
  for (size_t i = 0; i < entry.label.size; ++i) {
    const auto c = entry.label.data[i];
    hash = (hash ^ c) * 1099511628211ULL;
    if (entry.quoted && c == '\'') ++i;
  }
  return hash;
}
uint64_t label_hash(wire::slice label) {
  uint64_t hash = 1469598103934665603ULL;
  for (size_t i = 0; i < label.size; ++i) hash = (hash ^ label.data[i]) * 1099511628211ULL;
  return hash;
}
bool label_equal(const newick_entry& entry, wire::slice label) {
  if (entry.label_size != label.size) return false;
  size_t position = 0;
  for (size_t i = 0; i < entry.label.size; ++i) {
    const auto c = entry.label.data[i];
    if (c != label.data[position++]) return false;
    if (entry.quoted && c == '\'') ++i;
  }
  return true;
}
bool index_less(label_index left, label_index right) {
  return left.hash != right.hash ? left.hash < right.hash : left.node < right.node;
}
void sort_index(buffer<label_index>& index) {
  // Heapsort avoids unaccounted libc sorting buffers and recursion.
  const auto sift = [&](size_t root, size_t count) {
    while (root < count / 2) {
      size_t child = root * 2 + 1;
      if (child + 1 < count && index_less(index[child], index[child + 1])) ++child;
      if (!index_less(index[root], index[child])) break;
      const auto temporary = index[root]; index[root] = index[child]; index[child] = temporary;
      root = child;
    }
  };
  for (size_t i = index.size() / 2; i != 0; --i) sift(i - 1, index.size());
  for (size_t count = index.size(); count > 1; --count) {
    const auto temporary = index[0]; index[0] = index[count - 1]; index[count - 1] = temporary;
    sift(0, count - 1);
  }
}

}  // namespace

bool load_usher(byte_view input, byte_view reference, const load_options& options,
                graph& out, error& err) noexcept {
  if (!options.memory) return fail(err, errc::resource_limit, 0, "load requires a memory budget");
  if ((input.size && !input.data) || (reference.size && !reference.data))
    return fail(err, errc::malformed, input.offset, "null UShER input or reference");
  const auto scan_start = clock_ns();
  graph_plan plan{};
  wire::slice newick{};
  buffer<condensed_group> groups(*options.memory, true);
  uint64_t mutation_lists = 0, metadata_lists = 0;
  write_positions positions{};
  wire::reader reader(input.data, input.size, input.offset);
  wire::field field;
  while (reader.next(field)) {
    if (field.number >= 1 && field.number <= 4) {
      wire::slice nested;
      if (!message(reader, field, nested, options, err)) return false;
      if (field.number == 1) newick = nested;
      else if (field.number == 2) {
        if (!mutation_list(nested, options, plan, nullptr, positions, err)) return false;
        ++mutation_lists;
      } else if (field.number == 3) {
        condensed_group group{};
        if (!condensed(nested, options, plan, group, nullptr, positions, err) ||
            !groups.push(group, err)) return false;
      } else {
        if (!metadata(nested, options, plan, nullptr, positions, err)) return false;
        ++metadata_lists;
      }
    } else if (!reader.skip(field)) return wire_error(reader, err);
  }
  if (!reader.good()) return wire_error(reader, err);
  if (!newick.data || !newick.size)
    return fail(err, errc::malformed, input.offset, "UShER input has no Newick tree");
  newick_result topology{};
  if (!scan_newick(newick, nullptr, 0, nullptr, 0, topology))
    return fail(err, errc::malformed, topology.offset, topology.message);
  if (topology.count >= options.max_nodes)
    return fail(err, errc::resource_limit, newick.offset, "UShER node limit exceeded");
  if (mutation_lists > topology.count || metadata_lists > topology.count)
    return fail(err, errc::invalid_graph, input.offset, "UShER preorder table has more entries than Newick nodes");
  buffer<newick_entry> entries(*options.memory, true);
  buffer<newick_frame> frames(*options.memory, true);
  buffer<label_index> index(*options.memory, true);
  buffer<uint64_t> group_for_node(*options.memory, true);
  if (!entries.resize(topology.count, err) || !frames.resize(topology.depth, err) ||
      !group_for_node.resize(topology.count, err)) return false;
  if (!scan_newick(newick, entries.data(), entries.size(), frames.data(), frames.size(), topology))
    return fail(err, errc::malformed, topology.offset, topology.message);
  for (size_t i = 0; i < entries.size(); ++i) {
    group_for_node[i] = __UINT64_MAX__;
    if (!entries[i].internal && !index.push({label_hash(entries[i]), i}, err)) return false;
  }
  sort_index(index);
  plan.nodes = topology.count + 1;
  plan.edges = topology.count;  // Includes the synthetic UA-to-Newick-root edge.
  for (size_t group_id = 0; group_id < groups.size(); ++group_id) {
    auto& group = groups[group_id];
    const auto hash = label_hash(group.name);
    size_t lo = 0, hi = index.size();
    while (lo < hi) {
      const auto middle = lo + (hi - lo) / 2;
      if (index[middle].hash < hash) lo = middle + 1;
      else hi = middle;
    }
    for (size_t i = lo; i < index.size() && index[i].hash == hash; ++i) {
      if (!label_equal(entries[index[i].node], group.name)) continue;
      if (group.target != __UINT64_MAX__)
        return fail(err, errc::invalid_graph, group.name.offset, "ambiguous condensed-node name");
      group.target = index[i].node;
    }
    if (group.target == __UINT64_MAX__)
      return fail(err, errc::invalid_graph, group.name.offset, "condensed-node name is not a Newick leaf");
    if (group_for_node[group.target] != __UINT64_MAX__)
      return fail(err, errc::invalid_graph, group.name.offset, "duplicate condensed group for a Newick leaf");
    group_for_node[group.target] = group_id;
    if (group.samples > 1 &&
        (!add(plan.nodes, group.samples - 1, err, group.message.offset) ||
         !add(plan.edges, group.samples - 1, err, group.message.offset))) return false;
  }
  for (size_t i = 0; i < entries.size(); ++i) {
    if (!entries[i].internal &&
        (group_for_node[i] == __UINT64_MAX__ || groups[group_for_node[i]].samples == 0) &&
        !add(plan.samples, 1, err, entries[i].label.offset)) return false;
  }
  if (!add(plan.strings, topology.label_bytes, err, newick.offset) ||
      !add(plan.strings, newick.size, err, newick.offset) ||
      !add(plan.strings, reference.size, err, reference.offset)) return false;
  if (plan.nodes > options.max_nodes || plan.edges > options.max_edges)
    return fail(err, errc::resource_limit, input.offset, "expanded UShER graph exceeds node or edge limit");
  // Neither lookup nor parsing stacks overlap the graph's backing allocations.
  index = buffer<label_index>{*options.memory, true};
  frames = buffer<newick_frame>{*options.memory, true};
  out.metrics.scan_ns = clock_ns() - scan_start;
  const auto materialize_start = clock_ns();
  if (!out.initialize(plan, options, err)) return false;
  out.format = source_format::usher;
  out.root = topology.count;
  positions = {};
  out.newick = copy_text(out, positions, newick);
  out.reference_sequence = copy_text(out, positions, {reference.data, reference.size, size_t(reference.offset)});
  for (uint64_t i = 0; i < topology.count; ++i) {
    auto& node = out.nodes[i];
    node.source_id = int64_t(i);
    node.kind = entries[i].internal ? node_kind::inner : node_kind::leaf;
    node.label = copy_label(out, positions, entries[i]);
    auto& edge = out.edges[i];
    edge.source_id = int64_t(i);
    edge.child = i;
    edge.parent = entries[i].parent == size_t(-1) ? out.root : entries[i].parent;
    edge.clade = entries[i].clade;
    if (entries[i].parent != size_t(-1)) ++out.nodes[edge.parent].outgoing_count;
  }
  out.nodes[out.root].source_id = -1;
  out.nodes[out.root].kind = node_kind::ua;
  out.nodes[out.root].outgoing_count = 1;
  entries = buffer<newick_entry>{*options.memory, true};
  // Preorder tables are decoded directly into final edge/node ranges. Missing
  // trailing records mean empty mutations/metadata; excess records were rejected.
  wire::reader fill(input.data, input.size, input.offset);
  uint64_t mutation_node = 0, metadata_node = 0;
  while (fill.next(field)) {
    if (field.number >= 1 && field.number <= 4) {
      wire::slice nested;
      if (!message(fill, field, nested, options, err)) return false;
      if (field.number == 2) {
        auto& edge = out.edges[mutation_node++];
        edge.mutation_begin = positions.mutation;
        if (!mutation_list(nested, options, plan, &out, positions, err)) return false;
        edge.mutation_count = positions.mutation - edge.mutation_begin;
      } else if (field.number == 4) {
        auto& node = out.nodes[metadata_node++];
        node.annotations_begin = positions.annotation;
        if (!metadata(nested, options, plan, &out, positions, err)) return false;
        node.annotation_count = positions.annotation - node.annotations_begin;
      }
    } else if (!fill.skip(field)) return wire_error(fill, err);
  }
  if (!fill.good()) return wire_error(fill, err);
  uint64_t next_node = topology.count + 1, next_edge = topology.count;
  for (uint64_t i = 0; i < topology.count; ++i) {
    if (out.nodes[i].kind != node_kind::leaf) continue;
    const auto group_id = group_for_node[i];
    if (group_id == __UINT64_MAX__ || groups[group_id].samples == 0) {
      out.nodes[i].samples_begin = positions.sample;
      out.nodes[i].sample_count = 1;
      out.samples[positions.sample++] = out.nodes[i].label;
      continue;
    }
    auto& group = groups[group_id];
    const auto sample_begin = positions.sample;
    condensed_group ignored{};
    if (!condensed(group.message, options, plan, ignored, &out, positions, err)) return false;
    out.nodes[i].samples_begin = sample_begin;
    out.nodes[i].sample_count = 1;
    for (uint64_t sample = 1; sample < group.samples; ++sample) {
      auto& node = out.nodes[next_node];
      node = out.nodes[i];
      // Runtime indices distinguish expanded samples. Shared source IDs and
      // labels retain the originating condensed Newick node's provenance.
      node.samples_begin = sample_begin + sample;
      node.outgoing_count = 0;
      auto& edge = out.edges[next_edge];
      edge = out.edges[i];
      edge.child = next_node;
      edge.clade = out.nodes[edge.parent].outgoing_count++;
      ++next_node;
      ++next_edge;
    }
  }
  // Degree counters above were temporary clade-allocation cursors. Adjacency
  // construction owns and recomputes all structural counters.
  for (uint64_t i = 0; i < plan.nodes; ++i) out.nodes[i].outgoing_count = 0;
  if (next_node != plan.nodes || next_edge != plan.edges ||
      positions.mutation != plan.mutations || positions.allele != plan.alleles ||
      positions.string != plan.strings || positions.sample != plan.samples ||
      positions.annotation != plan.annotations)
    return fail(err, errc::invalid_graph, input.offset, "UShER materialization disagrees with storage plan");
  out.metrics.materialize_ns = clock_ns() - materialize_start;
  out.metrics.source_records = mutation_lists + metadata_lists + groups.size() + 1;
  out.metrics.copied_bytes = plan.strings;
  return true;
}

}  // namespace ogi_phylo
