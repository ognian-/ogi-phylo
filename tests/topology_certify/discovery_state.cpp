#include "../../src/topology_certify_discovery_state.hpp"
#include "../../src/topology_certify_verify_internal.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value)
    return;
  fprintf(stderr, "discovery state %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100000000;

struct fixture {
  const char* path;
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  error err{};
  topology_bound_deviation deviations[4][8]{};
  topology_bound_column cols[4]{};
  topology_bound_input input{cols, 4, 16};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  claim old{};
  discovery_state before{memory}, after{memory};
  hybrid_carry carry{memory};

  explicit fixture(const char* name) : path{name} {
    // Cartesian product of two squares. Their join has bipartite
    // nullity 9. Use one receipt weight and one transient operand.
    for (size_t i = 0; i < 4; ++i) {
      size_t n{};
      for (unsigned j = 0; j < 16; ++j)
        if ((j >> i) & 1)
          deviations[i][n++] = {j, 2};
      cols[i] = {deviations[i], n, 1};
    }
    old.identity = old.have_lower = true;
    old.sites = old.base = 4;
    old.leaves = 16;
    old.lower = 6;
    old.observation.bytes[14] = 42;
    old.reference.bytes[22] = 57;
    CHECK(initialize_topology_weighted(input, weights, memory, work, err));
    CHECK(weights.rows.push({0, 2, {1, 1}}, err));
    CHECK(weights.coordinates.push({1}, err));
    CHECK(weights.coordinates.push({2}, err));
    auto& r = before.rows;
    auto& b = before.bank;
    CHECK(r.primitives.push({hybrid_kind::weight, 0}, err));
    CHECK(r.primitives.push({hybrid_kind::diversity, 1, 0, 2}, err));
    CHECK(r.primitives.push({hybrid_kind::cycle, 9, 2, 1}, err));
    CHECK(r.labels.push({3, 1}, err) && r.labels.push({4, 1}, err) && r.labels.push({0, 2}, err));
    CHECK(build_hybrid_rows(input, structure, weights, r.primitives.data(), 3, r.labels.data(), 3, memory,
                            work, b, err, nullptr, nullptr, r.primitives.data(), 3));
    CHECK(b.rows[2].rhs == 11);
    CHECK(r.inputs.push({0, 1}, err) && r.inputs.push({1, 1}, err));
    CHECK(r.cuts.push({0, 2, 2}, err));
    CHECK(append_hybrid_cut(b, r.inputs.data(), 2, 2, memory, work, err));
    CHECK(r.selection.push({2, {1, 1}}, err));
    CHECK(before.keep.resize(4, err));
    before.keep[0] = before.keep[1] = before.keep[2] = 1;
    // Slack in a different slot from its column.
    carry.owner = &b;
    carry.rows = b.rows.size();
    carry.primitives = r.primitives.size();
    carry.columns = b.columns;
    CHECK(carry.active.push({carry.rows, 3}, err) && carry.active.push({2, 0}, err));
    auto& h = before.history;
    h.sites = 4;
    h.cursor = 4;
    h.count = 6;
    CHECK(h.points.resize(24, err));
    for (size_t i = 0; i < 24; ++i)
      h.points[i] = double(i) / 4;
    CHECK(before.points.parse("POINTS2 2 4 1 1 1 1 3 3 3 3", 4, work, err));
    before.points.viable = 0; // Must be independently reevaluated.
    CHECK(before.branch.push(0, err) && before.branch.push(42, err));
    before.progress = {7, 1, 3, 2, 21, 15, 1};
  }

  bool save(uint64_t budget = full) {
    err = {};
    work = topology_bound_meter{budget};
    return save_discovery(path, old, before.rows, before.bank, carry, before.keep, before.history,
                          before.points, &before.branch, before.progress, memory, work, err, 1);
  }
  bool load(uint64_t budget = full, const char* retain = nullptr) {
    err = {};
    work = topology_bound_meter{budget};
    return load_discovery(path, old, input, structure, weights, after, memory, work, err, retain);
  }
};

void retain_validated(const char* path) {
  fixture f{path};
  char next[4096];
  const auto length = snprintf(next, sizeof(next), "%s.next", path);
  CHECK(length > 0 && size_t(length) < sizeof(next));
  CHECK(f.save() && f.load() && !f.after.retained);
  const auto read = f.work.used;
  CHECK(f.load(read, next) && !f.after.retained);
  CHECK(f.load(full, next) && f.after.retained && f.work.used > read);
  // A well-framed invalid replacement must leave the last checked state intact.
  f.before.rows.primitives[2].index = 10;
  CHECK(f.save() && !f.load(full, next));
  fixture replay{next};
  CHECK(replay.load() && replay.after.progress.pass == 7 && replay.after.branch[1] == 42);
  CHECK(!remove(next));
}

void interleaved_rows(const char* path) {
  fixture f{path};
  auto& r = f.before.rows;
  auto& b = f.before.bank;
  // A sparse winning recipe can already contain labelled projections
  // before the controller appends missing ordinary premises.
  CHECK(r.primitives.push({hybrid_kind::weight, 0}, f.err));
  b = hybrid_bank{f.memory};
  CHECK(build_hybrid_rows(f.input, f.structure, f.weights, r.primitives.data(), r.primitives.size(),
                          r.labels.data(), r.labels.size(), f.memory, f.work, b, f.err, nullptr, nullptr,
                          r.primitives.data(), r.primitives.size()));
  CHECK(append_hybrid_cut(b, r.inputs.data(), 2, 2, f.memory, f.work, f.err));
  f.before.keep.clear();
  CHECK(f.save() && f.load());
  const auto& plain = f.after.rows.primitives[3];
  CHECK(plain.kind == hybrid_kind::weight && !plain.first && !plain.count);
  CHECK(f.after.bank.rows.size() == 5 && f.after.packing.lower == 15);
}

void active_snapshot(const char* path) {
  fixture f{path};
  auto& r = f.before.rows;
  auto& b = f.before.bank;
  auto& keep = f.before.keep;
  // Drop the first primitive. The virtual projection must follow it
  // down one slot. Keep a second ordinary row only for the basis, and
  // retain a cut whose active bit is the sole reason to preserve it.
  CHECK(r.primitives.push({hybrid_kind::weight, 0}, f.err));
  r.inputs[0].row = 2;
  b = hybrid_bank{f.memory};
  CHECK(build_hybrid_rows(f.input, f.structure, f.weights, r.primitives.data(), 4, r.labels.data(), 3,
                          f.memory, f.work, b, f.err, nullptr, nullptr, r.primitives.data(), 4));
  CHECK(append_hybrid_cut(b, r.inputs.data(), 2, 2, f.memory, f.work, f.err));
  f.carry.rows = 5;
  f.carry.primitives = 4;
  f.carry.active[0].row = 5;
  CHECK(f.carry.active.push({3, 2}, f.err));
  CHECK(keep.resize(5, f.err));
  for (auto& bit : keep) bit = 0;
  keep[4] = 1;
  f.before.branch.clear();
  f.before.progress.temporal = {51, 2, 1, 0, 1};
  size_t saved{};
  const auto save = [&](uint64_t budget = full) {
    f.err = {};
    f.work = topology_bound_meter{budget};
    return save_active_discovery(path, f.old, r, b, f.carry, keep, f.before.history, f.before.points,
                                 f.before.progress, f.memory, f.work, f.err, 1, saved);
  };
  CHECK(save() && saved == 4);
  const auto used = f.work.used;
  f.before.progress.pass = 8;
  saved = 0;
  CHECK(!save(used - 1) && f.work.stop == topology_bound_stop::work_limit && !saved);
  CHECK(f.load());
  const auto& x = f.after;
  CHECK(x.progress.pass == 7 && x.progress.temporal.prior_repairs == 2 && x.branch.empty());
  CHECK(x.points.viable == 3 && x.history.count == 6 && x.history.points[23] == 5.75);
  CHECK(x.keep.size() == 4 && !x.keep[0] && !x.keep[1] && !x.keep[2] && x.keep[3]);
  CHECK(x.rows.primitives.size() == 3 && x.rows.labels[2].tip == 1 && x.bank.rows[1].rhs == 11);
  CHECK(x.rows.inputs.size() == 2 && x.rows.inputs[0].row == 1 && !x.rows.inputs[1].row);
  CHECK(x.binding.size() == 2 && x.binding[0].row == 1 && x.binding[0].column == 2 &&
        x.binding[1].row == 2 && x.binding[1].column == 3);
  CHECK(x.packing.numerator == 15 && x.packing.denominator == 1 && x.rows.selection[0].row == 1);
  // A sparse snapshot must leave the working bank untouched. A failed
  // arithmetic replay or malformed mask cannot replace the last save.
  CHECK(r.labels[2].tip == 2 && r.inputs[0].row == 2 && r.selection[0].row == 2 && b.rows.size() == 5);
  keep[3] = 2;
  CHECK(!save() && f.err.code == errc::malformed && !saved);
  keep[3] = 0;
  ++f.before.progress.pack_n;
  CHECK(!save() && f.err.code == errc::malformed && !saved);
  CHECK(f.load() && x.progress.pass == 7);
  --f.before.progress.pack_n;
  // With no named rows or active cuts only the paid cycle and its
  // earlier projection remain. A full restore still checks both.
  f.carry.active.clear();
  keep[4] = 0;
  CHECK(save() && saved == 2 && f.load());
  CHECK(x.progress.pass == 8 && x.packing.lower == 15 && x.binding.empty() && x.rows.cuts.empty());
  CHECK(x.rows.selection[0].row == 1 && x.rows.labels[2].tip == 1);
}

void roundtrip(const char* path) {
  fixture f{path};
  CHECK(f.save());
  const auto saved = f.work.used;
  f.before.progress.pass = 8;
  CHECK(!f.save(saved - 1) && f.work.stop == topology_bound_stop::work_limit);
  CHECK(f.load());
  const auto loaded = f.work.used;
  auto& x = f.after;
  CHECK(x.progress.pass == 7 && x.progress.growth_scans == 3 && x.progress.pack_n == 15);
  CHECK(x.bank.rows.size() == 4 && x.bank.rows[2].rhs == 11 && x.bank.rows[3].rhs == 1);
  CHECK(x.rows.selection.size() == 1 && x.packing.lower == 15 && x.packing.prices.size() == 5);
  CHECK(x.binding.size() == 1 && x.binding[0].row == 2 && x.binding[0].column == 3);
  CHECK(x.keep.size() == 4 && x.keep[2] && !x.keep[3]);
  CHECK(x.history.cursor == 4 && x.history.count == 6 && x.history.reply.size() == 4 &&
        x.history.points[23] == 5.75);
  CHECK(x.branch.size() == 2 && !x.branch[0] && x.branch[1] == 42);
  CHECK(x.points.viable == 3);
  uint64_t live{};
  CHECK(x.points.survivors(x.bank, live, f.work, f.err) && live == 2);
  hybrid_repack fit{f.memory};
  CHECK(repack_hybrid(x.bank, f.memory, f.work, fit, f.err, {x.rows.selection.data(), 1}, 4096, nullptr,
                      false, &x.binding));
  CHECK(fit.restarted && fit.packing.lower == 15);
  CHECK(f.save());
  CHECK(!f.load(loaded - 1) && f.work.stop == topology_bound_stop::work_limit);
  CHECK(x.progress.pass == 7 && x.packing.lower == 15); // unchanged on interrupted replay
  CHECK(f.load() && x.progress.pass == 8);
  f.old.reference.bytes[1]++;
  CHECK(!f.load());
  f.old.reference.bytes[1]--;
  f.old.observation.bytes[2]++;
  CHECK(!f.load());
  f.old.observation.bytes[2]--;
  // The new receipt retained the ordinary row and published the projected
  // operand too. Virtual IDs have to move without changing any coefficients.
  CHECK(f.weights.rows.push({2, 2, {1, 1}}, f.err));
  CHECK(f.weights.coordinates.push({3}, f.err) && f.weights.coordinates.push({4}, f.err));
  CHECK(f.load() && x.rows.labels[2].tip == 3 && x.bank.rows[2].rhs == 11);
  f.weights.coordinates[0].site = 3;
  CHECK(!f.load());
  f.weights.coordinates[0].site = 1;
  CHECK(f.load());
}

void temporal(const char* path) {
  fixture f{path};
  CHECK(f.save() && f.load());
  const auto ordinary = f.work.used;
  CHECK(!f.after.progress.temporal.prior_repairs);
  f.before.progress.temporal = {998, 3, 5, 1, 1};
  CHECK(f.save() && f.load() && f.work.used > ordinary);
  const auto& t = f.after.progress.temporal;
  CHECK(t.prior_repair_work == 998 && t.prior_repairs == 3 && t.point_age == 5 &&
        t.prior_point_age == 1 && t.point_live);
  CHECK(f.after.packing.lower == 15 && f.after.points.viable == 3 && f.after.branch[1] == 42);
  f.before.progress.temporal.point_live = 2;
  CHECK(!f.save() && f.load() && t.point_live == 1);
  // Recomputing a digest cannot authorize an unknown live-point flag
  // or make a trailing history legal under the original format.
  uint8_t bytes[2048]{};
  auto* file = fopen(path, "rb");
  CHECK(file);
  const auto n = fread(bytes, 1, sizeof(bytes), file);
  CHECK(n > 80 && n < sizeof(bytes) && feof(file) && !ferror(file) && !fclose(file));
  CHECK(bytes[7] == '2' && bytes[n - 40] == 1);
  for (size_t i = 0; i < 2; ++i) {
    bytes[n - 40] = i ? 1 : 2;
    bytes[7] = i ? '1' : '2';
    ogi::sha256_digest hash{};
    CHECK(ogi::sha256({bytes, n - 32}, hash));
    file = fopen(path, "wb");
    CHECK(file && fwrite(bytes, 1, n - 32, file) == n - 32 && fwrite(hash.bytes, 1, 32, file) == 32 &&
          !fclose(file));
    CHECK(!f.load() && f.err.code == errc::malformed && t.point_age == 5);
  }
  f.before.progress.temporal = {};
  CHECK(f.save() && f.load() && f.work.used == ordinary && !t.prior_repairs);
}

void reject(const char* path) {
  fixture f{path};
  // Every save below is well-framed and carries a correct checksum.
  // None can be used to restart a solver.
  f.before.rows.primitives[2].index = 10;
  CHECK(f.save() && !f.load());
  f.before.rows.primitives[2].index = 9;
  f.before.rows.labels[2].tip = 3;
  CHECK(f.save() && !f.load());
  f.before.rows.labels[2].tip = 2;
  f.before.bank.rows[3].rhs++;
  CHECK(f.save() && !f.load());
  f.before.bank.rows[3].rhs--;
  f.before.rows.inputs[0].row = 3;
  CHECK(f.save() && !f.load());
  f.before.rows.inputs[0].row = 0;
  f.before.rows.selection[0].weight.numerator = 2;
  CHECK(f.save() && !f.load());
  f.before.rows.selection[0].weight.numerator = 1;
  f.before.history.points[4] = __builtin_nan("");
  CHECK(f.save() && !f.load());
  f.before.history.points[4] = 1;
  f.before.keep[0] = 2;
  CHECK(f.save() && !f.load());
  f.before.keep[0] = 1;
  CHECK(f.save() && f.load());
  memory_budget tiny{128};
  error err{};
  topology_bound_meter work{full};
  discovery_state short_state{tiny};
  CHECK(!load_discovery(path, f.old, f.input, f.structure, f.weights, short_state, tiny, work, err) &&
        err.code == errc::resource_limit && tiny.current() == 0);
  auto* file = fopen(path, "r+b");
  CHECK(file && fseek(file, -1, SEEK_END) == 0);
  const auto c = fgetc(file);
  CHECK(c != EOF && fseek(file, -1, SEEK_END) == 0 && fputc(c ^ 1, file) != EOF && fclose(file) == 0);
  CHECK(!f.load() && f.err.code == errc::malformed);
  file = fopen(path, "wb");
  CHECK(file && fputs("L3DISC01", file) >= 0 && fclose(file) == 0);
  CHECK(!f.load() && f.err.code == errc::malformed);
  CHECK(f.after.packing.lower == 15);
}

void many_cuts(const char* path, size_t count, bool prefer_fast) {
  fixture f{path};
  auto& r = f.before.rows;
  auto& bank = f.before.bank;
  // Measure the cost of constructing the cuts with exact reservations.
  const auto initial = f.memory.tracked_copy_bytes();
  const auto before = f.work.used;
  while (r.cuts.size() < count) {
    const auto at = r.inputs.size();
    CHECK(r.inputs.push({0, 1}, f.err) && r.inputs.push({1, 1}, f.err));
    CHECK(r.cuts.push({at, 2, 2}, f.err));
    CHECK(append_hybrid_cut(bank, r.inputs.data() + at, 2, 2, f.memory, f.work, f.err));
  }
  const auto copied = f.memory.tracked_copy_bytes() - initial;
  const auto exact_work = f.work.used - before;
  CHECK(f.before.keep.resize(bank.rows.size(), f.err));
  f.carry = hybrid_carry{f.memory};
  CHECK(f.save());
  // The smaller bank uses exact reservations by default. A paid restart
  // can opt in. Large banks must also grow efficiently on a later refit.
  if (prefer_fast) CHECK(!f.load(exact_work) && f.work.stop == topology_bound_stop::work_limit);
  const auto load = [&](uint64_t cap = full) {
    f.work = topology_bound_meter{cap};
    f.err = {};
    return load_discovery(path, f.old, f.input, f.structure, f.weights, f.after, f.memory, f.work, f.err,
                          nullptr, false, prefer_fast);
  };
  const auto start = f.memory.tracked_copy_bytes();
  CHECK(load(exact_work));
  const auto cost = f.work.used;
  CHECK(cost < exact_work && f.memory.tracked_copy_bytes() - start < copied / 4);
  CHECK(f.after.bank.coefficients.size() == bank.coefficients.size());
  CHECK(f.after.bank.rows.size() == bank.rows.size() && f.after.packing.lower == 15);
  CHECK(!load(cost - 1) && f.work.stop == topology_bound_stop::work_limit);
  CHECK(load(cost));
  // An equivalent out-of-order cut requires the full duplicate mask.
  // A repeated operand in a freshly saved frame must still be rejected.
  const auto last = r.cuts[r.cuts.size() - 1].first;
  r.inputs[last].row = 1;
  r.inputs[last + 1].row = 0;
  CHECK(f.save() && load() && f.work.used > cost);
  r.inputs[last + 1].row = 1;
  CHECK(f.save() && !load() && f.err.code == errc::malformed);
  r.inputs[last].row = 0;
  // A changed matrix pin must fail after exactly the same reconstruction.
  ++bank.rows[bank.rows.size() - 1].rhs;
  CHECK(f.save() && !load() && f.err.code == errc::malformed);
}

void extents(const char* path) {
  fixture f{path};
  f.before.keep.clear();
  f.before.rows.selection.clear();
  f.before.history = spread_bank{f.memory};
  f.before.points = counter_points{f.memory};
  f.before.branch.clear();
  f.before.progress = {};
  CHECK(f.save() && f.load());
  CHECK(f.after.binding.empty() && f.after.packing.prices.empty() && f.after.keep.empty() &&
        f.after.history.points.empty() && !f.after.points.count && f.after.branch.empty());

  // Even an adversary recalculating the checksum cannot use a forged
  // count to allocate beyond the frame, or point an operand past it.
  constexpr size_t counts = 8 + 3 * 32 + (5 + 7) * 8;
  constexpr size_t first_count = counts + 12 * 8 + 16;
  uint8_t bytes[1024]{};
  auto* file = fopen(path, "rb");
  CHECK(file);
  const auto n = fread(bytes, 1, sizeof(bytes), file);
  CHECK(n > first_count + 8 + 32 && n < sizeof(bytes) && feof(file) && !ferror(file) && !fclose(file));
  for (size_t i = 0; i < 13; ++i) {
    const auto offset = i == 12 ? first_count : counts + 8 * i;
    const auto saved = bytes[offset + 7];
    bytes[offset + 7] = 0xff;
    ogi::sha256_digest hash{};
    CHECK(ogi::sha256({bytes, n - 32}, hash));
    file = fopen(path, "wb");
    CHECK(file && fwrite(bytes, 1, n - 32, file) == n - 32 && fwrite(hash.bytes, 1, 32, file) == 32 &&
          !fclose(file));
    CHECK(!f.load() && f.err.code == errc::malformed);
    bytes[offset + 7] = saved;
  }
}

void byte_limit(const char* path) {
  fixture f{path};
  // Sparse files let us exercise both boundaries without allocating
  // a complete bank. Even an admissible length must pass the work meter.
  for (size_t excess = 0; excess <= 1; ++excess) {
    auto* file = fopen(path, "wb");
    CHECK(file && !fseek(file, long(discovery_byte_limit - 1 + excess), SEEK_SET) &&
          fputc(0, file) == 0 && !fclose(file));
    CHECK(!f.load(16));
    if (excess) CHECK(f.err.code == errc::malformed);
    else CHECK(f.work.stop == topology_bound_stop::work_limit);
  }
  CHECK(!remove(path));
}
} // namespace

int main(int argc, char** argv) {
  CHECK(argc == 2);
  roundtrip(argv[1]);
  retain_validated(argv[1]);
  interleaved_rows(argv[1]);
  active_snapshot(argv[1]);
  temporal(argv[1]);
  reject(argv[1]);
  many_cuts(argv[1], 513, true);
  many_cuts(argv[1], 4096, false);
  extents(argv[1]);
  byte_limit(argv[1]);
}
