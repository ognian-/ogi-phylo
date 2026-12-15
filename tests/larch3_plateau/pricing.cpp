#include "../native_dag_chart/fixture_graph.hpp"
#include "../../src/larch3_joint_pricing.hpp"

namespace {
using namespace native_chart_test;
using namespace matsen::larch3;
using namespace matsen::plateau_detail;
constexpr uint64_t cap = 10'000'000;

fixture make_literal(bool flat) {
  // All tips change the first column. The third is reference-invariant.
  // C at the second column is the reference, not the lowest encoded state.
  fixture f{"batch", "ACGTA", 12};
  add(f, 0, 1, 0);
  add(f, 1, 2, 0);
  add(f, 1, 3, 1);
  const char* names[]{"A","B","C","D","E","F","G","H"};
  const char* states[]{"CCGTA","CCGTC","CTGGT","CTGGA","CGGTA","CAGTC","CCGAT","CCGAA"};
  for (size_t j = 0; j < 8; ++j) {
    add(f, j < 4 ? 2 : 3, j + 4, j % 4);
    f.names[j + 4] = names[j];
    if (!flat) f.states[j + 4] = states[j];
  }
  return f;
}

void checked(bool value, const error& err) {
  if (!value) fprintf(stderr, "pricing failure %u: %s\n", unsigned(err.code), err.message);
  NC_CHECK(value);
}

void root_change() {
  stage = "a change at the root opens and closes the UA edge";
  fixture f{"UA", "A", 5};
  add(f, 0, 1, 0);
  add(f, 1, 2, 0);
  add(f, 1, 3, 1);
  add(f, 1, 4, 2);
  f.names[2] = "A"; f.names[3] = "B"; f.names[4] = "C";
  f.states[2] = f.states[3] = "C";
  memory_budget provider{8*mib}, memory{8*mib};
  graph literal;
  error err{};
  build_fixture(f, provider, literal, err);
  tree initial{memory};
  meter steps{.limit=cap, .problem=err};
  checked(initial.initialize(literal, steps), err);
  buffer<layout_node> layout{memory, true};
  buffer<uint64_t> links{memory, true};
  buffer<connector> changes{memory, true};
  for (size_t j = 0; j < 3; ++j) {
    NC_CHECK(layout.push({j + 2}, err));
    NC_CHECK(links.push(j, err));
  }
  NC_CHECK(layout.push({none, 0, 3}, err));
  NC_CHECK(layout.push({none, 0, 2}, err) && layout.push({none, 2, 2}, err));
  NC_CHECK(links.push(4, err) && changes.push({1, 3}, err));
  topology_bound_meter work{cap};
  joint_pricer bank{initial, memory, work, err, joint_bundle_pricing::check};
  uint64_t score{};
  checked(bank.price(layout, links, changes, score), err);
  NC_CHECK(score == 2 && bank.ua == 1);
  changes[0].root = 5;
  checked(bank.price(layout, links, changes, score), err);
  NC_CHECK(score == 1 && !bank.ua);
  changes[0].root = 3;
  checked(bank.price(layout, links, changes, score), err);
  NC_CHECK(score == 2 && bank.ua == 1 && bank.bank_hits == 1);
}

void exercise(bool flat) {
  memory_budget provider{16*mib}, memory{16*mib};
  graph literal;
  error err{};
  build_fixture(make_literal(flat), provider, literal, err);
  const auto original = fingerprint(literal);
  tree initial{memory};
  meter steps{.limit=cap, .problem=err};
  checked(initial.initialize(literal, steps), err);
  buffer<layout_node> layout{memory, true};
  buffer<uint64_t> links{memory, true};
  buffer<connector> changes{memory, true};
  for (size_t j = 0; j < 8; ++j) {
    NC_CHECK(layout.push({j + 4}, err));
    NC_CHECK(links.push(j, err));
  }
  NC_CHECK(layout.push({none, 0, 4}, err));
  NC_CHECK(layout.push({none, 4, 4}, err));
  NC_CHECK(changes.push({2, 8}, err));
  NC_CHECK(changes.push({3, 9}, err));

  topology_bound_meter warm{cap}, cold{cap}, paired{cap};
  joint_pricer bank{initial, memory, warm, err, joint_bundle_pricing::bank};
  joint_pricer direct{initial, memory, cold, err, joint_bundle_pricing::direct};
  joint_pricer check{initial, memory, paired, err, joint_bundle_pricing::check};
  const auto compare = [&]() {
    uint64_t a{}, b{}, c{}, d{}, ua{};
    checked(bank.price(layout, links, changes, a), err);
    checked(direct.price(layout, links, changes, b), err);
    checked(check.price(layout, links, changes, c), err);
    memory_budget scratch{8*mib}, staging{8*mib}, destination{8*mib};
    graph actual;
    meter publication{.limit=cap, .problem=err};
    const fitch_options algorithm{.genome_access=fitch_genome_access::stream_bulk};
    checked(publish(initial, layout, links, changes, actual, options(destination), scratch,
                    staging, algorithm, publication, d, ua), err);
    NC_CHECK(a == d && b == d && c == d);
    NC_CHECK(bank.ua == ua && direct.ua == ua && check.ua == ua);
    NC_CHECK(flat ? !ua && !d : ua && d > ua);
    NC_CHECK(!bank.direct_work && !direct.bank_work && !check.bank_fallbacks);
    NC_CHECK(warm.used == bank.bank_work && cold.used == direct.direct_work);
    NC_CHECK(paired.used == check.bank_work + check.direct_work);
    NC_CHECK(check.bank_work == bank.bank_work && check.direct_work == direct.direct_work);
    NC_CHECK(fingerprint(literal) == original);
    return d;
  };

  stage = "two disjoint hard stars";
  const auto star = compare();
  NC_CHECK(bank.bank_misses == 3 && !bank.bank_hits && bank.bank_bytes > 0);
  const auto first_work = warm.used;
  NC_CHECK(compare() == star);
  NC_CHECK(bank.bank_misses == 3 && bank.bank_hits == 3 && (flat || warm.used - first_work < first_work));

  stage = "same layout IDs, changed left topology, retained right";
  NC_CHECK(layout.push({none, 0, 2}, err));
  NC_CHECK(layout.push({none, 2, 2}, err));
  NC_CHECK(links.push(10, err) && links.push(11, err));
  layout[8] = {none, 8, 2};
  const auto refined = compare();
  NC_CHECK(bank.bank_hits == 4 && bank.bank_misses == 7);
  if (!flat) NC_CHECK(refined < star);
  for (unsigned j = 0; j < 4; ++j) {
    for (unsigned k = 0; k < 4; ++k) links[k] = (k + j) % 4;
    compare();
  }

  stage = "retained nested atom and exterior";
  NC_CHECK(layout.push({2}, err) && layout.push({3}, err));
  NC_CHECK(links.push(12, err) && links.push(13, err));
  NC_CHECK(layout.push({none, 10, 2}, err));
  NC_CHECK(changes.push({1, 14}, err));
  compare();
  changes.pop();
  changes.pop();
  compare();

  stage = "retained allocation cap forces cold fallback";
  const auto before = memory.current();
  {
    topology_bound_meter allowance{cap};
    joint_pricer capped{initial, memory, allowance, err, joint_bundle_pricing::bank, 1};
    uint64_t a{}, b{};
    checked(capped.price(layout, links, changes, a), err);
    checked(direct.price(layout, links, changes, b), err);
    NC_CHECK(a == b && capped.ua == direct.ua && capped.bank_fallbacks == 1);
    NC_CHECK(!capped.bank_bytes && capped.bank_work + capped.direct_work == allowance.used);
  }
  NC_CHECK(before == memory.current());

  stage = "malformed partitions and interrupted quotes never succeed";
  uint64_t price{42};
  links[0] = links[1];
  NC_CHECK(!bank.price(layout, links, changes, price) && !price && !bank.ua && err.code == errc::invalid_graph);
  links[0] = 4;
  NC_CHECK(!direct.price(layout, links, changes, price) && err.code == errc::invalid_graph);
  links[0] = 3;
  topology_bound_meter short_job{1};
  joint_pricer stopped{initial, memory, short_job, err, joint_bundle_pricing::bank};
  NC_CHECK(!stopped.price(layout, links, changes, price) && !price && !stopped.bank_fallbacks);
  NC_CHECK(short_job.stop == topology_bound_stop::work_limit && short_job.used <= 1);
  topology_bound_meter expired{cap};
  expired.deadline_ns = 1;
  joint_pricer late{initial, memory, expired, err, joint_bundle_pricing::check};
  NC_CHECK(!late.price(layout, links, changes, price) && expired.stop == topology_bound_stop::deadline);
}

enum class variant { ordinary, renumbered, relabeled, refined, name, allele, coordinate,
                     reference, reference_id, match, interleave, stale,
                     duplicates, renamed_duplicates, regrouped, multiplicity,
                     nonref, nonref_shift };
enum class outcome { success, invalid, limited, expired };
struct quote {
  uint64_t total{}, ua{}, hits{}, misses{}, resets{}, fallbacks{}, work{};
  const char* policy{};
  uint64_t age{}, binding{}, direct{};
};

// Each request destroys its graph, immutable tree, layout and scratch. Only
// the persistent provider can retain the basis and structural profile rows.
quote request(joint_profile_bank& store, variant change = variant::ordinary,
              outcome expected = outcome::success, uint64_t limit = cap,
              joint_bundle_pricing mode = joint_bundle_pricing::bank,
              uint64_t local_limit = 1) {
  auto f = make_literal(false);
  uint64_t carrier = 3;
  const auto tip = [change](size_t i) { return change == variant::renumbered ? 15-i : i; };
  if (change == variant::renumbered) {
    // Both inner and terminal IDs change while child order is preserved.
    const auto old = f;
    carrier = 2;
    const auto id = [&](size_t i) { return i >= 4 ? tip(i) : (i >= 2 ? 5-i : i); };
    for (size_t i = 0; i < f.node_count; ++i) {
      f.names[id(i)] = old.names[i];
      f.states[id(i)] = old.states[i];
    }
    for (size_t i = 0; i < f.edge_count; ++i) {
      f.edges[i].parent = uint8_t(id(old.edges[i].parent));
      f.edges[i].child = uint8_t(id(old.edges[i].child));
    }
  } else if (change == variant::refined) {
    // Keep the entire right carrier but replace the exterior left star.
    f.node_count = 14;
    for (size_t i = 0; i < 4; ++i) {
      f.edges[3+i].parent = uint8_t(12 + i/2);
      f.edges[3+i].clade = uint8_t(i%2);
    }
    add(f, 2, 12, 0);
    add(f, 2, 13, 1);
  } else if (change == variant::duplicates || change == variant::renamed_duplicates ||
             change == variant::regrouped || change == variant::multiplicity ||
             change == variant::nonref || change == variant::nonref_shift) {
    // Two hard stars with the same ordered tuple of responses. The empty
    // sparse genotype (all reference) must participate at full multiplicity.
    const bool collision = change == variant::nonref || change == variant::nonref_shift;
    if (collision) f.reference = "AAAAAA";
    const auto primary = collision ? "CCCCCC" : "CCGTA";
    const auto other = collision ? "CCCCGC" : "ACGTA";
    const char* names[]{"aa","bb","cc","dd","ee","ff","gg","hh"};
    for (size_t j = 0; j < 8; ++j) {
      const auto changed = change == variant::regrouped ? j < 4 : j%4 < 2;
      f.states[4+j] = changed ? primary : other;
      if (change == variant::renamed_duplicates) f.names[4+j] = names[7-j];
    }
    if (change == variant::multiplicity || change == variant::nonref_shift) f.states[10] = primary;
  } else if (change == variant::relabeled) f.states[2] = "TGATT";
  else if (change == variant::name) f.names[4] = "new-terminal";
  else if (change == variant::allele) f.states[4] = "GCGTA"; // same sparse extent
  else if (change == variant::coordinate) f.states[5] = "CCCTA"; // same masks, move site 5 to 3
  else if (change == variant::reference) f.reference = "TCGTA"; // same sparse rows
  else if (change == variant::match) f.reference = "CCGTA"; // remove the UA change

  memory_budget provider{16*mib}, memory{16*mib};
  error err{};
  graph literal;
  build_fixture(f, provider, literal, err);
  if (change == variant::reference_id) literal.strings[literal.reference_id.offset] = 'R';
  const auto original = fingerprint(literal);
  tree initial{memory};
  meter steps{.limit=cap, .problem=err};
  checked(initial.initialize(literal, steps), err);
  buffer<layout_node> layout{memory, true};
  buffer<uint64_t> links{memory, true};
  buffer<connector> changes{memory, true};
  for (size_t j = 0; j < 4; ++j) {
    NC_CHECK(layout.push({tip(j+8)}, err));
    NC_CHECK(links.push(j, err));
  }
  NC_CHECK(layout.push({none, 0, 4}, err) && changes.push({carrier, 4}, err));
  if (expected == outcome::invalid) links[0] = links[1];
  topology_bound_meter work{limit};
  if (expected == outcome::expired) work.deadline_ns = 1;
  const auto before = memory.current();
  quote result{42};
  {
    joint_pricer bank{initial, memory, work, err, mode, local_limit, &store};
    const bool ok = bank.price(layout, links, changes, result.total);
    if (expected == outcome::success) checked(ok, err);
    else {
      NC_CHECK(!ok && !result.total && !bank.ua && !bank.bank_fallbacks);
      if (expected == outcome::invalid) NC_CHECK(err.code == errc::invalid_graph);
      if (expected == outcome::limited) NC_CHECK(work.stop == topology_bound_stop::work_limit);
      if (expected == outcome::expired) NC_CHECK(work.stop == topology_bound_stop::deadline);
    }
    if (change == variant::interleave) {
      uint64_t again{};
      checked(bank.price(layout, links, changes, again), err);
      NC_CHECK(again == result.total && bank.bank_hits == 3 && !bank.persistent_hits);
      // Another writer invalidates the first pricer's map while it is alive.
      const auto other = request(store, variant::match);
      NC_CHECK(other.total + 1 == again && !other.ua && other.resets);
      checked(bank.price(layout, links, changes, again), err);
      NC_CHECK(again == result.total && bank.ua && bank.persistent_resets && bank.bank_misses == 6);
      NC_CHECK(!bank.persistent_hits);
    }
    if (change == variant::stale) {
      // Another owner promotes a different reference while this pricer
      // is still alive. The old map must neither read nor evict its rows.
      ogi::sha256_digest pin{};
      pin.bytes[0] = 2;
      store.observe(pin);
      const auto local = request(store, variant::match, outcome::success, cap, mode, mib);
      NC_CHECK(local.age == 1 && local.total + 1 == result.total && !local.ua);
      store.observe(pin);
      const auto other = request(store, variant::match);
      NC_CHECK(other.age == 2 && !other.hits && other.total == local.total && store.bytes());
      uint64_t again{};
      checked(bank.price(layout, links, changes, again), err);
      NC_CHECK(again == result.total && bank.ua && !bank.persistent_hits && !bank.bank_fallbacks);
      store.observe(pin);
      NC_CHECK(request(store, variant::match).hits == 3);
    }
    NC_CHECK(work.used <= limit && bank.bank_work + bank.direct_work == work.used);
    NC_CHECK(bank.persistent_work <= bank.bank_work && bank.persistent_hits <= bank.bank_hits);
    result.policy = bank.reuse_policy;
    result.age = bank.reuse_age;
    result.binding = bank.persistent_work;
    result.direct = bank.direct_work;
    if (expected == outcome::success && mode != joint_bundle_pricing::direct &&
        strcmp(result.policy, "local")) {
      NC_CHECK(bank.persistent_work && bank.persistent_bytes == store.bytes());
      NC_CHECK(bank.bank_bytes == store.peak_bytes());
    }
    result.ua = bank.ua;
    result.hits = bank.persistent_hits;
    result.misses = bank.bank_misses;
    result.resets = bank.persistent_resets;
    result.fallbacks = bank.bank_fallbacks;
    result.work = work.used;
  }
  NC_CHECK(memory.current() == before && fingerprint(literal) == original);
  if (expected == outcome::success) {
    memory_budget scratch{8*mib}, staging{8*mib}, destination{8*mib};
    meter publication{.limit=cap, .problem=err};
    graph actual;
    uint64_t total{}, ua{};
    const fitch_options algorithm{.genome_access=fitch_genome_access::stream_bulk};
    checked(publish(initial, layout, links, changes, actual, options(destination), scratch,
                    staging, algorithm, publication, total, ua), err);
    NC_CHECK(result.total == total && result.ua == ua);
  }
  return result;
}

void persistent() {
  stage = "persistent identities survive owner destruction and node renumbering";
  joint_profile_bank store{8*mib};
  const auto cold = request(store);
  NC_CHECK(!strcmp(cold.policy, "persistent"));
  NC_CHECK(!cold.hits && cold.misses == 3 && !cold.fallbacks && store.bytes() && cold.ua);
  const auto initial_peak = store.peak_bytes();
  const auto warm = request(store, variant::renumbered, outcome::success, cap, joint_bundle_pricing::check);
  NC_CHECK(warm.hits == 3 && !warm.misses && !warm.resets && warm.total == cold.total);
  NC_CHECK(request(store, variant::relabeled).hits == 3);
  const auto renamed = request(store, variant::name);
  NC_CHECK(renamed.hits == 3 && !renamed.resets && renamed.total == cold.total && renamed.ua == cold.ua);

  stage = "a different exterior retains only the intact subtree";
  const auto split = request(store, variant::refined);
  NC_CHECK(split.hits == 1 && split.misses == 4 && split.total < cold.total);
  NC_CHECK(request(store, variant::refined).hits == 5);

  stage = "equal lengths do not imply equal sparse responses or references";
  const variant changes[]{variant::allele, variant::coordinate, variant::reference,
                          variant::reference_id, variant::match};
  for (auto v : changes) {
    const auto changed = request(store, v);
    NC_CHECK(changed.resets && !changed.hits && changed.misses == 3);
    if (v == variant::allele) NC_CHECK(changed.total != cold.total);
    if (v == variant::match) NC_CHECK(changed.total + 1 == cold.total && !changed.ua);
    NC_CHECK(request(store, v).hits == 3);
    const auto restored = request(store);
    NC_CHECK(restored.resets && !restored.hits && restored.total == cold.total && restored.ua == cold.ua);
  }

  stage = "direct quotes and expired work do not touch the retained store";
  const auto retained = store.bytes();
  const auto direct = request(store, variant::match, outcome::success, cap, joint_bundle_pricing::direct);
  NC_CHECK(!strcmp(direct.policy, "direct"));
  NC_CHECK(!direct.hits && !direct.resets && store.bytes() == retained);
  request(store, variant::match, outcome::expired);
  NC_CHECK(store.bytes() == retained && request(store).hits == 3);

  stage = "failed validation and interrupted binding cannot leave stale hits";
  request(store, variant::ordinary, outcome::invalid);
  NC_CHECK(!store.bytes() && !request(store).hits);
  request(store, variant::allele, outcome::limited, 1);
  NC_CHECK(!store.bytes());
  request(store, variant::ordinary, outcome::limited, cold.work - 1);
  NC_CHECK(!store.bytes() && !request(store).hits && request(store).hits == 3);
  NC_CHECK(store.peak_bytes() >= store.bytes() && store.peak_bytes() <= 8*mib);

  stage = "a completed hit cannot mask an interrupted direct cross-check";
  const auto paired = request(store, variant::ordinary, outcome::success, cap, joint_bundle_pricing::check);
  NC_CHECK(paired.hits == 3);
  const auto stopped = request(store, variant::ordinary, outcome::limited, paired.work - 1,
                               joint_bundle_pricing::check);
  NC_CHECK(stopped.hits == 3 && !store.bytes());

  stage = "persistent storage too small for the basis falls back safely";
  joint_profile_bank tiny{1};
  const auto fallback = request(tiny);
  NC_CHECK(!fallback.hits && fallback.fallbacks == 1 && fallback.total == cold.total);
  NC_CHECK(!tiny.bytes() && tiny.peak_bytes() <= 1);

  stage = "a full provider retires partial entries and can start cold again";
  joint_profile_bank tight{initial_peak};
  NC_CHECK(!request(tight).fallbacks && request(tight).hits == 3);
  const auto grown = request(tight, variant::refined);
  NC_CHECK(grown.fallbacks && grown.total == split.total && !tight.bytes());
  NC_CHECK(!request(tight).hits && request(tight).hits == 3 && tight.peak_bytes() <= initial_peak);

  stage = "interleaved writers must rebind before reading old keys";
  joint_profile_bank serial{8*mib};
  NC_CHECK(request(serial, variant::interleave).total == cold.total);
}

void duplicates() {
  stage = "repeated genotype keys retain every physical contribution";
  joint_profile_bank store{8*mib};
  const auto first = request(store, variant::duplicates);
  // Both stars vote C,C,A,A. One shared row costs two *per occurrence*.
  NC_CHECK(!first.hits && first.misses == 2 && first.total == 4 && !first.ua);
  const auto renamed = request(store, variant::renamed_duplicates);
  NC_CHECK(renamed.hits == 3 && !renamed.misses && !renamed.resets && renamed.total == 4 && !renamed.ua);

  stage = "same leaf multiset, different placements change the joint score";
  const auto moved = request(store, variant::regrouped);
  NC_CHECK(!moved.resets && !moved.hits && moved.misses == 3 && moved.total == 1 && !moved.ua);
  NC_CHECK(request(store, variant::duplicates).hits == 3);

  stage = "same distinct genotypes, changed multiplicity breaks a UA tie";
  const auto changed = request(store, variant::multiplicity);
  NC_CHECK(changed.resets && !changed.hits && changed.total == first.total && changed.ua == 1);
  NC_CHECK(request(store, variant::multiplicity).hits == 3);
  const auto restored = request(store, variant::duplicates);
  NC_CHECK(restored.resets && !restored.hits && restored.total == 4 && !restored.ua);

  stage = "equal responses cannot justify a repeated physical tip";
  request(store, variant::duplicates, outcome::invalid);
  NC_CHECK(!store.bytes());

  stage = "equal sparse sizes still require exact per-genotype multiplicities";
  // Every leaf changes all six sites. The fifth site is skipped by all
  // five hash probes. C and G there change from 4:4 copies to 5:3.
  const auto equal = request(store, variant::nonref);
  NC_CHECK(equal.total == 10 && equal.ua == 6);
  const auto shifted = request(store, variant::nonref_shift);
  NC_CHECK(shifted.resets && !shifted.hits && shifted.total == 9 && shifted.ua == 6);
  NC_CHECK(request(store, variant::nonref_shift).hits == 3);
}

void adaptive() {
  stage = "adaptive storage waits for two consecutive matching observations";
  joint_profile_bank store{8*mib, true};
  ogi::sha256_digest pin{};
  pin.bytes[0] = 1;
  const auto ask = [&](variant tree = variant::ordinary, bool check = false) {
    store.observe(pin);
    return request(store, tree, outcome::success, cap,
                   check ? joint_bundle_pricing::check : joint_bundle_pricing::bank, mib);
  };
  const auto local = [&]() {
    return request(store, variant::ordinary, outcome::success, cap, joint_bundle_pricing::bank, mib);
  };
  const auto fresh = local();
  NC_CHECK(!strcmp(fresh.policy, "local") && !fresh.age && !fresh.hits && !store.bytes());
  const auto first = ask();
  NC_CHECK(!strcmp(first.policy, "local") && first.age == 1 && !first.fallbacks && !store.bytes());
  NC_CHECK(first.binding && first.work - first.binding == fresh.work - fresh.binding);
  const auto promoted = ask();
  NC_CHECK(!strcmp(promoted.policy, "promote") && promoted.age == 2 && !promoted.hits && store.bytes());
  const auto warm = ask(variant::ordinary, true);
  NC_CHECK(!strcmp(warm.policy, "reuse") && warm.age == 3 && warm.hits == 3 && warm.direct && warm.binding);
  NC_CHECK(warm.total == fresh.total && warm.ua == fresh.ua);
  // Only the last digest byte changes. Returning to an older digest also
  // starts a new streak, even when the literal itself never changed.
  pin.bytes[31] = 1;
  const auto changed = ask();
  NC_CHECK(!strcmp(changed.policy, "local") && changed.age == 1 && !changed.hits && !store.bytes());
  pin.bytes[31] = 0;
  NC_CHECK(ask().age == 1 && !store.bytes());
  NC_CHECK(ask().age == 2 && store.bytes());

  stage = "a stale digest never authorizes reuse of a different response";
  NC_CHECK(ask(variant::renumbered).hits == 3);
  const auto refined = ask(variant::refined);
  NC_CHECK(refined.hits == 1 && refined.total < fresh.total);
  const auto ref = ask(variant::match);
  NC_CHECK(!ref.hits && ref.resets && !ref.ua && ref.total + 1 == fresh.total);
  NC_CHECK(ask().resets);
  const auto allele = ask(variant::allele);
  NC_CHECK(!allele.hits && allele.resets && allele.total != fresh.total);
  const auto tied = ask(variant::duplicates);
  const auto shifted = ask(variant::multiplicity);
  NC_CHECK(!shifted.hits && shifted.resets && tied.total == shifted.total && tied.ua != shifted.ua);
  const auto missing = local();
  NC_CHECK(!strcmp(missing.policy, "local") && !missing.age && !missing.hits && !store.bytes());

  stage = "an old adaptive writer cannot displace a newly promoted owner";
  NC_CHECK(ask().age == 1);
  NC_CHECK(ask(variant::stale).total == fresh.total);
}

void adaptive_limits() {
  stage = "adaptive allocation failure falls back to exact direct pricing";
  joint_profile_bank tiny{1, true};
  ogi::sha256_digest pin{};
  pin.bytes[0] = 1;
  for (uint64_t age = 1; age <= 3; ++age) {
    tiny.observe(pin);
    const auto price = request(tiny);
    NC_CHECK(price.age == age && price.fallbacks == 1 && price.direct && !tiny.bytes());
    NC_CHECK(!strcmp(price.policy, age == 1 ? "local" : "promote"));
  }

  stage = "a capped adaptive rebind cannot leave partial rows or publish a score";
  joint_profile_bank store{8*mib, true};
  store.observe(pin);
  request(store, variant::ordinary, outcome::success, cap, joint_bundle_pricing::bank, mib);
  store.observe(pin);
  NC_CHECK(!request(store).hits && store.bytes());
  store.observe(pin);
  const auto warm = request(store);
  NC_CHECK(warm.hits == 3);
  // Neither expiry nor insufficient work to inspect a new pin may
  // interrupt the previous streak or discard its completed rows.
  auto different = pin;
  different.bytes[31] = 1;
  store.observe(different);
  request(store, variant::ordinary, outcome::expired);
  store.observe(different);
  request(store, variant::ordinary, outcome::limited, 1);
  const auto direct = request(store, variant::match, outcome::success, cap, joint_bundle_pricing::direct);
  NC_CHECK(!strcmp(direct.policy, "direct") && !direct.binding && !direct.age && store.bytes());
  store.observe(pin);
  const auto prior = request(store);
  NC_CHECK(prior.age == warm.age + 1 && prior.hits == 3);
  store.observe(pin);
  request(store, variant::ordinary, outcome::limited, warm.work - 1);
  NC_CHECK(!store.bytes());
  store.observe(pin);
  const auto retry = request(store);
  NC_CHECK(!strcmp(retry.policy, "promote") && !retry.hits && retry.total == warm.total);
  store.observe(pin);
  request(store, variant::ordinary, outcome::invalid);
  NC_CHECK(!store.bytes());
}
} // namespace

int main() {
  root_change();
  exercise(false);
  exercise(true);
  persistent();
  duplicates();
  adaptive();
  adaptive_limits();
}
