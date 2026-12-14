#include "../../src/larch3_joint_profile.hpp"
#include "../../src/topology_certify_intake.hpp"
#include "../native_dag_chart/fixture_graph.hpp"

#include <larch3/input.hpp>
#include <larch3/save_native.hpp>
#include <unistd.h>

namespace {
using namespace native_chart_test;
using namespace matsen::larch3;
constexpr uint64_t allowance = 1'000'000;

bool equal(const ogi::sha256_digest& a, const ogi::sha256_digest& b) {
  return !memcmp(a.bytes, b.bytes, sizeof(a.bytes));
}

bool hex(const ogi::sha256_digest& actual, const char* expected) {
  const char alphabet[] = "0123456789abcdef";
  for (auto byte : actual.bytes)
    if (*expected++ != alphabet[byte >> 4] || *expected++ != alphabet[byte & 15]) return false;
  return !*expected;
}

// Two optimal labels on incompatible resolutions. The third site charges
// the UA once and the fourth is invariant. Removing all internal changes
// preserves the named topology while changing the literal profile.
fixture resolved(bool cross, bool swapped, bool reset) {
  fixture f{"joint-profile", "AAAA", 8};
  add(f, 0, 1, 0);
  add(f, 1, swapped ? 3 : 2, 0);
  add(f, 1, swapped ? 2 : 3, 1);
  add(f, 2, 4, 0);
  add(f, 2, cross ? 6 : 5, 1);
  add(f, 3, cross ? 5 : 6, 0);
  add(f, 3, 7, 1);
  const char* names[]{"a", "b", "c", "d"};
  const char* states[]{"AAGA", "ACGA", "CAGA", "CCGA"};
  for (size_t i = 0; i < 4; ++i) {
    f.names[i + 4] = names[i];
    f.states[i + 4] = states[i];
  }
  if (!reset) {
    f.states[1] = f.states[2] = "AAGA";
    f.states[3] = cross ? "ACGA" : "CAGA";
  }
  return f;
}

void save(const fixture& f, const char* path, bool other_id = false) {
  memory_budget memory{16 * mib};
  graph g;
  error err{};
  build_fixture(f, memory, g, err);
  if (other_id) g.strings[g.reference_id.offset] = 'R';
  NC_CHECK(save_native(g, path, memory, err));
}

// The verifier pin refers to the decoded literal including its clades and
// mutation records. It differs from both the file hash and the topology hint.
ogi::sha256_digest verifier_pin(const char* path) {
  memory_budget memory{16 * mib};
  topology_bound_meter work{allowance};
  input_source file;
  graph g;
  error err{};
  buffer<uint64_t> names{memory};
  ogi::sha256_digest value{};
  NC_CHECK(file.open(path, {}, memory, err));
  NC_CHECK(load_native(file.view(), options(memory), g, err));
  NC_CHECK(finalize_graph(g, options(memory), err));
  NC_CHECK(topology_intake::collect_leaves(g, true, names, work, err));
  NC_CHECK(topology_intake::pin_literal(g, names, memory, work, value, err));
  return value;
}

void require_empty(const joint_profile& value) {
  NC_CHECK(!value.tree && !value.total && !value.ua && value.scores.empty());
  NC_CHECK(equal(value.reference, {}) && equal(value.observations, {}));
  NC_CHECK(equal(value.literal, {}) && equal(value.topology, {}));
}
} // namespace

int main() {
  char dir[] = "/tmp/larch3-joint-profile.XXXXXX";
  NC_CHECK(mkdtemp(dir));
  char paths[9][128]{};
  for (unsigned i = 0; i < 9; ++i)
    NC_CHECK(snprintf(paths[i], sizeof(paths[i]), "%s/%u.pb", dir, i) > 0);
  const auto ordinary = resolved(false, false, false);
  save(ordinary, paths[0]);
  save(resolved(true, false, false), paths[1]);
  save(resolved(false, true, false), paths[2]);
  save(resolved(false, false, true), paths[3]);
  auto family = quartet("family", "AAAA", "AAGA", "ACGA", "CAGA", "CCGA");
  save(family, paths[4]);
  family.states[10] = "CCGT";
  save(family, paths[5]);
  save(ordinary, paths[6], true);
  auto changed = ordinary;
  changed.names[5] = "wrong";
  save(changed, paths[7]);
  changed = ordinary;
  changed.reference = "AAAT";
  save(changed, paths[8]);

  stage = "basis-and-sites";
  memory_budget owner{16 * mib};
  joint_profile a{owner}, b{owner}, temp{owner};
  error err{};
  const auto inspect = [&](unsigned k, const char* basis, bool allow_dag, joint_profile& output) {
    memory_budget scratch{16 * mib};
    topology_bound_meter work{allowance};
    if (!profile_joint_input(paths[k], basis, allow_dag, scratch, work, output, err)) {
      fprintf(stderr, "%s\n", err.message);
      NC_CHECK(false);
    }
    NC_CHECK(!scratch.current() && work.used && work.used <= work.limit);
  };
  inspect(0, paths[4], false, a);
  NC_CHECK(a.tree && a.total == 4 && a.ua == 1 && a.scores.size() == 4);
  NC_CHECK(a.scores[0] == 1 && a.scores[1] == 2 && a.scores[2] == 1 && a.scores[3] == 0);
  NC_CHECK(hex(a.reference, "ed4158bd2a43cb7cb39a28533c10c008dffcd4911537d225dd5db2ed771836d3"));
  NC_CHECK(hex(a.observations, "ad38fd599e6608f3d01807c14244240bdbe6ae1eeb56e278577bc2968ae201c3"));
  NC_CHECK(equal(a.literal, verifier_pin(paths[0])));
  inspect(1, paths[0], true, b);
  NC_CHECK(b.tree && b.total == a.total && b.ua == 1 && b.scores[0] == 2 && b.scores[1] == 1);
  NC_CHECK(equal(a.observations, b.observations) && !equal(a.topology, b.topology));
  NC_CHECK(!equal(a.literal, b.literal));
  topology_bound_meter work{allowance};
  uint64_t distance{};
  NC_CHECK(joint_profile_distance(a, b, work, distance, err) && distance == 2);
  NC_CHECK(joint_profile_distance(b, a, work, distance, err) && distance == 2);
  inspect(2, nullptr, false, temp);
  NC_CHECK(equal(a.topology, temp.topology) && !equal(a.literal, temp.literal));
  NC_CHECK(joint_profile_distance(a, temp, work, distance, err) && !distance);
  inspect(3, nullptr, false, temp);
  NC_CHECK(equal(a.topology, temp.topology) && !equal(a.literal, temp.literal));
  NC_CHECK(temp.total == 8 && temp.ua == 0 && temp.scores[2] == 4);
  NC_CHECK(joint_profile_distance(a, temp, work, distance, err) && distance == 4);

  stage = "dag-identity-only";
  inspect(4, paths[0], true, temp);
  NC_CHECK(!temp.tree && !temp.total && !temp.ua && temp.scores.empty());
  NC_CHECK(equal(a.reference, temp.reference) && equal(a.observations, temp.observations));
  NC_CHECK(equal(temp.literal, {}) && equal(temp.topology, {}));
  NC_CHECK(!joint_profile_distance(temp, a, work, distance, err) && !distance);
  memory_budget scratch{16 * mib};
  NC_CHECK(!profile_joint_input(paths[4], nullptr, false, scratch, work, temp, err));
  require_empty(temp);
  for (size_t i = 5; i < 9; ++i) {
    NC_CHECK(!profile_joint_input(paths[0], paths[i], false, scratch, work, temp, err));
    NC_CHECK(err.code == errc::invalid_graph && !scratch.current());
    require_empty(temp);
  }
  inspect(6, nullptr, false, temp);
  NC_CHECK(!joint_profile_distance(a, temp, work, distance, err) && !distance);
  NC_CHECK(!profile_joint_input(paths[5], paths[0], true, scratch, work, temp, err));
  require_empty(temp);

  stage = "profiles-fail-closed";
  topology_bound_meter tiny{1};
  NC_CHECK(!joint_profile_distance(a, b, tiny, distance, err) && !distance);
  NC_CHECK(tiny.stop == topology_bound_stop::work_limit && err.code == errc::resource_limit);
  tiny = {1};
  NC_CHECK(!profile_joint_input(paths[0], nullptr, false, scratch, tiny, temp, err));
  NC_CHECK(tiny.stop == topology_bound_stop::work_limit);
  require_empty(temp);
  topology_bound_meter expired{.limit = allowance, .deadline_ns = 1};
  NC_CHECK(!profile_joint_input(paths[0], nullptr, false, scratch, expired, temp, err));
  NC_CHECK(expired.stop == topology_bound_stop::deadline);
  ogi::stop_source cancellation{};
  NC_CHECK(cancellation.request_stop());
  topology_bound_meter cancelled{.limit = allowance, .cancellation = cancellation.get_token()};
  NC_CHECK(!profile_joint_input(paths[0], nullptr, false, scratch, cancelled, temp, err));
  NC_CHECK(cancelled.stop == topology_bound_stop::cancelled && !scratch.current());
  require_empty(temp);
  memory_budget denied{1};
  joint_profile no_space{denied};
  NC_CHECK(!profile_joint_input(paths[0], nullptr, false, scratch, work, no_space, err));
  NC_CHECK(work.stop == topology_bound_stop::memory_limit && !scratch.current() && !denied.current());
  require_empty(no_space);
  work = {allowance};
  b.scores[0] = b.scores[1] = UINT64_MAX;
  NC_CHECK(!joint_profile_distance(a, b, work, distance, err) && !distance && err.code == errc::overflow);
  for (const auto& path : paths) NC_CHECK(!unlink(path));
  NC_CHECK(!rmdir(dir));
  puts("joint profile controls passed");
}
