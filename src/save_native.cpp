#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/io/protobuf_writer.hpp>
#include "native_writer_internal.hpp"

namespace ogi_phylo {
namespace {
using ogi::io::protobuf::varint_size;
uint64_t scalar_size(uint64_t value) noexcept { return 1 + varint_size(value); }
bool add_size(uint64_t& value, uint64_t count, error& err) noexcept {
  return checked_add(value, count, value) || fail(err, errc::overflow, 0, "protobuf output size overflow");
}
bool text_size(uint64_t& value, uint64_t count, error& err) noexcept {
  return add_size(value, 1 + varint_size(count), err) && add_size(value, count, err);
}
using native_detail::writer;
bool write_text(writer& out,const graph& g,uint8_t field,text_ref value) noexcept {
  if(!out.message(field,value.size))return false;
  for(uint64_t i=0;i<value.size;++i)if(!out.byte(g.strings[value.offset+i]))return false;
  return true;
}
bool valid_text(const graph& g, text_ref value) {
  return value.offset <= g.strings.size() && value.size <= g.strings.size() - value.offset;
}
bool mutation_size(const graph& g, const mutation& m, uint64_t& count, error& err) {
  if (!valid_text(g, m.chromosome) || m.alleles_begin > g.alleles.size() ||
      m.allele_count > g.alleles.size() - m.alleles_begin)
    return fail(err, errc::invalid_graph, 0, "invalid native output mutation range");
  count = scalar_size(uint64_t(int64_t(m.position))) + scalar_size(uint64_t(int64_t(m.parent)));
  uint64_t packed{};
  for (uint64_t i = 0; i < m.allele_count; ++i)
    if (!add_size(packed, varint_size(uint64_t(int64_t(g.alleles[m.alleles_begin + i]))), err)) return false;
  return text_size(count, packed, err) && (!m.chromosome.size || text_size(count, m.chromosome.size, err));
}
bool write_mutation(writer& out, const graph& g, const mutation& m, uint64_t count) {
  if (!out.message(5, count) || !out.scalar(1, uint64_t(int64_t(m.position))) ||
      !out.scalar(2, uint64_t(int64_t(m.parent)))) return false;
  uint64_t packed{};
  for (uint64_t i = 0; i < m.allele_count; ++i) packed += varint_size(uint64_t(int64_t(g.alleles[m.alleles_begin + i])));
  if (!out.message(3, packed)) return false;
  for (uint64_t i = 0; i < m.allele_count; ++i)
    if (!out.integer(uint64_t(int64_t(g.alleles[m.alleles_begin + i])))) return false;
  return !m.chromosome.size || write_text(out, g, 5, m.chromosome);
}

// The shared encoder knows only dense output topology and borrowed payload.
// The view adapter is intentionally not a graph conversion or a semantic
// validator: callers establish the immutable, verified-source contract first.
struct owned_projection {
  const graph& source;
  bool ready() const noexcept { return source.finalized; }
  uint64_t nodes() const noexcept { return source.nodes.size(); }
  uint64_t edges() const noexcept { return source.edges.size(); }
  bool ua(const node*& out, error& err) const noexcept {
    if (!nodes() || source.root >= nodes())
      return fail(err, errc::invalid_graph, 0, "invalid native output root");
    out = &source.nodes[source.root];
    return (out->kind == node_kind::ua && !out->incoming_count) ||
      fail(err, errc::invalid_graph, source.root, "invalid native output universal ancestor");
  }
  bool node_at(uint64_t i, const node*& out, error&) const noexcept { out = &source.nodes[i]; return true; }
  bool edge_at(uint64_t i, const edge*& out, uint64_t& parent, uint64_t& child, error&) const noexcept {
    out = &source.edges[i]; parent = out->parent; child = out->child; return true;
  }
};
struct view_projection {
  const sampled_tree_view& view;
  const graph& source;
  bool ready() const noexcept {
    return view.usable() && source.finalized && view.node_count() <= source.nodes.size() &&
      view.edge_count() <= source.edges.size();
  }
  uint64_t nodes() const noexcept { return view.node_count(); }
  uint64_t edges() const noexcept { return view.edge_count(); }
  bool ua(const node*& out, error& err) const noexcept {
    // A verified sampled view begins at dense node0, which must map to the
    // source's ACTUAL UA. Check both bounds before reading its payload; neither
    // a raw source_id nor an arbitrary first selected node certifies a root.
    if (!nodes() || view.root() != 0 || source.root >= source.nodes.size() ||
        view.source_node_id(0) != source.root)
      return fail(err, errc::invalid_graph, 0, "invalid native output view root");
    out = &source.nodes[source.root];
    return (out->kind == node_kind::ua && !out->incoming_count) ||
      fail(err, errc::invalid_graph, source.root, "invalid native output view universal ancestor");
  }
  bool node_at(uint64_t i, const node*& out, error& err) const noexcept {
    if (view.source_node_id(i) >= source.nodes.size())
      return fail(err, errc::invalid_graph, i, "invalid native output view node");
    out = &view.node_payload(i); return true;
  }
  bool edge_at(uint64_t i, const edge*& out, uint64_t& parent, uint64_t& child, error& err) const noexcept {
    if (view.source_edge_id(i) >= source.edges.size())
      return fail(err, errc::invalid_graph, i, "invalid native output view edge");
    out = &view.edge_payload(i);
    // edge_parent/child consult source-indexed remapping, so check source
    // endpoints first, then prove the returned dense IDs invert correctly.
    if (out->parent >= source.nodes.size() || out->child >= source.nodes.size())
      return fail(err, errc::invalid_graph, i, "invalid native output source endpoint");
    parent = view.edge_parent(i); child = view.edge_child(i);
    if (parent >= nodes() || child >= nodes() || view.source_node_id(parent) != out->parent ||
        view.source_node_id(child) != out->child)
      return fail(err, errc::invalid_graph, i, "invalid native output view endpoint");
    return true;
  }
};

template<class Projection>
bool save_projection(const Projection& projection, const char* path, memory_budget& memory,
                     error& err, native_save_metrics& metrics,
                     const root_genome_boundary* external_boundary, uint64_t byte_limit,
                     uint64_t* measured = nullptr, char* temporary = nullptr) noexcept {
  const auto& g = projection.source;
  if (!projection.ready() || (!measured && (!path || !*path)) || projection.nodes() > uint64_t(__INT64_MAX__) ||
      projection.edges() > uint64_t(__INT64_MAX__) || !valid_text(g, g.reference_sequence) ||
      !valid_text(g, g.reference_id)) return fail(err, errc::invalid_graph, 0, "native output requires a finalized graph");
  const node* ua{};
  if (!projection.ua(ua, err)) return false;
  // This wire format has no UA-genome field. Validate the actual handle before
  // writer scratch/O_EXCL. Only the explicitly named owned-payload entry point
  // supplies a separately retained seed; the ordinary owned/view APIs do not.
  genome_difference_cursor checked{};
  if (!g.genome_storage.begin_difference(ua->genome, ua->genome, checked, err)) return false;
  if (external_boundary) {
    if (!external_boundary->storage)
      return fail(err, errc::invalid_graph, g.root, "external native output boundary needs its owning store");
    int order{};
    if (!external_boundary->storage->compare(external_boundary->genome, g.genome_storage,
                                             ua->genome, order, err)) return false;
    if (order)
      return fail(err, errc::invalid_graph, g.root, "external native output boundary differs from the actual universal ancestor");
  } else if (ua->genome.count)
    return fail(err, errc::unsupported, g.root, "native output cannot encode a nonreference universal ancestor");
  metrics.nodes = projection.nodes(); metrics.edges = projection.edges();
  uint64_t counted_bytes{};
  const auto measure_field = [&](uint64_t size) noexcept {
    return text_size(counted_bytes, size, err) &&
      (counted_bytes <= byte_limit || fail(err, errc::resource_limit, counted_bytes,
                                         "native output exceeds the serialized byte limit"));
  };
  ogi::io::prepared_output prepared{};
  writer out{memory, err, metrics, prepared, byte_limit};
  if (!measured) {
    if (temporary) {
      if (!out.prepare()) return false;
      if (prepared.create_temporary(path, temporary))
        return fail(err, errc::io, 0, "cannot create native output temporary");
      if (!out.attach()) return false;
    } else if (!out.open(path)) return false;
  }
  for (uint64_t i = 0; i < projection.edges(); ++i) {
    const edge* payload{}; uint64_t parent{}, child{};
    if (!projection.edge_at(i, payload, parent, child, err)) return false;
    const auto& e = *payload;
    if (parent >= projection.nodes() || child >= projection.nodes() || e.clade > uint64_t(__INT64_MAX__) ||
        e.mutation_begin > g.mutations.size() || e.mutation_count > g.mutations.size() - e.mutation_begin)
      return fail(err, errc::invalid_graph, i, "invalid native output edge range");
    if (!add_size(metrics.mutations, e.mutation_count, err)) return false;
    uint64_t count = scalar_size(i) + scalar_size(parent) + scalar_size(e.clade) + scalar_size(child) + 5;
    for (uint64_t j = 0; j < e.mutation_count; ++j) {
      uint64_t nested{};
      const auto& mutation = g.mutations[e.mutation_begin + j];
      if (!mutation_size(g, mutation, nested, err) || !add_size(metrics.alleles, mutation.allele_count, err) ||
          !text_size(count, nested, err)) return false;
    }
    if (measured) {
      if (!measure_field(count)) return false;
      continue;
    }
    if (!out.message(1, count) || !out.scalar(1, i) || !out.scalar(2, parent) ||
        !out.scalar(3, e.clade) || !out.scalar(4, child)) return false;
    for (uint64_t j = 0; j < e.mutation_count; ++j) {
      const auto& m = g.mutations[e.mutation_begin + j]; uint64_t nested{};
      if (!mutation_size(g, m, nested, err) || !write_mutation(out, g, m, nested)) return false;
    }
    const auto bits=ogi::bit_cast<uint32_t>(e.weight);
    if (!out.byte((6 << 3) | 5)) return false;
    for (unsigned shift = 0; shift < 32; shift += 8) if (!out.byte(uint8_t(bits >> shift))) return false;
  }
  for (uint64_t i = 0; i < projection.nodes(); ++i) {
    const node* payload{};
    if (!projection.node_at(i, payload, err)) return false;
    const auto& n = *payload;
    text_ref sample{};
    if (n.kind == node_kind::leaf) {
      if (n.compat_sample_present && !valid_text(g, n.compat_sample))
        return fail(err, errc::invalid_graph, i, "invalid native output sample");
      if (n.sample_count && (n.samples_begin > g.samples.size() || n.sample_count > g.samples.size() - n.samples_begin))
        return fail(err, errc::invalid_graph, i, "invalid native output sample range");
      if (!n.sample_count) {
        if (n.compat_sample_present) sample = n.compat_sample;
        if (!valid_text(g, sample)) return fail(err, errc::invalid_graph, i, "invalid native output sample");
      }
    }
    uint64_t count = scalar_size(i);
    if (n.kind == node_kind::leaf) {
      if (n.sample_count) {
        for (uint64_t j = 0; j < n.sample_count; ++j) {
          const auto alias = g.samples[n.samples_begin + j];
          if (!valid_text(g, alias)) return fail(err, errc::invalid_graph, i, "invalid native output sample");
          if (!text_size(count, alias.size, err)) return false;
        }
      } else if (!text_size(count, sample.size, err)) return false;
    }
    if (measured) {
      if (!measure_field(count)) return false;
      continue;
    }
    if (!out.message(2, count) || !out.scalar(1, i)) return false;
    if (n.kind == node_kind::leaf) {
      if (n.sample_count) {
        for (uint64_t j = 0; j < n.sample_count; ++j)
          if (!write_text(out, g, 2, g.samples[n.samples_begin + j])) return false;
      } else if (!write_text(out, g, 2, sample)) return false;
    }
  }
  if (measured) {
    if ((g.reference_id.size && !measure_field(g.reference_id.size)) || !measure_field(g.reference_sequence.size)) return false;
    *measured = counted_bytes;
    return true;
  }
  if ((!g.reference_id.size || write_text(out, g, 3, g.reference_id)) &&
      write_text(out, g, 4, g.reference_sequence) && out.finish()) {
    return !temporary || !prepared.publish_no_replace() ||
      fail(err, errc::io, 0, "cannot exclusively publish native output");
  }
  return false;
}

template<class Projection>
bool measured_save(const Projection& projection, const char* path, memory_budget& memory,
                   error& err, native_save_metrics& metrics,
                   const root_genome_boundary* external_boundary = nullptr,
                   uint64_t byte_limit = __UINT64_MAX__, char* temporary = nullptr) noexcept {
  metrics = {};
  const auto begin = clock_ns(), allocations = memory.allocation_count(), copies = memory.tracked_copy_bytes();
  const auto saved = save_projection(projection, path, memory, err, metrics, external_boundary, byte_limit, nullptr, temporary);
  metrics.allocations = memory.allocation_count() - allocations;
  metrics.tracked_copy_bytes = memory.tracked_copy_bytes() - copies;
  metrics.total_ns = clock_ns() - begin;
  return saved;
}
}  // namespace

bool save_native(const graph& g, const char* path, memory_budget& memory, error& err,
                 native_save_metrics& metrics) noexcept {
  return measured_save(owned_projection{g}, path, memory, err, metrics);
}
bool save_native_bounded(const graph& g, const char* path, uint64_t byte_limit,
                         memory_budget& memory, error& err, native_save_metrics& metrics) noexcept {
  return measured_save(owned_projection{g}, path, memory, err, metrics, nullptr, byte_limit);
}
bool save_native_bounded_atomic(const graph& g, const char* path, uint64_t byte_limit,
                               memory_budget& memory, error& err, native_save_metrics& metrics) noexcept {
  if (!path || !*path) {
    metrics = {};
    return fail(err, errc::invalid_graph, 0, "native output requires a destination path");
  }
  char temporary[4096];
  const ogi::string_view fragments[]{path, ".XXXXXX"};
  if (!ogi::try_build_c_string(temporary, sizeof(temporary), fragments, 2)) {
    metrics = {};
    return fail(err, errc::overflow, 0, "native temporary output path is too long");
  }
  return measured_save(owned_projection{g}, path, memory, err, metrics, nullptr, byte_limit, temporary);
}
bool measure_native(const graph& g, uint64_t byte_limit, uint64_t& bytes, error& err) noexcept {
  err = {};
  memory_budget unused{0};
  native_save_metrics metrics{};
  return save_projection(owned_projection{g}, nullptr, unused, err, metrics, nullptr, byte_limit, &bytes);
}
bool save_native_with_external_boundary(const graph& g, root_genome_boundary boundary,
                                       const char* path, memory_budget& memory, error& err,
                                       native_save_metrics& metrics) noexcept {
  return measured_save(owned_projection{g}, path, memory, err, metrics, &boundary);
}
bool save_native(const sampled_tree_view& view, const char* path, memory_budget& memory, error& err,
                 native_save_metrics& metrics) noexcept {
  // A blank view has no payload owner to bind into the projection adapter.
  if (!view.source()) {
    metrics = {};
    return fail(err, errc::invalid_graph, 0, "native output requires a verified view");
  }
  return measured_save(view_projection{view, *view.source()}, path, memory, err, metrics);
}
bool save_native(const graph& g, const char* path, memory_budget& memory, error& err) noexcept {
  native_save_metrics metrics{}; return save_native(g, path, memory, err, metrics);
}
bool save_native_with_external_boundary(const graph& g, root_genome_boundary boundary,
                                       const char* path, memory_budget& memory, error& err) noexcept {
  native_save_metrics metrics{};
  return save_native_with_external_boundary(g, boundary, path, memory, err, metrics);
}
bool save_native(const sampled_tree_view& view, const char* path, memory_budget& memory, error& err) noexcept {
  native_save_metrics metrics{}; return save_native(view, path, memory, err, metrics);
}

}  // namespace ogi_phylo
