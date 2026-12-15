#include "larch3_joint_g4.hpp"
#include "larch3_joint_profile.hpp"
#include "topology_certify_intake.hpp"
#include "topology_certify_refinement.hpp"

#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using ogi::string_view;
using digest = ogi::sha256_digest;
constexpr uint64_t max_file = 512ULL << 20;
constexpr string_view shape_magic{"LARCH3-G4-1 shape\n"}, coverage_magic{"LARCH3-G4-1 coverage\n"};

bool invalid(error& err) noexcept {
  return fail(err, errc::malformed, 0, "invalid G4 receipt or mismatched proof source");
}

bool read_file(const char* path, io::owned_readonly_file& file, uint64_t cap, topology_bound_meter& work,
               error& err) noexcept {
  io::readonly_file_status s{};
  if (file.open_readonly(path, true) || file.inspect(s) || !s.regular || s.negative_size || !s.bytes)
    return fail(err, errc::io, 0, "cannot inspect G4 evidence");
  if (s.bytes > cap) return invalid(err);
  return work.take(s.bytes) &&
         (!file.map_readonly(s.bytes) || fail(err, errc::io, 0, "cannot map G4 evidence"));
}

void hex(const digest& pin, char (&out)[65]) noexcept {
  constexpr char digits[] = "0123456789abcdef";
  for (size_t i = 0; i < 32; ++i) {
    out[i * 2] = digits[pin.bytes[i] >> 4];
    out[i * 2 + 1] = digits[pin.bytes[i] & 15];
  }
  out[64] = 0;
}

// Canonical decimal records. Rebuild every byte after numerical replay,
// including the original site numbers, zeros in unused slots and trace.
// The input only gets to select the method and the proposed shape panel.
struct document {
  char bytes[16384]{};
  size_t used{};
  bool text(string_view value) noexcept {
    if (value.size() > sizeof(bytes) - used) return false;
    for (size_t i = 0; i < value.size(); ++i)
      bytes[used++] = value[i];
    return true;
  }
  bool pin(const digest& value) noexcept {
    char out[65];
    hex(value, out);
    return text(out) && text("\n");
  }
  template <class... T> bool row(T... values) noexcept {
    const uint64_t numbers[]{uint64_t(values)...};
    for (size_t i = 0; i < sizeof...(values); ++i) {
      char digits[20];
      const auto n = ogi::try_format_decimal_u64_padded(digits, sizeof(digits), numbers[i], 1);
      if (!n || (i && !text(" ")) || !text({digits, *n})) return false;
    }
    return text("\n");
  }
  bool write(const g4_result& r, const digest& file) noexcept {
    const bool shape = r.method == g4_method::shape;
    if (!text(shape ? shape_magic : coverage_magic) || !pin(file) || !pin(r.observations) ||
        !pin(r.reference))
      return false;
    if (shape) {
      const auto& p = r.panel;
      if (!p.count || p.count > shape_panel::capacity ||
          !row(p.anchors[0], p.anchors[1], p.anchors[2], p.count) ||
          !row(p.singleton, p.independent, p.totals[0], p.totals[1], p.totals[2], p.lower, p.preferred))
        return false;
      for (size_t i = 0; i < p.count; ++i) {
        const auto& b = p.blocks[i];
        if (!row(b.count, b.sites[0], b.sites[1], b.sites[2], b.cells[0], b.cells[1], b.cells[2]))
          return false;
      }
    } else {
      const auto& c = r.coverage;
      if (!c.complete || !c.leaves || c.leaves > coverage_limit || !pin(c.source_sha256) ||
          !row(c.leaves, c.sites, c.inside_count, c.outside_count) ||
          !row(c.inside_minimum, c.outside_minimum, c.minimum, c.actual_ua, c.outside_ua))
        return false;
      for (size_t k = 0; k < (c.outside_count ? 2u : 1u); ++k) {
        for (size_t i = 0; i + 1 < c.leaves; ++i) {
          const auto& j = k ? c.outside_joins[i] : c.joins[i];
          if (!row(j.left, j.right, j.subset, j.roots)) return false;
        }
      }
    }
    return true;
  }
};

struct decoder {
  string_view bytes;
  size_t pos{};
  bool prefix(string_view s) noexcept {
    if (bytes.size() < s.size() || string_view{bytes.data(), s.size()} != s) return false;
    pos = s.size();
    return true;
  }
  bool pin(digest& value) noexcept {
    if (bytes.size() - pos < 65) return false;
    for (size_t i = 0; i < 64; ++i) {
      const char c = bytes[pos++];
      unsigned d{};
      if (c >= '0' && c <= '9')
        d = unsigned(c - '0');
      else if (c >= 'a' && c <= 'f')
        d = unsigned(c - 'a') + 10;
      else
        return false;
      value.bytes[i / 2] = uint8_t(i & 1 ? value.bytes[i / 2] * 16 + d : d);
    }
    return bytes[pos++] == '\n';
  }
  bool number(uint64_t& value) noexcept {
    const auto start = pos;
    while (pos < bytes.size() && bytes[pos] >= '0' && bytes[pos] <= '9')
      ++pos;
    if (pos == start || pos == bytes.size() ||
        !ogi::parse_decimal_u64({bytes.data() + start, pos - start}, value))
      return false;
    ++pos;
    return true;
  }
  bool panel(g4_result& r) noexcept {
    digest unused{};
    auto& p = r.panel;
    if (!pin(unused) || !pin(r.observations) || !pin(r.reference)) return false;
    for (auto& a : p.anchors)
      if (!number(a)) return false;
    if (!number(p.count) || !p.count || p.count > shape_panel::capacity || !number(p.singleton) ||
        !number(p.independent))
      return false;
    for (auto& t : p.totals)
      if (!number(t)) return false;
    if (!number(p.lower) || !number(p.preferred)) return false;
    for (size_t i = 0; i < p.count; ++i) {
      auto& b = p.blocks[i];
      if (!number(b.count) || !b.count || b.count > 3) return false;
      for (auto& s : b.sites)
        if (!number(s)) return false;
      for (auto& c : b.cells)
        if (!number(c)) return false;
    }
    return pos == bytes.size();
  }
};

bool encode(const char* source, const g4_result& r, document& doc, topology_bound_meter& work,
            error& err) noexcept {
  io::owned_readonly_file input;
  digest pin{};
  if (!read_file(source, input, max_file, work, err)) return false;
  if (!ogi::sha256(input.view(), pin) || input.finish() || !doc.write(r, pin)) return invalid(err);
  return work.take(0);
}

// Confirm the universal value using an independent unrestricted refinement
// search. It has no grammar roots, automaton states, or membership tests.
bool universal(const graph& g, const coverage_result& c, memory_budget& memory, topology_bound_meter& work,
               error& err) noexcept {
  using namespace topology_intake;
  using namespace topology_certify_detail;
  buffer<uint64_t> names{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  topology_bound_report basis{};
  topology_refinement_report report{};
  uint64_t count{};
  if (!collect_leaves(g, false, names, work, err) ||
      !census(g, names, columns, count, memory, work, basis, err) ||
      !gather_columns(g, names, columns, count, memory, entries, work, err) ||
      !prove_topology_refinements({columns.data(), columns.size(), names.size()}, {}, c.minimum, memory, work,
                                  report, err))
    return false;
  return (report.complete && report.minimum_available && report.minimum == c.minimum) ||
         fail(err, errc::invalid_graph, 0, "G4 coverage disagrees with unrestricted refinement");
}

bool coverage(const char* source, bool checking, g4_result& r, memory_budget& memory,
              topology_bound_meter& work, error& err) noexcept {
  graph g;
  if (!load_joint_graph(source, g, memory, work, err)) return false;
  auto& c = r.coverage;
  if (!prove_coverage(g, memory, work, c, err)) {
    if (checking || err.code != errc::unsupported) return false;
    err = {};
    return true;
  }
  if (!c.complete) return invalid(err);
  r.observations = c.observations_sha256;
  r.reference = c.reference_sha256;
  return !checking || universal(g, c, memory, work, err);
}
} // namespace

bool produce_g4(g4_method method, const char* source, const char* receipt, memory_budget& memory,
                topology_bound_meter& work, bool& published, error& err) noexcept {
  published = false;
  g4_result r{};
  r.method = method;
  if (method == g4_method::shape) {
    if (!propose_shape_panel(source, memory, work, r.panel, err, &r.observations, &r.reference)) return false;
    if (!r.panel.count) return true;
  } else {
    if (!coverage(source, false, r, memory, work, err)) return false;
    if (!r.coverage.complete) return true;
  }
  document doc{};
  if (!encode(source, r, doc, work, err) || !work.take(doc.used)) return false;
  char tmp[4096];
  const string_view parts[]{receipt, ".XXXXXX"};
  io::prepared_output file{};
  uint8_t storage[4096];
  if (!ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) || file.create_temporary(receipt, tmp) ||
      file.bind_buffer({storage, sizeof(storage)}) ||
      file.raw({reinterpret_cast<const uint8_t*>(doc.bytes), doc.used}) || file.finish() ||
      file.publish_no_replace())
    return fail(err, errc::io, 0, "cannot publish G4 receipt");
  published = true;
  return true;
}

bool replay_g4(const char* source, const char* receipt, memory_budget& memory, topology_bound_meter& work,
               g4_result& result, error& err) noexcept {
  result = {};
  g4_result r{};
  document doc{};
  io::owned_readonly_file file;
  if (!read_file(receipt, file, sizeof(doc.bytes), work, err)) return false;
  decoder input{{reinterpret_cast<const char*>(file.view().data), file.view().size()}};
  if (input.prefix(shape_magic)) {
    if (!input.panel(r)) return invalid(err);
    if (!verify_shape_founder(source, r.observations, r.reference, r.panel, memory, work, err)) return false;
  } else if (input.prefix(coverage_magic)) {
    r.method = g4_method::coverage;
    if (!coverage(source, true, r, memory, work, err)) return false;
  } else
    return invalid(err);
  if (!encode(source, r, doc, work, err)) return false;
  if (input.bytes != string_view{doc.bytes, doc.used} || file.finish()) return invalid(err);
  if (!work.take(0)) return false;
  auto& v = r.replay;
  v.status = topology_receipt_status::verified;
  v.proof_version = 1;
  v.lower_available = true;
  if (r.method == g4_method::shape)
    v.lower_bound = r.panel.lower;
  else {
    v.upper_available = v.ua_available = v.globally_optimal = true;
    v.lower_bound = v.upper_bound = r.coverage.minimum;
    v.actual_ua = r.coverage.actual_ua;
  }
  v.work = work.used;
  v.peak_bytes = memory.peak();
  result = r;
  return true;
}

int verify_g4_cli(int argc, char** argv, io::byte_sink out, io::byte_sink diagnostics) noexcept {
  uint64_t units{}, bytes{}, millis{}, deadline{};
  char source[4096], receipt[4096];
  const auto member = [&](char (&dest)[4096], const char* leaf) noexcept {
    const string_view parts[]{argv[3], "/", leaf};
    return bool(ogi::try_build_c_string(dest, sizeof(dest), parts, 3));
  };
  if (argc != 7 || !*argv[3] || !member(source, "source.pb") || !member(receipt, "proof.txt") ||
      !ogi::parse_decimal_u64(argv[4], units) || !units || units == UINT64_MAX ||
      !ogi::parse_decimal_u64(argv[5], bytes) || !bytes || bytes == UINT64_MAX ||
      !ogi::parse_decimal_u64(argv[6], millis) || !millis || millis > UINT64_MAX / 1'000'000 ||
      !checked_add(clock_ns(), millis * 1'000'000, deadline))
    return 2;
  error err{};
  memory_budget memory{bytes};
  topology_bound_meter work{units};
  work.deadline_ns = deadline;
  g4_result r{};
  if (!replay_g4(source, receipt, memory, work, r, err)) {
    if (diagnostics.write("G4 replay failed: ") &&
        diagnostics.write(err.code == errc::none ? "resource limit" : err.message) && diagnostics.write("\n"))
      (void)diagnostics.flush();
    return 2;
  }
  char observations[65], reference[65];
  hex(r.observations, observations);
  hex(r.reference, reference);
  io::json_writer j{out};
  j.object()
      .field("format", "g4-v1")
      .field("method", r.method == g4_method::shape ? "shape" : "coverage")
      .field("observations_sha256", observations)
      .field("reference_sha256", reference)
      .field("lower_bound", r.replay.lower_bound)
      .field("work", work.used)
      .field("peak_bytes", memory.peak());
  if (r.replay.upper_available)
    j.field("upper_bound", r.replay.upper_bound).field("actual_ua", r.replay.actual_ua);
  else
    j.key("upper_bound").null().key("actual_ua").null();
  return j.end().finish_line() && out.flush() ? 0 : 2;
}
} // namespace matsen::larch3
