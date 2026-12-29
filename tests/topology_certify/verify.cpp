#include "../../src/larch3_topology_certify_response.hpp"
#include "../../src/topology_certify_connector.hpp"
#include "../../src/topology_certify_intake.hpp"
#include "../../src/topology_certify_verify.hpp"
#include "../../src/topology_certify_verify_internal.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::larch3;

void check(bool okay, const char* expression, int line) {
  if (okay) return;
  fprintf(stderr,"cold topology receipt at line %d: %s\n",line,expression);
  exit(1);
}
#define CHECK(expression) check(bool(expression),#expression,__LINE__)

constexpr uint64_t cap = 1'000'000, bytes_cap = 1u << 20;

void fixture(graph& out, memory_budget& owner, uint8_t allele) {
  // Reference A, unary UA -> inner -> named leaf a. The stored root edge
  // supplies the one change to the named observation.
  const uint8_t protobuf[]{
    34,1,'A',26,1,'r',
    10,16, 8,10,16,0,24,0,32,1,42,6,8,1,16,0,24,allele,
    10,8, 8,11,16,1,24,0,32,2,
    18,5, 8,2,18,1,'a',
  };
  error problem{};
  const load_options options{.memory=&owner};
  CHECK(load_native({protobuf,sizeof(protobuf)},options,out,problem));
  CHECK(finalize_graph(out,options,problem));
}

struct output {
  char data[4096]{};
  size_t used{};
  ogi::io::byte_sink sink() noexcept {
    return {this,[](void* context, ogi::string_view text) noexcept {
      auto& to = *static_cast<output*>(context);
      if (text.size() > sizeof(to.data) - to.used) return false;
      for (const auto c : text) to.data[to.used++] = c;
      return true;
    }};
  }
  byte_view view() const noexcept { return {reinterpret_cast<const uint8_t*>(data),used}; }
  char& at(ogi::string_view key) {
    const auto offset = ogi::string_view{data,used}.find(key);
    CHECK(offset != ogi::string_view::npos && offset + key.size() < used);
    return data[offset + key.size()];
  }
};

output issue(const graph& source, bool literal) {
  using namespace topology_intake;
  memory_budget memory{bytes_cap};
  topology_bound_meter work{cap};
  buffer<uint64_t> names{memory};
  buffer<topology_bound_column> columns{memory};
  buffer<topology_bound_deviation> deviations{memory};
  topology_certify_report report{};
  topology_certify_certificate evidence{memory};
  error problem{};
  uint64_t entries{};
  CHECK(collect_leaves(source,literal,names,work,problem));
  CHECK(census(source,names,columns,entries,memory,work,report.bracket,problem));
  auto& interval = report.bracket;
  CHECK(interval.lower_available && interval.lower_bound == 1);
  report.phase = topology_certify_phase::complete;
  interval.stop = topology_bound_stop::optimum;
  interval.upper_available = interval.globally_optimal = report.ua_available = report.completed = true;
  interval.upper_bound = interval.actual_ua = 1;
  report.target_available = true;
  if (literal) {
    report.incumbent = topology_incumbent_kind::witness;
    report.witness_pin_available = true;
    CHECK(pin_literal(source,names,memory,work,report.witness_sha256,problem));
  } else {
    report.incumbent = topology_incumbent_kind::source;
    CHECK(gather_columns(source,names,columns,entries,memory,deviations,work,problem));
    CHECK(attain_topology_score(source,{columns.data(),columns.size(),names.size()},names.data(),memory,work,
                                evidence.choices,report.attained,report.chart_peak_bytes,problem));
    CHECK(report.attained.available && report.attained.total == 1 && report.attained.actual_ua == 1);
  }
  interval.work = work.used;
  interval.work_limit = work.limit;
  interval.bytes_limit = memory.limit();
  interval.peak_bytes = memory.peak();
  output text{};
  CHECK(write_topology_certify_response(text.sink(),"S",literal ? "W" : nullptr,report,evidence,true,problem));
  return text;
}

topology_receipt_verification replay(const graph& source, const graph* witness, const output& receipt,
                                      topology_receipt_status expected, uint64_t work_cap = cap,
                                      uint64_t bytes = bytes_cap, uint64_t deadline = 0,
                                      ogi::stop_token token = {}) {
  memory_budget memory{bytes};
  topology_bound_meter work{work_cap,0,token,topology_bound_stop::none,deadline};
  topology_receipt_verification result{};
  error problem{};
  const auto okay = verify_topology_receipt(source,witness,receipt.view(),"S",nullptr,memory,work,result,problem);
  if (result.status != expected) fprintf(stderr,"verification detail: %s\n",problem.message);
  CHECK(result.status == expected);
  CHECK(okay == (expected != topology_receipt_status::invalid));
  CHECK(!!okay == (problem.code == errc::none));
  CHECK(!memory.current() && work.used <= work_cap && memory.peak() <= bytes);
  return result;
}

void required_steiner() {
  const topology_bound_deviation change{0,2};
  topology_bound_column columns[8]{};
  for (auto& site : columns) site = {&change,1,1};
  topology_bound_meter work{cap};
  memory_budget memory{bytes_cap};
  topology_connector_report report{};
  error problem{};
  const auto evaluate = [&](size_t sites, memory_budget& scratch, topology_bound_meter& meter) {
    problem = {};
    buffer<uint64_t> packing{scratch};
    return topology_certify_detail::evaluate_topology_connectors(
        {columns,sites,1},nullptr,scratch,meter,packing,report,true,problem);
  };
  CHECK(evaluate(8,memory,work) && report.steiner_complete && report.steiner_floor == 8);
  topology_bound_meter short_job{work.used - 1};
  CHECK(!evaluate(8,memory,short_job) && short_job.stop == topology_bound_stop::work_limit);
  memory_budget tiny{2048}; // 4 subsets x 256 vertices x 4 bytes exceeds this limit.
  CHECK(!evaluate(8,tiny,work) && problem.code == errc::resource_limit && report.packing_complete);
  // A connected projection cannot have an exact Steiner transcript.
  CHECK(evaluate(1,memory,work) && !report.steiner_complete && work.stop == topology_bound_stop::none);
}

void complementary_split() {
  using namespace topology_receipt_detail;
  // The complement is AB, AC and A. Its last two sites form a block.
  // Omitting AB costs two at AB, displaying AB costs two at AC. The
  // duplicate AB at site one has already been paid on the retained side.
  const topology_bound_deviation ab[]{{0,2},{1,2}}, ac[]{{0,2},{2,2}};
  const topology_bound_column columns[]{{ab,2,1},{ab,2,1},{ac,2,1},{ab,1,1}};
  const uint8_t included[]{0,1,1,1};
  const auto replay_case = [&](ogi::string_view arms, bool valid) {
    memory_budget memory{bytes_cap};
    topology_bound_meter work{cap};
    error problem{};
    frame proof{memory};
    CHECK(proof.rows.push({row_kind::mixed,2,0,"available=1 lower=4"},problem));
    CHECK(proof.rows.push({row_kind::block,2,0,
                           "count=2 site1=3 site2=4 site3=0 site4=0 distinct=3 floor=2"},problem));
    CHECK(proof.rows.push({row_kind::split_case,2,0,arms},problem));
    legacy_scope got{memory};
    CHECK(check_legacy(proof,{columns,4,3},included,2,true,6,3,memory,work,got,problem));
    CHECK(got.complete == valid && got.lower == (valid ? 4u : 3u));
  };
  replay_case("site=2 required=0 target=6 omission_floor=4 presence_floor=4 lower=4",true);
  replay_case("site=2 required=0 target=6 omission_floor=5 presence_floor=4 lower=4",false);
  replay_case("site=2 required=0 target=6 omission_floor=4 presence_floor=5 lower=4",false);
}

void pivot_candidates() {
  using namespace topology_receipt_detail;
  // The first two sites have eight distinct words including the reference,
  // so cost at least seven. The last two splits {3,7} and {4,7} cross and
  // cost at least three together. Tips 8 through 19 all match the reference.
  const topology_bound_deviation x[]{{2,2},{3,2},{4,2},{5,4},{6,4}},
                                 y[]{{0,2},{1,4},{3,2},{4,4},{6,2}},
                                 a[]{{3,2},{7,2}}, b[]{{4,2},{7,2}};
  const topology_bound_column columns[]{{x,5,1},{y,5,1},{a,2,1},{b,2,1}};
  const auto replay_case = [&](ogi::string_view candidate, topology_receipt_status status) {
    memory_budget memory{bytes_cap};
    topology_bound_meter work{10'000'000};
    error problem{};
    structural_check structure{memory};
    weighted_check weighted{memory};
    structure.complete = weighted.complete = true;
    CHECK(structure.bank.blocks.push({{{1,2},2},7},problem));
    frame proof{memory};
    proof.counts[size_t(row_kind::reprice)][0] = 2;
    const auto add = [&](row_kind kind, ogi::string_view body) {
      CHECK(proof.rows.push({kind,0,0,body},problem));
    };
    // The earlier exclusion nominates the first block as a pivot. Its
    // catalogue checks that requiring {3,8} raises the block cost to eight.
    add(row_kind::reprice,"target=9 lower=10 scope_lower=10 cases=1 cuts=1 required=1 forbidden=0 "
                          "catalogues=1 complete=1 excluded=1");
    add(row_kind::reprice_cut,"attempt=0 cut=0 word=0 mask=264");
    add(row_kind::reprice_case,"attempt=0 ordinal=0 site=0 cut=0 prior_required=0 prior_forbidden=0 "
                               "present_lower=9 omitted_lower=10 admitted=1 palettes=0");
    add(row_kind::catalogue,"attempt=0 ordinal=0 block=0 prior_required=1 prior_forbidden=0 "
                            "lower=8 exact_graphs=1 next_graphs=0");

    // At cost seven the pivot forbids {3,7} and {4,7}. Testing {3,7}
    // rules it out and forces {4,7} to keep the total at ten. The next
    // pass excludes that split too. Neither was decided by a reprice case.
    add(row_kind::reprice,"target=10 lower=0 scope_lower=9 cases=0 cuts=1 required=0 forbidden=0 "
                          "catalogues=0 complete=0 excluded=0");
    add(row_kind::reprice_cut,candidate);
    add(row_kind::continuation,"ordinal=1 target=10 method=2 lower=11 pivot=1");
    claim expected{};
    expected.lower = 11;
    uint64_t lower = 10;
    bool unresolved{};
    refinement_check refinement{};
    const bool okay = check_reprices(proof,expected,{columns,4,20},structure,weighted,memory,work,
                                      lower,refinement,unresolved,problem);
    CHECK(work.stop == topology_bound_stop::none);
    CHECK(okay == (status != topology_receipt_status::invalid));
    CHECK(problem.code == (okay ? errc::none : errc::invalid_graph));
    CHECK(unresolved == (status == topology_receipt_status::unresolved));
    CHECK(lower == (status == topology_receipt_status::verified ? 11u : 10u));
  };
  replay_case("attempt=1 cut=0 word=0 mask=136",topology_receipt_status::verified); // {3,7}
  replay_case("attempt=1 cut=0 word=0 mask=3",topology_receipt_status::unresolved); // {0,1}
  replay_case("attempt=1 cut=0 word=0 mask=1",topology_receipt_status::invalid);
}

} // namespace

int main() {
  required_steiner();
  complementary_split();
  pivot_candidates();
  constexpr auto valid = topology_receipt_status::verified;
  constexpr auto invalid = topology_receipt_status::invalid;
  constexpr auto unresolved = topology_receipt_status::unresolved;
  memory_budget storage{bytes_cap};
  graph source{}, foreign{};
  fixture(source,storage,1);
  fixture(foreign,storage,3);

  const auto selected = issue(source,false);
  const auto direct = replay(source,nullptr,selected,valid);
  CHECK(direct.lower_available && direct.upper_available && direct.ua_available && direct.globally_optimal);
  CHECK(direct.lower_bound == 1 && direct.upper_bound == 1 && direct.actual_ua == 1);
  const auto literal = issue(source,true);
  const auto witnessed = replay(source,&source,literal,valid);
  CHECK(witnessed.globally_optimal && witnessed.actual_ua == 1);
  const auto absent = replay(source,nullptr,literal,unresolved);
  CHECK(absent.lower_available && absent.lower_bound == 1 && !absent.upper_available && !absent.ua_available);
  replay(source,&foreign,literal,invalid);
  replay(foreign,nullptr,selected,invalid);

  auto changed = selected;
  changed.at("source_sha256=") = 'g';
  replay(source,nullptr,changed,invalid);
  changed = selected;
  changed.at("source_actual_ua=") = '0';
  replay(source,nullptr,changed,invalid);
  changed = selected;
  --changed.used;
  replay(source,nullptr,changed,invalid);
  changed = selected;
  CHECK(changed.sink().write("topology_certify_end S work=0\n"));
  replay(source,nullptr,changed,invalid);
  changed = selected;
  changed.at("site_coordinate_base=") = '0';
  replay(source,nullptr,changed,invalid);
  changed = selected;
  changed.at("proof_version=") = '4';
  replay(source,nullptr,changed,invalid);
  changed.at("proof_version=") = '5';
  replay(source,nullptr,changed,invalid);
  changed = selected;
  changed.at("topology_certify_choice S ordinal=") = '5';
  replay(source,nullptr,changed,invalid);

  CHECK(replay(source,nullptr,selected,unresolved,1).stop == topology_bound_stop::work_limit);
  CHECK(replay(source,nullptr,selected,unresolved,cap,1).stop == topology_bound_stop::memory_limit);
  CHECK(replay(source,nullptr,selected,unresolved,cap,bytes_cap,1).stop == topology_bound_stop::deadline);
  ogi::stop_source cancellation{};
  CHECK(cancellation.request_stop());
  CHECK(replay(source,nullptr,selected,unresolved,cap,bytes_cap,0,cancellation.get_token()).stop ==
        topology_bound_stop::cancelled);
  bool prefix{};
  for (uint64_t allowance = direct.work - 1; allowance > 0 && allowance + 160 > direct.work; --allowance) {
    const auto partial = replay(source,nullptr,selected,unresolved,allowance);
    if (partial.lower_available) { CHECK(partial.lower_bound == 1); prefix = true; break; }
  }
  CHECK(prefix);
  return 0;
}
