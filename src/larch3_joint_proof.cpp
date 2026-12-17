#include "larch3_joint_proof.hpp"
#include "larch3_joint_guidance.hpp"
#include "larch3_topology_certify_combined.hpp"
#include "larch3_topology_certify_response.hpp"
#include "topology_certify_intake.hpp"

#include <larch3/larch3_workspace.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/io/read_fd.hpp>

namespace matsen::larch3 {
namespace {

using path = char[4096];
using ogi::io::byte_sink;

// Keep the graph allowance separate from proof scratch as in the public
// frontend. Producer and verifier never share a workspace or graph handle.
constexpr uint64_t graph_bytes = uint64_t{512} << 20;

bool finite(uint64_t value) noexcept { return value && value != UINT64_MAX; }

uint64_t elapsed(uint64_t started) noexcept {
  const auto ended = clock_ns();
  return started && ended >= started ? ended - started : 0;
}

// The workspace interprets zero milliseconds as unlimited. Never round
// an exhausted absolute deadline down to an unlimited call.
bool remaining(uint64_t end, uint64_t& millis) noexcept {
  millis = 0;
  if (!end) return true;
  const auto now = clock_ns();
  if (!now || now >= end) return false;
  millis = (end - now) / 1'000'000;
  return millis != 0;
}

bool make_path(path& output, const char* dir, const char* suffix, error& err) noexcept {
  const ogi::string_view parts[]{dir, suffix};
  return bool(ogi::try_build_c_string(output, sizeof(output), parts, 2)) ||
         fail(err, errc::overflow, 0, "joint evidence path too long");
}

template<class Writer>
bool publish(const char* to, Writer write, error& err) noexcept {
  path temporary{};
  if (!make_path(temporary, to, ".XXXXXX", err)) return false;
  uint8_t bytes[32 * 1024];
  ogi::io::prepared_output file{};
  return (!file.create_temporary(to, temporary) && !file.bind_buffer({bytes, sizeof(bytes)}) &&
          write(ogi::io::buffered_writer_sink(file)) && !file.finish() && !file.publish_no_replace()) ||
         fail(err, errc::io, 0, "could not publish joint proof output");
}

// This sidecar records discovery, including the final open attempt that
// a verifier may skip. Only proof.txt is an input to topology_verify.
bool record_grammar(byte_sink out, const joint_proof_request& request, const topology_bound_report& basis,
                    const topology_certify_combined& proof, joint_proof_result& result) noexcept {
  using ogi::io::json_writer;
  using namespace topology_certify_detail;
  const auto& g = *proof.grammar;
  const auto words = size_t(basis.leaves / 64 + 1);
  const auto digest = [](json_writer& row, const char* key, const ogi::sha256_digest& value) noexcept {
    constexpr char hex[] = "0123456789abcdef";
    char text[64];
    for (size_t i = 0; i < sizeof(value.bytes); ++i) {
      text[i*2] = hex[value.bytes[i] >> 4];
      text[i*2+1] = hex[value.bytes[i] & 15];
    }
    row.key(key).string({text, sizeof(text)});
  };
  result.grammar_cuts = g.offered.size();
  auto& priority = result.priority;
  const bool scheduled = request.priority != proof_priority::normal;
  result.grammar_work = priority.work + g.nomination_work + g.probe_work + g.pricing_work;
  json_writer header{out};
  header.object().field("event", "grammar").field("authority", "advisory")
    .field("epoch", request.grammar_epoch).field("generation", request.grammar_generation)
    .field("leaves", basis.leaves).field("sites", basis.sites).field("words", words)
    .field("nominated", g.offered.size()).field("truncated", g.truncated)
    .field("nomination_work", g.nomination_work).field("probe_work", g.probe_work)
    .field("cutoff_work", g.pricing_work).field("production_work", basis.work + priority.work);
  if (scheduled)
    header.field("priority_work", priority.work).field("previous_generation",request.previous_generation)
      .field("priority_status",priority.status)
      .field("proof_priority",proof_priority_name(request.priority));
  if (g.pinned) digest(header, "source_sha256", g.source);
  if (basis.identity_available) {
    digest(header, "observations_sha256", basis.observations_sha256);
    digest(header, "reference_sha256", basis.reference_sha256);
  }
  if (!header.end().finish_line(false)) return false;
  constexpr const char* origins[]{"proposal", "touched", "alternative", "source"};
  for (size_t i = 0; i < g.offered.size(); ++i) {
    const auto& item = g.offered[i];
    json_writer row{out};
    row.object().field("event", "nomination").field("cut", i).field("origin", origins[size_t(item.kind)])
      .field("tips", item.tips);
    if (item.kind != topology_grammar_pricing::origin::proposal) row.field("source_node", item.node);
    if (scheduled && item.kind == topology_grammar_pricing::origin::touched) {
      const auto position = priority.nominated++;
      if (position >= priority.count || priority.selected_nodes[position] != item.node) return false;
      const auto born = priority.selected_changed[position];
      row.field("changed",born).field("priority_index",position);
      priority.changed_nominated += born;
    }
    row.key("mask").array();
    for (size_t j = 0; j < words; ++j) row.number(g.masks[i*words+j]);
    if (!row.end().end().finish_line(false)) return false;
  }
  const auto cases = [&](const topology_reprice_result& prices, size_t attempt, bool probe) noexcept {
    if (!prices.words) return true;
    if (prices.words != words) return false;
    const auto channel = probe ? "probe" : "receipt";
    // Both schedules place distinct nontrivial nominations at the front
    // of the mask table. Check actual words before attributing any case.
    const auto prefix = prices.cuts.size() / words < g.offered.size() ?
        prices.cuts.size() / words : g.offered.size();
    for (size_t i = 0; i < prefix * words; ++i) if (g.masks[i] != prices.cuts[i]) return false;
    json_writer scope{out};
    scope.object().field("event", "scope").field("channel", channel).field("attempt", attempt)
      .field("target", prices.cutoff).field("matched_cuts", prefix).field("cases", prices.cases.size())
      .field("excluded", prices.excluded).field("complete", prices.complete);
    if (!scope.end().finish_line(false)) return false;
    for (size_t i = 0; i < prices.cases.size(); ++i) {
      const auto& arm = prices.cases[i];
      const auto cut = arm.cut_offset / words;
      if (cut >= prefix) continue;
      const auto decision = arm.admitted;
      ++result.grammar_cases;
      result.grammar_receipt_cases += !probe;
      if (scheduled && g.offered[cut].kind == topology_grammar_pricing::origin::touched) {
        priority.probe_cases += probe;
        priority.receipt_cases += !probe;
      }
      result.grammar_required += decision == topology_reprice_admission::required;
      result.grammar_forbidden += decision == topology_reprice_admission::forbidden;
      result.grammar_excluded += decision == topology_reprice_admission::excluded;
      constexpr const char* decisions[]{"neither", "required", "forbidden", "excluded"};
      // Match the K+1 ceiling used by the native cutoff receipt.
      const auto price = [&](uint64_t value) noexcept { return value > prices.cutoff ? prices.cutoff + 1 : value; };
      json_writer row{out};
      row.object().field("event", "case").field("channel", channel).field("attempt", attempt)
        .field("ordinal", i).field("target", prices.cutoff).field("cut", cut)
        .field("prior_required", arm.prior_required).field("prior_forbidden", arm.prior_forbidden)
        .field("prior_catalogues", arm.prior_catalogues).field("palettes", arm.palettes)
        .field("present_lower", price(arm.present_lower)).field("omitted_lower", price(arm.omitted_lower))
        .field("admitted", decisions[size_t(decision)]);
      if (!row.end().finish_line(false)) return false;
    }
    return true;
  };
  if (!cases(g.probe, 0, true)) return false;
  for (size_t i = 0; i < proof.cutoffs.size(); ++i)
    if (!cases(proof.cutoffs[i], i, false)) return false;
  return true;
}

struct evidence {
  path source{}, witness{}, receipt{}, script{}, verification{};
  bool expired{};

  // The verifier reads the entire receipt into scratch. Refuse impossible
  // extents before copying and check the phase clock even within one file.
  bool snapshot(const char* from, const char* to, uint64_t limit, uint64_t end, error& err) noexcept {
    uint64_t millis{};
    const auto allowed = [&]() noexcept {
      expired = !remaining(end, millis);
      return !expired;
    };
    if (!allowed()) return false;
    ogi::io::owned_readonly_file input{};
    ogi::io::readonly_file_status info{};
    if (input.open_readonly(from, true) || input.inspect(info) || !info.regular || info.negative_size || !info.bytes)
      return fail(err, errc::io, 0, "joint evidence needs a nonempty regular file");
    if (info.bytes > limit || info.bytes > input_limits{}.max_input_bytes)
      return fail(err, errc::resource_limit, info.bytes, "joint evidence exceeds the phase input limit");
    path temporary{};
    if (!make_path(temporary, to, ".XXXXXX", err)) return false;
    uint8_t bytes[64 * 1024], storage[16 * 1024];
    ogi::io::prepared_output file{};
    if (file.create_temporary(to, temporary) || file.bind_buffer({storage, sizeof(storage)}))
      return fail(err, errc::io, 0, "could not stage joint proof input");
    uint64_t left = info.bytes;
    while (left) {
      if (!allowed()) return false;
      const auto count = left < sizeof(bytes) ? size_t(left) : sizeof(bytes);
      const auto read = ogi::io::read_fd_some(input.descriptor(), {bytes, count});
      if (read.error_number || !read.bytes_read || file.raw({bytes, read.bytes_read}))
        return fail(err, errc::io, info.bytes - left, "could not copy joint proof input");
      left -= read.bytes_read;
    }
    if (!allowed()) return false;
    const auto eof = ogi::io::read_fd_some(input.descriptor(), {bytes, 1});
    return (!eof.error_number && !eof.bytes_read && !input.finish() && !file.finish() &&
            !file.publish_no_replace()) || fail(err, errc::io, info.bytes, "could not preserve joint proof input");
  }

  bool prepare(const joint_proof_request& request, error& err) noexcept {
    if (!make_path(source, request.dir, "/source.pb", err) ||
        (request.witness && !make_path(witness, request.dir, "/witness.pb", err)) ||
        !make_path(receipt, request.dir, "/proof.txt", err) ||
        !make_path(script, request.dir, "/verify.l3", err) ||
        !make_path(verification, request.dir, "/verify.stdout", err)) return false;
    if (ogi::io::create_directory_exclusive(request.dir))
      return fail(err, errc::io, 0, "joint proof requires a new private directory");
    const auto end = request.receipt ? request.verify_end : request.produce_end;
    return snapshot(request.source, source, graph_bytes, end, err) &&
           (!request.witness || snapshot(request.witness, witness, graph_bytes, end, err)) &&
           (!request.receipt || snapshot(request.receipt, receipt, request.bytes, end, err));
  }

  bool write_script(const joint_proof_request& request, error& err) const noexcept {
    // Keep the saved work and memory limits. The original controller's
    // absolute deadline is meaningless to a later independent process.
    return publish(script, [&](byte_sink out) noexcept {
      return out.write("load(S,\"source.pb\");\n") &&
             (!witness[0] || out.write("load(W,\"witness.pb\");\n")) &&
             out.write(witness[0] ? "topology_verify(S,W," : "topology_verify(S,") &&
             out.write("\"proof.txt\",") && ogi::io::decimal_u64(out, request.verify_work) &&
             out.write(",") && ogi::io::decimal_u64(out, request.bytes) && out.write(");\n");
    }, err);
  }

  bool load(workspace& space, object_handle& s, object_handle& w, error& err) const noexcept {
    return space.load("S", source, s, err) && (!witness[0] || space.load("W", witness, w, err));
  }
};

// A single full-domain round without any blocks or forced splits uses
// exactly the same conflict problem as the receipt's cover field. Ask
// replay to prove the required credit directly. A lower for a restricted
// domain, a sum of overlapping floors or a partial upper cannot qualify.
bool compact_cover(topology_certify_report& report, topology_certify_certificate& proof,
                   topology_certify_combined& direct, joint_proof_result& result) noexcept {
  const auto& c = *proof.combined;
  const auto& m = proof.mixed;
  auto& b = report.bracket;
  if (!c.enabled || c.shell.complete || c.refinement_sealed || c.complement_components_sealed ||
      !c.continuations.empty() || report.plan_available || !b.identity_available ||
      !b.lower_available || !b.upper_available || !report.witness_pin_available ||
      (report.incumbent != topology_incumbent_kind::witness && report.incumbent != topology_incumbent_kind::source) ||
      !report.mixed.available || report.mixed.lower != b.lower_bound || !m.blocks.empty() ||
      !m.cases.empty() || !m.splits.empty() || m.rounds.size() != 1) return false;
  const auto& r = m.rounds[0];
  if (r.round || r.required || r.block_floor || r.residual_floor != b.distinct_floor ||
      r.cover_floor <= b.cover_floor || r.conditional_floor != b.lower_bound ||
      __uint128_t{b.distinct_floor} + r.cover_floor != b.lower_bound) return false;
  // Keep the ordinary v2 receipt and its exact Source, witness and mixed
  // evidence. No cutoff or auxiliary bank is needed by either endpoint.
  // The verifier still rebuilds and prices the full cover from observations.
  result.omitted_cutoffs = c.cutoffs.size();
  result.omitted_clauses = c.structure_sealed ? c.structure.clauses.size() : 0;
  result.omitted_weights = c.weighted_sealed ? c.weighted.bank.rows.size() : 0;
  result.cover_credit = b.cover_floor = r.cover_floor;
  b.cover_complete = false;
  direct.enabled = true;
  direct.grammar = c.grammar;
  proof.combined = &direct;
  return true;
}

// Omit the whole structural -> weighted -> cutoff dependency chain only
// when an independent v2 prefix already establishes the exact same claim.
// Check the numerical support as well as the producer's winning phase.
// None of the omitted banks is an input to replay of the retained prefix.
bool compact_banks(const topology_certify_report& report, topology_certify_certificate& proof,
                   topology_certify_combined& direct, joint_proof_result& result) noexcept {
  const auto& c = *proof.combined;
  const auto& b = report.bracket;
  if (!c.enabled || c.shell.complete || c.complement_components_sealed || !c.continuations.empty() ||
      c.refinement_sealed || report.plan_available || !b.identity_available || !b.lower_available ||
      !b.upper_available || !report.ua_available || !report.witness_pin_available ||
      report.incumbent != topology_incumbent_kind::witness) return false;
  if (report.lower_phase == topology_certify_phase::cheap) {
    const auto pairs = proof.cheap.pairs.size();
    const auto credit = pairs > b.cover_floor ? pairs : b.cover_floor;
    if (__uint128_t{b.distinct_floor} + credit != b.lower_bound) return false;
  } else if (report.lower_phase != topology_certify_phase::blocks ||
             !report.mixed.available || report.mixed.lower != b.lower_bound) return false;

  const auto structural = c.surplus_sealed ? c.surplus.report.lower :
                          c.structure_sealed ? c.structure.intrinsic : 0;
  const auto weighted = c.weighted_sealed ? c.weighted_report.lower : 0;
  const auto blocks = c.structure_sealed ? c.structure.blocks.size() : 0;
  const auto weights = c.weighted_sealed ? c.weighted.bank.rows.size() : 0;
  if (structural >= b.lower_bound || weighted >= b.lower_bound ||
      (!blocks && !weights && !c.cutoffs.size())) return false;
  result.omitted_blocks = blocks;
  result.omitted_weights = weights;
  result.omitted_clauses = c.structure_sealed ? c.structure.clauses.size() : 0;
  result.omitted_cutoffs = c.cutoffs.size();
  result.omitted_structural_lower = structural;
  result.omitted_weighted_lower = weighted;
  // Keep the search diagnostics. Only sealed evidence and its claims
  // disappear from the response. The production meter never gets a refund.
  direct.enabled = true;
  direct.grammar = c.grammar;
  direct.structure.pairs_examined = c.structure.pairs_examined;
  direct.structure.split_cases_examined = c.structure.split_cases_examined;
  direct.structure.catalogues_examined = c.structure.catalogues_examined;
  direct.surplus.report.nodes = c.surplus.report.nodes;
  direct.surplus.report.flow_calls = c.surplus.report.flow_calls;
  direct.partition = c.partition;
  proof.combined = &direct;
  return true;
}

struct proof_cycle {
  const joint_proof_request& request;
  joint_guidance* guide;
  joint_proof_result& result;
  error& err;
  evidence files{};

  bool guidance(const graph& tree, const topology_certify_certificate& proof,
                const topology_certify_report& report, uint64_t retained) noexcept {
    const auto started = clock_ns();
    memory_budget scratch{request.bytes - retained};
    const auto left = request.production_remaining - result.production_work;
    topology_bound_meter work{request.guide_work < left ? request.guide_work : left};
    work.deadline_ns = request.produce_end;
    const auto* previous = request.refresh ? &request.guide_cache->bank : nullptr;
    // The producer can find a cheaper incumbent than the supplied TREE.
    // In that case recover the literal's actual genome differences under
    // the guidance meter. Raw mutation tape length can include overwritten records.
    uint64_t total = report.incumbent == topology_incumbent_kind::witness ? report.bracket.upper_bound : 0;
    const bool ready = work.take(0) &&
        (report.incumbent == topology_incumbent_kind::witness ||
         topology_intake::check_routes(tree, scratch, work, &total, nullptr, err)) &&
        build_joint_guidance(tree, total, proof, report, scratch, work, *guide, err, previous);
    if (ready && !previous && request.guide_cache && ogi::string_view{guide->method} == "structure") {
      const auto before = work.used;
      result.guide_cached = request.guide_cache->capture(proof.combined->structure, report.bracket, work);
      result.guide_cache_work = work.used - before;
    }
    result.guide_work = work.used;
    result.guide_peak = scratch.peak();
    result.guidance_ns = elapsed(started);
    if (ready) {
      // An all-zero vector would activate the guided policy without
      // distinguishing any sites. Let the ordinary policy handle it.
      if (!guide->positive) guide->clear();
      return true;
    }
    guide->clear();
    if (err.code == errc::resource_limit || (err.code == errc::none && work.stop != topology_bound_stop::none)) {
      err = {};
      return true;
    }
    return false;
  }

  bool produce(bool& written, bool& pinned) noexcept {
    uint64_t millis{};
    if (!remaining(request.produce_end, millis)) return true;
    memory_budget graphs{graph_bytes}, scratch{request.bytes};
    workspace space{graphs, {.aggregate_bytes = graph_bytes + request.bytes}};
    object_handle s{}, w{};
    if (!files.load(space, s, w, err)) return false;
    if (!remaining(request.produce_end, millis)) return true;
    auto& priority = result.priority;
    const bool price_grammar = request.grammar && !request.refresh;
    const bool schedule = price_grammar && request.priority != proof_priority::normal;
    const bool obligations = schedule && (request.priority == proof_priority::obligation ||
                                          request.priority == proof_priority::obligation_shuffle);
    if (schedule && (request.touched_count || request.priority > proof_priority::obligation_shuffle))
      return fail(err,errc::malformed,0,"conflicting joint proof priorities");
    if (schedule && !obligations) {
      const auto* graph = space.graph_view(s,err);
      if (!graph || !select_proof_priority(*graph,request,priority,err)) return false;
      result.production_work = priority.work;
      result.production_peak = priority.peak_bytes;
      if (!remaining(request.produce_end,millis)) return true;
    }
    // The topology workspace requires a fresh meter. Debit the completed
    // comparison first, including any unsuccessful bounded attempt.
    topology_bound_meter work{request.work - priority.work};
    topology_certify_combined combined{scratch};
    combined.prefer_literal = request.prefer_literal;
    combined.witness_only = request.refresh;
    combined.method = request.method;
    topology_grammar_pricing grammar{scratch};
    if (price_grammar) {
      if (obligations) {
        priority.obligation.seed = request.priority_seed;
        priority.obligation.shuffle = request.priority == proof_priority::obligation_shuffle;
        grammar.obligations = &priority.obligation;
      }
      grammar.touched = schedule ? priority.selected_nodes : request.touched;
      grammar.touched_count = schedule ? priority.count : request.touched_count;
      grammar.cut = request.cut;
      grammar.cut_mask = request.cut_mask;
      grammar.cut_words = request.cut_words;
      combined.grammar = &grammar;
    }
    topology_certify_certificate proof{scratch};
    proof.combined = &combined;
    topology_certify_report report{};
    const bool accepted = space.topology_certify(s, w, nullptr, millis, scratch, work, proof, report, err);
    if (obligations) priority.status = priority.obligation.rounds ? "complete" : "no_cutoff";
    result.production_work = work.used + priority.work;
    if (report.bracket.peak_bytes > result.production_peak) result.production_peak = report.bracket.peak_bytes;
    if (!accepted) return false;
    result.feedback = combined.feedback;
    result.feedback.leaves = report.bracket.leaves;
    result.feedback.cover_won = report.lower_phase == topology_certify_phase::blocks;
    if (request.method == lower_method::ordinary) result.feedback.blocks = proof.multiblock.blocks.size();
    topology_certify_combined direct{scratch};
    const auto original_cover = report.bracket.cover_floor;
    const auto original_complete = report.bracket.cover_complete;
    const bool compacted = !request.refresh && request.compact && compact_cover(report, proof, direct, result);
    result.compacted_banks = !request.refresh && !request.compact && request.compact_proofs &&
                             compact_banks(report, proof, direct, result);
    if (!publish(files.receipt, [&](byte_sink out) noexcept {
          return write_topology_certify_response(out, "S", request.witness ? "W" : nullptr,
                                                  report, proof, true, err);
        }, err)) return false;
    if (price_grammar) {
      path diagnostics{};
      if (!make_path(diagnostics, request.dir, "/grammar.jsonl", err) ||
          !publish(diagnostics, [&](byte_sink out) noexcept {
            return record_grammar(out, request, report.bracket, *proof.combined, result);
          }, err)) return false;
    }
    written = true;
    pinned = report.bracket.identity_available && (!request.witness || report.witness_pin_available);
    if (!pinned || !guide || !request.witness || !request.guide_work || !report.bracket.lower_available ||
        (request.refresh && (!request.guide_cache || !request.guide_cache->matches(report.bracket))) ||
        result.production_work >= request.production_remaining)
      return true;
    const auto* tree = space.graph_view(w, err);
    if (result.compacted_banks || (compacted && request.keep_guide)) {
      // The receipt and discovery sidecar are already published. Restore
      // only this producer's input to the advisory move ranker. Neither
      // replay nor price extraction has access to these omitted rows.
      proof.combined = &combined;
      report.bracket.cover_floor = original_cover;
      report.bracket.cover_complete = original_complete;
    }
    return tree && guidance(*tree, proof, report, scratch.current());
  }

  bool replay(topology_receipt_verification& checked) noexcept {
    uint64_t millis{};
    const auto allowed = [&]() noexcept {
      if (remaining(request.verify_end, millis)) return true;
      checked.status = topology_receipt_status::unresolved;
      checked.stop = topology_bound_stop::deadline;
      return false;
    };
    if (!allowed()) return true;
    memory_budget graphs{graph_bytes}, scratch{request.bytes};
    workspace space{graphs, {.aggregate_bytes = graph_bytes + request.bytes}};
    object_handle s{}, w{};
    if (!files.load(space, s, w, err)) return false;
    if (!allowed()) return true;
    topology_bound_meter work{request.verify_work};
    return space.topology_verify(s, w, "S", files.receipt, millis, scratch, work, checked, err, request.prices);
  }

  bool run() noexcept {
    const auto started = clock_ns();
    if (!request.dir || !*request.dir || !request.source || !*request.source ||
        (request.witness && !*request.witness) || (request.receipt && !*request.receipt) ||
        (request.refresh && (request.receipt || !request.witness)) ||
        (!request.receipt && (!finite(request.work) || request.work > request.production_remaining)) ||
        !finite(request.verify_work) ||
        !request.bytes || request.bytes >= UINT64_MAX - graph_bytes || request.guide_work == UINT64_MAX)
      return fail(err, errc::malformed, 0, "joint proof needs paths and finite positive budgets");
    const bool prepared = files.prepare(request, err);
    bool written = prepared && request.receipt, pinned = written;
    const bool produced = prepared && (written || produce(written, pinned));
    const auto duration = elapsed(started);
    result.production_ns = duration > result.guidance_ns ? duration - result.guidance_ns : 0;
    if (!produced && !files.expired) return false;
    if (!written) {
      result.stop = request.receipt ? "verification_deadline" : "production_deadline";
      result.replay.status = topology_receipt_status::unresolved;
      result.replay.stop = topology_bound_stop::deadline;
      return true;
    }

    const auto verifying = clock_ns();
    if (!files.write_script(request, err)) return false;
    topology_receipt_verification checked{};
    bool accepted = true;
    if (!pinned) {
      // An interrupted intake can lack even the witness pin. The ordinary
      // verifier need not check an unclaimed witness, so keep this cycle open.
      checked.status = topology_receipt_status::unresolved;
    } else {
      accepted = replay(checked);
    }
    const bool saved = publish(files.verification, [&](byte_sink out) noexcept {
      return write_topology_verify_response(out, "S", checked, accepted, err);
    }, err);
    result.verification_ns = elapsed(verifying);
    if (!saved || !accepted) {
      result.replay.work = checked.work;
      result.replay.peak_bytes = checked.peak_bytes;
      return false;
    }
    result.replay = checked;
    if (checked.status == topology_receipt_status::verified) {
      result.stop = "verified";
      result.guided = guide && guide->view().active();
      result.refreshed_guide = result.guided && request.refresh;
      result.kept_guide = result.guided && request.keep_guide && result.cover_credit &&
                          ogi::string_view{guide->method} == "structure";
    } else {
      result.stop = !pinned ? "production_incomplete" :
          checked.stop == topology_bound_stop::deadline ? "verification_deadline" : "verification_unresolved";
    }
    return true;
  }
};

} // namespace

bool run_joint_proof(const joint_proof_request& request, joint_guidance* guide,
                     joint_proof_result& result, error& err) noexcept {
  result = {};
  result.refresh = request.refresh;
  err = {};
  if (guide) guide->clear();
  if (request.prices) request.prices->denominator = 0;
  bool okay = proof_cycle{request, guide, result, err}.run();
  if (!okay && err.code == errc::resource_limit) {
    result.replay.status = topology_receipt_status::unresolved;
    result.replay.stop = topology_bound_stop::memory_limit;
    result.stop = "memory_limit";
    err = {};
    okay = true;
  }
  if (!okay) result.stop = "invalid";
  if (!okay || result.replay.status != topology_receipt_status::verified) {
    // Never let a provisional priority or a partial replay steer a later run.
    if (guide) guide->clear();
    if (result.guide_cached) {
      request.guide_cache->reset();
      result.guide_cached = false;
    }
    if (request.prices) request.prices->denominator = 0;
    result.guided = false;
    auto& replay = result.replay;
    replay.lower_bound = replay.upper_bound = replay.actual_ua = 0;
    replay.lower_available = replay.upper_available = replay.ua_available = replay.globally_optimal = false;
  }
  return okay;
}

} // namespace matsen::larch3
