#include "../../src/larch3_coverage.hpp"
#include "../../src/larch3_joint_profile.hpp"
#include "../native_dag_chart/fixture_graph.hpp"

#include <larch3/save_native.hpp>
#include <unistd.h>

namespace {
using namespace matsen::larch3;
using namespace native_chart_test;
constexpr uint64_t allowance = 100'000'000;

// Independent enumeration on up to six leaves. The physical oracle visits
// edge choices. The universal oracle merges arbitrary *pairs* of active
// clusters and tries every four-state internal assignment, including UA.
struct oracle {
  const fixture& f;
  size_t leaves{}, named[6]{}, rank[max_nodes]{};
  uint64_t physical[max_trees]{}, seen[945]{};
  size_t languages{}, trees{}, inside{};
  uint64_t outside_best{UINT64_MAX}, inside_best{UINT64_MAX};
  size_t left[5]{}, right[5]{}, subsets[11]{};

  size_t parse(size_t node, uint64_t edges, bool& binary, uint64_t& shape) const {
    if (f.leaf(node)) return size_t{1} << rank[node];
    size_t mask{}, degree{};
    for (size_t i = 0; i < f.edge_count; ++i) {
      if (!has(edges, i) || f.edges[i].parent != node) continue;
      mask |= parse(f.edges[i].child, edges, binary, shape);
      ++degree;
    }
    NC_CHECK(degree);
    if (degree > 2) binary = false;
    if (degree == 2) shape |= uint64_t{1} << mask;
    return mask;
  }

  bool contains(uint64_t shape) const {
    for (size_t i = 0; i < languages; ++i) if (physical[i] == shape) return true;
    return false;
  }

  uint64_t score(uint64_t expected_ua = UINT64_MAX) const {
    uint64_t total{}, min_ua{}, max_ua{};
    for (size_t s = 0; s < f.sites(); ++s) {
      uint8_t states[11]{};
      for (size_t i = 0; i < leaves; ++i) states[i] = base(f.sequence(named[i])[s]);
      uint64_t best = UINT64_MAX, lo{}, hi{};
      for (unsigned assignment = 0; assignment < (1u << (2*(leaves-1))); ++assignment) {
        uint64_t cost{};
        for (size_t i = 0; i+1 < leaves; ++i) {
          const auto state = uint8_t((assignment >> (2*i)) & 3);
          states[leaves+i] = state;
          cost += (state != states[left[i]]) + (state != states[right[i]]);
        }
        const uint64_t edge = states[2*leaves-2] != base(f.reference[s]);
        cost += edge;
        if (cost < best) { best = cost; lo = hi = edge; }
        if (cost == best && edge < lo) lo = edge;
        if (cost == best && edge > hi) hi = edge;
      }
      total += best;
      min_ua += lo;
      max_ua += hi;
    }
    NC_CHECK(expected_ua == UINT64_MAX || (min_ua <= expected_ua && expected_ua <= max_ua));
    return total;
  }

  void enumerate(size_t depth, uint64_t active, uint64_t shape) {
    if (depth+1 == leaves) {
      for (size_t i = 0; i < trees; ++i) if (seen[i] == shape) return;
      NC_CHECK(trees < 945);
      seen[trees++] = shape;
      const auto accepted = contains(shape);
      inside += accepted;
      auto& best = accepted ? inside_best : outside_best;
      const auto value = score();
      if (value < best) best = value;
      return;
    }
    const size_t parent = leaves + depth;
    for (size_t l = 0; l < parent; ++l) if (has(active, l)) {
      for (size_t r = l+1; r < parent; ++r) if (has(active, r)) {
        left[depth] = l;
        right[depth] = r;
        subsets[parent] = subsets[l] | subsets[r];
        enumerate(depth+1, active ^ (uint64_t{1} << l) ^ (uint64_t{1} << r) ^ (uint64_t{1} << parent),
                  shape | (uint64_t{1} << subsets[parent]));
      }
    }
  }

  void compute() {
    for (size_t i = 1; i < f.node_count; ++i) if (f.leaf(i)) {
      NC_CHECK(leaves < 6);
      size_t j = leaves++;
      while (j && strcmp(f.names[i], f.names[named[j-1]]) < 0) {
        named[j] = named[j-1];
        --j;
      }
      named[j] = i;
    }
    for (size_t i = 0; i < leaves; ++i) {
      rank[named[i]] = i;
      subsets[i] = size_t{1} << i;
    }
    const auto parses = exhaustive(f);
    for (size_t i = 0; i < parses.count; ++i) {
      bool binary = true;
      uint64_t shape{};
      NC_CHECK(parse(0, parses.trees[i].edges, binary, shape) == (size_t{1} << leaves)-1);
      if (binary && !contains(shape)) physical[languages++] = shape;
    }
    enumerate(0, (uint64_t{1} << leaves)-1, 0);
    NC_CHECK(languages == inside);
  }

  void trace(const coverage_join* joins, uint64_t target, uint64_t ua, bool outside) {
    uint64_t shape{};
    for (size_t j = 0; j+1 < leaves; ++j) {
      const auto& step = joins[j];
      NC_CHECK(step.left < leaves+j && step.right < leaves+j);
      left[j] = step.left;
      right[j] = step.right;
      NC_CHECK(!(subsets[step.left] & subsets[step.right]));
      subsets[leaves+j] = subsets[step.left] | subsets[step.right];
      NC_CHECK(subsets[leaves+j] == step.subset);
      shape |= uint64_t{1} << step.subset;
    }
    NC_CHECK(subsets[2*leaves-2] == (size_t{1} << leaves)-1);
    NC_CHECK(score(ua) == target);
    if (outside) NC_CHECK(!contains(shape));
    else NC_CHECK(contains(shape) ? inside_best == target : outside_best == target);
  }
};

coverage_result check(const fixture& f) {
  stage = f.name;
  oracle truth{f};
  truth.compute();
  memory_budget memory{32*mib};
  error err{};
  graph g;
  build_fixture(f, memory, g, err);
  const auto pin = fingerprint(g), before = memory.current();
  topology_bound_meter work{allowance};
  coverage_result result{};
  NC_CHECK(prove_coverage(g, memory, work, result, err));
  NC_CHECK(result.complete && result.leaves == truth.leaves && result.sites == f.sites());
  NC_CHECK(result.inside_count == truth.inside && result.outside_count == truth.trees - truth.inside);
  NC_CHECK(result.inside_minimum == truth.inside_best && result.outside_minimum == truth.outside_best);
  NC_CHECK(result.minimum == (truth.inside_best < truth.outside_best ? truth.inside_best : truth.outside_best));
  truth.trace(result.joins, result.minimum, result.actual_ua, false);
  if (result.outside_count) {
    truth.trace(result.outside_joins, result.outside_minimum, result.outside_ua, true);
    NC_CHECK(result.leaves > 1 && !result.outside_joins[result.leaves-2].roots);
  }
  NC_CHECK(fingerprint(g) == pin && memory.current() == before);
  auto stale = result;
  topology_bound_meter short_work{work.used - 1};
  NC_CHECK(!prove_coverage(g, memory, short_work, stale, err));
  NC_CHECK(short_work.stop == topology_bound_stop::work_limit && !stale.complete && !stale.inside_count &&
           !stale.outside_count && stale.minimum == UINT64_MAX && memory.current() == before);
  return result;
}

fixture full() {
  fixture f{"all-three-reversed", "AA", 10};
  for (size_t i = 0; i < 3; ++i) {
    add(f, 0, 1+i, 0);
    add(f, 1+i, 7+i, 0);
    add(f, 1+i, 4+i, 1);
    add(f, 4+i, 7+(i+1)%3, 0);
    add(f, 4+i, 7+(i+2)%3, 1);
  }
  f.names[7]="z"; f.names[8]="0"; f.names[9]="a";
  f.states[7]="CC"; f.states[8]="CC"; f.states[9]="AA";
  return f;
}

// Three displayed shapes share their exterior. A clade grouping a and b
// is absent from all three, and every universal minimum needs that clade.
fixture absent() {
  fixture f{"missing-optimum", "AAAA", 16};
  add(f,0,1,0); add(f,1,2,0); add(f,1,3,0); add(f,1,4,0); add(f,1,5,1);
  add(f,2,6,0); add(f,2,7,1); add(f,3,8,0); add(f,3,9,1);
  add(f,4,10,0); add(f,4,13,1); add(f,10,11,0); add(f,10,12,1);
  add(f,6,12,0); add(f,6,14,1); add(f,7,13,0); add(f,7,15,1);
  add(f,8,12,0); add(f,8,15,1); add(f,9,13,0); add(f,9,14,1);
  add(f,11,14,0); add(f,11,15,1);
  f.names[5]="z"; f.states[5]="AAAA";
  f.names[12]="a"; f.states[12]="CCCC";
  f.names[13]="b"; f.states[13]="CCAA";
  f.names[14]="c"; f.states[14]="AACA";
  f.names[15]="d"; f.states[15]="AAAC";
  return f;
}

// All profiles agree. The two UA parents may not exchange their left and
// right choices. A recognizer that unions rows by cost would accept extras.
fixture correlated() {
  fixture f{"two-physical-parents", "A", 17};
  add(f,0,1,0); add(f,0,2,0);
  for (size_t i = 0; i < 2; ++i) {
    add(f,1+i,3+2*i,0); add(f,1+i,4+2*i,1);
    for (size_t side = 0; side < 2; ++side) {
      const auto leaf = 11 + 3*side;
      const auto role = 3 + 2*i + side;
      add(f,role,role+4,0); add(f,role,leaf+i,1);
      add(f,role+4,leaf+1-i,0); add(f,role+4,leaf+2,1);
    }
  }
  const char* names[]{"f","b","a","c","d","e"};
  for (size_t i = 0; i < 6; ++i) { f.names[11+i]=names[i]; f.states[11+i]="A"; }
  return f;
}

void limits() {
  stage = "limits";
  memory_budget memory{32*mib};
  topology_bound_meter work{allowance};
  error err{};
  coverage_result result{};
  auto star = [](size_t count) {
    fixture f{"wide-star","A",count+2};
    const char* names[]{"a","b","c","d","e","f","g","h","i","j","k","l","m"};
    add(f,0,1,0);
    for (size_t i = 0; i < count; ++i) {
      add(f,1,2+i,i); f.states[2+i]="A"; f.names[2+i]=names[i];
    }
    return f;
  };
  graph g;
  build_fixture(star(12), memory, g, err);
  NC_CHECK(prove_coverage(g, memory, work, result, err));
  NC_CHECK(result.minimum == 0 && result.inside_count == 0 && result.outside_count == 13'749'310'575ULL);
  NC_CHECK(result.states == 4095 && result.transitions == 261625);
  graph large;
  build_fixture(star(13), memory, large, err);
  NC_CHECK(!prove_coverage(large, memory, work, result, err) && !result.complete && err.code == errc::unsupported);
  memory_budget tiny{1};
  NC_CHECK(!prove_coverage(g, tiny, work, result, err) && err.code == errc::resource_limit && !tiny.current());
  topology_bound_meter expired{allowance};
  expired.deadline_ns = 1;
  NC_CHECK(!prove_coverage(g, memory, expired, result, err) && expired.stop == topology_bound_stop::deadline);
  auto broken = full();
  graph corrupt;
  build_fixture(broken, memory, corrupt, err);
  corrupt.edges[0].clade = 3;
  NC_CHECK(!prove_coverage(corrupt, memory, work, result, err) && !result.complete);
}

void roundtrip(const fixture& f) {
  stage = f.name;
  char dir[] = "/tmp/larch3-coverage.XXXXXX";
  NC_CHECK(mkdtemp(dir));
  char input[160]{}, output[160]{};
  NC_CHECK(snprintf(input, sizeof(input), "%s/source.pb", dir) > 0);
  NC_CHECK(snprintf(output, sizeof(output), "%s/minimum.pb", dir) > 0);
  memory_budget memory{32*mib};
  topology_bound_meter work{allowance};
  error err{};
  graph source;
  build_fixture(f, memory, source, err);
  NC_CHECK(save_native(source, input, memory, err));
  coverage_result result{};
  NC_CHECK(prove_coverage(source, memory, work, result, err));
  auto stale = result;
  stale.source_sha256.bytes[0] ^= 1;
  NC_CHECK(!save_coverage(source, stale, output, memory, work, err));
  stale = result;
  stale.observations_sha256.bytes[31] ^= 1;
  NC_CHECK(!save_coverage(source, stale, output, memory, work, err));
  stale = result;
  stale.reference_sha256.bytes[0] ^= 1;
  NC_CHECK(!save_coverage(source, stale, output, memory, work, err));
  if (result.leaves > 1) {
    stale = result;
    stale.joins[0].subset = 0;
    NC_CHECK(!save_coverage(source, stale, output, memory, work, err));
  }
  stale = result;
  stale.actual_ua ^= 1;
  NC_CHECK(!save_coverage(source, stale, output, memory, work, err) && access(output, F_OK) == -1);
  topology_bound_meter save{allowance};
  NC_CHECK(save_coverage(source, result, output, memory, save, err));
  joint_profile checked{memory};
  NC_CHECK(profile_joint_input(output, input, false, memory, work, checked, err));
  NC_CHECK(checked.tree && checked.total == result.minimum && checked.ua == result.actual_ua);
  NC_CHECK(!save_coverage(source, result, output, memory, work, err) && err.code == errc::io);
  NC_CHECK(unlink(output) == 0);
  topology_bound_meter short_save{save.used-1};
  NC_CHECK(!save_coverage(source, result, output, memory, short_save, err));
  NC_CHECK(short_save.stop == topology_bound_stop::work_limit && access(output, F_OK) == -1);
  NC_CHECK(unlink(input) == 0 && rmdir(dir) == 0);
}
} // namespace

int main() {
  const auto hard = check(star());
  NC_CHECK(!hard.inside_count && hard.outside_minimum == 1 && exhaustive(star()).minimum == 2);
  const auto missing = check(absent());
  NC_CHECK(missing.inside_count == 3 && missing.inside_minimum == 7 &&
           missing.outside_count == 102 && missing.outside_minimum == 6);
  bool found{};
  for (size_t j = 0; j+1 < missing.leaves; ++j) found |= missing.outside_joins[j].subset == 3;
  NC_CHECK(found);
  NC_CHECK(check(full()).outside_count == 0);
  NC_CHECK(check(correlated()).inside_count == 2);
  NC_CHECK(check(nested_shared()).inside_count == 1);
  NC_CHECK(check(unary()).actual_ua == 1);
  check(outside_fixed_minimum());
  check(weighted_reference_classes());
  check(cross_pattern());
  check(quartet("repeated-columns","AACCT","AACCT","CCGGT","TTTTT","TTTTT"));
  limits();
  roundtrip(star());
  roundtrip(absent());
  roundtrip(unary());
  roundtrip(full());
  puts("Binary coverage, exact physical recognition, traces, actual UA and replay limits passed");
}
