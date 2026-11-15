#include "app386_original/fixture.hpp"
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/larch3_rs_refinement.hpp>
#include <ogi_phylo/rs_local_rich_sweep.hpp>

#include <stdio.h>
#include <string.h>
#include <unistd.h>

namespace t = app386;
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
namespace {
constexpr uint64_t mib = uint64_t{1} << 20;
struct transcript { char bytes[131072]{}; size_t size{}; };
struct submission {
  transcript output{};
  errc code{errc::none};
  uint64_t commits{};
  bool ready{}, accepted{};
};

submission script(workspace& w, const char* text) {
  submission out;
  memory_budget parse{16 * mib};
  {
    command_frontend frontend{parse};
    error e;
    const byte_view input{reinterpret_cast<const uint8_t*>(text), strlen(text), 0};
    if (!frontend.begin(input, e) || frontend.refine(1, e) != parse_status::ready) {
      out.code = e.code;
      return out;
    }
    out.ready = true;
    A386(frontend.refine(1, e) == parse_status::ready);
    FILE* output = tmpfile();
    A386(output);
    dispatch_result result;
    out.accepted = frontend.dispatch(w, output, result, e);
    out.code = e.code;
    out.commits = result.committed_commands;
    A386(!fflush(output) && !fseeko(output, 0, SEEK_END));
    const auto size = ftello(output);
    A386(size >= 0 && size_t(size) < sizeof out.output.bytes && !fseeko(output, 0, SEEK_SET));
    out.output.size = size_t(size);
    A386(fread(out.output.bytes, 1, out.output.size, output) == out.output.size);
    out.output.bytes[out.output.size] = 0;
    if (out.accepted) {
      A386(!fseeko(output, 0, SEEK_END));
      const auto position = ftello(output);
      dispatch_result replay;
      A386(frontend.refine(1, e) == parse_status::ready);
      A386(frontend.dispatch(w, output, replay, e));
      A386(replay.committed_commands == out.commits && ftello(output) == position);
    }
    A386(!fclose(output));
  }
  A386(!parse.current());
  return out;
}

rs_local_domain_metrics inspect(workspace& w, rs_local_domain_handle owner) {
  resident_rs_local_domain_report report;
  error e;
  A386(w.inspect_rs_local_domain(owner, report, e));
  return report.domain;
}
rs_local_enrichment_summary summary(workspace& w, rs_local_domain_handle owner) {
  rs_local_enrichment_summary out;
  error e;
  A386(w.inspect_rs_local_enrichment(owner, out, e));
  return out;
}
void same_summary(const rs_local_enrichment_summary& a, const rs_local_enrichment_summary& b) {
  const uint64_t left[]{a.bound,a.policy.max_rounds,a.policy.max_objectives,a.policy.max_cells,a.policy.max_retained,
    a.attempts,a.finished,a.failures,a.work,a.ordinary_objectives,a.ordinary_cells,a.context_objectives,
    a.captured,a.admitted,a.new_contexts,a.last_port,a.input_revision,a.result_revision,uint64_t(a.stop)};
  const uint64_t right[]{b.bound,b.policy.max_rounds,b.policy.max_objectives,b.policy.max_cells,b.policy.max_retained,
    b.attempts,b.finished,b.failures,b.work,b.ordinary_objectives,b.ordinary_cells,b.context_objectives,
    b.captured,b.admitted,b.new_contexts,b.last_port,b.input_revision,b.result_revision,uint64_t(b.stop)};
  A386(!memcmp(left, right, sizeof left));
}
void same_carrier_language(const rs_local_domain_metrics& a, const rs_local_domain_metrics& b) {
  const uint64_t left[]{a.revision,a.leaves,a.sites,a.classes,a.ports,a.partitions,a.contexts,a.logical_local_entries,
    a.loci,a.moves,a.starts,a.adoptions,a.next_rng,a.score,a.ua,a.changed_parts,a.new_contexts,a.no_change,
    a.outside_projections,a.retired_ports,a.retired_contexts,a.allowances.work_limit,a.allowances.persistence_limit};
  const uint64_t right[]{b.revision,b.leaves,b.sites,b.classes,b.ports,b.partitions,b.contexts,b.logical_local_entries,
    b.loci,b.moves,b.starts,b.adoptions,b.next_rng,b.score,b.ua,b.changed_parts,b.new_contexts,b.no_change,
    b.outside_projections,b.retired_ports,b.retired_contexts,b.allowances.work_limit,b.allowances.persistence_limit};
  A386(!memcmp(left, right, sizeof left));
}
void same_catalog(const t::catalog& a, const t::catalog& b) { t::subset(a, b); t::subset(b, a); }

struct port_list { uint64_t mandatory[3]{}; size_t count{}; bool valid{}; };
void read_ports(void* opaque, const rs_conditional_chart_builder& chart) noexcept {
  auto& out = *static_cast<port_list*>(opaque);
  error e;
  rs_conditional_chart_metrics aggregate;
  if (!chart.inspect(aggregate, e) || aggregate.mandatory_ports != 3 || aggregate.optional_ports != 1 || aggregate.owner.ports != 4) return;
  for (uint64_t p = 0; p < aggregate.owner.ports; ++p) {
    rs_conditional_port_metrics port;
    if (!chart.inspect_port(p, port, e)) return;
    if (port.role == rs_conditional_port_role::mandatory) {
      if (out.count == 3) return;
      out.mandatory[out.count++] = p;
    }
  }
  out.valid = out.count == 3;
}
port_list ports(workspace& w, rs_local_domain_handle owner) {
  port_list out;
  error e;
  A386(w.inspect_rs_local_domain_language_view(owner, &out, read_ports, e) && out.valid);
  return out;
}

void malformed_has_no_workspace_effect(workspace& w, rs_local_domain_handle owner) {
  const auto before = inspect(w, owner);
  const auto history = summary(w, owner);
  const auto language = t::capture(w, owner);
  const auto selected = ports(w, owner);
  char command[2048];
  const char* formats[]{
    "rs_local_domain_enrich_begin(owner386,source386,%llu,0);",
    "rs_local_domain_enrich_begin(owner386,source386,%llu,18446744073709551615+1);",
    "rs_local_domain_sweep(owner386,%llu,0,16,4000000000);",
    "rs_local_domain_sweep(owner386,%llu,2,16,600000000001);"
  };
  for (const char* format : formats) {
    A386(snprintf(command, sizeof command, format, (unsigned long long)before.revision) > 0);
    const auto result = script(w, command);
    A386(!result.accepted && !result.commits);
    const auto after = inspect(w, owner);
    same_carrier_language(before, after);
    A386(after.allowances.work_spent == before.allowances.work_spent && after.allowances.persistence_spent == before.allowances.persistence_spent);
    same_summary(history, summary(w, owner));
    same_catalog(language, t::capture(w, owner));
  }
  A386(snprintf(command, sizeof command,
      "rs_local_domain_enrich_part(owner386,%llu,%llu,100,1000,2,0);",
      (unsigned long long)before.revision, (unsigned long long)selected.mandatory[0]) > 0);
  const auto wrong_arity = script(w, command);
  A386(!wrong_arity.accepted && !wrong_arity.commits);
  const auto after_wrong_arity = inspect(w, owner);
  same_carrier_language(before, after_wrong_arity);
  A386(after_wrong_arity.allowances.work_spent == before.allowances.work_spent && after_wrong_arity.allowances.persistence_spent == before.allowances.persistence_spent);
  same_summary(history, summary(w, owner));
  same_catalog(language, t::capture(w, owner));
}

rs_local_enrichment_limits enrichment_limits() {
  rs_local_enrichment_limits out;
  out.kernel = t::calls();
  out.ordinary.max_node_site_work = 1000000;
  out.radius = 100;
  out.pair_cap = 1000;
  out.neutral = 2;
  out.improving = 0;
  return out;
}
rs_local_rich_sweep_limits sweep_limits() {
  rs_local_rich_sweep_limits out;
  out.kernel = t::calls();
  out.pool_per_port = 2;
  out.max_sweeps = 16;
  out.max_candidates = 100000;
  return out;
}

void typed_sweep_stops(workspace& w, rs_local_domain_handle owner) {
  const auto original = t::capture(w, owner);
  const auto history = summary(w, owner);
  auto check_refusal = [&](const rs_local_domain_metrics& before, const resident_rs_local_rich_sweep_report& result) {
    const auto after = inspect(w, owner);
    A386(!result.sweep.adopted && !result.sweep.one_away_optimal);
    same_carrier_language(before, after);
    A386(after.allowances.work_spent >= before.allowances.work_spent && after.allowances.work_spent <= after.allowances.work_limit);
    A386(after.allowances.work_spent - before.allowances.work_spent == result.sweep.work);
    A386(after.allowances.persistence_spent == before.allowances.persistence_spent);
    same_summary(history, summary(w, owner));
    same_catalog(original, t::capture(w, owner));
  };
  error e;
  {
    const auto before = inspect(w, owner);
    auto limits = sweep_limits();
    limits.max_candidates = 1;
    resident_rs_local_rich_sweep_report limited;
    (void)w.sweep_rs_local_domain(owner, before.revision, limits, limited, e);
    A386(limited.sweep.stop == rs_local_rich_sweep_stop::candidate_limit && !limited.sweep.completed && limited.sweep.candidates_scored <= 1);
    check_refusal(before, limited);
  }
  {
    const auto before = inspect(w, owner);
    auto limits = sweep_limits();
    limits.kernel.work.max_work = 1;
    resident_rs_local_rich_sweep_report limited;
    (void)w.sweep_rs_local_domain(owner, before.revision, limits, limited, e);
    A386(limited.sweep.stop == rs_local_rich_sweep_stop::work_limit && !limited.sweep.completed);
    check_refusal(before, limited);
  }
  {
    const auto before = inspect(w, owner);
    resident_rs_local_rich_sweep_report stale;
    (void)w.sweep_rs_local_domain(owner, before.revision + 1, sweep_limits(), stale, e);
    A386(stale.sweep.stale);
    check_refusal(before, stale);
  }
  {
    const auto before = inspect(w, owner);
    ogi::stop_source stop;
    stop.request_stop();
    resident_rs_local_rich_sweep_report cancelled;
    (void)w.sweep_rs_local_domain(owner, before.revision, sweep_limits(), cancelled, e, stop.get_token());
    A386(cancelled.sweep.cancelled && cancelled.sweep.stop == rs_local_rich_sweep_stop::cancelled);
    check_refusal(before, cancelled);
  }
}

struct line { const char* data{}; size_t size{}; };
bool space(char c) { return c == ' ' || c == '\t' || c == '\r'; }
bool contains(line text, const char* wanted) {
  const size_t bytes = strlen(wanted);
  for (size_t at = 0; at + bytes <= text.size; ++at) if (!memcmp(text.data + at, wanted, bytes)) return true;
  return false;
}
line certificate(const transcript& text) {
  line found;
  size_t matches{};
  for (size_t begin = 0; begin < text.size;) {
    size_t end = begin;
    while (end < text.size && text.bytes[end] != '\n') ++end;
    const line candidate{text.bytes + begin, end - begin};
    if (contains(candidate, "pool_selectors=original_prefix")) { found = candidate; ++matches; }
    begin = end < text.size ? end + 1 : end;
  }
  A386(matches == 1 && contains(found, "frozen_input_pool_one_away"));
  return found;
}
uint64_t field(line text, const char* name) {
  const size_t length = strlen(name);
  uint64_t value{};
  size_t matches{};
  for (size_t begin = 0; begin < text.size;) {
    while (begin < text.size && space(text.data[begin])) ++begin;
    size_t end = begin;
    while (end < text.size && !space(text.data[end])) ++end;
    if (end > begin + length + 1 && !memcmp(text.data + begin, name, length) && text.data[begin + length] == '=') {
      A386(!matches++);
      for (size_t n = begin + length + 1; n < end; ++n) {
        A386(text.data[n] >= '0' && text.data[n] <= '9');
        uint64_t shifted;
        A386(checked_mul(value, 10, shifted) && checked_add(shifted, uint64_t(text.data[n] - '0'), value));
      }
    }
    begin = end;
  }
  A386(matches == 1);
  return value;
}

void run(const char* directory) {
  t::fixture source{true};
  char physical[1024], bootstrap[1024], checkpoint[1024];
  t::path(physical, directory, "App386-original-workspace-source.pb");
  t::path(bootstrap, directory, "App386-original-workspace-bootstrap.l3");
  t::path(checkpoint, directory, "App386-original-workspace-checkpoint.l3");
  t::write_native(physical, source.source);
  t::bootstrap(bootstrap, source, true);
  rs_local_domain_metrics saved;
  rs_local_enrichment_summary saved_history;
  t::catalog saved_language;
  memory_budget memory{512 * mib};
  {
    workspace w{memory, t::options()};
    error e;
    object_handle ordinary;
    A386(w.load("source386", physical, ordinary, e));
    rs_local_domain_handle owner;
    resident_rs_local_persistence_report restored;
    uint64_t extra{};
    A386(w.restore_rs_local_domain("owner386", bootstrap, t::persistence(), extra, owner, restored, e) && restored.persistence.restored);
    const auto old = t::capture(w, owner);
    A386(old.words_available && old.words >= 8 && old.ports.size() == 4);
    malformed_has_no_workspace_effect(w, owner);
    auto before = inspect(w, owner);
    char command[4096];
    A386(snprintf(command, sizeof command,
        "const owner386=17;const source386=23;const work386=2000000000+2000000000;"
        "rs_local_domain_enrich_begin(owner386,source386,%llu,work386);",
        (unsigned long long)before.revision) > 0);
    const auto begun = script(w, command);
    A386(begun.ready && begun.accepted && begun.commits == 1);
    A386(w.drop_graph(ordinary, e));
    workspace_snapshot objects;
    A386(w.list_objects(objects, e) && objects.has_local_domain && !objects.graph_count && !objects.fold_count);
    const auto selected = ports(w, owner);
    resident_rs_local_enrichment_report first, repeated;
    before = inspect(w, owner);
    A386(w.enrich_prepared_rs_local_domain(owner, before.revision, selected.mandatory[0], enrichment_limits(), first, e));
    A386(first.enrichment.finished && first.enrichment.preparation_ready && first.enrichment.preparation_reused);
    t::subset(old, t::capture(w, owner));
    before = inspect(w, owner);
    A386(w.enrich_prepared_rs_local_domain(owner, before.revision, selected.mandatory[0], enrichment_limits(), repeated, e));
    A386(repeated.enrichment.finished && repeated.enrichment.preparation_reused && repeated.enrichment.context_reused);
    for (size_t p = 0; p < selected.count; ++p) {
      const auto prior = t::capture(w, owner);
      before = inspect(w, owner);
      A386(snprintf(command, sizeof command,
          "const work386=2000000000+2000000000;rs_local_domain_enrich_part(owner386,%llu,%llu,50+50,500+500,1+1,0,work386);",
          (unsigned long long)before.revision, (unsigned long long)selected.mandatory[p]) > 0);
      const auto part = script(w, command);
      if (!(part.ready && part.accepted && part.commits == 1)) {
        resident_rs_local_domain_report observed{};
        error observation_error{};
        const bool observed_ok = w.inspect_rs_local_domain(owner, observed, observation_error);
        rs_local_enrichment_summary counters{};
        error counters_error{};
        const bool counters_ok = w.inspect_rs_local_enrichment(owner, counters, counters_error);
        ::fprintf(stderr,
            "App386 OWN diagnostic authoredpart port_iteration=%llu ready=%u accepted=%u commits=%llu diagnostic=%u output_bytes=%llu observed=%u observation_error=%u counters=%u counters_error=%u before_revision=%llu after_revision=%llu before_W=%llu after_W=%llu before_P=%llu after_P=%llu attempts=%llu finished=%llu failures=%llu W=%llu ordinary_objectives=%llu ordinary_cells=%llu context_objectives=%llu captured=%llu admitted=%llu new_contexts=%llu last_port=%llu input_revision=%llu result_revision=%llu stop=%u\n",
            (unsigned long long)p, unsigned(part.ready), unsigned(part.accepted),
            (unsigned long long)part.commits, unsigned(part.code),
            (unsigned long long)part.output.size, unsigned(observed_ok),
            unsigned(observation_error.code), unsigned(counters_ok), unsigned(counters_error.code),
            (unsigned long long)before.revision, (unsigned long long)observed.domain.revision,
            (unsigned long long)before.allowances.work_spent, (unsigned long long)observed.domain.allowances.work_spent,
            (unsigned long long)before.allowances.persistence_spent, (unsigned long long)observed.domain.allowances.persistence_spent,
            (unsigned long long)counters.attempts, (unsigned long long)counters.finished,
            (unsigned long long)counters.failures, (unsigned long long)counters.work,
            (unsigned long long)counters.ordinary_objectives, (unsigned long long)counters.ordinary_cells,
            (unsigned long long)counters.context_objectives, (unsigned long long)counters.captured,
            (unsigned long long)counters.admitted, (unsigned long long)counters.new_contexts,
            (unsigned long long)counters.last_port, (unsigned long long)counters.input_revision,
            (unsigned long long)counters.result_revision, unsigned(counters.stop));
        ::fprintf(stderr, "App386 OWN submitted command: %s\n", command);
        (void)::fwrite(part.output.bytes, 1, part.output.size, stderr);
        (void)::fflush(stderr);
      }
      A386(part.ready && part.accepted && part.commits == 1);
      t::subset(prior, t::capture(w, owner));
      t::subset(old, t::capture(w, owner));
      A386(inspect(w, owner).score == before.score && inspect(w, owner).ua == before.ua);
    }
    before = inspect(w, owner);
    A386(snprintf(command, sizeof command, "rs_local_domain_enrich_end(owner386,%llu);", (unsigned long long)before.revision) > 0);
    const auto ended = script(w, command);
    A386(ended.ready && ended.accepted && ended.commits == 1);
    typed_sweep_stops(w, owner);
    before = inspect(w, owner);
    const auto grown = t::capture(w, owner);
    resident_rs_local_rich_sweep_report complete;
    A386(w.sweep_rs_local_domain(owner, before.revision, sweep_limits(), complete, e) == rs_scaffold_outcome::complete);
    A386(complete.sweep.completed && complete.sweep.one_away_optimal && complete.sweep.stop == rs_local_rich_sweep_stop::one_away_optimal);
    A386(!complete.sweep.adopted && complete.sweep.input_revision == before.revision && complete.sweep.input_generation && complete.sweep.pool_per_port == 2);
    same_catalog(grown, t::capture(w, owner));
    before = inspect(w, owner);
    A386(snprintf(command, sizeof command,
        "const owner386=19;const pool386=1+1;rs_local_domain_sweep(owner386,%llu,pool386,8+8,2000000000+2000000000);",
        (unsigned long long)before.revision) > 0);
    const auto swept = script(w, command);
    A386(swept.ready && swept.accepted && swept.commits == 1);
    const auto scope = certificate(swept.output);
    A386(field(scope, "input_generation") == complete.sweep.input_generation);
    A386(field(scope, "input_revision") == before.revision && field(scope, "pool_per_port") == 2);
    same_carrier_language(before, inspect(w, owner));
    same_catalog(grown, t::capture(w, owner));
    resident_rs_local_persistence_report written;
    A386(w.checkpoint_rs_local_domain(owner, checkpoint, t::persistence(), written, e) && written.persistence.completed);
    saved = inspect(w, owner);
    saved_history = summary(w, owner);
    saved_language = t::capture(w, owner);
    A386(w.drop_rs_local_domain(owner, e));
  }
  A386(!memory.current());
  {
    // A new workspace restores the normal persisted language and paid history;
    // it receives no live ordinary-preparation pointer from the first owner.
    workspace w{memory, t::options()};
    error e;
    rs_local_domain_handle owner;
    resident_rs_local_persistence_report restored;
    uint64_t extra{};
    A386(w.restore_rs_local_domain("owner386", checkpoint, t::persistence(), extra, owner, restored, e) && restored.persistence.restored);
    const auto resumed = inspect(w, owner);
    same_carrier_language(saved, resumed);
    uint64_t expected_persistence{};
    A386(checked_add(saved.allowances.persistence_spent, extra, expected_persistence));
    A386(resumed.allowances.work_spent == saved.allowances.work_spent && resumed.allowances.persistence_spent == expected_persistence);
    same_summary(saved_history, summary(w, owner));
    const auto language = t::capture(w, owner);
    same_catalog(saved_language, language);
    const auto selected = ports(w, owner);
    resident_rs_local_enrichment_report cold;
    A386(!w.enrich_prepared_rs_local_domain(owner, resumed.revision, selected.mandatory[0], enrichment_limits(), cold, e));
    A386(!cold.enrichment.published && !cold.enrichment.preparation_ready);
    same_catalog(language, t::capture(w, owner));
    object_handle ordinary;
    A386(w.load("cold_source386", physical, ordinary, e));
    char command[2048];
    const auto before = inspect(w, owner);
    A386(snprintf(command, sizeof command,
        "rs_local_domain_enrich(owner386,cold_source386,%llu,%llu,100,1000,2,0,4000000000);",
        (unsigned long long)before.revision, (unsigned long long)selected.mandatory[0]) > 0);
    const auto cold_call = script(w, command);
    A386(cold_call.ready && cold_call.accepted && cold_call.commits == 1);
    t::subset(language, t::capture(w, owner));
    const auto final = inspect(w, owner);
    rs_fold_handle output;
    resident_rs_local_domain_report finished;
    A386(w.finish_rs_local_domain("fresh386", owner, output, finished, e));
    const auto* whole = w.rs_fold_view(output, e);
    A386(whole);
    const auto truth = t::verify(*whole, source.source);
    A386(truth.total == final.score && truth.ua == final.ua);
    A386(w.drop_rs_local_domain(owner, e) && w.drop_graph(ordinary, e));
    whole = w.rs_fold_view(output, e);
    A386(whole);
    const auto retired_truth = t::verify(*whole, source.source);
    A386(retired_truth.total == truth.total && retired_truth.ua == truth.ua);
    A386(w.drop_rs_fold(output, e));
    workspace_snapshot empty;
    A386(w.list_objects(empty, e) && !empty.has_local_domain && !empty.graph_count && !empty.fold_count && !empty.private_owned_bytes && !empty.private_reserved_bytes);
  }
  A386(!memory.current());
  A386(!unlink(physical) && !unlink(bootstrap) && !unlink(checkpoint));
}
} // namespace

int main(int argc, char** argv) {
  A386(argc == 2);
  run(argv[1]);
  puts("App386 Original workspace/authored PASS retained_owned_source three_laminar_parts optional_plan old_language frozen_input_pool certificate typed_stops fresh_cold_restore exact_observations");
}
