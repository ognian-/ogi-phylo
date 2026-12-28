#include "topology_certify_verify_internal.hpp"
#include "topology_certify_wide.hpp"
#include "topology_bound_internal.hpp"
#include "topology_certify_attainment.hpp"
#include "topology_certify_complement.hpp"
#include "topology_certify_conflict.hpp"
#include "topology_certify_connector.hpp"
#include "topology_certify_dicut.hpp"
#include "topology_certify_intake.hpp"
#include "topology_certify_shells.hpp"
#ifdef LARCH3_RESEARCH_CONTROLS
#include "topology_family_slack.hpp"
#endif

#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/read_fd.hpp>

namespace matsen::larch3::topology_intake {

bool pin_literal(const graph& tree, const buffer<uint64_t>& names, memory_budget& memory, topology_bound_meter& work,
                 ogi::sha256_digest& digest, error& err) noexcept {
  constexpr char domain[]{"larch3-topology-certify-literal:v1"};
  uint64_t words{}, fields{}, bytes{};
  if (!checked_mul(tree.edges.size(), 4, fields) || !checked_add(fields, 4, words) ||
      !checked_add(words, names.size(), words))
    return fail(err, errc::overflow, 0, "literal witness topology pin overflows");
  for (const auto& edge : tree.edges) {
    if (!work.take() || !checked_mul(edge.mutation_count, 2, fields) || !checked_add(words, fields, words))
      return work.stop != topology_bound_stop::none ? false :
        fail(err, errc::overflow, edge.child, "literal witness mutation pin overflows");
  }
  if (!checked_mul(words, 8, bytes) || !checked_add(bytes, sizeof(domain), bytes) || bytes > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "literal witness pin extent overflows");
  buffer<uint8_t> payload{memory, true};
  if (!work.take(bytes) || !payload.resize(size_t(bytes), err)) return false;
  size_t offset{};
  for (const auto byte : domain) payload[offset++] = uint8_t(byte);
  const auto append = [&](uint64_t value) noexcept {
    for (unsigned i = 0; i < 8; ++i) { payload[offset++] = uint8_t(value); value >>= 8; }
  };
  append(tree.nodes.size()); append(tree.edges.size()); append(tree.root); append(names.size());
  for (const auto id : names) append(id);
  for (const auto& edge : tree.edges) {
    if (!work.take(0)) return false;
    append(edge.parent); append(edge.clade); append(edge.child); append(edge.mutation_count);
    for (uint64_t i = 0; i < edge.mutation_count; ++i) {
      const auto& mutation = tree.mutations[edge.mutation_begin + i];
      append(uint64_t(mutation.position)); append(uint64_t(tree.alleles[mutation.alleles_begin]));
    }
  }
  if (offset != payload.size() || !ogi::sha256({payload.data(), payload.size()}, digest))
    return fail(err, errc::invalid_graph, offset, "literal witness pin could not be sealed");
  return work.take(0);
}


} // namespace matsen::larch3::topology_intake

namespace matsen::larch3 {
namespace {

using namespace topology_receipt_detail;

bool check_directed(const frame& proof, topology_bound_input input, uint64_t base,
                    memory_budget& memory, topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  // Read only actual records. No extent from an untrusted header is
  // used to allocate a vertex table or to enumerate a product alphabet.
  dicut_certificate partition{memory};
  fields row{memory};
  size_t sites{}, cuts{}, vertices{};
  for (const auto& rec : proof.rows) {
    if (!work.take()) return false;
    if (rec.kind != row_kind::dicut) continue;
    if (!row.parse(rec.payload, rec.offset, work, err)) return false;
    const auto kind = row.find("kind");
    if (!sites && !cuts && !vertices) {
      dicut_block b{};
      uint64_t width{}, q{}, count{};
      if (kind != "block" || row.entries.size() != 7 || !row.number("width", width, err) ||
          !row.number("cuts", q, err) || !row.number("vertices", count, err) ||
          !row.number("denominator", b.denominator, err) || !row.flag("observed", b.observed, err) ||
          !width || width > topology_block_sites_max || !q || q > dicut_block::capacity ||
          !count || count > proof.rows.size())
        return fail(err, errc::malformed, rec.offset, "invalid directed cut block");
      b.block.count = uint8_t(sites = size_t(width));
      b.cuts = cuts = size_t(q);
      b.vertices = vertices = size_t(count);
      b.first = partition.vertices.size();
      if (!partition.blocks.push(b, err)) return false;
      continue;
    }
    auto& b = partition.blocks[partition.blocks.size() - 1];
    if (sites) {
      if (kind != "site" || row.entries.size() != 3 ||
          !row.number("site", b.block.sites[b.block.count - sites], err))
        return fail(err, errc::malformed, rec.offset, "invalid directed cut site");
      --sites;
    } else if (cuts) {
      if (kind != "cut" || row.entries.size() != 3 || !row.number("mass", b.mass[b.cuts - cuts], err))
        return fail(err, errc::malformed, rec.offset, "invalid directed cut payment");
      --cuts;
    } else {
      dicut_vertex v{};
      if (kind != "vertex" || row.entries.size() != 4 + b.chunks() || !row.number("word", v.word, err) ||
          !row.number("potential", v.potential, err))
        return fail(err, errc::malformed, rec.offset, "invalid directed cut vertex");
      for (size_t j = 0; j < b.chunks(); ++j)
        if (!row.number(dicut_mask::fields[j], v.membership.bits[j], err)) return false;
      if (!partition.vertices.push(v, err)) return false;
      --vertices;
    }
  }
  if (sites || cuts || vertices) return fail(err, errc::malformed, 0, "truncated directed cut block");
  return check_dicut_partition(input, base, partition, memory, work, lower, err);
}

// v4 is a deterministic proof recipe, not a list of trusted distances.
// The verifier materializes the complement from this independent section
// and reruns the complete distance and incompatibility checks.
bool check_shells(const frame& proof, topology_bound_input input, memory_budget& memory,
                  topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  using namespace topology_certify_detail;
  const auto& h = proof.header;
  uint64_t radius{}, distinct{}, charges{}, retained{}, singleton{}, complement{}, total{};
  if (!h.number("shell_radius",radius,err) || !h.number("shell_distinct",distinct,err) ||
      !h.number("shell_charges",charges,err) || !h.number("shell_retained",retained,err) ||
      !h.number("shell_singleton",singleton,err) || !h.number("shell_complement",complement,err) ||
      !h.number("shell_lower",total,err)) return false;
  if (!radius || radius > 512 || proof.counts[size_t(row_kind::shell_site)][0] >= input.sites ||
      proof.counts[size_t(row_kind::shell_group)][0] > proof.counts[size_t(row_kind::shell_site)][0] / 2)
    return fail(err,errc::malformed,h.offset,"invalid shell proof extent");
  buffer<uint64_t> sites{memory,true};
  buffer<topology_shell_group> groups{memory,true};
  fields row{memory};
  for (const auto& item : proof.rows) {
    if (!work.take()) return false;
    if (item.kind == row_kind::shell_site) {
      uint64_t site{};
      if (!row.parse(item.payload,item.offset,work,err) || !row.number("site",site,err)) return false;
      if (row.entries.size() != 2 || !site || site > input.sites ||
          (!sites.empty() && site <= sites[sites.size()-1]))
        return fail(err,errc::malformed,item.offset,"invalid shell site row");
      if (!sites.push(site,err)) return false;
    } else if (item.kind == row_kind::shell_group) {
      topology_shell_group group{};
      if (!row.parse(item.payload,item.offset,work,err) || !row.number("left",group.left,err) ||
          !row.number("right",group.right,err) || !row.number("third",group.third,err)) return false;
      if (row.entries.size() != 4)
        return fail(err,errc::malformed,item.offset,"invalid shell group row");
      if (!groups.push(group,err)) return false;
    }
  }
  topology_shell_report checked{};
  if (!prove_topology_shells(input,sites.data(),sites.size(),groups.data(),groups.size(),radius,
                             memory,work,checked,err)) return false;
  if (!checked.complete || distinct != checked.distinct || charges != checked.shells ||
      retained != checked.retained_lower || singleton != checked.singleton_floor ||
      complement != checked.complement_lower || total != checked.lower)
    return fail(err,errc::malformed,h.offset,"shell claims differ from reconstructed partition");
  lower = checked.lower;
  return true;
}

} // namespace

bool topology_receipt_detail::load_bytes(const char* path, buffer<uint8_t>& bytes, topology_bound_meter& work,
                                         error& err) noexcept {
  if (!work.take()) return false;
  ogi::io::owned_readonly_file file;
  ogi::io::readonly_file_status size{};
  if (file.open_readonly(path,true) || file.inspect(size) || !size.regular || size.negative_size)
    return fail(err, errc::io, 0, "topology verification requires a readable regular file");
  if (!size.bytes || size.bytes > SIZE_MAX)
    return fail(err, errc::malformed, 0, "invalid topology verification input file extent");
  if (!work.take(size.bytes) || !bytes.resize(size_t(size.bytes),err)) return false;
  size_t consumed{};
  while (consumed < bytes.size()) {
    if (!work.take(0)) return false;
    const auto remaining = bytes.size() - consumed;
    const auto read = ogi::io::read_fd_some(file.descriptor(),
        {bytes.data() + consumed,remaining < 16384 ? remaining : 16384});
    if (read.error_number || !read.bytes_read)
      return fail(err, errc::io, consumed, "short read of topology verification input");
    consumed += read.bytes_read;
  }
  if (file.finish()) return fail(err, errc::io, consumed, "cannot close topology verification input");
  return true;
}

namespace {

using topology_bound_detail::partition;

bool check_pairs(const frame& proof, topology_bound_input input, memory_budget& memory,
                 topology_bound_meter& work, uint64_t& lower, error& err, topology_site_prices* prices) noexcept {
  if (!proof.counts[size_t(row_kind::pair)][0]) return true;
  const auto words = size_t(input.leaves / 64 + 1);
  uint64_t slots{};
  if (!checked_mul(words, 8, slots) || slots > SIZE_MAX)
    return fail(err, errc::overflow, words, "topology pair replay mask extent overflows");
  buffer<uint64_t> masks{memory, true};
  buffer<uint8_t> used{memory, true};
  if (!work.take(slots) || !masks.resize(size_t(slots),err) ||
      !work.take(input.sites) || !used.resize(input.sites,err)) return false;
  fields row{memory};
  const auto part = [&](uint64_t site, uint64_t* storage, partition& result) noexcept {
    const auto& column = input.columns[site-1];
    if (!work.take(4 * words) || !work.take(column.size)) return false;
    for (size_t i = 0; i < 4 * words; ++i) storage[i] = 0;
    unsigned states = column.reference_mask;
    for (size_t i = 0; i < column.size; ++i) states |= column.deviations[i].mask;
    const auto index = [&](unsigned mask) noexcept {
      return size_t(__builtin_popcount(states & (mask - 1)));
    };
    auto* reference = storage + words * index(column.reference_mask);
    for (size_t i = 0; i < words; ++i) reference[i] = UINT64_MAX;
    reference[words-1] = UINT64_MAX >> (63 - unsigned(input.leaves % 64));
    for (size_t i = 0; i < column.size; ++i) {
      const auto item = column.deviations[i];
      const auto word = size_t(item.leaf / 64);
      const auto bit = uint64_t{1} << (item.leaf % 64);
      storage[index(item.mask) * words + word] |= bit;
      reference[word] &= ~bit;
    }
    result = {site,storage,0,uint8_t(__builtin_popcount(states))};
    return true;
  };
  for (const auto& item : proof.rows) {
    if (item.kind != row_kind::pair) continue;
    uint64_t left{}, right{};
    if (!row.parse(item.payload,item.offset,work,err) || !row.number("first_site",left,err) ||
        !row.number("second_site",right,err)) return false;
    if (!left || !right || left > input.sites || right > input.sites || left == right ||
        used[left-1] || used[right-1])
      return fail(err, errc::malformed, item.offset, "topology pair repeats or leaves original coordinates");
    partition a{}, b{};
    bool conflict{};
    if (!part(left,masks.data(),a) || !part(right,masks.data() + 4 * words,b) ||
        !topology_bound_detail::incompatible(a,b,words,work,conflict)) return false;
    if (!conflict)
      return fail(err, errc::malformed, item.offset, "projected columns do not prove a topology pair debit");
    used[left-1] = used[right-1] = 1;
    if (!checked_add(lower,1,lower))
      return fail(err, errc::overflow, item.offset, "topology pair proof floor overflows");
  }
  // Each disjoint incompatible pair consumes both site capacities to
  // prove one unit above the distinct-state floor. Only unpaired sites
  // retain a unit price. The enclosing replay controls publication.
  if (prices && prices->allow_pairs && prices->values && prices->count == input.sites &&
      prices->extraction && prices->extraction != &work && prices->extraction->take(input.sites)) {
    for (size_t i = 0; i < input.sites; ++i) prices->values[i] = !used[i];
    prices->numerator = lower;
    prices->denominator = 1;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (prices->rows) prices->rows->sites = input.sites;
#endif
  }
  return true;
}

bool check_cover(const frame& proof, topology_bound_input input, const claim& expected, memory_budget& memory,
                 topology_bound_meter& work, bool price_needed, error& err) noexcept {
  using namespace topology_certify_detail;
  const auto group_rows = proof.counts[size_t(row_kind::group)][0];
  if (!price_needed && !group_rows) return true;
  conflict_basis basis{memory};
  if (price_needed) {
    if (!build_conflicts(input,nullptr,basis,memory,work,err)) return false;
  } else {
    buffer<partition> partitions{memory,true};
    topology_bound_report prepared{};
    if (!prepare_conflict_partitions(input,nullptr,partitions,basis.masks,prepared,work,err) ||
        !work.take(input.sites) || !basis.site_group.resize(input.sites,err)) return false;
    basis.leaves = size_t(input.leaves);
    basis.state_words = size_t(prepared.state_words);
    for (auto& index : basis.site_group) index = UINT64_MAX;
    if (!group_conflict_partitions(partitions.data(),partitions.size(),basis,memory,work,err)) return false;
  }
  bool complete{};
  if (!proof.header.flag("grouping_complete",complete,err)) return false;
  if (complete && group_rows != basis.groups.size())
    return fail(err,errc::malformed,0,"complete topology conflict groups omit an original partition");
  buffer<uint8_t> in_receipt{memory,true};
  if (!work.take(basis.groups.size()) || !in_receipt.resize(basis.groups.size(),err)) return false;
  fields row{memory};
  for (const auto& entry : proof.rows) {
    if (entry.kind != row_kind::group) continue;
    uint64_t site{}, count{};
    if (!row.parse(entry.payload,entry.offset,work,err) || !row.number("representative_site",site,err) ||
        !row.number("weight",count,err)) return false;
    if (!site || site > input.sites || site > basis.site_group.size())
      return fail(err,errc::malformed,entry.offset,"topology conflict group uses a foreign coordinate");
    const auto index = basis.site_group[site-1];
    if (index >= in_receipt.size() || in_receipt[index] || basis.capacities[index] != count)
      return fail(err,errc::malformed,entry.offset,"repeated topology group or wrong original weight");
    in_receipt[index] = 1;
  }
  if (!price_needed) return true;
  cover_result cover{};
  if (!weighted_cover(basis,basis.capacities.data(),memory,work,cover,err,expected.cover)) return false;
  return cover.lower >= expected.cover ||
      fail(err,errc::malformed,0,"weighted conflict cover exceeds the checked cutoff charge");
}

struct connector_claim {
  uint64_t lower{}, steiner_floor{}, genomes{}, components{}, forest{}, packed{}, rows{};
  bool available{}, component_complete{}, packing_complete{}, steiner_complete{};
};

bool legacy_domains(const frame& proof, topology_bound_input input, memory_budget& memory, topology_bound_meter& work,
                    buffer<uint8_t>& retained, connector_claim (&connectors)[2], error& err) noexcept {
  fields row{memory};
  uint64_t packing_count[2]{}, blocks[2]{}, splits[2]{}, rounds[2]{}, cases[2]{};
  const bool partitioning = proof.counts[size_t(row_kind::site)][2] != 0;
  if (partitioning && (!work.take(input.sites) || !retained.resize(input.sites,err))) return false;
  for (auto& site : retained) site = 1;
  for (const auto& item : proof.rows) {
    switch (item.kind) {
      case row_kind::site: {
        uint64_t site{};
        if (!row.parse(item.payload,item.offset,work,err) || !row.number("site",site,err)) return false;
        if (!site || site > input.sites || !retained[site-1])
          return fail(err, errc::malformed, item.offset, "topology complement repeats or leaves original coordinates");
        retained[site-1] = 0;
        break;
      }
      case row_kind::packing:
        ++packing_count[item.domain-1];
        break;
      case row_kind::block:
        ++blocks[item.domain-1];
        break;
      case row_kind::split:
        ++splits[item.domain-1];
        break;
      case row_kind::round:
        ++rounds[item.domain-1];
        break;
      case row_kind::split_case:
        ++cases[item.domain-1];
        break;
      default:
        break;
    }
  }
  for (const auto& item : proof.rows) {
    if (item.kind == row_kind::connector) {
      const auto i = size_t(item.domain-1);
      auto& c = connectors[i];
      if (!row.parse(item.payload,item.offset,work,err) || !row.flag("available",c.available,err) ||
          !row.flag("components_complete",c.component_complete,err) ||
          !row.flag("packing_complete",c.packing_complete,err) ||
          !row.flag("steiner_complete",c.steiner_complete,err) ||
          !row.number("lower",c.lower,err) || !row.number("genomes",c.genomes,err) ||
          !row.number("components",c.components,err) || !row.number("forest_edges",c.forest,err) ||
          !row.number("packed",c.packed,err) || !row.number("packing_rows",c.rows,err) ||
          !row.number("steiner_floor",c.steiner_floor,err)) return false;
      if (c.rows != packing_count[i] || c.rows != c.packed || (i && c.available && !partitioning) ||
          (!c.available && (c.lower || c.genomes || c.components || c.packed || c.steiner_complete)) ||
          (c.available && (!c.genomes || c.genomes > input.leaves + 1 || c.lower < c.genomes - 1)) ||
          (c.component_complete && (c.forest >= c.genomes || c.genomes-c.forest != c.components)) ||
          (c.steiner_complete && (!c.component_complete || c.steiner_floor != c.lower)))
        return fail(err, errc::malformed, item.offset, "inconsistent topology connector receipt");
    } else if (item.kind == row_kind::mixed) {
      const auto i = size_t(item.domain-1);
      uint64_t b{}, s{}, r{}, c{};
      if (!row.parse(item.payload,item.offset,work,err) || !row.number("block_rows",b,err) ||
          !row.number("split_rows",s,err) || !row.number("round_rows",r,err) ||
          !row.number("case_rows",c,err)) return false;
      if (b != blocks[i] || s != splits[i] || r != rounds[i] || c != cases[i])
        return fail(err, errc::malformed, item.offset, "topology mixed proof row count differs");
    }
  }
  // Even a packing that is not needed for the final bracket must not repeat
  // a named rank or refer beyond the additional fixed-reference rank.
  buffer<uint8_t> used{memory,true};
  for (size_t domain = 1; domain <= 2; ++domain) {
    if (!packing_count[domain-1]) continue;
    if (used.empty()) {
      if (!work.take(input.leaves+1) || !used.resize(size_t(input.leaves+1),err)) return false;
    } else {
      if (!work.take(used.size())) return false;
      for (auto& flag : used) flag = 0;
    }
    for (const auto& item : proof.rows) {
      if (item.kind != row_kind::packing || item.domain != domain) continue;
      uint64_t rank{};
      if (!row.parse(item.payload,item.offset,work,err) || !row.number("rank",rank,err)) return false;
      if (rank > input.leaves || used[rank])
        return fail(err, errc::malformed, item.offset, "topology connector packing rank is foreign or repeated");
      used[rank] = 1;
    }
  }
  return true;
}

bool check_complement(const frame& proof, topology_bound_input input, const buffer<uint8_t>& retained,
                      const connector_claim& connector, memory_budget& memory, topology_bound_meter& work,
                      uint64_t& lower, bool& checked, error& err) noexcept {
  using namespace topology_certify_detail;
  const auto summaries = proof.counts[size_t(row_kind::complement_components)][0];
  const auto components = proof.counts[size_t(row_kind::complement_component)][0];
  if (!summaries && !components) return true;
  if (summaries != 1 || retained.empty() || !connector.available)
    return fail(err,errc::malformed,0,"complement component proof has no checked retained partition");
  buffer<uint8_t> included{memory,true};
  if (!work.take(retained.size()) || !included.resize(retained.size(),err)) return false;
  for (size_t i = 0; i < included.size(); ++i) included[i] = uint8_t(!retained[i]);
  buffer<topology_complement_component> verified{memory,true};
  topology_complement_report report{};
  if (!prove_topology_complement_components(input,included.data(),memory,work,verified,report,err)) return false;
  if (!report.complete || verified.size() != components)
    return fail(err,errc::malformed,0,"complement component proof changed its covering rows");

  fields row{memory};
  size_t ordinal{};
  for (const auto& item : proof.rows) {
    if (item.kind == row_kind::complement_components) {
      if (!row.parse(item.payload,item.offset,work,err)) return false;
      const struct { const char* key; uint64_t actual; } numbers[]{
        {"singleton_floor",report.singleton_floor},{"cover_floor",report.cover_floor},{"surplus",report.surplus},
        {"lower",report.lower},{"groups",report.groups},{"conflict_edges",report.conflict_edges},
        {"components",report.components},{"checked_projections",report.checked_projections},
        {"rows",components},{"complete",1}
      };
      for (const auto& entry : numbers) {
        uint64_t value{};
        if (!row.number(entry.key,value,err)) return false;
        if (value != entry.actual)
          return fail(err,errc::malformed,item.offset,"complement component summary differs from replay");
      }
    } else if (item.kind == row_kind::complement_component) {
      if (!row.parse(item.payload,item.offset,work,err)) return false;
      const auto& component = verified[ordinal++];
      const struct { const char* key; uint64_t actual; } numbers[]{
        {"count",component.count},{"genotypes",component.genotypes},{"hamming_components",component.hamming_components},
        {"singleton_floor",component.singleton_floor},{"local_cover",component.local_cover},
        {"connector_floor",component.connector_floor},{"surplus",component.surplus},{"one_connector",component.one_connector}
      };
      for (const auto& entry : numbers) {
        uint64_t value{};
        if (!row.number(entry.key,value,err)) return false;
        if (value != entry.actual)
          return fail(err,errc::malformed,item.offset,"complement component numerical proof differs from replay");
      }
      constexpr const char* keys[]{"site1","site2","site3","site4","site5","site6"};
      static_assert(sizeof(keys) / sizeof(*keys) == topology_complement_component::capacity);
      for (size_t j = 0; j < topology_complement_component::capacity; ++j) {
        uint64_t site{};
        if (!row.number(keys[j],site,err)) return false;
        if (site != component.sites[j])
          return fail(err,errc::malformed,item.offset,"complement component original coordinates differ from replay");
      }
    } else if (item.kind == row_kind::mixed && item.domain == 2) {
      uint64_t checked_base{}, available{}, mixed_floor{};
      if (!row.parse(item.payload,item.offset,work,err) ||
          !row.number("residual_floor",checked_base,err) || !row.number("lower",mixed_floor,err) ||
          !row.number("available",available,err)) return false;
      if (available != 1 || checked_base != report.singleton_floor || mixed_floor != report.lower - report.surplus)
        return fail(err,errc::malformed,item.offset,"complement proof baseline differs from separately charged rows");
    }
  }
  if (!checked_add(connector.lower,report.lower,lower))
    return fail(err,errc::overflow,0,"retained and complement proof sum overflows");
  checked = true;
  return true;
}

struct verification_run {
  const graph& source;
  const graph* witness;
  const char* plan_path;
  memory_budget& memory;
  topology_bound_meter& work;
  topology_receipt_verification& result;
  error& err;
  topology_site_prices* prices{};
  wide_job* discovery{};
  verified_opening* opening{};

  bool error_result() noexcept {
    if (err.code == errc::resource_limit && work.stop == topology_bound_stop::none) {
      work.stop = topology_bound_stop::memory_limit;
      err = {};
    }
    result.stop = work.stop;
    result.work = work.used;
    result.peak_bytes = memory.peak();
    if (err.code != errc::none || work.stop == topology_bound_stop::none) {
      if (err.code == errc::none)
        fail(err,errc::invalid_graph,work.used,"topology receipt check stopped without a reason");
      result.status = topology_receipt_status::invalid;
      result.lower_available = result.upper_available = result.ua_available = result.globally_optimal = false;
      return false;
    }
    result.status = topology_receipt_status::unresolved;
    result.globally_optimal = result.lower_available && result.upper_available && result.lower_bound == result.upper_bound;
    return true;
  }

  bool finite_limits() noexcept {
    if (work.limit && work.limit < UINT64_MAX && work.used <= work.limit &&
        memory.limit() && memory.limit() < UINT64_MAX) return true;
    return fail(err,errc::invalid_graph,0,"topology receipt replay requires finite positive work and bytes");
  }

  void lower(uint64_t floor) noexcept {
    if (!result.lower_available || floor > result.lower_bound) result.lower_bound = floor;
    result.lower_available = true;
  }

  void upper(uint64_t total, uint64_t ua, bool have_ua, bool incumbent = false) noexcept {
    // Equal TOTAL can come from different assignments on the UA edge.
    // Preserve a checked UA on a tie, preferring the receipt's named
    // incumbent when both attainments supply an actual UA.
    if (result.upper_available && (result.upper_bound < total ||
        (result.upper_bound == total && result.ua_available && (!have_ua || !incumbent)))) return;
    result.upper_available = true;
    result.upper_bound = total;
    result.actual_ua = have_ua ? ua : 0;
    result.ua_available = have_ua;
  }

  bool score_source(const frame& proof, const claim& expected, topology_bound_input input,
                    const buffer<uint64_t>& leaves) noexcept {
    buffer<topology_attainment_choice> choices{memory, true};
    fields row{memory};
    for (const auto& item : proof.rows) {
      if (item.kind != row_kind::choice) continue;
      topology_attainment_choice one{};
      if (!row.parse(item.payload,item.offset,work,err) || !row.number("parent",one.parent,err) ||
          !row.number("group",one.group,err) || !row.number("edge",one.edge,err) ||
          !choices.push(one,err)) return false;
    }
    if (!expected.source_score) {
      if (!choices.empty())
        return fail(err,errc::malformed,0,"topology receipt contains Source choices without a scored derivation");
      return true;
    }
    if (choices.empty())
      return fail(err,errc::malformed,0,"topology receipt omits the scored Source derivation");
    uint64_t total{}, ua{};
    if (!replay_topology_attainment(source,input,leaves.data(),choices.data(),choices.size(),expected.source,
                                    memory,work,total,ua,err)) return false;
    if (total != expected.source_total || (expected.source_ua_available && ua != expected.source_ua))
      return fail(err,errc::malformed,0,"checked Source TOTAL or UA differs from its receipt");
    upper(total,ua,expected.source_ua_available,expected.incumbent == topology_incumbent_kind::source);
    if (expected.incumbent == topology_incumbent_kind::source &&
        (total != expected.upper || expected.have_ua != expected.source_ua_available ||
         (expected.have_ua && ua != expected.ua)))
      return fail(err,errc::malformed,0,"Source attainment differs from the claimed upper endpoint");
    if (expected.have_upper && total < expected.upper)
      return fail(err,errc::malformed,0,"receipt upper exceeds its own checked Source witness");
    return true;
  }

  bool score_witness(const claim& expected, const buffer<uint64_t>& leaves, bool& unresolved) noexcept {
    if (!expected.witness_pin) return true;
    if (!witness) {
      unresolved |= expected.incumbent == topology_incumbent_kind::witness;
      return true;
    }
    using namespace topology_intake;
    buffer<uint64_t> witness_names{memory,true};
    uint64_t total{}, ua{};
    ogi::sha256_digest pin{};
    if (!collect_leaves(*witness,true,witness_names,work,err) ||
        !same_observations(source,leaves,*witness,witness_names,work,err) ||
        !check_routes(*witness,memory,work,&total,&ua,err) ||
        !pin_literal(*witness,witness_names,memory,work,pin,err)) return false;
    if (!same_digest(pin,expected.witness))
      return fail(err,errc::malformed,0,"checked literal witness pin differs from its receipt");
    if (expected.incumbent == topology_incumbent_kind::witness && (total != expected.upper || ua != expected.ua))
      return fail(err,errc::malformed,0,"literal witness TOTAL or UA differs from its claimed endpoint");
    upper(total,ua,true,expected.incumbent == topology_incumbent_kind::witness);
    return true;
  }

  bool verify(byte_view receipt, string_view name) noexcept {
    if (!finite_limits()) return error_result();
    if (!receipt.data || !receipt.size)
      return fail(err,errc::malformed,0,"empty topology receipt"), error_result();
    frame proof{memory};
    claim expected{};
    if (!proof.read({reinterpret_cast<const char*>(receipt.data),receipt.size},name,memory,work,err) ||
        !expected.decode(proof,err)) return error_result();
    result.proof_version = expected.version;
    bool unresolved{!expected.identity};
    if (!expected.identity) return complete(expected,unresolved);

    using namespace topology_intake;
    topology_bound_report basis{};
    buffer<uint64_t> leaves{memory,true};
    buffer<topology_bound_column> columns{memory,true};
    buffer<topology_bound_deviation> deviations{memory,true};
    uint64_t entries{};
    if (!collect_leaves(source,false,leaves,work,err) ||
        !check_routes(source,memory,work,nullptr,nullptr,err) ||
        !census(source,leaves,columns,entries,memory,work,basis,err)) return error_result();
    if (expected.leaves != basis.leaves || expected.sites != basis.sites || expected.active != basis.active_sites ||
        !same_digest(expected.observation,basis.observations_sha256) ||
        !same_digest(expected.reference,basis.reference_sha256) ||
        (expected.have_lower && expected.base != basis.distinct_floor)) {
      fail(err,errc::malformed,0,"topology receipt named observation basis differs from Source");
      return error_result();
    }
    if (expected.have_lower) lower(basis.distinct_floor);
    if (expected.plan_pin && plan_path) {
      buffer<uint8_t> plan{memory,true};
      ogi::sha256_digest actual{};
      if (!load_bytes(plan_path,plan,work,err) || !work.take(plan.size())) return error_result();
      if (!ogi::sha256({plan.data(),plan.size()},actual) || !same_digest(actual,expected.plan)) {
        fail(err,errc::malformed,0,"topology receipt plan SHA-256 differs");
        return error_result();
      }
    }
    if (!score_witness(expected,leaves,unresolved) ||
        !gather_columns(source,leaves,columns,entries,memory,deviations,work,err)) return error_result();
    const topology_bound_input input{columns.data(),columns.size(),leaves.size()};
    if (!score_source(proof,expected,input,leaves)) return error_result();
    if (expected.version == 4) {
      uint64_t shell_floor{};
      if (!check_shells(proof,input,memory,work,shell_floor,err)) return error_result();
      lower(shell_floor);
    }

    uint64_t pair_floor = basis.distinct_floor;
    const auto checked_pairs = check_pairs(proof,input,memory,work,pair_floor,err,
                                           expected.version == 2 ? prices : nullptr);
    if (expected.have_lower) lower(pair_floor);
    if (!checked_pairs) return error_result();
    uint64_t counted{}, cover_floor{};
    const bool counted_first = expected.cover && proof.counts[size_t(row_kind::count_block)][0];
    if (counted_first) {
      if (!check_multiblock(proof,input,basis.distinct_floor,memory,work,counted,err)) return error_result();
      if (expected.have_lower && counted) lower(counted);
    }
    if (!checked_add(basis.distinct_floor,expected.cover,cover_floor)) {
      fail(err,errc::overflow,0,"topology conflict cover floor overflows");
      return error_result();
    }
    const bool cover_needed = expected.cover && (!result.lower_available || result.lower_bound < cover_floor);
    if (!check_cover(proof,input,expected,memory,work,cover_needed,err)) return error_result();
    if (cover_needed && expected.have_lower) lower(cover_floor);

    buffer<uint8_t> retained{memory,true};
    connector_claim connectors[2]{};
    if (!legacy_domains(proof,input,memory,work,retained,connectors,err)) return error_result();
    for (size_t i = 0; i < 2; ++i) {
      const auto& got = connectors[i];
      if (!got.available) continue;
      topology_connector_report checked{};
      buffer<uint64_t> packing{memory,true};
      if (!topology_certify_detail::evaluate_topology_connectors(input,i ? retained.data() : nullptr,
          memory,work,packing,checked,got.steiner_complete,err))
        return error_result();
      if (!checked.available || got.genomes != checked.genomes ||
          (got.component_complete && (!checked.components_complete || got.components != checked.components)) ||
          got.lower > checked.lower || (got.steiner_complete &&
          (!checked.steiner_complete || got.steiner_floor != checked.steiner_floor))) {
        fail(err,errc::malformed,0,"topology connector claims exceed its checked graph");
        return error_result();
      }
      if (!i && expected.have_lower) lower(got.lower);
      if (!i && expected.incumbent == topology_incumbent_kind::connector) {
        if (!got.steiner_complete || got.steiner_floor != expected.upper) {
          fail(err,errc::malformed,0,"missing exact connector attainment for promised upper");
          return error_result();
        }
        upper(got.steiner_floor,0,false);
      }
    }

    uint64_t complement_floor{};
    bool complement_checked{};
    if (!check_complement(proof,input,retained,connectors[1],memory,work,complement_floor,complement_checked,err))
      return error_result();
    if (expected.have_lower && complement_checked) lower(complement_floor);
    if (!counted_first) {
      if (!check_multiblock(proof,input,basis.distinct_floor,memory,work,counted,err)) return error_result();
      if (expected.have_lower && counted) lower(counted);
    }
    auto legacy_target = expected.target;
    auto legacy_target_available = expected.have_target;
    if (expected.incumbent == topology_incumbent_kind::refinement &&
        (!proof.header.number("pre_refinement_target",legacy_target,err) ||
         !proof.header.flag("pre_refinement_target_available",legacy_target_available,err))) return error_result();
    if (expected.incumbent == topology_incumbent_kind::refinement &&
        (legacy_target_available ? legacy_target < expected.upper : legacy_target != 0)) {
      fail(err,errc::malformed,0,"refinement receipt uses a stale pre-refinement target");
      return error_result();
    }
    legacy_scope legacy{memory};
    if (!check_legacy(proof,input,nullptr,1,legacy_target_available,legacy_target,
                      result.lower_available ? result.lower_bound : 0,memory,work,legacy,err))
      return error_result();
    if (expected.have_lower && legacy.lower) lower(legacy.lower);
    bool other_legacy_open{};
    if (!complement_checked) {
      legacy_scope other{memory};
      const auto retained_floor = connectors[1].lower;
      const bool target_needed = legacy_target_available && retained_floor <= legacy_target;
      const auto target = target_needed ? legacy_target - retained_floor : 0;
      const auto redundant = result.lower_available && result.lower_bound > retained_floor ?
          result.lower_bound - retained_floor : 0;
      buffer<uint8_t> complement{memory,true};
      if (!retained.empty()) {
        if (!work.take(retained.size()) || !complement.resize(retained.size(),err)) return error_result();
        for (size_t i = 0; i < complement.size(); ++i) complement[i] = uint8_t(!retained[i]);
      }
      if (!check_legacy(proof,input,complement.data(),2,target_needed,target,redundant,memory,work,other,err))
        return error_result();
      uint64_t total{};
      if (!checked_add(other.lower,retained_floor,total)) {
        fail(err,errc::overflow,0,"legacy retained and complement lower overflows");
        return error_result();
      }
      if (expected.have_lower && total) lower(total);
      other_legacy_open = !other.complete;
    }
    refinement_check refinement{};
    if (!check_refinements(proof,input,&legacy,nullptr,0,memory,work,refinement,err)) return error_result();
    unresolved |= refinement.unresolved;
    if (expected.have_lower && refinement.lower) lower(refinement.lower);
    structural_check structural{memory};
    const auto checked_structure = check_structure(proof,input,memory,work,structural,err);
    if (expected.have_lower && structural.lower) lower(structural.lower);
    if (!checked_structure) return error_result();
    weighted_check weighted{memory};
    const auto checked_weighted = check_weighted(proof,input,structural,memory,work,weighted,err);
    if (expected.have_lower && weighted.lower) lower(weighted.lower);
    if (!checked_weighted) return error_result();
    unresolved |= !structural.complete || !weighted.complete;
    uint64_t refreshed = result.lower_available ? result.lower_bound : 0;
    // Cutoff transcripts were issued before any mixed packing. Replaying a
    // different target here could reopen an unfinished final attempt.
    auto prior = expected;
    if (hybrid_version(expected.version) || expected.version == 7) {
      if (!proof.header.number(expected.version == 7 ? "dicut_prior" : "hybrid_prior",prior.lower,err))
        return error_result();
      if (prior.lower < expected.base || prior.lower > expected.lower) {
        fail(err,errc::malformed,0,"prior lower bound leaves the claimed interval");
        return error_result();
      }
    }
    const auto repriced = check_reprices(proof,prior,input,structural,weighted,memory,work,refreshed,
                                         refinement,unresolved,err);
    if (expected.have_lower && refreshed) lower(refreshed);
    if (expected.incumbent == topology_incumbent_kind::refinement && refinement.upper_available)
      upper(refinement.upper,0,false);
    if (!repriced) return error_result();
    if (expected.version == 7) {
      uint64_t directed{};
      if (!check_directed(proof, input, basis.distinct_floor, memory, work, directed, err)) return error_result();
      if (directed != expected.lower || directed <= prior.lower ||
          (!unresolved && (!result.lower_available || result.lower_bound < prior.lower))) {
        fail(err, errc::malformed, 0, "directed cut receipt differs from its checked endpoints");
        return error_result();
      }
      lower(directed);
    } else if (hybrid_version(expected.version)) {
      if (!structural.complete || !weighted.complete) return complete(expected,true);
      uint64_t mixed{};
      bool finished{};
      if (!check_hybrid(proof,input,structural,weighted,memory,work,mixed,finished,err,prices)) return error_result();
      if (!finished) return complete(expected,true);
      const bool missing_prior = !result.lower_available || result.lower_bound < prior.lower;
      if ((missing_prior && !unresolved) || expected.lower != (mixed > prior.lower ? mixed : prior.lower)) {
        fail(err,errc::malformed,0,"mixed capacity receipt differs from its checked endpoints");
        return error_result();
      }
      lower(mixed);
    }
    if (expected.incumbent == topology_incumbent_kind::refinement &&
        (!refinement.upper_available || refinement.upper != expected.upper)) {
      if (unresolved) return complete(expected,true);
      fail(err,errc::malformed,0,"refinement upper endpoint lacks exact original-column attainment");
      return error_result();
    }
    if ((legacy.lower < expected.lower && !legacy.complete) || other_legacy_open)
      unresolved |= !result.lower_available || result.lower_bound < expected.lower;
    if (!complete(expected,unresolved)) return false;
    if (opening && result.status == topology_receipt_status::verified && expected.have_lower &&
        structural.complete && weighted.complete) {
      opening->expected = expected;
      opening->proof = static_cast<frame&&>(proof);
      opening->columns = static_cast<buffer<topology_bound_column>&&>(columns);
      opening->deviations = static_cast<buffer<topology_bound_deviation>&&>(deviations);
      opening->structure = static_cast<topology_structure_bank&&>(structural.bank);
      opening->weights = static_cast<topology_weighted_bank&&>(weighted.proof.bank);
      opening->input = input;
    }
    if (!discovery || result.status != topology_receipt_status::verified) return true;
    if (expected.version == 7 && structural.bank.blocks.empty()) return true;
    // A checked literal tree can guide the choice of two-site cores. Its
    // charges never enter the proof or constrain a new topology.
    // Keep witness ordering and its intake cost identical for all arms
    // of an instrumented comparison, including the ordinary control.
    if (discovery->automatic && (discovery->automatic->options.guards ||
                                 discovery->automatic->options.probe != probe_policy::off)) {
      auto& counts = discovery->guard_counts;
      counts.clear();
      const auto* tree = expected.incumbent == topology_incumbent_kind::source ? &source :
                         expected.incumbent == topology_incumbent_kind::witness ? witness : nullptr;
      if (tree && tree->edges.size() + 1 == tree->nodes.size() &&
          tree->mutations.size() == expected.upper) {
        if (!work.take(input.sites) || !counts.resize(input.sites,err) ||
            !work.take(tree->mutations.size())) return error_result();
        for (auto& value : counts) value = 0;
        for (const auto& m : tree->mutations) {
          if (m.position <= 0 || size_t(m.position) > counts.size()) {
            counts.clear();
            break;
          }
          ++counts[m.position - 1];
        }
      }
    }
    return extend_verified(proof,expected,input,structural.bank,weighted.proof.bank,
                           memory,work,*discovery,err) || error_result();
  }

  bool complete(const claim& expected, bool unresolved) noexcept {
    if ((result.lower_available && result.upper_available && result.lower_bound > result.upper_bound) ||
        (expected.have_upper && result.upper_available && result.upper_bound < expected.upper)) {
      fail(err,errc::malformed,0,"topology receipt bracket contradicts checked evidence");
      return error_result();
    }
    // Archive verification answers the bound the receipt asserted. A newer
    // checker may independently rederive a stronger lower along that path.
    if (expected.have_lower && result.lower_available && result.lower_bound > expected.lower)
      result.lower_bound = expected.lower;
    unresolved |= work.stop != topology_bound_stop::none;
    const bool lower_missing = expected.have_lower && (!result.lower_available || result.lower_bound != expected.lower);
    const bool upper_missing = expected.have_upper && (!result.upper_available || result.upper_bound != expected.upper ||
        (expected.have_ua && (!result.ua_available || result.actual_ua != expected.ua)));
    if (!unresolved && (lower_missing || upper_missing)) {
      fail(err,errc::malformed,0,"topology receipt endpoints lack replayed proof");
      return error_result();
    }
    result.status = unresolved ? topology_receipt_status::unresolved : topology_receipt_status::verified;
    result.globally_optimal = result.lower_available && result.upper_available && result.lower_bound == result.upper_bound;
    result.work = work.used;
    result.stop = work.stop;
    result.peak_bytes = memory.peak();
    return true;
  }
};

} // namespace

bool topology_receipt_detail::capture_opening(const graph& source, const graph* witness, const char* path,
                                             memory_budget& memory, topology_bound_meter& work,
                                             verified_opening& out, error& err) noexcept {
  topology_receipt_verification result{};
  verification_run run{source, witness, nullptr, memory, work, result, err, nullptr, nullptr, &out};
  out.input = {};
  if (!run.finite_limits() || !load_bytes(path, out.receipt, work, err) ||
      !run.verify({out.receipt.data(), out.receipt.size()}, {})) return false;
  return (result.status == topology_receipt_status::verified && out.input.columns) ||
         fail(err, errc::malformed, 0, "refit requires a fully verified receipt with structural and weighted premises");
}

bool topology_receipt_detail::discover_from_receipt(
    const graph& source, const graph* witness, const char* path, memory_budget& memory,
    topology_bound_meter& work, topology_receipt_verification& result, wide_job& job, error& err) noexcept {
  result = {};
  err = {};
  job.candidate.clear();
  verification_run run{source,witness,nullptr,memory,work,result,err,nullptr,&job};
  buffer<uint8_t> receipt{memory,true};
  if (!run.finite_limits() || !load_bytes(path,receipt,work,err)) return run.error_result();
  const bool ok = run.verify({receipt.data(),receipt.size()},"S");
  if (!ok || result.status != topology_receipt_status::verified) job.candidate.clear();
  return ok;
}

bool verify_topology_receipt(const graph& source, const graph* witness, byte_view receipt,
                             string_view name, const char* plan_path, memory_budget& memory,
                             topology_bound_meter& work, topology_receipt_verification& result,
                             error& err, topology_site_prices* prices) noexcept {
  result = {};
  err = {};
  topology_site_prices pending{};
  if (prices) {
    prices->numerator = prices->denominator = 0;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (prices->rows) prices->rows->reset();
#endif
    pending = *prices;
  }
  verification_run run{source,witness,plan_path,memory,work,result,err,prices ? &pending : nullptr};
  const bool okay = run.verify(receipt,name);
  if (okay && prices && result.status == topology_receipt_status::verified) {
    prices->numerator = pending.numerator;
    prices->denominator = pending.denominator;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (prices->rows) prices->rows->ready = pending.denominator != 0;
#endif
  }
  return okay;
}

bool verify_topology_receipt_file(const graph& source, const graph* witness, const char* path,
                                  string_view name, const char* plan_path, memory_budget& memory,
                                  topology_bound_meter& work, topology_receipt_verification& result,
                                  error& err, topology_site_prices* prices) noexcept {
  result = {};
  err = {};
  topology_site_prices pending{};
  if (prices) {
    prices->numerator = prices->denominator = 0;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (prices->rows) prices->rows->reset();
#endif
    pending = *prices;
  }
  verification_run run{source,witness,plan_path,memory,work,result,err,prices ? &pending : nullptr};
  buffer<uint8_t> receipt{memory,true};
  if (!run.finite_limits() || !load_bytes(path,receipt,work,err)) return run.error_result();
  const bool okay = run.verify({receipt.data(),receipt.size()},name);
  if (okay && prices && result.status == topology_receipt_status::verified) {
    prices->numerator = pending.numerator;
    prices->denominator = pending.denominator;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (prices->rows) prices->rows->ready = pending.denominator != 0;
#endif
  }
  return okay;
}

} // namespace matsen::larch3
