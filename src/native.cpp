#include <ogi_phylo/graph.hpp>
#include <ogi/io/protobuf_reader.hpp>
#include <ogi/sort.hpp>
#include <ogi/ranges.hpp>
#include <ogi/pthread/thread.hpp>
#include "native_clade_repair.hpp"

namespace ogi_phylo {
namespace protobuf=ogi::io::protobuf;
namespace {

bool wire_failure(const protobuf::reader& reader, error& err) {
  return fail(err, errc::malformed, reader.error_offset(),
              protobuf::describe(reader.problem()));
}

bool record_limit(protobuf::slice value, const load_options& options, error& err) {
  return value.size <= options.max_record_bytes ||
         fail(err, errc::resource_limit, value.offset,
              "protobuf record exceeds max_record_bytes");
}

bool add_count(uint64_t& count, uint64_t amount, uint64_t offset, error& err) {
  uint64_t next;
  if (!checked_add(count, amount, next))
    return fail(err, errc::overflow, offset, "native protobuf count overflow");
  count = next;
  return true;
}

bool read_int(protobuf::reader& reader, const protobuf::field& field, uint64_t& result,
              error& err) {
  if (!reader.expect(field, 0) || !reader.varint(result))
    return wire_failure(reader, err);
  return true;
}

bool read_message(protobuf::reader& reader, const protobuf::field& field,
                  protobuf::slice& result, const load_options& options, error& err) {
  if (!reader.expect(field, 2) || !reader.bytes(result))
    return wire_failure(reader, err);
  return record_limit(result, options, err);
}

uint64_t find_node(const graph& graph, int64_t source_id) {
  uint64_t first = 0, last = graph.nodes.size();
  while (first != last) {
    const auto middle = first + (last - first) / 2;
    if (graph.nodes[middle].source_id < source_id) first = middle + 1;
    else last = middle;
  }
  return first;
}

struct decode_batch {
  size_t begin{}, end{};
  uint64_t edge_begin{}, mutation_begin{}, allele_begin{}, string_begin{};
  uint64_t edge_count{}, mutation_count{}, allele_count{}, string_count{};
};

struct decoder {
  const load_options& options;
  error& err;
  graph* output{};
  buffer<int64_t>* source_ids{};
  buffer<decode_batch>* batches{};
  graph_plan counts{};
  uint64_t edge_cursor{}, mutation_cursor{}, allele_cursor{}, string_cursor{};
  uint64_t mutation_string_count{};
  protobuf::slice reference_id{}, reference_sequence{};
  decode_batch pending_batch{};
  bool skip_edges{};

  bool finish_batch(size_t end) {
    if (!batches || counts.edges == pending_batch.edge_begin) return true;
    pending_batch.end = end;
    pending_batch.edge_count = counts.edges - pending_batch.edge_begin;
    pending_batch.mutation_count = counts.mutations - pending_batch.mutation_begin;
    pending_batch.allele_count = counts.alleles - pending_batch.allele_begin;
    pending_batch.string_count = mutation_string_count - pending_batch.string_begin;
    if (!batches->push(pending_batch, err)) return false;
    pending_batch = {.begin = end, .edge_begin = counts.edges,
                     .mutation_begin = counts.mutations,
                     .allele_begin = counts.alleles,
                     .string_begin = mutation_string_count};
    return true;
  }

  bool copy_text(protobuf::slice value, text_ref& result) {
    result = {string_cursor, value.size};
    if (!output) return true;
    if (string_cursor > output->strings.size() ||
        value.size > output->strings.size() - string_cursor)
      return fail(err, errc::overflow, value.offset, "native string plan mismatch");
    if (value.size) {
      ogi::copy(ogi::span<const uint8_t>{value.data,value.size},
                output->strings.iter_at(string_cursor));
      string_cursor += value.size;
    }
    return true;
  }

  bool allele(uint64_t value, uint64_t offset) {
    if (!add_count(counts.alleles, 1, offset, err)) return false;
    if (output) output->alleles[allele_cursor++] = protobuf::as_int32(value);
    return true;
  }

  bool parse_mutation(protobuf::slice payload) {
    if (!add_count(counts.mutations, 1, payload.offset, err)) return false;
    mutation result{};
    result.alleles_begin = allele_cursor;
    protobuf::slice chromosome{};
    protobuf::reader reader(payload);
    protobuf::field field;
    while (reader.next(field)) {
      uint64_t value;
      switch (field.number) {
        case 1:
          if (!read_int(reader, field, value, err)) return false;
          result.position = protobuf::as_int32(value);
          break;
        case 2:
          if (!read_int(reader, field, value, err)) return false;
          result.parent = protobuf::as_int32(value);
          break;
        case 3:
          if (field.type == 2) {
            protobuf::slice packed;
            if (!read_message(reader, field, packed, options, err)) return false;
            protobuf::reader values(packed);
            while (!values.done()) {
              if (!values.varint(value)) return wire_failure(values, err);
              if (!allele(value, field.offset)) return false;
              ++result.allele_count;
            }
          } else {
            if (!read_int(reader, field, value, err) || !allele(value, field.offset))
              return false;
            ++result.allele_count;
          }
          break;
        case 5:
          if (!read_message(reader, field, chromosome, options, err)) return false;
          break;
        default:
          if (!reader.skip(field)) return wire_failure(reader, err);
      }
    }
    if (!reader.good()) return wire_failure(reader, err);
    if (!add_count(counts.strings, chromosome.size, chromosome.offset, err) ||
        !add_count(mutation_string_count, chromosome.size, chromosome.offset, err) ||
        !copy_text(chromosome, result.chromosome)) return false;
    if (output) output->mutations[mutation_cursor++] = result;
    return true;
  }

  bool parse_edge(protobuf::slice payload) {
    if (!add_count(counts.edges, 1, payload.offset, err)) return false;
    if (counts.edges > options.max_edges)
      return fail(err, errc::resource_limit, payload.offset, "native edge limit exceeded");
    edge result{};
    int64_t parent = 0, child = 0;
    result.mutation_begin = mutation_cursor;
    protobuf::reader reader(payload);
    protobuf::field field;
    while (reader.next(field)) {
      uint64_t value;
      switch (field.number) {
        case 1:
          if (!read_int(reader, field, value, err)) return false;
          result.source_id = protobuf::as_int64(value);
          break;
        case 2:
          if (!read_int(reader, field, value, err)) return false;
          parent = protobuf::as_int64(value);
          break;
        case 3:
          if (!read_int(reader, field, value, err)) return false;
          result.clade = value;
          break;
        case 4:
          if (!read_int(reader, field, value, err)) return false;
          child = protobuf::as_int64(value);
          break;
        case 5: {
          protobuf::slice nested;
          if (!read_message(reader, field, nested, options, err) ||
              !parse_mutation(nested)) return false;
          ++result.mutation_count;
          break;
        }
        case 6: {
          uint32_t weight;
          if (!reader.expect(field, 5) || !reader.fixed32(weight))
            return wire_failure(reader, err);
          result.weight = ogi::bit_cast<float>(weight);
          break;
        }
        default:
          if (!reader.skip(field)) return wire_failure(reader, err);
      }
    }
    if (!reader.good()) return wire_failure(reader, err);
    if (source_ids && (!source_ids->push(parent, err) || !source_ids->push(child, err)))
      return false;
    if (output) {
      result.parent = find_node(*output, parent);
      result.child = find_node(*output, child);
      if (result.parent == output->nodes.size() || result.child == output->nodes.size())
        return fail(err, errc::invalid_graph, payload.offset, "native node map changed");
      output->edges[edge_cursor++] = result;
    }
    return true;
  }

  bool parse_name(protobuf::slice payload, int64_t& source_id, uint64_t& sample_count) {
    source_id = 0;
    sample_count = 0;
    protobuf::reader reader(payload);
    protobuf::field field;
    while (reader.next(field)) {
      if (field.number == 1) {
        uint64_t value;
        if (!read_int(reader, field, value, err)) return false;
        source_id = protobuf::as_int64(value);
      } else if (field.number == 2) {
        protobuf::slice value;
        if (!read_message(reader, field, value, options, err) ||
            !add_count(counts.samples, 1, field.offset, err) ||
            !add_count(counts.strings, value.size, value.offset, err) ||
            !add_count(sample_count, 1, field.offset, err)) return false;
      } else if (!reader.skip(field)) return wire_failure(reader, err);
    }
    return reader.good() || wire_failure(reader, err);
  }

  bool parse(protobuf::slice input) {
    protobuf::reader reader(input);
    protobuf::field field;
    while (reader.next(field)) {
      if (field.number == 1) {
        protobuf::slice payload;
        if (!read_message(reader, field, payload, options, err)) return false;
        if (!skip_edges) {
          if (!parse_edge(payload)) return false;
          if (batches && counts.edges % 256 == 0 &&
              !finish_batch(size_t(reader.offset() - input.offset))) return false;
        }
      } else if (field.number == 2) {
        protobuf::slice payload;
        int64_t source_id;
        uint64_t sample_count;
        if (!read_message(reader, field, payload, options, err) ||
            !parse_name(payload, source_id, sample_count)) return false;
        if (source_ids && !source_ids->push(source_id, err)) return false;
        if (output) {
          const auto index = find_node(*output, source_id);
          if (index == output->nodes.size())
            return fail(err, errc::invalid_graph, payload.offset, "native node map changed");
          if (!add_count(output->nodes[index].sample_count, sample_count, payload.offset, err))
            return false;
        }
      } else if (field.number == 3 || field.number == 4) {
        protobuf::slice& value = field.number == 3 ? reference_id : reference_sequence;
        if (!read_message(reader, field, value, options, err)) return false;
      } else if (!reader.skip(field)) return wire_failure(reader, err);
    }
    if (!reader.good()) return wire_failure(reader, err);
    if (!finish_batch(input.size)) return false;
    if (!add_count(counts.strings, reference_id.size, reference_id.offset, err) ||
        !add_count(counts.strings, reference_sequence.size, reference_sequence.offset, err))
      return false;
    if (output && (!copy_text(reference_id, output->reference_id) ||
                   !copy_text(reference_sequence, output->reference_sequence))) return false;
    return true;
  }

  bool decode_edges(protobuf::slice input, const decode_batch& batch) {
    edge_cursor = batch.edge_begin;
    mutation_cursor = batch.mutation_begin;
    allele_cursor = batch.allele_begin;
    string_cursor = batch.string_begin;
    protobuf::reader reader(input.data + batch.begin, batch.end - batch.begin,
                        input.offset + batch.begin);
    protobuf::field field;
    while (reader.next(field)) {
      if (field.number == 1) {
        protobuf::slice payload;
        if (!read_message(reader, field, payload, options, err) || !parse_edge(payload))
          return false;
      } else if (!reader.skip(field)) return wire_failure(reader, err);
    }
    if (!reader.good()) return wire_failure(reader, err);
    if (edge_cursor != batch.edge_begin + batch.edge_count ||
        mutation_cursor != batch.mutation_begin + batch.mutation_count ||
        allele_cursor != batch.allele_begin + batch.allele_count ||
        string_cursor != batch.string_begin + batch.string_count)
      return fail(err, errc::invalid_graph, input.offset + batch.begin,
                  "native parallel batch plan mismatch");
    return true;
  }

  // Names can precede their source ID and multiple name records may target the
  // same node. A final cheap wire pass fills already-counted contiguous ranges.
  bool fill_samples(protobuf::slice input) {
    protobuf::reader reader(input);
    protobuf::field field;
    while (reader.next(field)) {
      if (field.number != 2) {
        if (!reader.skip(field)) return wire_failure(reader, err);
        continue;
      }
      protobuf::slice payload;
      if (!read_message(reader, field, payload, options, err)) return false;
      int64_t source_id = 0;
      protobuf::reader names(payload);
      protobuf::field name_field;
      while (names.next(name_field)) {
        if (name_field.number == 1) {
          uint64_t value;
          if (!read_int(names, name_field, value, err)) return false;
          source_id = protobuf::as_int64(value);
        } else if (!names.skip(name_field)) return wire_failure(names, err);
      }
      if (!names.good()) return wire_failure(names, err);
      auto& node = output->nodes[find_node(*output, source_id)];
      protobuf::reader values(payload);
      bool first_sample = true;
      while (values.next(name_field)) {
        if (name_field.number == 2) {
          protobuf::slice value;
          text_ref stored;
          if (!read_message(values, name_field, value, options, err) ||
              !copy_text(value, stored)) return false;
          output->samples[node.samples_begin + node.sample_count++] = stored;
          if (first_sample) {
            node.compat_sample = stored;
            node.compat_sample_present = true;
            first_sample = false;
          }
        } else if (!values.skip(name_field)) return wire_failure(values, err);
      }
      if (!values.good()) return wire_failure(values, err);
    }
    return reader.good() || wire_failure(reader, err);
  }
};

struct native_worker {
  const load_options* options{};
  graph* output{};
  const buffer<decode_batch>* batches{};
  protobuf::slice input{};
  size_t first{}, stride{};
  error problem{};
  bool okay{true};
  void run() {
    for (size_t i = first; i < batches->size(); i += stride) {
      decoder worker{*options, problem, output};
      if (!worker.decode_edges(input, (*batches)[i])) { okay = false; return; }
    }
  }
};

bool decode_parallel(protobuf::slice input, const load_options& options, graph& output,
                     const buffer<decode_batch>& batches, uint32_t workers,
                     error& err) {
  constexpr size_t stack_bytes = 256 * 1024;
  const size_t total_stack_bytes = stack_bytes * (workers - 1);
  void* stacks = options.memory->allocate(total_stack_bytes, err);
  if (!stacks) return false;
  struct stack_owner {
    memory_budget& memory;
    void* pointer;
    ~stack_owner() { memory.deallocate(pointer); }
  } stack_lifetime{*options.memory, stacks};
  native_worker states[64];
  ogi::thread threads[63];
  size_t started = 0;
  bool spawned = true;
  for (uint32_t i = 0; i != workers; ++i) {
    states[i] = {&options, &output, &batches, input, i, workers};
    if (!i) continue;
    ogi::thread_attr attr;
    auto placed = attr.set_stack<ogi::capi::expected_policy>(
        static_cast<uint8_t*>(stacks) + (i - 1) * stack_bytes, stack_bytes);
    if (!placed) { spawned = false; break; }
    auto* state = &states[i];
    auto launched = ogi::thread::create<ogi::capi::expected_policy>(attr,
                                                                 [state] { state->run(); });
    if (!launched) { spawned = false; break; }
    threads[started++] = ogi::move(*launched);
  }
  if (spawned) states[0].run();
  for (size_t i = 0; i != started; ++i) threads[i].join();
  if (!spawned)
    return fail(err, errc::resource_limit, input.offset, "cannot start bounded native worker");
  for (uint32_t i = 0; i != workers; ++i)
    if (!states[i].okay) { err = states[i].problem; return false; }
  output.metrics.workers_used = workers;
  output.metrics.worker_stack_bytes = total_stack_bytes;
  return true;
}

}  // namespace

bool load_native(byte_view input, const load_options& options, graph& output,
                 error& err) noexcept {
  if (!options.memory)
    return fail(err, errc::resource_limit, input.offset, "native importer needs a memory budget");
  if (!options.workers || options.workers > 64)
    return fail(err, errc::resource_limit, input.offset, "native worker budget must be 1..64");
  if (input.size && !input.data)
    return fail(err, errc::malformed, input.offset, "null native input");
  const auto start = clock_ns();
  buffer<int64_t> source_ids(*options.memory, true);
  buffer<decode_batch> batches(*options.memory, true);
  decoder scan{options, err, nullptr, &source_ids,
               options.workers > 1 ? &batches : nullptr};
  const protobuf::slice raw{input.data, input.size, input.offset};
  if (!scan.parse(raw)) return false;
  if (source_ids.size() > 1) ogi::sort_in_place(source_ids.begin(), source_ids.end());
  size_t unique = 0;
  for (size_t i = 0; i != source_ids.size(); ++i)
    if (!unique || source_ids[i] != source_ids[unique - 1]) source_ids[unique++] = source_ids[i];
  if (unique > options.max_nodes)
    return fail(err, errc::resource_limit, input.offset, "native node limit exceeded");
  if (!source_ids.resize(unique, err)) return false;
  scan.counts.nodes = unique;
  const auto scanned = clock_ns();
  if (!output.initialize(scan.counts, options, err)) return false;
  output.format = source_format::native;
  for (size_t i = 0; i != unique; ++i) output.nodes[i].source_id = source_ids[i];
  source_ids = buffer<int64_t>{};
  const uint32_t workers = batches.size() > 1
      ? uint32_t(batches.size() < options.workers ? batches.size() : options.workers) : 1;
  decoder fill{options, err, &output};
  if (workers > 1) {
    fill.skip_edges = true;
    fill.string_cursor = scan.mutation_string_count;
  }
  if (!fill.parse(raw)) return false;
  uint64_t sample_offset = 0;
  for (uint64_t i = 0; i != output.nodes.size(); ++i) {
    auto& node = output.nodes[i];
    node.samples_begin = sample_offset;
    sample_offset += node.sample_count;
    node.sample_count = 0;
  }
  if (sample_offset != output.samples.size())
    return fail(err, errc::invalid_graph, input.offset, "native sample plan mismatch");
  if (!fill.fill_samples(raw)) return false;
  if (workers > 1 && !decode_parallel(raw, options, output, batches, workers, err)) return false;
  if ((workers == 1 && (fill.edge_cursor != output.edges.size() ||
      fill.mutation_cursor != output.mutations.size() ||
      fill.allele_cursor != output.alleles.size())) ||
      fill.string_cursor != output.strings.size())
    return fail(err, errc::invalid_graph, input.offset, "native decode plan mismatch");
  output.metrics.scan_ns = scanned - start;
  output.metrics.source_records = scan.counts.edges;
  output.metrics.copied_bytes = scan.counts.strings;
  const bool repaired = native_detail::repair_imported_clades(output, options, err);
  output.metrics.materialize_ns = clock_ns() - scanned;
  return repaired;
}

}  // namespace ogi_phylo
