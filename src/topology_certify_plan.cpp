#include "topology_certify_plan.hpp"

#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <errno.h>
#include <unistd.h>

namespace matsen::larch3 {
namespace {

bool blank(char c) noexcept { return c == ' ' || c == '\t' || c == '\r'; }

ogi::string_view word(ogi::string_view& line) noexcept {
  size_t first{};
  while (first < line.size() && blank(line[first])) ++first;
  auto last = first;
  while (last < line.size() && !blank(line[last]) && line[last] != '#') ++last;
  const auto token = line.substr(first, last - first);
  line = last < line.size() && line[last] == '#' ? ogi::string_view{} : line.substr(last);
  return token;
}

} // namespace

bool read_certification_plan(const char* path, size_t sites, memory_budget& memory, topology_bound_meter& work,
                             certification_plan& plan, topology_certify_report& report, error& err) noexcept {
  if (!path) return true;
  if (!work.take()) return false;
  ogi::io::owned_readonly_file file;
  ogi::io::readonly_file_status status{};
  if (file.open_readonly(path, true) || file.inspect(status) || !status.regular || status.negative_size)
    return fail(err, errc::io, 0, "topology certification requires a readable regular plan file");
  if (!status.bytes || status.bytes > __SIZE_MAX__)
    return fail(err, errc::malformed, 0, "topology certification plan has an invalid extent");
  uint64_t scan{};
  if (!checked_mul(status.bytes, 2, scan))
    return fail(err, errc::overflow, 0, "topology certification plan scan overflows");
  buffer<uint8_t> bytes{memory, true};
  if (!work.take(scan) || !bytes.resize(size_t(status.bytes), err)) return false;
  size_t filled{};
  while (filled < bytes.size()) {
    if (!work.take(0)) return false;
    const auto left = bytes.size() - filled;
    const auto next = ::read(file.descriptor(), bytes.data() + filled, left < 16384 ? left : 16384);
    if (next < 0 && errno == EINTR) continue;
    if (next <= 0) return fail(err, errc::io, filled, "short read of topology certification plan");
    filled += size_t(next);
  }
  if (file.finish()) return fail(err, errc::io, filled, "cannot close topology certification plan");
  const ogi::string_view text{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
  if (!ogi::sha256({bytes.data(), bytes.size()}, report.plan_sha256))
    return fail(err, errc::overflow, 0, "cannot pin topology certification plan");

  bool version{};
  size_t offset{};
  while (offset < text.size()) {
    if (!work.take(0)) return false;
    const auto start = offset;
    while (offset < text.size() && text[offset] != '\n') {
      if ((offset & 4095) == 0 && !work.take(0)) return false;
      ++offset;
    }
    auto line = text.substr(start, offset - start);
    if (offset < text.size()) ++offset;
    const auto directive = word(line);
    if (directive.empty()) continue;
    if (!version) {
      if (directive != "topology_certify_plan" || word(line) != "1" || !word(line).empty())
        return fail(err, errc::malformed, start, "expected topology_certify_plan 1");
      version = true;
      continue;
    }
    const auto site = [&](uint64_t& value) noexcept {
      return ogi::parse_decimal_u64(word(line), value) && value && value <= sites;
    };
    if (directive == "complement") {
      if (plan.complement.empty() && (!work.take(sites) || !plan.complement.resize(sites, err))) return false;
      uint64_t value{};
      do {
        if (!work.take()) return false;
        if (!site(value) || plan.complement[size_t(value - 1)])
          return fail(err, errc::malformed, start, "invalid or repeated topology complement coordinate");
        plan.complement[size_t(value - 1)] = 1;
        size_t first{};
        while (first < line.size() && blank(line[first])) ++first;
        line = line.substr(first);
      } while (!line.empty() && line[0] != '#');
    } else if (directive == "block") {
      uint64_t count{};
      if (!ogi::parse_decimal_u64(word(line), count) || count < 2 || count > 4)
        return fail(err, errc::malformed, start, "topology joint block must have two to four coordinates");
      topology_joint_block block{};
      block.count = uint8_t(count);
      for (uint64_t i = 0; i < count; ++i)
        if (!site(block.sites[i])) return fail(err, errc::malformed, start, "invalid topology block coordinate");
      if (!word(line).empty()) return fail(err, errc::malformed, start, "extra topology block tokens");
      if (!work.take() || !plan.blocks.push(block, err)) return false;
    } else if (directive == "count_block") {
      uint64_t count{};
      if (!ogi::parse_decimal_u64(word(line), count) || count < 2 || count > topology_projected_block::capacity)
        return fail(err, errc::malformed, start, "topology counted block must have two to 32 coordinates");
      topology_projected_block block{};
      block.count = uint8_t(count);
      if (!work.take(count)) return false;
      for (size_t i = 0; i < count; ++i)
        if (!site(block.sites[i])) return fail(err, errc::malformed, start, "invalid topology counted coordinate");
      if (!word(line).empty()) return fail(err, errc::malformed, start, "extra topology counted block tokens");
      if (!plan.count_blocks.push(block, err)) return false;
    } else if (directive == "split") {
      topology_split_request split{};
      const auto prior = plan.splits.empty() ? 0 : plan.splits[plan.splits.size() - 1].round;
      if (!ogi::parse_decimal_u64(word(line), split.round) || !split.round || split.round < prior ||
          split.round - prior > 1 || !site(split.site) || !word(line).empty())
        return fail(err, errc::malformed, start, "invalid topology split round or coordinate");
      if (!work.take() || !plan.splits.push(split, err)) return false;
    } else {
      return fail(err, errc::malformed, start, "unknown topology certification plan directive");
    }
  }
  if (!version) return fail(err, errc::malformed, 0, "empty topology certification plan");

  buffer<uint8_t> used{memory, true};
  if ((!plan.blocks.empty() || !plan.splits.empty()) &&
      (!work.take(sites) || !used.resize(sites, err))) return false;
  for (const auto& block : plan.blocks) {
    if (!work.take(block.count)) return false;
    for (unsigned i = 0; i < block.count; ++i) {
      const auto index = size_t(block.sites[i] - 1);
      if (used[index] || (!plan.complement.empty() && !plan.complement[index]))
        return fail(err, errc::malformed, block.sites[i], "topology joint blocks overlap or leave their proof domain");
      used[index] = 1;
    }
  }
  for (const auto& split : plan.splits) {
    if (!work.take()) return false;
    const auto index = size_t(split.site - 1);
    if (used[index] == 2 || (!plan.complement.empty() && !plan.complement[index]))
      return fail(err, errc::malformed, split.site, "topology split repeats or leaves its proof domain");
    used[index] = 2;
  }
  if (!plan.count_blocks.empty()) {
    buffer<uint8_t> counted{memory, true};
    if (!work.take(sites) || !counted.resize(sites, err)) return false;
    for (const auto& block : plan.count_blocks) {
      if (!work.take(block.count)) return false;
      for (size_t i = 0; i < block.count; ++i) {
        const auto coordinate = block.sites[i];
        if (counted[coordinate - 1])
          return fail(err, errc::malformed, coordinate, "topology counted blocks overlap");
        counted[coordinate - 1] = 1;
      }
    }
  }
  report.plan_available = true;
  report.plan_bytes = status.bytes;
  return true;
}

} // namespace matsen::larch3
