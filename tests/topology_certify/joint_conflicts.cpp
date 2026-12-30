#include "../../src/topology_certify_conflicts.hpp"
#include "../../src/topology_certify_connector.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

#define CHECK(v) do { if (!(v)) { fprintf(stderr,"joint conflicts at %d: %s\n",__LINE__,#v); exit(1); } } while (0)
constexpr uint64_t full = 100'000'000;

struct alignment {
  topology_bound_deviation dev[4][16]{};
  topology_bound_column cols[4]{};
  topology_bound_input input{};

  alignment(const char* const* states, unsigned width, unsigned n, unsigned reference, bool repeat) {
    for (unsigned j = 0; j < width; ++j) {
      auto& c = cols[j];
      const auto mask = [&](unsigned i) { return uint8_t(1u << unsigned(states[j][i]-'0')); };
      c.reference_mask = mask(reference);
      c.deviations = dev[j];
      for (unsigned r = 0; r < n-1; ++r) {
        const auto m = mask((r+reference+1)%n);
        if (m == c.reference_mask) continue;
        dev[j][c.size++] = {repeat ? 2*r : r,m};
        if (repeat) dev[j][c.size++] = {2*r+1,m};
      }
    }
    input = {cols,width,(n-1)*(repeat ? 2u : 1u)};
  }
};

void example(const char* const* states, unsigned width, unsigned n, bool mixed) {
  for (unsigned r = 0; r < n; ++r) {
    alignment a{states,width,n,r,bool(r%2)};
    memory_budget memory{4u<<20};
    wide_recipe rows{memory};
    topology_bound_meter work{full};
    joint_conflict_report stats{};
    error err{};
    double prices[]{0,0,0,0};
    CHECK(discover_joint_conflicts(a.input,prices,width,8,r,memory,work,rows,stats,err));
    CHECK(stats.incompatible == 1 && stats.offered == 1 && stats.mixed == uint64_t(mixed));
    CHECK(stats.quartets == uint64_t(width == 4));
    CHECK(rows.primitives.size() == 1 && rows.labels.size() == n-1 + width);
    const auto& term = rows.primitives[0];
    CHECK(term.index == n-1 && term.kind == hybrid_kind::shape);
    topology_structure_bank structure{memory};
    topology_weighted_bank weights{memory};
    hybrid_bank bank{memory};
    topology_bound_meter replay{full};
    CHECK(build_hybrid_rows(a.input,structure,weights,&term,1,rows.labels.data(),rows.labels.size(),
                            memory,replay,bank,err));
    CHECK(bank.rows[0].rhs == 1 && bank.coefficients.size() == width);
    for (unsigned j = 0; j < width; ++j) CHECK(bank.coefficients[j].column == j);
    // Stopping at the last work unit must preserve the caller's prior recipe.
    topology_bound_meter short_run{work.used-1};
    CHECK(!discover_joint_conflicts(a.input,prices,width,8,r,memory,short_run,rows,stats,err));
    CHECK(short_run.stop == topology_bound_stop::work_limit && !stats.offered && rows.primitives.size() == 1);
    rows.labels[0].tip = rows.labels[1].tip;
    CHECK(!build_hybrid_rows(a.input,structure,weights,&term,1,rows.labels.data(),rows.labels.size(),
                             memory,replay,bank,err) && bank.rows.empty());
    err = {};
    for (unsigned j = 0; j < width; ++j) prices[j] = 1.0/width;
    CHECK(discover_joint_conflicts(a.input,prices,width,8,r,memory,work,rows,stats,err));
    CHECK(!stats.offered && rows.primitives.empty());
    // Each proper subset must be compatible, including the F4 triples.
    for (unsigned j = 0; j < width; ++j) {
      const auto saved = a.cols[j];
      a.cols[j] = {nullptr,0,1};
      prices[0] = prices[1] = prices[2] = prices[3] = 0;
      CHECK(discover_joint_conflicts(a.input,prices,width,8,r,memory,work,rows,stats,err));
      CHECK(!stats.incompatible && rows.primitives.empty());
      a.cols[j] = saved;
    }
  }
}

void reprice_overlapping_triples() {
  // The first and last sites complete two different obstructions with
  // sites 2 and 3. Moving excess between them preserves the total price.
  const char* states[]{"00122","02011","21001","00111"};
  const alignment a{states,4,5,0,false};
  memory_budget memory{4u<<20};
  topology_bound_meter work{full};
  wide_recipe rows{memory};
  error err{};
  const auto check = [&](double first, double last, unsigned first_site) {
    double prices[]{first,0.125,0.375,last};
    joint_conflict_report stats{};
    CHECK(discover_joint_conflicts(a.input,prices,4,8,1,memory,work,rows,stats,err));
    CHECK(rows.primitives.size() == unsigned(first_site != 0));
    CHECK(stats.offered == rows.primitives.size() && stats.mixed == unsigned(first_site == 2));
    if (!first_site) return;
    const auto& term = rows.primitives[0];
    CHECK(term.count == term.index + 3);
    const auto* sites = rows.labels.data() + term.first + term.index;
    for (unsigned j = 0; j < 3; ++j) CHECK(sites[j].block == first_site + j);
  };
  check(0.25,0.75,1);
  check(0.75,0.25,2);
  // A deficit smaller than the 1e-7 pricing tolerance is ignored.
  check(0.5 - 5e-8,0.5 + 5e-8,0);
  check(0.5 - 2e-7,0.5 + 2e-7,1);
}

void five_taxa() {
  // All informative two- and three-state partitions of five observations
  // up to renaming states. Name the first state zero and introduce each
  // new state in increasing order.
  char words[25][6]{};
  unsigned floor[25]{}, count = 0;
  for (unsigned code = 0; code < 81; ++code) {
    char word[5]{'0'};
    unsigned n[3]{1}, high = 0, rest = code;
    bool canonical = true;
    for (unsigned i = 1; i < 5; ++i) {
      const auto a = rest % 3;
      rest /= 3;
      if (a > high + 1) canonical = false;
      if (a > high) high = a;
      ++n[a];
      word[i] = char('0' + a);
    }
    if (!canonical || (n[0] > 1) + (n[1] > 1) + (n[2] > 1) < 2) continue;
    CHECK(count < 25);
    for (unsigned i = 0; i < 5; ++i) words[count][i] = word[i];
    floor[count++] = high;
  }
  CHECK(count == 25);
  memory_budget memory{4u<<20};
  const auto exact = [&](const alignment& a) {
    topology_bound_meter work{full};
    topology_connector_report report{};
    buffer<uint64_t> packing{memory};
    error err{};
    CHECK(topology_certify_detail::evaluate_topology_connectors(a.input, nullptr, memory, work,
                                                                packing, report, true, err));
    CHECK(report.steiner_complete || report.forest_edges + 1 == report.genomes);
    return report.steiner_complete ? report.steiner_floor : report.genomes - 1;
  };
  bool pair[25][25]{};
  for (unsigned i = 0; i < count; ++i) for (unsigned j = i+1; j < count; ++j) {
    const char* sites[]{words[i], words[j]};
    pair[i][j] = exact(alignment{sites,2,5,0,false}) == floor[i] + floor[j];
  }
  unsigned found = 0, mixed = 0, valid = 0;
  for (unsigned i = 0; i < count; ++i) for (unsigned j = i+1; j < count; ++j)
    for (unsigned k = j+1; k < count; ++k) {
      const char* sites[]{words[i], words[j], words[k]};
      const alignment a{sites,3,5,0,false};
      const bool eligible = pair[i][j] && pair[j][k] && pair[i][k];
      const bool obstruction = eligible && exact(a) > floor[i] + floor[j] + floor[k];
      topology_bound_meter work{full};
      wide_recipe rows{memory};
      joint_conflict_report stats{};
      error err{};
      double prices[3]{};
      CHECK(discover_joint_conflicts(a.input,prices,3,1,0,memory,work,rows,stats,err));
      CHECK(stats.incompatible == obstruction && rows.primitives.size() == obstruction);
      found += obstruction;
      mixed += stats.mixed;
      valid += eligible && !obstruction;
    }
  // Independent enumeration of the 15 binary trees gives 445 compatible
  // triples and 1,655 containing a conflicting pair.
  CHECK(found == 200 && mixed == 60 && valid == 445);
}

void mandatory() {
  // Only UA supplies the 00 cell. Two identical forced splits conflict
  // with the same opposite site and should generate just one new row.
  const char* states[]{"01100","01100","01011"};
  const alignment a{states,3,5,0,false};
  memory_budget memory{1u<<20};
  topology_bound_meter work{full};
  error err{};
  hybrid_packing pack{memory};
  pack.denominator = 3;
  pack.numerator = 11;
  buffer<uint32_t> point{memory,true};
  CHECK(point.resize(3,err) && pack.prices.resize(3,err));
  pack.prices[0] = pack.prices[1] = 2;
  wide_recipe rows{memory};
  const auto find = [&](uint64_t cutoff, topology_bound_meter& w) {
    return discover_fixing_conflicts(a.input,pack,cutoff,point,8,memory,w,rows,err);
  };
  CHECK(find(4,work) && rows.primitives.size() == 1);
  topology_bound_meter stop{work.used-1};
  CHECK(!find(4,stop) && stop.stop == topology_bound_stop::work_limit && rows.primitives.size() == 1);
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  hybrid_bank bank{memory};
  CHECK(build_hybrid_rows(a.input,structure,weights,rows.primitives.data(),1,rows.labels.data(),
                          rows.labels.size(),memory,work,bank,err));
  CHECK(bank.rows[0].rhs == 1 && bank.coefficients.size() == 2 && bank.coefficients[1].column == 2);
  CHECK(find(5,work) && rows.primitives.empty());
  CHECK(find(UINT64_MAX,work) && rows.primitives.empty());
  point[2] = 1;
  CHECK(find(4,work) && rows.primitives.empty());
  point[2] = 0;
  pack.prices[0] = pack.prices[1] = 1;
  CHECK(find(4,work) && rows.primitives.empty());
}

void compatible() {
  // Duplicating a multistate character or supplying an already conflicting
  // pair must not produce an allegedly minimal triple.
  const char* same[]{"001122","001122","001122"};
  const char* conflict[]{"001122","010122","012012"};
  for (unsigned i = 0; i < 2; ++i) {
    const alignment a{i ? same : conflict,3,6,0,false};
    memory_budget memory{1u<<20};
    topology_bound_meter work{full};
    error err{};
    wide_recipe rows{memory};
    joint_conflict_report stats{};
    double prices[]{0,0,0};
    CHECK(discover_joint_conflicts(a.input,prices,3,1,0,memory,work,rows,stats,err));
    CHECK(!stats.incompatible && rows.primitives.empty());
    prices[1] = __builtin_nan("");
    CHECK(!discover_joint_conflicts(a.input,prices,3,1,0,memory,work,rows,stats,err));
    CHECK(err.code == errc::malformed);
  }
}
} // namespace

int main() {
  // Lam, Gusfield and Sridhar, Figure 45 in the authors' version,
  // followed by the four-state Fitch-Meacham construction.
  const char* l1[]{"00122","02011","21001"};
  const char* l2[]{"00121","02011","21001"};
  const char* l3[]{"00111","02011","21001"};
  const char* l4[]{"01201","10022","00112"};
  const char* f4[]{"010321","011032","012103","013210"};
  example(l1,3,5,false);
  example(l2,3,5,false);
  example(l3,3,5,true);
  example(l4,3,5,false);
  example(f4,4,6,false);
  reprice_overlapping_triples();
  compatible();
  mandatory();
  five_taxa();
}
