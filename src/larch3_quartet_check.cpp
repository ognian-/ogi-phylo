#include "larch3_quartet.hpp"
#include "larch3_joint_profile.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3 {
namespace {
using integer = __int128_t;
struct potentials {
  integer value[15]{};
};

bool add(integer& sum, integer term, error& err) noexcept {
  return !__builtin_add_overflow(sum, term, &sum) ||
         fail(err, errc::overflow, 0, "quartet potential overflows");
}

bool valid_face(const quartet_face& a, const quartet_face& b, size_t& omitted) noexcept {
  const auto extra = unsigned(a.mask & ~b.mask);
  if (!extra || (extra & (extra - 1))) return false;
  omitted = __builtin_ctz(extra);
  return omitted < 7;
}
} // namespace

// For the restriction of any one full tree, every message cancels against
// the opposite end on the same induced triple. Spend each block's excess at
// most once. Taking independent minima over the fifteen shapes at each end
// is a relaxation. The only rounding is after summing these signed minima.
bool check_quartets(const quartet_table& table, const quartet_recipe& recipe, memory_budget& memory,
                    topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  lower = 0;
  const auto n = table.faces.size();
  const auto d = recipe.denominator;
  if (!d || !n || n > 35 || !table.blocks || table.blocks > shape_panel::capacity ||
      table.prices.size() != n * table.groups() * 15)
    return fail(err, errc::malformed, 0, "invalid quartet table or denominator");
  buffer<potentials> values{memory, true};
  buffer<uint64_t> spent{memory, true};
  if (!work.take(n * 15 + table.blocks) || !values.resize(n, err) || !spent.resize(table.blocks, err))
    return false;
  for (const auto& p : recipe.pay) {
    if (!work.take(16)) return false;
    if (p.panel >= n || !p.units || p.a > p.b || p.b >= table.blocks || p.units > d - spent[p.a] ||
        p.units > d - spent[p.b])
      return fail(err, errc::malformed, p.panel, "invalid quartet payment or block overdraw");
    spent[p.a] += p.units;
    if (p.a != p.b) spent[p.b] += p.units;
    for (size_t s = 0; s < 15; ++s) {
      const auto cost = table.prices[table.index(p.panel, p.a, p.b, s)];
      if (!add(values[p.panel].value[s], integer(p.units) * cost, err)) return false;
    }
  }
  for (const auto& m : recipe.messages) {
    if (!work.take(31)) return false;
    size_t i{}, j{};
    if (m.left >= m.right || m.right >= n || m.shape >= 3 ||
        !valid_face(table.faces[m.left], table.faces[m.right], i) ||
        !valid_face(table.faces[m.right], table.faces[m.left], j))
      return fail(err, errc::malformed, m.left, "quartet message requires a shared triple");
    const auto v = integer(m.positive) - integer(m.negative);
    for (size_t s = 0; s < 15; ++s) {
      if (table.faces[m.left].restrict_to[i][s] == m.shape && !add(values[m.left].value[s], v, err))
        return false;
      if (table.faces[m.right].restrict_to[j][s] == m.shape && !add(values[m.right].value[s], -v, err))
        return false;
    }
  }
  integer total{};
  for (const auto& row : values) {
    if (!work.take(15)) return false;
    auto best = row.value[0];
    for (auto v : row.value)
      if (v < best) best = v;
    if (!add(total, best, err)) return false;
  }
  integer bound = total / integer(d) + integer(total % integer(d) > 0);
  if (!add(bound, table.base, err)) return false;
  if (bound < 0 || bound > UINT64_MAX)
    return fail(err, errc::overflow, 0, "quartet result outside score range");
  if (!work.take(0)) return false;
  lower = uint64_t(bound);
  return true;
}

bool run_quartets(const char* source, const g4_result& prior, size_t tips, const quartet_mode* mode,
                  memory_budget& memory, topology_bound_meter& work, quartet_recipe& recipe, uint64_t& lower,
                  error& err, const size_t* ranks) noexcept {
  lower = 0;
  if (prior.method != g4_method::shape || prior.replay.status != topology_receipt_status::verified ||
      prior.replay.proof_version != 1 || !prior.replay.lower_available || tips < 4 || tips > 7)
    return fail(err, errc::malformed, 0, "quartets require verified G4 shape evidence and 4 to 7 named tips");
  using namespace topology_intake;
  graph g{};
  buffer<uint64_t> names{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  topology_bound_report basis{};
  uint64_t count{};
  if (!load_joint_graph(source, g, memory, work, err) || !collect_leaves(g, false, names, work, err) ||
      !check_routes(g, memory, work, nullptr, nullptr, err) ||
      !census(g, names, columns, count, memory, work, basis, err))
    return false;
  for (size_t i = 0; i < sizeof(prior.observations.bytes); ++i)
    if (!basis.identity_available || prior.observations.bytes[i] != basis.observations_sha256.bytes[i] ||
        prior.reference.bytes[i] != basis.reference_sha256.bytes[i])
      return fail(err, errc::malformed, i, "quartet observation or reference pin differs");
  if (!gather_columns(g, names, columns, count, memory, entries, work, err)) return false;
  quartet_table table{memory};
  if (!build_quartets({columns.data(), columns.size(), names.size()}, prior.panel, tips, memory, work, table,
                      err, ranks))
    return false;
  if (mode && !search_quartets(table, *mode, memory, work, recipe, err)) return false;
  return check_quartets(table, recipe, memory, work, lower, err);
}

} // namespace matsen::larch3
