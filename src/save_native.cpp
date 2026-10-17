#include <ogi_phylo/save_native.hpp>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

namespace ogi_phylo {
namespace {
uint64_t varint_size(uint64_t value) noexcept {
  uint64_t count = 1;
  while (value > 127) { value >>= 7; ++count; }
  return count;
}
uint64_t scalar_size(uint64_t value) noexcept { return 1 + varint_size(value); }
bool add_size(uint64_t& value, uint64_t count, error& err) noexcept {
  return checked_add(value, count, value) || fail(err, errc::overflow, 0, "protobuf output size overflow");
}
bool text_size(uint64_t& value, uint64_t count, error& err) noexcept {
  return add_size(value, 1 + varint_size(count), err) && add_size(value, count, err);
}
class writer {
  int fd_{-1};
  buffer<uint8_t> data_;
  size_t used_{};
  error& err_;
 public:
  writer(memory_budget& memory, error& err) : data_{memory, true}, err_{err} {}
  ~writer() { if (fd_ >= 0) close(fd_); }
  bool open(const char* path) {
    if (!data_.resize(65536, err_)) return false;
    fd_ = ::open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    return fd_ >= 0 || fail(err_, errc::io, 0, "cannot exclusively create native output");
  }
  bool flush() {
    size_t offset{};
    while (offset < used_) {
      auto count = ::write(fd_, data_.data() + offset, used_ - offset);
      if (count < 0 && errno == EINTR) continue;
      if (count <= 0) return fail(err_, errc::io, 0, "native output write failed");
      offset += size_t(count);
    }
    used_ = 0; return true;
  }
  bool byte(uint8_t value) {
    if (used_ == data_.size() && !flush()) return false;
    data_[used_++] = value; return true;
  }
  bool integer(uint64_t value) {
    while (value > 127) { if (!byte(uint8_t(value) | 128)) return false; value >>= 7; }
    return byte(uint8_t(value));
  }
  bool scalar(uint8_t field, uint64_t value) { return byte(uint8_t(field << 3)) && integer(value); }
  bool message(uint8_t field, uint64_t size) { return byte(uint8_t((field << 3) | 2)) && integer(size); }
  bool text(const graph& g, uint8_t field, text_ref value) {
    if (!message(field, value.size)) return false;
    for (uint64_t i = 0; i < value.size; ++i) if (!byte(g.strings[value.offset + i])) return false;
    return true;
  }
  bool finish() {
    if (!flush()) return false;
    auto descriptor = fd_; fd_ = -1;
    return close(descriptor) == 0 || fail(err_, errc::io, 0, "native output close failed");
  }
};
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
  return !m.chromosome.size || out.text(g, 5, m.chromosome);
}
}  // namespace

bool save_native(const graph& g, const char* path, memory_budget& memory, error& err) noexcept {
  if (!g.finalized || !path || !*path || g.nodes.size() > uint64_t(__INT64_MAX__) ||
      g.edges.size() > uint64_t(__INT64_MAX__) || !valid_text(g, g.reference_sequence) ||
      !valid_text(g, g.reference_id)) return fail(err, errc::invalid_graph, 0, "native output requires a finalized graph");
  writer out{memory, err};
  if (!out.open(path)) return false;
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    const auto& e = g.edges[i];
    if (e.parent >= g.nodes.size() || e.child >= g.nodes.size() || e.clade > uint64_t(__INT64_MAX__) ||
        e.mutation_begin > g.mutations.size() || e.mutation_count > g.mutations.size() - e.mutation_begin)
      return fail(err, errc::invalid_graph, i, "invalid native output edge range");
    uint64_t count = scalar_size(i) + scalar_size(e.parent) + scalar_size(e.clade) + scalar_size(e.child) + 5;
    for (uint64_t j = 0; j < e.mutation_count; ++j) {
      uint64_t nested{};
      if (!mutation_size(g, g.mutations[e.mutation_begin + j], nested, err) || !text_size(count, nested, err)) return false;
    }
    if (!out.message(1, count) || !out.scalar(1, i) || !out.scalar(2, e.parent) ||
        !out.scalar(3, e.clade) || !out.scalar(4, e.child)) return false;
    for (uint64_t j = 0; j < e.mutation_count; ++j) {
      const auto& m = g.mutations[e.mutation_begin + j]; uint64_t nested{};
      if (!mutation_size(g, m, nested, err) || !write_mutation(out, g, m, nested)) return false;
    }
    uint32_t bits{}; memcpy(&bits, &e.weight, sizeof(bits));
    if (!out.byte((6 << 3) | 5)) return false;
    for (unsigned shift = 0; shift < 32; shift += 8) if (!out.byte(uint8_t(bits >> shift))) return false;
  }
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    text_ref sample{};
    if (n.kind == node_kind::leaf) {
      if (n.compat_sample_present) sample = n.compat_sample;
      else if (n.sample_count && n.samples_begin < g.samples.size()) sample = g.samples[n.samples_begin];
      if (!valid_text(g, sample)) return fail(err, errc::invalid_graph, i, "invalid native output sample");
    }
    uint64_t count = scalar_size(i);
    if (n.kind == node_kind::leaf && !text_size(count, sample.size, err)) return false;
    if (!out.message(2, count) || !out.scalar(1, i)) return false;
    if (n.kind == node_kind::leaf && !out.text(g, 2, sample)) return false;
  }
  return (!g.reference_id.size || out.text(g, 3, g.reference_id)) && out.text(g, 4, g.reference_sequence) && out.finish();
}

}  // namespace ogi_phylo
