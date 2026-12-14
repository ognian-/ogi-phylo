#include "../../src/topology_certify_shells.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::topology_certify_detail;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "shell group discovery at line %d: %s\n", line, expression);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

struct fixture {
  topology_bound_deviation deviations[7][8]{};
  topology_bound_column columns[7]{};

  explicit fixture(const unsigned (&masks)[7]) noexcept {
    for (size_t i = 0; i < 7; ++i) {
      auto& c = columns[i];
      c.deviations = deviations[i];
      c.reference_mask = 1;
      for (size_t j = 0; j < 8; ++j)
        if ((masks[i] >> j) & 1) deviations[i][c.size++] = {j, 2};
    }
  }

  topology_bound_input input() const noexcept { return {columns, 7, 8}; }
};

bool conflict(unsigned a, unsigned b) noexcept {
  // The fixed reference supplies the 00 intersection.
  return (a & b) && (a & ~b) && (b & ~a);
}
} // namespace

int main() {
  constexpr uint64_t full = 10'000'000;
  constexpr uint64_t all[]{1, 2, 3, 4, 5, 6, 7};
  memory_budget memory{1 << 20};
  buffer<topology_shell_group> groups{memory};
  buffer<uint64_t> proposal{memory};
  error err{};
  // All three partitions of a binary cube have two interchangeable
  // original columns. The last column is constant.
  const unsigned cube[]{170, 204, 240, 170, 204, 240, 0};
  fixture f{cube};
  topology_bound_meter work{full};
  CHECK(select_topology_shell_groups(f.input(), all, 7, memory, work, groups, err));
  CHECK(groups.size() == 2);
  CHECK(groups[0].left == 1 && groups[0].right == 2 && groups[0].third == 3);
  CHECK(groups[1].left == 4 && groups[1].right == 5 && groups[1].third == 6);

  topology_bound_meter short_run{work.used - 1};
  CHECK(!select_topology_shell_groups(f.input(), all, 7, memory, short_run, groups, err));
  CHECK(short_run.stop == topology_bound_stop::work_limit && groups.empty());

  const uint64_t pair[]{1, 5, 7};
  CHECK(select_topology_shell_groups(f.input(), pair, 3, memory, work, groups, err));
  CHECK(groups.size() == 1 && groups[0].left == 1 && groups[0].right == 5 && !groups[0].third);
  CHECK(select_topology_shell_groups(f.input(), nullptr, 0, memory, work, groups, err));
  CHECK(groups.empty());

  // Independently check all groups and maximality on 128 complement masks.
  const unsigned mixed[]{3, 5, 6, 9, 17, 15, 3};
  fixture g{mixed};
  for (unsigned mask = 0; mask < 128; ++mask) {
    uint64_t sites[7]{};
    size_t count = 0;
    for (unsigned i = 0; i < 7; ++i)
      if (mask >> i & 1) sites[count++] = i + 1;
    CHECK(select_topology_shell_groups(g.input(), sites, count, memory, work, groups, err));
    unsigned remaining = mask;
    for (const auto& group : groups) {
      CHECK(group.left && group.left < group.right && group.right <= 7);
      CHECK(!group.third || (group.right < group.third && group.third <= 7));
      const uint64_t chosen[]{group.left, group.right, group.third};
      for (size_t i = 0; i < 3 && chosen[i]; ++i) {
        const auto bit = 1u << (chosen[i] - 1);
        CHECK(remaining & bit);
        remaining ^= bit;
        for (size_t j = 0; j < i; ++j)
          CHECK(conflict(mixed[chosen[i] - 1], mixed[chosen[j] - 1]));
      }
    }
    for (unsigned i = 0; i < 7; ++i)
      for (unsigned j = 0; j < i; ++j)
        if ((remaining >> i) & (remaining >> j) & 1) CHECK(!conflict(mixed[i], mixed[j]));
    CHECK(propose_topology_shell_restoration(g.input(), sites, count, groups.data(), groups.size(),
                                             memory, work, proposal, err));
    // Directly enumerate retained rows and score each site separately.
    size_t kept = 0;
    for (unsigned s = 0; s < 7; ++s) {
      if (!(mask >> s & 1)) continue;
      unsigned observed[128]{};
      for (unsigned tip = 0; tip < 9; ++tip) { // Last tip is the UA.
        unsigned key = 0;
        for (unsigned i = 0; i < 7; ++i)
          if (!(mask >> i & 1)) key |= (mixed[i] >> tip & 1) << i;
        observed[key] |= 1u << (mixed[s] >> tip & 1);
      }
      unsigned splits = 0;
      for (auto states : observed) splits += states == 3;
      if (!splits || (splits == 1 && !(remaining >> s & 1))) {
        CHECK(kept < proposal.size() && proposal[kept] == s + 1);
        ++kept;
      }
    }
    CHECK(kept == proposal.size());
  }

  // The second column splits one wholly changed bucket into three states,
  // and leaves some references in the other. The third is its duplicate.
  const topology_bound_deviation x[]{{0, 2}, {1, 2}, {2, 2}};
  const topology_bound_deviation y[]{{0, 2}, {1, 4}, {2, 8}, {3, 4}, {4, 8}};
  const topology_bound_column multi[]{{x, 3, 1}, {y, 5, 1}, {y, 5, 1}};
  const topology_bound_input input{multi, 3, 6};
  topology_bound_meter estimate{full};
  CHECK(propose_topology_shell_restoration(input, all + 2, 1, nullptr, 0,
                                           memory, estimate, proposal, err));
  CHECK(proposal.size() == 1 && proposal[0] == 3);
  topology_bound_meter short_estimate{estimate.used - 1};
  CHECK(!propose_topology_shell_restoration(input, all + 2, 1, nullptr, 0,
                                            memory, short_estimate, proposal, err));
  CHECK(short_estimate.stop == topology_bound_stop::work_limit && proposal.empty());
  CHECK(propose_topology_shell_restoration(input, all + 1, 2, nullptr, 0,
                                           memory, work, proposal, err));
  CHECK(proposal.empty());
  const topology_shell_group invalid{1, 3, 0};
  CHECK(!propose_topology_shell_restoration(input, all + 1, 2, &invalid, 1,
                                            memory, work, proposal, err));
  CHECK(err.code == errc::invalid_graph && proposal.empty());
  err = {};
  const topology_shell_group overlap[]{{1, 2, 0}, {2, 3, 0}};
  CHECK(!propose_topology_shell_restoration(g.input(), all, 7, overlap, 2,
                                            memory, work, proposal, err));
  CHECK(err.code == errc::invalid_graph && proposal.empty());
  err = {};
  g.deviations[0][1].leaf = 0;
  CHECK(!propose_topology_shell_restoration(g.input(), all + 1, 6, nullptr, 0,
                                            memory, work, proposal, err));
  CHECK(err.code == errc::invalid_graph && proposal.empty());
  err = {};

  const uint64_t duplicate[]{1, 1};
  CHECK(!select_topology_shell_groups(f.input(), duplicate, 2, memory, work, groups, err));
  CHECK(err.code == errc::invalid_graph && groups.empty());
  memory_budget tiny{1};
  err = {};
  CHECK(!select_topology_shell_groups(f.input(), all, 7, tiny, work, groups, err));
  CHECK(err.code == errc::resource_limit && groups.empty());
  err = {};
  CHECK(!propose_topology_shell_restoration(f.input(), all, 7, nullptr, 0,
                                            tiny, work, proposal, err));
  CHECK(err.code == errc::resource_limit && proposal.empty());
}
