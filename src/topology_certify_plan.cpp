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

bool named_cut(ogi::string_view token, size_t leaves, buffer<uint64_t>& cuts,
               topology_bound_meter& work, size_t& index, error& err) noexcept {
  index = SIZE_MAX;
  if (token == "-") return true;
  const size_t words = leaves / 64 + 1;
  const size_t start = cuts.size();
  if (token.size() <= 2 || token.substr(0, 2) != "0x" || token.size() - 2 > (leaves + 3) / 4 ||
      start > SIZE_MAX - words)
    return fail(err, errc::malformed, start, "invalid named topology cut");
  if (!work.take(words) || !cuts.resize(start + words, err)) return false;
  uint64_t count{};
  for (size_t i = 0; i < token.size() - 2; ++i) {
    if (!work.take()) return false;
    const auto c = token[token.size() - 1 - i];
    unsigned digit{};
    if (c >= '0' && c <= '9') digit = unsigned(c - '0');
    else if (c >= 'a' && c <= 'f') digit = unsigned(c - 'a') + 10;
    else if (c >= 'A' && c <= 'F') digit = unsigned(c - 'A') + 10;
    else return fail(err, errc::malformed, start, "invalid hexadecimal topology cut");
    cuts[start + i / 16] |= uint64_t(digit) << ((i % 16) * 4);
    count += __builtin_popcount(digit);
  }
  if (cuts[start + words - 1] >> (leaves % 64) || count < 2 || count >= leaves)
    return fail(err, errc::malformed, start, "named topology cut leaves its fixed-reference domain");
  index = start / words;
  return true;
}

} // namespace

bool read_certification_plan(const char* path, size_t sites, size_t leaves, memory_budget& memory, topology_bound_meter& work,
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

  size_t offset{};
  bool other_recipes{};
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
    if (!plan.version) {
      if (directive != "topology_certify_plan" || !ogi::parse_decimal_u64(word(line), plan.version) ||
          (plan.version != 1 && plan.version != 2) || !word(line).empty())
        return fail(err, errc::malformed, start, "expected topology_certify_plan 1 or 2");
      continue;
    }
    const auto site = [&](uint64_t& value) noexcept {
      return ogi::parse_decimal_u64(word(line), value) && value && value <= sites;
    };
    const auto number = [&](uint64_t& value) noexcept {return ogi::parse_decimal_u64(word(line), value);};
    const auto block_id = [&](uint64_t& value) noexcept {return number(value) && value < sites;};
    if (plan.version == 2 && directive == "shells") {
      if (plan.shell_radius || !number(plan.shell_radius) || !plan.shell_radius ||
          plan.shell_radius > 512 || !word(line).empty())
        return fail(err, errc::malformed, start, "expected one shell radius between 1 and 512");
      continue;
    }
    if (plan.version == 2 && directive == "shell_group") {
      topology_certify_detail::topology_shell_group group{};
      if (!site(group.left) || !site(group.right) || !number(group.third) ||
          group.left >= group.right || (group.third && group.third <= group.right) ||
          group.third > sites || !word(line).empty())
        return fail(err, errc::malformed, start, "invalid shell conflict group");
      if (!work.take() || !plan.shell_groups.push(group, err)) return false;
      continue;
    }
    other_recipes |= directive != "complement";
    if (plan.version == 2 && directive == "discover") {
      if (plan.discover || !word(line).empty())
        return fail(err, errc::malformed, start, "invalid topology discovery directive");
      plan.discover = true;
    } else if (plan.version == 2 && directive == "rank") {
      uint64_t left{}, right{}, rank{};
      if (!block_id(left) || !block_id(right) || left >= right || !number(rank) || !rank || !word(line).empty())
        return fail(err, errc::malformed, start, "invalid topology incidence proposal");
      if (!work.take() || !plan.ranks.push({size_t(left), size_t(right), rank}, err)) return false;
    } else if (plan.version == 2 && directive == "clause") {
      topology_structure_clause clause{};
      const auto rule = word(line);
      if (rule == "bridge") clause.rule = topology_structure_rule::bridge_crossing;
      else if (rule == "opposite") clause.rule = topology_structure_rule::split_opposite;
      else if (rule == "crossing") clause.rule = topology_structure_rule::split_crossing;
      else if (rule == "repeat") clause.rule = topology_structure_rule::network_repeat;
      else if (rule == "network") clause.rule = topology_structure_rule::network_pair;
      else return fail(err, errc::malformed, start, "unknown topology obligation rule");
      uint64_t left{}, right{};
      if (!block_id(left) || !number(clause.left_debit) || !clause.left_debit || !block_id(right) ||
          left == right || !number(clause.right_debit) || !clause.right_debit)
        return fail(err, errc::malformed, start, "invalid topology obligation proposal");
      clause.left = size_t(left);
      clause.right = size_t(right);
      if (!named_cut(word(line), leaves, plan.cuts, work, clause.left_cut, err) ||
          !named_cut(word(line), leaves, plan.cuts, work, clause.right_cut, err)) return false;
      const bool named = clause.rule == topology_structure_rule::split_opposite ||
                         clause.rule == topology_structure_rule::split_crossing;
      if ((named && (clause.left_cut == SIZE_MAX || clause.right_cut == SIZE_MAX)) ||
          (clause.rule >= topology_structure_rule::network_repeat &&
           (clause.left_cut != SIZE_MAX || clause.right_cut != SIZE_MAX)) ||
          (clause.left_cut == SIZE_MAX) != (clause.right_cut == SIZE_MAX) || !word(line).empty())
        return fail(err, errc::malformed, start, "topology obligation has the wrong named cuts");
      if (!work.take() || !plan.clauses.push(clause, err)) return false;
    } else if (plan.version == 2 && directive == "floor") {
      uint64_t index{}, lower{};
      if (!block_id(index) || !number(lower) || !lower || !word(line).empty())
        return fail(err, errc::malformed, start, "invalid topology block floor proposal");
      if (index >= plan.floors.size() &&
          (!work.take(index + 1 - plan.floors.size()) || !plan.floors.resize(size_t(index + 1), err))) return false;
      if (plan.floors[index])
        return fail(err, errc::malformed, start, "repeated topology block floor proposal");
      plan.floors[index] = lower;
    } else if (plan.version == 2 && directive == "cutoff_site") {
      uint64_t value{};
      if (!site(value) || !word(line).empty())
        return fail(err, errc::malformed, start, "invalid topology cutoff coordinate");
      if (!work.take() || !plan.cutoff_sites.push(value, err)) return false;
    } else if (plan.version == 2 && directive == "cutoff_split") {
      size_t mask{};
      if (!named_cut(word(line), leaves, plan.cutoff_cuts, work, mask, err)) return false;
      if (mask == SIZE_MAX || !word(line).empty())
        return fail(err, errc::malformed, start, "invalid topology cutoff split");
    } else if (plan.version == 2 && (directive == "weight_term" || directive == "weight_pick" ||
               directive == "weight_dual" || directive == "weight_parity")) {
      if (!read_topology_weighted_plan_line(directive, line, sites, plan.weighted_proof, work, err)) return false;
    } else if (plan.version == 2 && (directive == "weight_group" || directive == "weight_markers")) {
      certification_weight_group proposal{};
      uint64_t anchor{}, width{};
      const bool markers = directive == "weight_markers";
      if ((markers && !block_id(anchor)) || !number(width) || width < (markers ? 1u : 2u) ||
          width > topology_projected_block::capacity)
        return fail(err, errc::malformed, start, "invalid weighted topology proposal width");
      if (markers) proposal.anchor = size_t(anchor);
      proposal.block.count = uint8_t(width);
      if (!work.take(width)) return false;
      for (size_t i = 0; i < width; ++i) {
        if (!site(proposal.block.sites[i]) || (i && proposal.block.sites[i] <= proposal.block.sites[i - 1]))
          return fail(err, errc::malformed, start, "weighted topology coordinates must increase");
      }
      if (!word(line).empty()) return fail(err, errc::malformed, start, "extra weighted topology proposal tokens");
      if (!plan.weight_groups.push(proposal, err)) return false;
    } else if (directive == "complement") {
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
      if (!number(count) || count < (plan.version == 2 ? 1 : 2) || count > topology_projected_block::capacity)
        return fail(err, errc::malformed, start, "invalid topology counted block width");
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
  if (!plan.version) return fail(err, errc::malformed, 0, "empty topology certification plan");
  if ((!plan.shell_groups.empty() && (!plan.shell_radius || plan.complement.empty())) ||
      (plan.shell_radius && other_recipes))
    return fail(err, errc::malformed, 0, "shell plan accepts only shells, complement and shell_group");
  if (plan.shell_radius && !plan.complement.empty()) {
    bool retained{};
    if (!work.take(sites)) return false;
    for (auto flag : plan.complement) retained |= !flag;
    if (!retained) return fail(err,errc::malformed,0,"shell plan requires a retained projection");
    buffer<uint8_t> taken{memory, true};
    if (!work.take(sites) || !taken.resize(sites, err)) return false;
    for (const auto& group : plan.shell_groups) {
      if (!work.take(3)) return false;
      const uint64_t positions[]{group.left, group.right, group.third};
      for (const auto at : positions) {
        if (!at) continue;
        if (!plan.complement[at-1] || taken[at-1])
          return fail(err, errc::malformed, at, "shell groups overlap or leave the complement");
        taken[at-1] = 1;
      }
    }
  }
  const auto& weighted = plan.weighted_proof;
  if ((weighted.terms.empty() && !weighted.picks.empty()) ||
      (weighted.picks.empty() && (!weighted.dual.empty() || !weighted.equations.empty())))
    return fail(err, errc::malformed, 0, "weighted topology proof needs terms and their selected slate");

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
