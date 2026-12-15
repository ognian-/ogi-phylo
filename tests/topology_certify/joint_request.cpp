#include "../../src/larch3_joint_request.hpp"
#include "../../src/larch3_joint_profile.hpp"
#include "../native_dag_chart/fixture_graph.hpp"

#include <larch3/save_native.hpp>
#include <unistd.h>

namespace {
using namespace native_chart_test;
using namespace matsen::larch3;

void save(const char* path, bool alternatives, bool solved, bool repeat,
          bool mismatch = false, bool crossing = false) {
  const size_t a = alternatives ? 11 : 5, b = a + 1, c = a + 2, d = a + 3, z = a + 4;
  fixture f{"request", repeat ? "AAAAAAAAAAAAAAAA" : "AAAA", z + 1};
  add(f, 0, 1, 0);
  add(f, 1, 2, 0);
  if (alternatives) { add(f, 1, 5, 0); add(f, 1, 8, 0); }
  add(f, 1, z, 1);
  add(f, 2, 3, 0); add(f, 2, 4, 1);
  add(f, 3, a, 0); add(f, 3, solved ? b : c, 1);
  add(f, 4, solved ? c : b, 0); add(f, 4, d, 1);
  if (alternatives) {
    add(f, 5, 6, 0); add(f, 5, 7, 1);
    add(f, 6, a, 0); add(f, 6, d, 1);
    add(f, 7, b, 0); add(f, 7, c, 1);
    add(f, 8, 9, 0); add(f, 8, b, 1);
    add(f, 9, 10, 0); add(f, 9, a, 1);
    add(f, 10, c, 0); add(f, 10, d, 1);
  }
  f.names[a] = "a"; f.names[b] = "b"; f.names[c] = "c"; f.names[d] = "d"; f.names[z] = mismatch ? "q" : "z";
  const char* ab = repeat ? "CCAACCAACCAACCAA" : "CCAA";
  const char* ac = repeat ? "AACAAACAAACAAACA" : "AACA";
  f.states[3] = solved ? ab : ac;
  f.states[a] = repeat ? "CCCCCCCCCCCCCCCC" : "CCCC";
  f.states[b] = ab;
  f.states[c] = ac;
  f.states[d] = repeat ? "AAACAAACAAACAAAC" : "AAAC";
  f.states[z] = f.reference;
  if (crossing) {
    f.states[3] = f.reference;
    f.states[a] = "CCAA";
    f.states[b] = "AACC";
    f.states[c] = "CACA";
    f.states[d] = "ACAC";
  }
  memory_budget memory{16 * mib};
  graph g;
  error err{};
  build_fixture(f, memory, g, err);
  NC_CHECK(save_native(g, path, memory, err));
}

// Two carriers straddle a machine-word boundary. Each terminal has an
// explicit two-byte key so numeric and bytewise ranks agree.
void save_wide(const char* path) {
  memory_budget memory{16 * mib};
  graph g;
  error err{};
  NC_CHECK(g.initialize({.nodes = 67, .edges = 66, .mutations = 2, .alleles = 2,
                         .strings = 134, .samples = 65}, options(memory), err));
  size_t offset{};
  g.reference_sequence = append_text(g, offset, "A", 1);
  g.reference_id = append_text(g, offset, "ref", 3);
  g.edges[0] = {.parent = 0, .child = 1};
  size_t mutations{};
  for (size_t i = 0; i < 65; ++i) {
    char name[]{char('0' + i / 10), char('0' + i % 10)};
    auto& leaf = g.nodes[i + 2];
    leaf.sample_count = 1;
    leaf.samples_begin = i;
    leaf.compat_sample_present = true;
    leaf.compat_sample = g.samples[i] = append_text(g, offset, name, 2);
    auto& edge = g.edges[i + 1];
    edge = {.source_id = int64_t(i + 1), .parent = 1, .child = i + 2,
            .clade = i, .mutation_begin = mutations};
    if (i && i != 64) continue;
    edge.mutation_count = 1;
    g.mutations[mutations] = {.position = 1, .has_reference = true,
        .alleles_begin = mutations, .allele_count = 1};
    g.alleles[mutations++] = 1;
  }
  for (size_t i = 0; i < g.nodes.size(); ++i) g.nodes[i].source_id = int64_t(i);
  NC_CHECK(finalize_graph(g, options(memory), err) && validate_semantics(g, options(memory), err));
  NC_CHECK(save_native(g, path, memory, err));
}

// Four compatible doubletons, two independent nested pairs, or a single
// singleton deviation that leaves no named cut for the request selector.
void save_contacts(const char* path, int kind) {
  const char* names[]{"a", "b", "c", "d", "e", "f", "g", "h", "z"};
  const char* disjoint[]{"CAAA", "CAAA", "ACAA", "ACAA", "AACA", "AACA", "AAAC", "AAAC", "AAAA"};
  const char* nested[]{"CCAA", "CCAA", "ACAA", "AACC", "AACC", "AAAC", "AAAA", "AAAA", "AAAA"};
  fixture f{"contacts", "AAAA", 11};
  add(f, 0, 1, 0);
  for (size_t i = 0; i < 9; ++i) {
    add(f, 1, 2 + i, i);
    f.names[2 + i] = names[i];
    f.states[2 + i] = kind == 0 ? disjoint[i] : kind == 1 ? nested[i] : i ? "AAAA" : "CAAA";
  }
  memory_budget memory{16 * mib};
  graph g;
  error err{};
  build_fixture(f, memory, g, err);
  NC_CHECK(save_native(g, path, memory, err));
}

void save_preservation(const char* path) {
  // Four crossings of ab and cd plus dz and az. Keeping ab allows
  // dz and keeping cd allows az, even as the cheaper floor asks for absence.
  fixture f{"preserve", "AAAAAA", 10};
  add(f, 0, 1, 0); add(f, 1, 2, 0); add(f, 1, 9, 1);
  add(f, 2, 3, 0); add(f, 2, 4, 1);
  add(f, 3, 5, 0); add(f, 3, 6, 1); add(f, 4, 7, 0); add(f, 4, 8, 1);
  const char* names[]{"a", "b", "c", "d", "z"};
  const char* states[]{"CCAAAC", "AACCAA", "CACAAA", "ACACCA", "AAAACC"};
  for (size_t i = 0; i < 5; ++i) {
    f.names[i + 5] = names[i];
    f.states[i + 5] = states[i];
  }
  memory_budget memory{16 * mib};
  graph g;
  error err{};
  build_fixture(f, memory, g, err);
  NC_CHECK(save_native(g, path, memory, err));
}
} // namespace

int main() {
  char dir[] = "/tmp/larch3-joint-request.XXXXXX";
  NC_CHECK(mkdtemp(dir));
  char paths[8][128]{};
  for (size_t i = 0; i < 8; ++i) NC_CHECK(snprintf(paths[i], sizeof(paths[i]), "%s/%zu", dir, i) > 0);
  memory_budget memory{32 * mib};
  error err{};
  joint_request_report r{};
  memory_budget retained{4096};
  buffer<uint64_t> mask{retained};
  for (const unsigned repeats : {1u, 4u}) {
    stage = "missing-ab";
    const bool repeated = repeats > 1;
    save(paths[0], true, false, repeated);
    save(paths[1], false, false, repeated);
    save(paths[2], true, true, repeated);
    save(paths[3], false, false, repeated, true);
    topology_bound_meter work{10'000'000};
    const auto run = [&](int source, int incumbent, int output, int log) {
      return build_joint_request(paths[source], paths[incumbent], paths[output],
          log < 0 ? nullptr : paths[log], 31, 6 * repeats, memory, work, r, err, &mask);
    };
    if (!run(0, 1, 4, 5)) { fprintf(stderr, "%s\n", err.message); NC_CHECK(false); }
    NC_CHECK(r.verified && r.required && !r.forbidden && !r.represented && r.new_clade);
    NC_CHECK(r.cut == 3 && r.site == 1 && r.other_site == 3 && r.positions == 2 * repeats);
    NC_CHECK(mask.size() == 1 && mask[0] == 3);
    NC_CHECK(r.present == 6 * repeats && r.absent == 7 * repeats && r.total == r.present && r.ua == 0);
    NC_CHECK(!memory.current());
    FILE* input = fopen(paths[5], "rb");
    NC_CHECK(input);
    char text[8192]{};
    NC_CHECK(fread(text, 1, sizeof(text) - 1, input) && feof(input) && !fclose(input));
    NC_CHECK(strstr(text, "\"generation\":31") && strstr(text, "\"names_hex\":[\"61\",\"62\"]"));
    NC_CHECK(strstr(text, "\"complement_reused\":true") && strstr(text, "\"new_named_clade\":true"));
    NC_CHECK(strstr(text, repeats == 1 ? "\"products\":3,\"present\":null,\"absent\":7" :
                                        "\"products\":3,\"present\":null,\"absent\":28"));
    {
      joint_profile trial{memory};
      memory_budget scratch{16 * mib};
      NC_CHECK(profile_joint_input(paths[4], paths[0], false, scratch, work, trial, err));
      NC_CHECK(trial.total == 6 * repeats && !trial.ua && trial.scores.size() == 4 * repeats);
      for (size_t i = 0; i < trial.scores.size(); ++i) NC_CHECK(trial.scores[i] == 1 + (i % 4 >= 2));
    }
    stage = "represented";
    NC_CHECK(run(2, 1, 6, -1) && r.represented && r.required && r.verified && !r.new_clade);
    NC_CHECK(r.total == 6 * repeats);
    NC_CHECK(run(2, 4, 7, -1) && r.represented && !r.verified && r.required && access(paths[7], F_OK));
    stage = "refuse";
    NC_CHECK(!run(0, 3, 7, -1) && err.code == errc::invalid_graph && !r.verified);
    NC_CHECK(mask.empty());
    work = {1};
    NC_CHECK(!run(0, 1, 7, -1) && err.code == errc::resource_limit && !r.verified);
    NC_CHECK(!memory.current() && access(paths[7], F_OK));
    for (size_t i = 0; i < 7; ++i) NC_CHECK(!unlink(paths[i]));
  }
  stage = "forbidden-ab";
  // Four individually cheap carriers ac, ad, bc, bd all cross the old
  // ab cut. Absence can attain six by rebuilding ac and its complement.
  save(paths[0], false, true, false, false, true);
  topology_bound_meter crossing{10'000'000};
  NC_CHECK(build_joint_request(paths[0], paths[0], paths[1], nullptr, 0, 6, memory, crossing, r, err, &mask));
  NC_CHECK(r.verified && r.forbidden && !r.required && r.represented && r.new_clade);
  NC_CHECK(r.present == 8 && r.absent == 6 && r.total == 6 && r.ua == 0);
  NC_CHECK(r.site == 1 && r.other_site == 2 && r.positions == 0 && r.cut == 3);
  NC_CHECK(mask.size() == 1 && mask[0] == 3);
  stage = "crossing with tied triple";
  // The legacy ac,bd trial misses ad|b. The compatible ad,bc opening
  // ties its TOTAL and realizes the preferred induced triple.
  joint_bundle_options tied{2, 32, joint_bundle_pricing::check, joint_bundle_order::signed_rank,
                            true, 0, 3, 1};
  NC_CHECK(build_joint_request(paths[0], paths[0], paths[2], nullptr, 0, 6, memory, crossing,
                               r, err, &mask, &tied));
  NC_CHECK(r.verified && r.forbidden && r.triple_realized && r.total == 6 && !r.ua && r.trials > 1);
  NC_CHECK(!unlink(paths[2]));
  stage = "forced exclusion takes precedence";
  tied.preserve_clade = true;
  NC_CHECK(build_joint_request(paths[0], paths[0], paths[2], nullptr, 0, 6, memory, crossing,
                               r, err, &mask, &tied));
  NC_CHECK(r.verified && r.forbidden && !r.preserved_clade && r.total == 6 && r.triple_realized);
  NC_CHECK(!unlink(paths[2]));
  stage = "no safe companion";
  NC_CHECK(build_joint_request(paths[0], paths[0], paths[2], nullptr, 0, 8, memory, crossing,
                               r, err, &mask, &tied));
  NC_CHECK(!r.verified && !r.trials && !r.preserved_clade && access(paths[2], F_OK));
  NC_CHECK(!unlink(paths[0]) && !unlink(paths[1]));
  stage = "preserve incumbent clade";
  save_preservation(paths[0]);
  tied.triple = false;
  NC_CHECK(build_joint_request(paths[0], paths[0], paths[1], paths[2], 0, 12, memory, crossing,
                               r, err, &mask, &tied));
  NC_CHECK(r.verified && r.preserved_clade && !r.required && !r.forbidden && r.contacts == 1);
  NC_CHECK(r.present > r.absent && r.total >= r.present && mask.size() == 1 && mask[0] == r.cut);
  {
    FILE* input = fopen(paths[2], "rb");
    NC_CHECK(input);
    char text[8192]{};
    NC_CHECK(fread(text, 1, sizeof(text) - 1, input) && !fclose(input));
    NC_CHECK(strstr(text, "\"construction_direction\":\"preserve\"") &&
             strstr(text, "\"direction\":\"absent\"") && strstr(text, "\"kind\":\"preserving_spr\""));
  }
  NC_CHECK(!unlink(paths[0]) && !unlink(paths[1]) && !unlink(paths[2]));
  stage = "multiword";
  save_wide(paths[0]);
  topology_bound_meter wide{10'000'000};
  NC_CHECK(build_joint_request(paths[0], paths[0], paths[1], nullptr, 0, 1, memory, wide, r, err, &mask));
  NC_CHECK(r.verified && r.required && !r.cut && r.total == 1 && !r.ua);
  NC_CHECK(mask.size() == 2 && mask[0] == 1 && mask[1] == 1);
  NC_CHECK(!build_joint_request(paths[0], paths[0], paths[1], nullptr, 0, 1, memory, wide, r, err, &mask));
  NC_CHECK(err.code == errc::io && mask.empty() && !r.verified && !memory.current());
  NC_CHECK(!unlink(paths[0]) && !unlink(paths[1]));
  joint_bundle_options bundles{4, 64, joint_bundle_pricing::check};
  const auto contact_run = [&](uint64_t cap = 10'000'000) {
    topology_bound_meter meter{cap};
    const bool ok = build_joint_request(paths[0], paths[0], paths[1], paths[2], 0, 4,
                                         memory, meter, r, err, &mask, &bundles);
    NC_CHECK(meter.used <= cap && !memory.current());
    return ok;
  };
  for (int kind = 0; kind < 2; ++kind) {
    stage = kind ? "nested contacts" : "disjoint contacts";
    save_contacts(paths[0], kind);
    // At arity one the first, old construction remains available.
    bundles.contacts = bundles.trials = 1;
    NC_CHECK(contact_run() && r.verified && r.contacts == 1 && r.trials == 1 && r.total > 4);
    NC_CHECK(!unlink(paths[1]) && !unlink(paths[2]));
    bundles.contacts = 4;
    bundles.trials = 64;
    if (!kind) {
      // Stop midway through pricing. A completed winner must still fit
      // its independent reassignment, validation and trace publication.
      NC_CHECK(contact_run(16'000) && r.verified && r.total == 4 && r.contacts == 4);
      FILE* input = fopen(paths[2], "rb");
      NC_CHECK(input);
      char text[8192]{};
      NC_CHECK(fread(text, 1, sizeof(text) - 1, input) && !fclose(input));
      NC_CHECK(strstr(text, "\"work_capped\":true"));
      NC_CHECK(!unlink(paths[1]) && !unlink(paths[2]));
    }
    for (auto mode : {joint_bundle_pricing::direct, joint_bundle_pricing::bank,
                      joint_bundle_pricing::check}) {
      bundles.pricing = mode;
      if (!contact_run()) { fprintf(stderr, "%s\n", err.message); NC_CHECK(false); }
      NC_CHECK(r.verified && r.required && r.new_clade && r.contacts == 4 && r.trials > 1);
      NC_CHECK(r.total == 4 && r.ua == 0 && !r.bank_fallbacks && r.trials <= bundles.trials);
      NC_CHECK((mode == joint_bundle_pricing::direct) == !r.bank_work);
      NC_CHECK((mode == joint_bundle_pricing::bank) == !r.direct_work);
      if (mode != joint_bundle_pricing::direct) NC_CHECK(r.bank_hits && r.bank_misses && r.bank_bytes);
      NC_CHECK(!unlink(paths[1]) && !unlink(paths[2]));
    }
    NC_CHECK(!unlink(paths[0]));
  }
  stage = "standalone triple";
  save_contacts(paths[0], 2);
  bundles.triple = true;
  bundles.a = 0; bundles.b = 1; bundles.c = 2;
  NC_CHECK(contact_run() && r.verified && r.triple_realized && r.total == 1 && !r.ua);
  NC_CHECK(!r.cut && mask.empty() && !r.required && !r.forbidden);
  NC_CHECK(!unlink(paths[1]) && !unlink(paths[2]));
  stage = "invalid contact options";
  bundles.c = 1;
  NC_CHECK(!contact_run() && err.code == errc::invalid_graph);
  bundles.c = 2;
  bundles.contacts = 5;
  NC_CHECK(!contact_run() && err.code == errc::invalid_graph);
  bundles.contacts = 4;
  bundles.trials = 4097;
  NC_CHECK(!contact_run() && err.code == errc::invalid_graph);
  bundles.trials = 12;
  NC_CHECK(!contact_run(1) && err.code == errc::resource_limit);
  NC_CHECK(!r.verified && mask.empty() && access(paths[1], F_OK) && access(paths[2], F_OK));
  NC_CHECK(!unlink(paths[0]));
  NC_CHECK(!rmdir(dir));
  puts("joint request controls passed");
}
