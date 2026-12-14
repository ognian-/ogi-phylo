#include "../../src/larch3_topology_certify_response.hpp"
#include "../../src/topology_certify_intake.hpp"
#include "../../src/topology_certify_verify.hpp"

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

} // namespace

int main() {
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
