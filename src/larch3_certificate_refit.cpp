#include "larch3_certificate_refit.hpp"
#include "larch3_certificate_cli.hpp"
#include "larch3_certificate_join.hpp"
#include "topology_certify_complete.hpp"
#include "topology_certify_dependencies.hpp"
#include "topology_certify_discovery_state.hpp"
#include "topology_certify_history.hpp"
#include "topology_certify_rotate.hpp"
#include "topology_certify_round.hpp"
#include "topology_certify_wide.hpp"
#include "topology_certify_wide_write.hpp"

#include <errno.h>
#include <fcntl.h>
#include <larch3/larch3_workspace.hpp>
#include <linux/fs.h>
#include <ogi/c_string_build.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_temporary_directory.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using namespace topology_receipt_detail;
using ogi::string_view;
using path = char[4096];

struct options {
  const char *target{}, *out{}, *bank{}, *donor{}, *other_bank{}, *append{};
  string_view mode{};
  uint64_t units{240'000'000'000ULL}, verification{120'000'000'000ULL}, mib{4096}, seconds{1200};
  uint64_t rounds{}, rotations{}, seed{};
  uint8_t sweeps{};
  string_view nominate{};
  bool cold{}, fast{}, deduplicate{}, history{}, projections{}, allow_single{};
  bool incremental{}, contacts{}, selective{}, catalog{};
  bool mixed{}, complements{}, directional{}, portable{}, rescan{};
  bool dual_shapes{}, star_shapes{};
};

bool parse(int argc, char** argv, options& q) noexcept {
  bool units{}, verification{}, memory{}, time{};
  for (int i = 2; i < argc; ++i) {
    const string_view k{argv[i]};
    bool* flag = k == "--cold" ? &q.cold : k == "--fast" ? &q.fast :
                 k == "--history" ? &q.history : k == "--deduplicate" ? &q.deduplicate :
                 k == "--projections" ? &q.projections : k == "--allow-single" ? &q.allow_single :
                 k == "--incremental" ? &q.incremental : k == "--contacts" ? &q.contacts :
                 k == "--selective" ? &q.selective : k == "--catalog" ? &q.catalog :
                 k == "--mixed" ? &q.mixed : k == "--complements" ? &q.complements :
                 k == "--directional" ? &q.directional : k == "--portable" ? &q.portable :
                 k == "--dual-shapes" ? &q.dual_shapes :
                 k == "--star-shapes" ? &q.star_shapes :
                 k == "--rescan" ? &q.rescan : nullptr;
    if (flag) {
      if (*flag) return false;
      *flag = true;
      continue;
    }
    if (++i == argc || !*argv[i]) return false;
    auto v = argv[i];
    if (k == "--resume" && !q.target)
      q.target = v;
    else if (k == "--out" && !q.out)
      q.out = v;
    else if (k == "--bank" && !q.bank)
      q.bank = v;
    else if (k == "--append" && !q.append)
      q.append = v;
    else if (k == "--donor" && !q.donor)
      q.donor = v;
    else if (k == "--donor-bank" && !q.other_bank)
      q.other_bank = v;
    else if (k == "--mode" && q.mode.empty())
      q.mode = v;
    else if (k == "--nominate" && q.nominate.empty())
      q.nominate = v;
    else {
      uint64_t n{};
      if (!ogi::parse_decimal_u64(v, n) || !n || n == UINT64_MAX) return false;
      if (k == "--work" && !units) {
        units = true;
        q.units = n;
      } else if (k == "--rounds" && !q.rounds)
        q.rounds = n;
      else if (k == "--sweeps" && !q.sweeps && (n == 1 || n == 2 || n == 4))
        q.sweeps = uint8_t(n);
      else if (k == "--rotate" && !q.rotations && n <= SIZE_MAX)
        q.rotations = n;
      else if (k == "--seed" && !q.seed)
        q.seed = n;
      else if (k == "--verify-work" && !verification) {
        verification = true;
        q.verification = n;
      } else if (k == "--seconds" && !time) {
        time = true;
        q.seconds = n;
      } else if (k == "--memory-mib" && !memory) {
        memory = true;
        q.mib = n;
      } else
        return false;
    }
  }
  if (q.allow_single && q.mode != "joint") return false;
  if ((q.dual_shapes || q.star_shapes) && (!q.rounds || q.rounds > UINT64_MAX - 2 ||
      q.sweeps || q.rotations || q.projections || q.donor || (q.dual_shapes && q.star_shapes))) return false;
  if (q.portable && (q.donor || q.directional == q.complements)) return false;
  if (q.sweeps) {
    if (!q.rounds || q.donor || q.rotations || q.projections) return false;
    if (q.nominate.empty()) q.nominate = "all";
    if (q.nominate != "all" && q.nominate != "first" && q.nominate != "direct") return false;
    q.incremental = true;
  } else if (!q.nominate.empty()) return false;
  if (q.rescan && (!q.sweeps || q.nominate == "all" || q.rounds > UINT64_MAX / 2)) return false;
  if ((q.append && q.bank) || ((q.append || q.catalog) && (q.donor || q.rotations))) return false;
  if ((q.mixed && (!q.projections || q.contacts)) || (q.complements && !q.mixed) ||
      (q.directional && !q.selective)) return false;
  if ((q.contacts && !q.projections) || (q.incremental && !q.rounds) ||
      (q.selective && q.rotations != 1)) return false;
  if (q.rotations) {
    if (!q.mode.empty() || q.donor || q.other_bank || q.projections) return false;
    q.mode = "rotate";
    return q.target && q.out;
  }
  if (q.seed || (q.projections && (q.donor || !q.rounds))) return false;
  if (q.mode.empty()) q.mode = q.donor ? "transfer" : "full";
  if (q.deduplicate && (!q.donor || q.mode == "joint")) return false;
  return q.target && q.out && (!q.other_bank || q.donor) &&
         (q.donor ? q.mode == "shapes" || q.mode == "transfer" || q.mode == "joint" : q.mode == "full");
}

bool filename(path& p, string_view base, const char* tail, error& err) noexcept {
  const string_view parts[]{base, tail};
  return bool(ogi::try_build_c_string(p, sizeof(p), parts, 2)) ||
         fail(err, errc::overflow, 0, "refit path too long");
}

// A refit owns a private temporary directory. Resolve child names against
// its pinned descriptor even if an ancestor is moved during a long fit.
void clear_part(int fd) noexcept {
  const char* names[]{"source.pb", "proof.txt", "witness.pb", "plan.txt", "discovery.bin", "RESULT.json"};
  for (auto name : names) (void)io::remove_child(fd, name);
}

bool remove_part(int parent, const char* name) noexcept {
  const auto fd = ::openat(parent, name, O_DIRECTORY | O_NOFOLLOW | O_RDONLY | O_CLOEXEC);
  if (fd < 0) return errno == ENOENT;
  clear_part(fd);
  (void)::close(fd);
  // This also checks that no unexpected or unremovable files remain.
  return !::unlinkat(parent, name, AT_REMOVEDIR);
}

struct transaction {
  path root{}, a{}, b{};
  io::owned_temporary_directory temp{};
  bool done{};
  bool start(const options& q, error& err) noexcept {
    struct stat s{};
    if (!::lstat(q.out, &s) || errno != ENOENT || !filename(root, q.out, ".tmp.XXXXXX", err) ||
        temp.create(root))
      return fail(err, errc::io, 0, "refit requires a fresh output directory");
    if (q.mode == "joint") {
      if (!filename(a, root, "/part-0", err) || !filename(b, root, "/part-1", err) ||
          ::mkdirat(temp.descriptor(), "part-0", 0700) || ::mkdirat(temp.descriptor(), "part-1", 0700))
        return fail(err, errc::io, 0, "cannot stage joint parts");
    } else if (!filename(a, root, "", err))
      return false;
    return true;
  }
  bool publish(const char* dest, error& err) noexcept {
    struct stat expected{}, current{};
    if (::fstat(temp.descriptor(), &expected) || ::lstat(root, &current) ||
        expected.st_dev != current.st_dev || expected.st_ino != current.st_ino ||
        ::syscall(SYS_renameat2, AT_FDCWD, root, AT_FDCWD, dest, RENAME_NOREPLACE))
      return fail(err, errc::io, 0, "cannot publish refit directory");
    temp.retain();
    done = true;
    return true;
  }
  ~transaction() {
    if (done || temp.descriptor() < 0) return;
    if (*b) {
      (void)remove_part(temp.descriptor(), "part-0");
      (void)remove_part(temp.descriptor(), "part-1");
    }
    clear_part(temp.descriptor());
    (void)io::remove_child(temp.descriptor(), "JOIN.txt");
    (void)io::remove_child(temp.descriptor(), "HISTORY.tsv");
    (void)io::remove_child(temp.descriptor(), "PARENT.tsv");
    (void)io::remove_child(temp.descriptor(), "BANK1");
  }
};

template <class Write>
bool output_file(const char* dir, const char* suffix, Write write, error& err) noexcept {
  path p{};
  uint8_t bytes[32768];
  io::prepared_output file{};
  if (!filename(p, dir, suffix, err) || file.open_exclusive(p, 0600) ||
      file.bind_buffer({bytes, sizeof(bytes)}) || !write(io::buffered_writer_sink(file)) || file.finish())
    return err.code == errc::none ? fail(err, errc::io, 0, "refit output failed") : false;
  return true;
}

bool copy_input(const char* directory, const char* name, const char* dest, memory_budget& memory,
                topology_bound_meter& work, error& err) noexcept {
  path source{};
  buffer<uint8_t> data{memory, true};
  return filename(source, directory, name, err) && load_bytes(source, data, work, err) &&
         work.take(data.size()) &&
         output_file(
             dest, name,
             [&](io::byte_sink sink) noexcept {
               return sink.write({reinterpret_cast<const char*>(data.data()), data.size()});
             },
             err);
}

bool rebuild(const verified_opening& v, const wide_recipe& r, hybrid_bank& bank, memory_budget& memory,
             topology_bound_meter& work, error& err) noexcept {
  if (!build_hybrid_rows(v.input, v.structure, v.weights, r.primitives.data(), r.primitives.size(),
                         r.labels.data(), r.labels.size(), memory, work, bank, err, nullptr, nullptr,
                         r.primitives.data(), r.primitives.size()))
    return false;
  for (const auto& cut : r.cuts)
    if (!append_hybrid_cut(bank, r.inputs.data() + cut.first, cut.count, cut.divisor, memory, work, err))
      return false;
  return true;
}

struct opening {
  verified_opening v;
  discovery_state data;
  bool witness{}, plan{};
  explicit opening(memory_budget& m) noexcept : v{m}, data{m} {}
  dependency_source source() const noexcept { return {v.structure, v.weights, data.rows}; }

  bool read(const char* dir, const char* catalog, bool fast, memory_budget& memory, topology_bound_meter& work,
            error& err) noexcept {
    path file{};
    if (!open_refit_input(dir, v, witness, plan, memory, work, err)) return false;
    if (catalog) {
      // The supplied BANK1 coefficients are never trusted. Recalculate
      // every projection, occurrence and cut before a bytewise comparison.
      wide_job import{memory};
      if (!resume_counter(catalog, data.rows, import, work, err, true) ||
          !rebuild(v, data.rows, data.bank, memory, work, err) ||
          !snapshot_counter(data.bank, data.rows, import, work, err))
        return false;
      if (v.expected.version != 5) return true;
      wide_recipe decoded{memory};
      hybrid_bank packed{memory};
      return decoded.decode(v.proof, memory, work, err) && rebuild(v, decoded, packed, memory, work, err) &&
             restore_selection(packed, decoded, data.bank, data.rows, memory, work, err);
    }
    if (!filename(file, dir, "/discovery.bin", err)) return false;
    struct stat s{};
    if (!::lstat(file, &s)) {
      return load_discovery(file, v.expected, v.input, v.structure, v.weights, data, memory, work, err, nullptr, fast);
    }
    if (errno != ENOENT || (v.expected.version != 5 && v.expected.version != 6))
      return fail(err, errc::malformed, 0, "refit needs a checkpoint, BANK1, or v5/v6 proof");
    return data.rows.decode(v.proof, memory, work, err) &&
           rebuild(v, data.rows, data.bank, memory, work, err);
  }
};

// Independent occurrence columns may have identical ordinal numbers.
// Concatenate rows without merging any such columns across openings.
bool unite(const hybrid_bank& a, const hybrid_bank& b, hybrid_bank& dst, topology_bound_meter& work,
           error& err) noexcept {
  if (a.sites != b.sites || a.base != b.base || a.columns < a.sites || b.columns < b.sites ||
      b.columns - b.sites > SIZE_MAX - a.columns || a.rows.size() > SIZE_MAX - b.rows.size() ||
      a.coefficients.size() > SIZE_MAX - b.coefficients.size())
    return fail(err, errc::malformed, 0, "incompatible joint bank dimensions");
  dst.sites = a.sites;
  dst.columns = a.columns + (b.columns - b.sites);
  dst.base = a.base;
  const auto nr = a.rows.size() + b.rows.size(), nc = a.coefficients.size() + b.coefficients.size();
  if (!work.take(nr) || !work.take(nc) || !dst.rows.reserve(nr, err) || !dst.coefficients.reserve(nc, err))
    return false;
  const auto append = [&](const hybrid_bank& src, size_t offset) noexcept {
    const auto first = dst.coefficients.size();
    for (auto row : src.rows) {
      row.first += first;
      if (!dst.rows.push(row, err)) return false;
    }
    for (auto entry : src.coefficients) {
      if (entry.column >= src.sites) entry.column += offset;
      if (!dst.coefficients.push(entry, err)) return false;
    }
    return true;
  };
  return append(a, 0) && append(b, a.columns - a.sites);
}

struct report {
  // Only the single-bank campaign needs the identity of the actual
  // bytes opened here. Never infer it from a parent's RESULT.json.
  certificate_result* campaign{};
  completion_stats fit{};
  history_report history{}, parent_history{};
  rotation_report rotation{};
  portfolio_report proposals{};
  uint64_t acquisition_work{}, opening_work{}, opening_check{};
  uint64_t appended{}, appended_cuts{}, shifted{}, append_work{}, catalog_bytes{};
  uint64_t duplicate_primitives{}, duplicate_cuts{}, retained_aliases{}, dedup_work{};
  uint64_t before{}, donor_lower{}, target_rows{}, donor_rows{}, shared{}, connectors{};
  uint64_t dropped_bridges{}, dropped_incidence{}, dropped_cuts{}, dropped_other{};
  uint64_t numerator{}, denominator{}, lower{}, verified{}, paid{}, other_paid{}, shared_sites{};
  uint64_t used{}, verification{}, peak{}, elapsed{};
  bool original{}, from_donor{}, checkpoint{}, upper_known{};
  uint64_t initial{}, rounds{}, extra_pivots{}, extra_pricing{}, generated{}, payments{};
  uint64_t cut_passes{}, cut_candidates{}, cut_added{}, cut_refits{};
  uint64_t round_restarts{}, round_full{}, round_partial{}, round_priced{};
  uint64_t attempts{}, reused{}, fallback{}, reuse_work{}, reuse_basics{}, reuse_zero{}, reuse_slots{};
  uint64_t rescans{}, scanned{}, supplemented{}, scan_work{}, scan_pricing{}, scan_pivots{}, scan_reused{};
  uint64_t transfer_unpaid{}, transfer_unpaid_cuts{};
  uint64_t sole{}, sole_floor{};
  uint64_t upper{}, version{}, final_rows{}, added_a{}, added_b{};

  bool write(const options& q, io::byte_sink sink) const noexcept {
    io::json_writer j{sink};
    j.object()
        .field("status", "verified")
        .field("mode", q.mode)
        .field("verified", true)
        .field("lower_available", true)
        .field("upper_available", upper_known)
        .field("globally_optimal", upper_known && verified == upper);
    if (version)
      j.field("proof_version", version);
    else
      j.field("joint_version", uint64_t{1});
    if (q.append)
      j.field("appended", appended).field("appended_cuts", appended_cuts)
          .field("shifted_keys", shifted).field("append_work", append_work);
    if (q.catalog) j.field("catalog_bytes", catalog_bytes);
    if (q.mode == "joint") {
      j.field("allow_single", q.allow_single);
      if (sole) j.field("sole_part", sole - 1);
    }
    if (upper_known)
      j.field("upper_bound", upper).field("gap", upper - verified);
    else
      j.key("upper_bound").null().key("gap").null();
    if (q.history)
      j.field("history_frames", history.frames).field("history_bytes", history.bytes)
          .field("history_work", history.work).field("history_sha256", history.sha256);
    if (q.history && rotation.rotated)
      j.field("parent_history_frames", parent_history.frames).field("parent_history_bytes", parent_history.bytes)
          .field("parent_history_work", parent_history.work).field("parent_history_sha256", parent_history.sha256);
    if (q.rotations)
      j.field("rotations", q.rotations).field("seed", q.seed)
          .field("disputed", rotation.disputed).field("screened", rotation.screened)
          .field("scored", rotation.scored).field("rotated", rotation.rotated)
          .field("changed", rotation.changed).field("peak_sites", rotation.peak_sites)
          .field("intrinsic_before", rotation.before).field("intrinsic_after", rotation.after)
          .field("acquisition_work", acquisition_work).field("opening_work", opening_work)
          .field("opening_check", opening_check);
    if (q.selective)
      j.field("selective", true).field("no_change", !rotation.rotated)
          .field("evaluated", rotation.evaluated).field("rejected_floor", rotation.rejected_floor)
          .field("rejected_loss", rotation.rejected_loss).field("lost_rows", rotation.lost_rows)
          .field("lost_cuts", rotation.lost_cuts).field("lost_n", rotation.lost_n)
          .field("lost_d", rotation.lost_d).field("split_ppm", rotation.split_ppm)
          .field("left", rotation.left).field("right", rotation.right)
          .field("unmapped_paid", transfer_unpaid).field("unmapped_paid_cuts", transfer_unpaid_cuts);
    if (q.star_shapes)
      j.field("star_shapes", true).field("five", proposals.five).field("six", proposals.six);
    if (q.dual_shapes || q.star_shapes)
      j.field("dual_shapes", q.dual_shapes).field("dual_candidates", proposals.dual_candidates)
          .field("dual_guards", proposals.dual_guards).field("dual_scans", proposals.dual_scans)
          .field("shape_rounds", proposals.rounds).field("shape_work", proposals.shape_work)
          .field("shape_offered", proposals.shape_offered).field("shape_added", proposals.shape_added)
          .field("shape_paid", proposals.shape_paid).field("triples", proposals.triples)
          .field("weighted", proposals.weighted).field("four", proposals.four).field("near", proposals.near)
          .field("hint_vectors", proposals.hint_vectors).field("contrasts", proposals.contrasts)
          .field("shape_limited", proposals.limited).field("incidence_added", proposals.incidence_added)
          .field("cut_passes", cut_passes).field("cut_candidates", cut_candidates)
          .field("cut_added", cut_added).field("cut_refits", cut_refits);
    if (q.incremental)
      j.field("incremental", true).field("reuse_attempts", attempts).field("reused", reused)
          .field("reuse_fallbacks", fallback).field("reuse_work", reuse_work)
          .field("reuse_basics", reuse_basics).field("reuse_zero", reuse_zero)
          .field("reuse_slots", reuse_slots);
    if (q.sweeps)
      j.field("sweeps", uint64_t(q.sweeps)).field("nominate", q.nominate)
          .field("depth_calls", proposals.rounds).field("depth_batches", proposals.depth_batches)
          .field("depth_empty", proposals.depth_empty).field("depth_limited", proposals.limited)
          .field("depth_work", proposals.incidence_work).field("depth_groups", proposals.groups)
          .field("depth_parents", proposals.parents).field("depth_offered", proposals.incidence_offered)
          .field("depth_pool", proposals.depth_pool).field("depth_selected", proposals.incidence_added)
          .field("depth_nomination_work", proposals.depth_nomination_work);
    if (q.rescan)
      j.field("rescan", true).field("rescan_calls", rescans).field("rescan_rows", scanned)
          .field("rescan_added", supplemented).field("rescan_work", scan_work)
          .field("rescan_pricing_work", scan_pricing).field("rescan_pivots", scan_pivots)
          .field("rescan_reused", scan_reused);
    if (q.portable) {
      const auto write_panel = [&](const auto& p) noexcept {
        j.field("portable", true).field("portable_tested", p.portable_tested)
            .field("portable_offered", p.portable_offered).field("portable_width", p.portable_width)
            .field("portable_work", p.portable_work).field("portable_limited", p.portable_limited)
            .field("portable_violations", p.portable_violations).field("portable_paid", p.portable_paid);
      };
      if (q.directional) write_panel(rotation);
      else write_panel(proposals);
    }
    if (q.directional)
      j.field("directional", true)
          .field("directional_rows", rotation.directional_rows)
          .field("return_rows", rotation.return_rows)
          .field("return_pivots", rotation.return_pivots)
          .field("return_work", rotation.return_work)
          .field("return_n", rotation.return_n)
          .field("return_d", rotation.return_d)
          .field("return_hits", rotation.return_hits)
          .field("return_ties", rotation.return_ties)
          .field("return_paid", rotation.return_paid)
          .field("return_limited", rotation.return_limited)
          .field("rejected_return", rotation.rejected_return)
          .field("rescue_attempts", rotation.rescue_attempts)
          .field("rescue_hits", rotation.rescue_hits)
          .field("rescue_work", rotation.rescue_work)
          .field("rescue_n", rotation.rescue_n)
          .field("rescue_d", rotation.rescue_d)
          .field("rescue_limited", rotation.rescue_limited);
    if (q.mixed)
      j.field("mixed", true).field("complements", q.complements)
          .field("mixed_pair_slots", proposals.mixed_pair_slots)
          .field("mixed_triple_slots", proposals.mixed_triple_slots)
          .field("mixed_pool", proposals.mixed_pool)
          .field("mixed_vectors", proposals.mixed_vectors)
          .field("mixed_selected", proposals.mixed_selected)
          .field("mixed_work", proposals.mixed_work)
          .field("mixed_moves", proposals.mixed_moves)
          .field("mixed_repairs", proposals.mixed_repairs)
          .field("mixed_changed", proposals.mixed_changed)
          .field("mixed_cover_n", proposals.mixed_cover_n)
          .field("mixed_cover_d", proposals.mixed_cover_d);
    if (q.contacts || q.mixed)
      j.field("contacts", q.contacts).field("contact_edges", proposals.contact_edges)
          .field("contact_rare", proposals.contact_rare).field("contact_anchors", proposals.contact_anchors)
          .field("contact_wedges", proposals.contact_wedges).field("contact_facets", proposals.contact_facets)
          .field("contact_alternate", proposals.contact_alternate)
          .field("contact_consensus", proposals.contact_consensus)
          .field("contact_finalists", proposals.contact_finalists)
          .field("contact_emitted", proposals.contact_emitted).field("contact_work", proposals.contact_work);
    if (q.projections)
      j.field("hint_vectors", proposals.hint_vectors).field("hint_work", proposals.hint_work)
          .field("hint_scans", proposals.hint_scans).field("hint_offered", proposals.hint_offered)
          .field("hint_triples", proposals.hint_triples).field("hint_weighted", proposals.hint_weighted)
          .field("hint_pairs", proposals.hint_pairs).field("hint_novel", proposals.hint_novel)
          .field("hint_limited", proposals.hint_limited).field("hint_paid", proposals.hint_paid);
    return j.field("initial_packing_lower", initial)
        .field("fast", q.fast).field("full_scans", fit.full_scans)
        .field("partial_scans", fit.partial_scans).field("priced_rows", fit.priced_rows)
        .field("projections", q.projections).field("history", q.history)
        .field("deduplicate", q.deduplicate).field("duplicate_primitives", duplicate_primitives)
        .field("duplicate_cuts", duplicate_cuts).field("retained_aliases", retained_aliases)
        .field("dedup_work", dedup_work)
        .field("rounds", rounds)
        .field("final_rows", final_rows)
        .field("added", added_a)
        .field("other_added", added_b)
        .field("new_paid", payments)
        .field("generation_work", generated)
        .field("round_pivots", extra_pivots)
        .field("round_pricing_work", extra_pricing)
        .field("round_restarts", round_restarts).field("round_full_scans", round_full)
        .field("round_partial_scans", round_partial).field("round_priced_rows", round_priced)
        .field("lower_bound", verified)
        .field("prior", before)
        .field("donor_prior", donor_lower)
        .field("retained_prior", original)
        .field("saved_state", checkpoint)
        .field("target_rows", target_rows)
        .field("donor_rows", donor_rows)
        .field("shared_blocks", shared)
        .field("connectors", connectors)
        .field("dropped_bridges", dropped_bridges)
        .field("dropped_incidence", dropped_incidence)
        .field("dropped_cuts", dropped_cuts)
        .field("dropped_other", dropped_other)
        .field("rows", fit.rows)
        .field("columns", fit.columns)
        .field("cold", q.cold)
        .field("donor_warm", from_donor)
        .field("warm", fit.warm_rows)
        .field("basis", fit.basis_rows)
        .field("basis_used", fit.basis_used)
        .field("zero_basics", fit.zero_basics)
        .field("active", fit.active)
        .field("dormant", fit.dormant)
        .field("awakened", fit.awakened)
        .field("scans", fit.scans)
        .field("pivots", fit.pivots)
        .field("pricing_work", fit.work)
        .field("converged", fit.converged)
        .field("limited", fit.limited)
        .field("violations", fit.violations)
        .field("paid", paid)
        .field("other_paid", other_paid)
        .field("shared_sites", shared_sites)
        .field("numerator", numerator)
        .field("denominator", denominator)
        .field("packing_lower", lower)
        .field("work", used)
        .field("verify_work", verification)
        .field("peak_bytes", peak)
        .field("elapsed_ns", elapsed)
        .end()
        .finish_line();
  }
};

topology_weight_slate_view slate(const wide_recipe& r) noexcept {
  return {r.selection.data(), r.selection.size()};
}

// Keep the verified recipes in place. The counter decoder reads only
// the suffix of each section. Re-encoding checks every byte, including
// all skipped prefix rows, named premises, cut dependencies and labels.
bool append_catalog(opening& a, const char* file, report& r, memory_budget& memory,
                    topology_bound_meter& work, error& err) noexcept {
  auto& d = a.data;
  const auto start = work.used;
  const auto np = d.rows.primitives.size(), nc = d.rows.cuts.size(), old = d.bank.rows.size();
  wide_job import{memory};
  if (!resume_counter(file, d.rows, import, work, err, true)) return false;
  r.appended = d.rows.primitives.size() - np;
  r.appended_cuts = d.rows.cuts.size() - nc;
  if (!r.appended && !r.appended_cuts)
    return fail(err, errc::malformed, old, "append requires at least one additional row");
  if (!extend_checked_primitives(a.v.input, a.v.structure, a.v.weights, d.rows, np,
                                 memory, work, d.bank, err, nullptr, nullptr)) return false;
  for (size_t i = nc; i < d.rows.cuts.size(); ++i) {
    const auto& cut = d.rows.cuts[i];
    if (!work.take() ||
        !append_hybrid_cut(d.bank, d.rows.inputs.data() + cut.first, cut.count, cut.divisor,
                           memory, work, err)) return false;
  }
  if (!snapshot_counter(d.bank, d.rows, import, work, err) ||
      !work.take(d.binding.size()) || !work.take(d.rows.selection.size())) return false;
  // Primitives precede cuts, so a new primitive shifts every old cut
  // ordinal. Column identities are fixed by the verified opening.
  for (auto& k : d.binding) {
    if (k.row >= old) return fail(err, errc::malformed, k.row, "unknown basis row");
    if (r.appended && k.row >= np) {
      k.row += r.appended;
      ++r.shifted;
    }
  }
  for (auto& p : d.rows.selection) {
    if (p.row >= old) return fail(err, errc::malformed, p.row, "unknown payment row");
    if (p.row >= np) p.row += r.appended;
  }
  if (!d.rows.selection.empty() &&
      !check_hybrid_packing(d.bank, slate(d.rows), memory, work, d.packing, err)) return false;
  d.points = counter_points{memory};
  d.progress.temporal = {};
  r.append_work = work.used - start;
  return true;
}

bool part(const opening& o, const char* dir, const char* dest, bool original, memory_budget& memory,
          topology_bound_meter& work, error& err) noexcept {
  if (!copy_input(dir, "/source.pb", dest, memory, work, err) ||
      (o.witness && !copy_input(dir, "/witness.pb", dest, memory, work, err)))
    return false;
  return output_file(
      dest, "/proof.txt",
      [&](io::byte_sink sink) noexcept {
        if (original)
          return work.take(o.v.receipt.size()) &&
                 sink.write({reinterpret_cast<const char*>(o.v.receipt.data()), o.v.receipt.size()});
        const auto& d = o.data;
        if (d.rows.selection.empty())
          return fail(err, errc::malformed, 0,
                      "joint refit requires a positive contribution from each partition");
        hybrid_packing checked{memory};
        return check_hybrid_packing(d.bank, slate(d.rows), memory, work, checked, err) &&
               write_widened(sink, o.v.proof, o.v.expected, d.rows, checked, 0, 0, memory, work, err);
      },
      err);
}

bool prepare_transfer(opening& a, const opening& b, const options& q, refit_history* history, report& r, memory_budget& memory,
                      topology_bound_meter& work, error& err) noexcept {
  dependency_transfer merged{memory};
  auto& d = a.data;
  if (!transfer_dependencies(a.v.input, a.source(), b.source(), &d.binding, memory, work, merged, err,
                             q.mode == "shapes", q.deduplicate))
    return false;
  if (history && !history->transfer(merged, work, err)) return false;
  if (q.selective) {
    // Compare the predicted dependency loss with the actual transfer.
    // A transferable row can still be priced out by the child packing.
    const auto& donor = b.data.rows;
    if (!work.take(donor.selection.size())) return false;
    for (auto pick : donor.selection) {
      if (pick.row >= merged.donor_rows.size())
        return fail(err, errc::malformed, pick.row, "missing transfer entry for paid donor row");
      if (merged.donor_rows[pick.row] == SIZE_MAX) {
        ++r.transfer_unpaid;
        r.transfer_unpaid_cuts += pick.row >= donor.primitives.size();
      }
    }
    if (r.transfer_unpaid_cuts != r.rotation.lost_cuts ||
        r.transfer_unpaid - r.transfer_unpaid_cuts != r.rotation.lost_rows)
      return fail(err, errc::malformed, 0, "rotation transfer disagrees with paid dependency audit");
  }
  r.duplicate_primitives = merged.duplicate_primitives;
  r.duplicate_cuts = merged.duplicate_cuts;
  r.retained_aliases = merged.retained_aliases;
  r.dedup_work = merged.dedup_work;
  r.shared = merged.shared_blocks;
  r.connectors = merged.connectors;
  r.dropped_bridges = merged.dropped_bridges;
  r.dropped_incidence = merged.dropped_incidence;
  r.dropped_cuts = merged.dropped_cuts;
  r.dropped_other = merged.dropped_other;
  d.rows = static_cast<wide_recipe&&>(merged.rows);
  d.binding = static_cast<buffer<hybrid_basis_index>&&>(merged.binding);
  d.bank = hybrid_bank{memory};
  // History points and leaves were checked on the old inequalities only.
  d.points = counter_points{memory};
  d.progress.temporal = {};
  return rebuild(a.v, d.rows, d.bank, memory, work, err);
}

// A feasible packing on either constituent is feasible on the union after
// translation. Use the larger exact rational charge to start full pricing.
bool joint_warm(opening& a, opening& b, report& r, memory_budget& memory, topology_bound_meter& work,
                error& err) noexcept {
  discovery_state* sources[]{&a.data, &b.data};
  for (auto* d : sources) {
    if (!d->rows.selection.empty() &&
        !check_hybrid_packing(d->bank, slate(d->rows), memory, work, d->packing, err))
      return false;
  }
  auto& d = a.data;
  auto& e = b.data;
  if (e.rows.selection.empty() ||
      (!d.rows.selection.empty() && __uint128_t(d.packing.numerator) * e.packing.denominator >=
                                        __uint128_t(e.packing.numerator) * d.packing.denominator))
    return true;
  if (!work.take(e.rows.selection.size()) || !work.take(e.binding.size())) return false;
  r.from_donor = true;
  d.rows.selection = static_cast<buffer<topology_weight_selection>&&>(e.rows.selection);
  for (auto& pick : d.rows.selection)
    pick.row += d.bank.rows.size();
  d.binding = static_cast<buffer<hybrid_basis_index>&&>(e.binding);
  for (auto& k : d.binding) {
    k.row += d.bank.rows.size();
    if (k.column >= e.bank.sites) k.column += d.bank.columns - d.bank.sites;
  }
  return true;
}

bool distribute(opening& a, opening& b, hybrid_repack& opt, bool joint, topology_bound_meter& work,
                error& err) noexcept {
  auto& r = a.data.rows;
  if (!joint) {
    r.selection = static_cast<buffer<topology_weight_selection>&&>(opt.selected);
    return true;
  }
  r.selection.clear();
  b.data.rows.selection.clear();
  if (!work.take(opt.selected.size())) return false;
  const auto offset = a.data.bank.rows.size();
  for (auto p : opt.selected) {
    if (p.row < offset) {
      if (!r.selection.push(p, err)) return false;
    } else {
      p.row -= offset;
      if (!b.data.rows.selection.push(p, err)) return false;
    }
  }
  return true;
}

// The site dual is shared. Occurrence prices belong to one partition and
// must be returned to its original column order before local separation.
struct local_search {
  memory_budget& memory;
  portfolio_search search{memory};
  portfolio_report stats{};
  wide_recipe deferred{memory};
  size_t initial{};
  bool extend(opening& o, const hybrid_repack& opt, size_t offset, uint64_t pass, size_t& added,
              topology_bound_meter& work, error& err, const options& q, bool rescan = false) noexcept {
    auto& d = o.data;
    const auto first = d.rows.primitives.size();
    if (!pass && !rescan) initial = first;
    buffer<double> local{memory, true}, empty{memory, true};
    if (!work.take(d.bank.columns) || !local.resize(d.bank.columns, err)) return false;
    if (offset > opt.dual.size() || local.size() > opt.dual.size() - offset)
      return fail(err, errc::malformed, offset, "insufficient joint prices");
    for (size_t j = 0; j < local.size(); ++j)
      local[j] = opt.dual[j < d.bank.sites ? j : j + offset];
    if (rescan) {
      if (!rescan_depth(o.v.input, o.v.structure, o.v.weights, d.bank, d.rows, local, deferred,
                        search, stats, work, err)) return false;
    } else if (q.sweeps) {
      const auto policy = q.nominate == "direct" ? depth_menu::direct :
                          q.nominate == "first" ? depth_menu::first : depth_menu::all;
      uint64_t start{};
      if (!checked_add(d.progress.pass, stats.rounds, start))
        return fail(err, errc::overflow, pass, "separator pass overflow");
      if (!extend_depth(o.v.input, o.v.structure, o.v.weights, d.bank, d.rows, local, start,
                        q.sweeps, policy, search, stats, work, err, q.rescan ? &deferred : nullptr))
        return false;
    } else {
      wide_recipe menu{memory};
      search.portable = q.portable && q.complements;
      search.dual_shapes = q.dual_shapes;
      search.star_shapes = q.star_shapes;
      if (!search.generate(o.v.input, o.v.structure, d.bank, d.rows, local, empty, d.progress.pass + pass,
                           {16, 12000, 1500}, menu, stats, work, err, true,
                           q.projections || q.dual_shapes ? &d.points : nullptr,
                           q.contacts, q.mixed, q.complements) ||
          !extend_portfolio(d.rows, menu, memory, work, err) ||
          !search.admitted(d.rows, first, stats, work, err))
        return false;
    }
    added = d.rows.primitives.size() - first;
    if (!added) return true;
    d.points = counter_points{memory};
    d.progress.temporal = {};
    if (q.incremental)
      return extend_checked_primitives(o.v.input, o.v.structure, o.v.weights, d.rows, first,
                                       memory, work, d.bank, err, nullptr, nullptr);
    d.bank = hybrid_bank{memory};
    return rebuild(o.v, d.rows, d.bank, memory, work, err);
  }
  bool observe(const opening& o, report& r, topology_bound_meter& work, error& err) noexcept {
    const auto& rows = o.data.rows;
    if (!search.observe(rows, stats, work, err) || !work.take(rows.selection.size())) return false;
    for (auto pick : rows.selection)
      r.payments += pick.row >= initial && pick.row < rows.primitives.size();
    return true;
  }
};

// Append to both local banks before another global solve. Both the basis
// rows and the exact payment slate move past inserted rows.
bool feedback(opening& a, opening& b, hybrid_bank& both, hybrid_repack& opt, hybrid_carry& carry,
              const options& q, report& r, refit_history* history, memory_budget& memory, topology_bound_meter& work,
              error& err) noexcept {
  const bool joint = q.mode == "joint";
  auto& d = a.data;
  auto& bank = joint ? both : d.bank;
  local_search left{memory}, right{memory};
  const history_part ha{a.v, a.data.rows, a.data.bank}, hb{b.v, b.data.rows, b.data.bank};
  if (history && !history->record(ha, joint ? &hb : nullptr, opt, r.fit, work, err)) return false;
  r.initial = opt.packing.lower;
  // A rescan fits only the deferred rows that violate the smaller
  // solution. Carry the basis to both fits without reopening the bank.
  const uint64_t stages = q.rescan ? 2 : 1;
  wide_job rounding{memory};
  rounding.mod_limit = 64;
  rounding.mod_passes = q.dual_shapes ? 2 : 0;
  for (uint64_t turn = 0; turn < q.rounds * stages + rounding.mod_passes; ++turn) {
    const auto pass = turn / stages;
    const bool cuts = pass >= q.rounds;
    const bool rescan = turn % stages;
    if (rescan) {
      if (left.deferred.primitives.empty()) continue;
      ++r.rescans;
      r.scanned += left.deferred.primitives.size();
    }
    const auto before = work.used;
    const auto n = d.rows.primitives.size(), m = b.data.rows.primitives.size(), split = d.bank.rows.size();
    const auto offset = d.bank.columns - d.bank.sites;
    buffer<hybrid_basis_index> keys{memory, true};
    if (!discovery_keys(bank, carry, joint ? bank.rows.size() : n, keys, memory, work, err)) return false;
    size_t x{}, y{};
    if (cuts) {
      // Price each pass on the preceding checked fit. Rounding accepts
      // primitive operands only, so no cut depends on an earlier cut.
      if (!separate_modular(bank, d.rows, opt, rounding, memory, work, err)) return false;
      r.cut_passes = rounding.mod_attempts;
      r.cut_candidates = rounding.mod_candidates;
      r.cut_added = rounding.mod_added;
      if (bank.rows.size() > split) {
        ++r.cut_refits;
        d.points = counter_points{memory};
        d.progress.temporal = {};
      }
    } else if (!left.extend(a, opt, 0, pass, x, work, err, q, rescan) ||
               (joint && !right.extend(b, opt, offset, pass, y, work, err, q))) return false;
    if (!x && !y && bank.rows.size() == split) {
      r.generated += work.used - before;
      if (rescan) r.scan_work += work.used - before;
      // Even a duplicate-only batch advances the parent cursors. Keep
      // moving within the requested horizon without pricing unchanged rows.
      if (q.sweeps || q.dual_shapes || q.star_shapes) continue;
      break;
    }
    // The incremental inverse only supports primitive insertion. Reset
    // it on cut appends but preserve the old named basis, including zeros.
    if (!q.incremental || cuts) carry = hybrid_carry{memory};
    if (joint) {
      both = hybrid_bank{memory};
      if (!unite(d.bank, b.data.bank, both, work, err)) return false;
    }
    if (!work.take(keys.size())) return false;
    for (auto& k : keys) {
      if (joint && k.row >= split + m) k.row += y;
      if (k.row >= n) k.row += x;
    }
    buffer<topology_weight_selection> warm{memory, true};
    if (!work.take(d.rows.selection.size()) || (joint && !work.take(b.data.rows.selection.size()))) return false;
    for (auto pick : d.rows.selection)
      if (!warm.push(pick, err)) return false;
    if (joint)
      for (auto pick : b.data.rows.selection) {
        pick.row += d.bank.rows.size();
        if (!warm.push(pick, err)) return false;
      }
    r.generated += work.used - before;
    completion_stats stats{};
    const completion_append extension{n, x, joint ? split + m : 0, y};
    if (!complete_refit(bank, {warm.data(), warm.size()}, keys.empty() ? nullptr : &keys,
                        joint ? bank.rows.size() : d.rows.primitives.size(), memory, work, opt, stats, err,
                        &carry, q.fast, q.incremental && !cuts ? &extension : nullptr))
      return false;
    if (!opt.available || !opt.packing.denominator)
      return fail(err, errc::malformed, pass, "no checked packing after separator feedback");
    if (!distribute(a, b, opt, joint, work, err)) return false;
    if (history && !history->record(ha, joint ? &hb : nullptr, opt, stats, work, err)) return false;
    ++r.rounds;
    r.added_a += x;
    r.added_b += y;
    r.payments = 0;
    r.extra_pivots += stats.pivots;
    r.extra_pricing += stats.work;
    r.round_restarts += stats.basis_used;
    r.round_full += stats.full_scans;
    r.round_partial += stats.partial_scans;
    r.round_priced += stats.priced_rows;
    r.attempts += stats.reuse_attempted;
    r.reused += stats.reused;
    r.fallback += stats.reuse_fallback;
    r.reuse_work += stats.reuse_work;
    r.reuse_basics += stats.reuse_basics;
    r.reuse_zero += stats.reuse_zero;
    r.reuse_slots += stats.reuse_slots;
    r.fit.converged &= stats.converged;
    r.fit.limited |= stats.limited;
    r.fit.violations += stats.violations;
    if (!left.observe(a, r, work, err) || (joint && !right.observe(b, r, work, err))) return false;
    if (rescan) {
      r.supplemented += x;
      r.scan_work += work.used - before;
      r.scan_pricing += stats.work;
      r.scan_pivots += stats.pivots;
      r.scan_reused += stats.reused;
    }
  }
  r.proposals = left.stats;
  r.final_rows = bank.rows.size();
  return true;
}

// The inner certification transaction produces the premises of the new
// partition. Keep it private. Only the outer transaction publishes a proof.
struct rotation_stage {
  const transaction& tx;
  path pathname{};
  bool cleanup() noexcept {
    if (!*pathname) return true;
    const auto fd = tx.temp.descriptor();
    const auto status = io::remove_child(fd, "proposal.txt");
    if (!remove_part(fd, "premise") || (status && status != ENOENT)) return false;
    *pathname = 0;
    return true;
  }
  ~rotation_stage() { (void)cleanup(); }
};

// A rejected rotation has already priced the full parent. Continue from
// that very basis and price vector, including any requested growth rounds.
bool finish_fit(rotation_stage& stage, const options& q, const char* base,
                opening& a, opening& b, hybrid_bank& both, hybrid_repack& opt,
                hybrid_carry& carry, refit_history* history, report& r,
                memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  auto& d = a.data;
  const auto& tx = stage.tx;
  const bool joint = q.mode == "joint";
  if (!feedback(a, b, both, opt, carry, q, r, history, memory, work, err) ||
      (history && !history->finish(r.history, work, err)))
    return false;
  if (q.catalog) {
    wide_job dump{memory};
    if (!snapshot_counter(d.bank, d.rows, dump, work, err) || !work.take(dump.checkpoint.size()) ||
        !output_file(tx.root, "/BANK1", [&](io::byte_sink sink) noexcept {
          return sink.write({reinterpret_cast<const char*>(dump.checkpoint.data()), dump.checkpoint.size()});
        }, err)) return false;
    r.catalog_bytes = dump.checkpoint.size();
  }
  r.numerator = opt.packing.numerator;
  r.denominator = opt.packing.denominator;
  r.lower = opt.packing.lower;
  if (joint) {
    r.paid = d.rows.selection.size();
    r.other_paid = b.data.rows.selection.size();
    if (q.allow_single && (bool(r.paid) != bool(r.other_paid))) {
      // A solved joint LP can still select just one partition. Publish
      // exactly that ordinary receipt. Never manufacture a second part.
      auto& winner = r.paid ? a : b;
      const auto* dir = r.paid ? q.target : q.donor;
      r.sole = r.paid ? 1 : 2;
      r.sole_floor = winner.v.expected.lower;
      r.original = r.lower < r.sole_floor;
      if (::unlinkat(tx.temp.descriptor(), "part-0", AT_REMOVEDIR) ||
          ::unlinkat(tx.temp.descriptor(), "part-1", AT_REMOVEDIR))
        return fail(err, errc::io, 0, "cannot close empty joint staging directories");
      return (!winner.plan || copy_input(dir, "/plan.txt", tx.root, memory, work, err)) &&
             part(winner, dir, tx.root, r.original, memory, work, err);
    }
    return part(a, q.target, tx.a, false, memory, work, err) &&
           part(b, q.donor, tx.b, false, memory, work, err);
  }
  d.progress.pass += q.sweeps || q.dual_shapes || q.star_shapes ? r.proposals.rounds : r.rounds;
  r.paid = d.rows.selection.size();
  r.original = r.lower < r.before;
  if ((a.plan && !copy_input(base, "/plan.txt", tx.a, memory, work, err)) ||
      !part(a, base, tx.a, r.original, memory, work, err)) return false;
  d.progress.pack_n = r.numerator;
  d.progress.pack_d = r.denominator;
  d.progress.stale = 0;
  d.keep.clear();
  path file{};
  bool oversize{};
  if (!filename(file, tx.a, "/discovery.bin", err) ||
      !save_discovery(file, a.v.expected, d.rows, d.bank, carry, d.keep, d.history, d.points,
                      nullptr, d.progress, memory, work, err, a.v.weights.rows.size(), &oversize))
    return false;
  r.checkpoint = !oversize;
  return stage.cleanup() || fail(err, errc::io, 0, "cannot remove rotation inputs");
}

// Both the generator and the nested checker draw from the outer work
// allowance. First price the original bank before selecting any moved sites.
bool acquire(rotation_stage& stage, const options& q, opening& parent, opening& rotated,
             report& r, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  auto& v = parent.v;
  auto& d = parent.data;
  path plan{}, source{}, witness{};
  if (!filename(stage.pathname, stage.tx.root, "/premise", err) ||
      !filename(plan, stage.tx.root, "/proposal.txt", err) ||
      !filename(source, q.target, "/source.pb", err) ||
      (parent.witness && !filename(witness, q.target, "/witness.pb", err))) return false;
  {
    hybrid_repack opt{memory};
    hybrid_carry carry{memory};
    completion_stats stats{};
    topology_structure_bank proposed{memory};
    const auto* binding = q.cold || d.binding.empty() ? nullptr : &d.binding;
    if (!complete_refit(d.bank, q.cold ? topology_weight_slate_view{} : slate(d.rows), binding,
                        d.rows.primitives.size(), memory, work, opt, stats, err,
                        q.selective ? &carry : nullptr, q.fast))
      return false;
    if (!opt.available || !opt.packing.denominator)
      return fail(err, errc::malformed, 0, "cannot rotate without a checked parent packing");
    refit_history log{memory};
    const history_part original{v, d.rows, d.bank};
    if ((q.history && !log.start(stage.tx.root, "full", original, nullptr, work, err)) ||
        !distribute(parent, rotated, opt, false, work, err)) return false;
    const rotation_costs costs{v.weights, d.rows, q.directional, q.portable};
    if (!rotate_structure(v.input, v.structure, d.bank, opt.dual, size_t(q.rotations), q.seed,
                          memory, work, proposed, r.rotation, err, q.selective ? &costs : nullptr))
      return false;
    if (!r.rotation.rotated) {
      if (!q.selective)
        return fail(err, errc::malformed, 0, "no eligible site exchange for rotation");
      r.acquisition_work = work.used;
      r.before = v.expected.lower;
      r.target_rows = d.bank.rows.size();
      r.fit = stats;
      hybrid_bank unused{memory};
      return finish_fit(stage, q, q.target, parent, rotated, unused, opt, carry,
                        q.history ? &log : nullptr, r, memory, work, err);
    }
    if (q.history) {
      // The parent and child have different occurrence coordinates. Seal
      // the parent independently before the second history starts.
      if (!log.record(original, nullptr, opt, stats, work, err) ||
          !log.finish(r.parent_history, work, err)) return false;
      const auto root = stage.tx.temp.descriptor();
      if (::syscall(SYS_renameat2, root, "HISTORY.tsv", root, "PARENT.tsv", RENAME_NOREPLACE))
        return fail(err, errc::io, 0, "cannot preserve rotation parent history");
    }
    if (!output_file(stage.tx.root, "/proposal.txt", [&](io::byte_sink sink) noexcept {
          return write_rotation_plan(sink, proposed, work, err);
        }, err)) return false;
  }
  const auto now = clock_ns();
  if (!now || now >= work.deadline_ns || !work.take(0)) return false;
  certificate_options options{};
  options.out = stage.pathname;
  options.source = source;
  options.witness = parent.witness ? witness : nullptr;
  options.plan = plan;
  options.improve = false;
  options.memory_mib = (memory.limit() - memory.current()) >> 20;
  options.seconds = (work.deadline_ns - now) / 1'000'000'000;
  options.work = (work.limit - work.used) / 2;
  // Avoid asking an optional exact subproblem on a small input to
  // consume the allowance intended for the subsequent row search.
  constexpr uint64_t per_site = 50'000'000;
  if (v.input.sites < options.work / per_site)
    options.work = v.input.sites * per_site;
  options.verify_work = options.work;
  certificate_result result{};
  if (!options.seconds || !options.work || !options.memory_mib)
    return fail(err, errc::resource_limit, work.used, "insufficient rotation budget");
  if (!certify_directory(options, result, err) ||
      !work.take(result.certify_work) || !work.take(result.verify_work)) return false;
  r.opening_work = result.certify_work;
  r.opening_check = result.verify_work;
  r.peak = result.peak_bytes + memory.current();
  auto& fresh = rotated.v;
  if (!open_refit_input(stage.pathname, fresh, rotated.witness, rotated.plan, memory, work, err))
    return false;
  if (!rotated.plan || fresh.structure.blocks.size() != v.structure.blocks.size())
    return fail(err, errc::malformed, 0, "incomplete rotated frame");
  if (q.selective) {
    // PLAN2 floors are targets. A constrained opening can produce a
    // valid certificate without reaching them. Recheck the assumptions
    // of the winning comparison before transferring its dependencies.
    if (!work.take(fresh.structure.blocks.size())) return false;
    for (size_t i = 0; i < fresh.structure.blocks.size(); ++i)
      if (fresh.structure.blocks[i].lower < v.structure.blocks[i].lower)
        return fail(err, errc::resource_limit, i, "rotated opening lost a protected block floor");
    if (fresh.structure.intrinsic < r.rotation.after)
      return fail(err, errc::resource_limit, 0, "rotated opening missed the selected floor");
  }
  // The target has no saved search. Provide one independently checked
  // bridge per new block, then transfer compatible rows by original sites.
  auto& terms = rotated.data.rows.primitives;
  const auto size = fresh.structure.blocks.size() + fresh.structure.clauses.size() +
                    fresh.weights.rows.size();
  if (!work.take(size) || !terms.reserve(size, err)) return false;
  for (size_t i = 0; i < fresh.structure.blocks.size(); ++i)
    if (!terms.push({hybrid_kind::bridge, i}, err)) return false;
  for (size_t i = 0; i < fresh.structure.clauses.size(); ++i)
    if (!terms.push({hybrid_kind::clause, i}, err)) return false;
  for (size_t i = 0; i < fresh.weights.rows.size(); ++i)
    if (fresh.weights.rows[i].excess.numerator && !terms.push({hybrid_kind::weight, i}, err)) return false;
  if (q.directional &&
      !append_rotation_connectors(v.input, v.structure, fresh.structure, rotated.data.rows,
                                  memory, work, err, q.portable)) return false;
  return rebuild(fresh, rotated.data.rows, rotated.data.bank, memory, work, err);
}

bool price(const options& q, const transaction& tx, report& r, memory_budget& memory,
           topology_bound_meter& work, error& err) noexcept {
  opening a{memory}, b{memory};
  rotation_stage stage{tx};
  const auto* base = q.target;
  if (q.rotations) {
    if (!b.read(q.target, q.bank, q.fast, memory, work, err) ||
        !acquire(stage, q, b, a, r, memory, work, err)) return false;
    if (!r.rotation.rotated) return true;
    base = stage.pathname;
    r.acquisition_work = work.used;
  } else if (!a.read(base, q.bank, q.fast, memory, work, err)) return false;
  const auto pin_parent = [&](const opening& input, char (&dst)[65]) noexcept {
    ogi::sha256_digest hash{};
    if (!work.take(input.v.receipt.size()) ||
        !ogi::sha256({input.v.receipt.data(), input.v.receipt.size()}, hash)) return false;
    constexpr char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof(hash.bytes); ++i) {
      dst[2*i] = hex[hash.bytes[i] >> 4];
      dst[2*i+1] = hex[hash.bytes[i] & 15];
    }
    return true;
  };
  const bool paired = q.donor || q.rotations;
  if (q.donor && !b.read(q.donor, q.other_bank, q.fast, memory, work, err)) return false;
  if (r.campaign) {
    auto& d = r.campaign->discovery;
    d.details.restore_ns = clock_ns() - r.campaign->elapsed_ns;
    d.details.restore_work = work.used;
    d.start_pass = a.data.progress.pass;
    if (!pin_parent(a, r.campaign->prior_proof_sha256) ||
        (q.donor && !pin_parent(b, r.campaign->donor_proof_sha256))) return false;
  }
  auto& d = a.data;
  r.before = a.v.expected.lower;
  r.target_rows = d.bank.rows.size();
  const bool joint = q.mode == "joint";
  if (q.append && !append_catalog(a, q.append, r, memory, work, err)) return false;
  hybrid_bank both{memory};
  refit_history log{memory};
  auto* history = q.history ? &log : nullptr;
  const history_part ha{a.v, a.data.rows, a.data.bank}, hb{b.v, b.data.rows, b.data.bank};
  if (history && !history->start(tx.root, q.rotations ? string_view{"transfer"} : q.mode,
                                  ha, paired ? &hb : nullptr, work, err)) return false;
  if (paired) {
    const auto& x = a.v.expected;
    const auto& y = b.v.expected;
    if (!x.identity || !y.identity || !same_digest(x.observation, y.observation) ||
        !same_digest(x.reference, y.reference) || x.sites != y.sites || x.leaves != y.leaves ||
        x.base != y.base)
      return fail(err, errc::malformed, 0, "refit observation or reference mismatch");
    r.donor_lower = y.lower;
    r.donor_rows = b.data.bank.rows.size();
    if (joint) {
      if (!unite(d.bank, b.data.bank, both, work, err) ||
          (!q.cold && !joint_warm(a, b, r, memory, work, err)))
        return false;
    } else if (!prepare_transfer(a, b, q, history, r, memory, work, err))
      return false;
  }
  hybrid_repack opt{memory};
  hybrid_carry carry{memory};
  const auto* binding = q.cold || d.binding.empty() ? nullptr : &d.binding;
  if (!complete_refit(joint ? both : d.bank, q.cold ? topology_weight_slate_view{} : slate(d.rows), binding,
                      joint ? both.rows.size() : d.rows.primitives.size(), memory, work, opt, r.fit, err,
                      joint && !q.rounds ? nullptr : &carry, q.fast))
    return false;
  if (!opt.available || !opt.packing.denominator)
    return fail(err, errc::malformed, 0, "no checked packing available for refit");
  if (r.campaign) r.campaign->discovery.details.startup_work = work.used;
  return distribute(a, b, opt, joint, work, err) &&
         finish_fit(stage, q, base, a, b, both, opt, carry, history, r, memory, work, err);
}

bool replay(const options& q, const transaction& tx, report& r, memory_budget& memory,
            topology_bound_meter& work, error& err) noexcept {
  if (q.mode == "joint" && !r.sole) {
    joint_certificate_result proof{};
    if (!write_joint_certificate(tx.root, 2, memory, work, proof, err)) return false;
    r.verification = work.used;
    r.shared_sites = proof.shared;
    r.verified = proof.lower;
    r.upper_known = proof.upper_available;
    r.upper = proof.upper;
    return (proof.lower == r.lower &&
            __uint128_t(proof.numerator) * r.denominator == __uint128_t(r.numerator) * proof.denominator) ||
           fail(err, errc::malformed, 0, "joint proof disagrees with refit");
  }
  certificate_options checked{};
  certificate_result proof{};
  const auto now = clock_ns();
  if (!now || now >= work.deadline_ns) return false;
  checked.out = tx.root;
  checked.verify_work = q.verification;
  checked.seconds = 1 + (work.deadline_ns - now - 1) / 1'000'000'000;
  checked.memory_mib = q.mib;
  if (!verify_certificate(checked, proof, err)) return false;
  if (r.campaign) {
    auto& c = *r.campaign;
    c.verified = proof.verified;
    c.verify_work = proof.verify_work;
    c.replay_ns = proof.replay_ns;
    __builtin_memcpy(c.source_sha256, proof.source_sha256, sizeof(c.source_sha256));
    __builtin_memcpy(c.proof_sha256, proof.proof_sha256, sizeof(c.proof_sha256));
    __builtin_memcpy(c.observations_sha256, proof.observations_sha256, sizeof(c.observations_sha256));
    __builtin_memcpy(c.reference_sha256, proof.reference_sha256, sizeof(c.reference_sha256));
  }
  r.verification = proof.verify_work;
  if (proof.peak_bytes > r.peak) r.peak = proof.peak_bytes;
  r.verified = proof.verified.lower_bound;
  r.upper_known = proof.verified.upper_available;
  r.upper = proof.verified.upper_bound;
  r.version = proof.verified.proof_version;
  const auto prior = r.sole ? r.sole_floor : r.before;
  return (proof.verified.lower_available && r.verified == (r.original ? prior : r.lower)) ||
         fail(err, errc::malformed, 0, "standalone proof disagrees with refit");
}
} // namespace

bool frontier_refit(const certificate_options& in, unsigned rounds, certificate_result& out, error& err,
                    const char* donor) noexcept {
  out = {};
  options q{};
  q.target = in.resume;
  q.out = in.out;
  q.donor = donor;
  q.deduplicate = donor != nullptr;
  q.mode = donor ? "transfer" : "full";
  q.fast = q.incremental = true;
  q.nominate = "all";
  q.dual_shapes = in.campaign.dual_shapes;
  q.star_shapes = in.campaign.star_shapes;
  q.sweeps = q.dual_shapes || q.star_shapes || !rounds ? 0 : 4;
  q.rounds = rounds;
  q.units = in.work;
  q.verification = in.verify_work;
  q.mib = in.memory_mib;
  q.seconds = in.seconds;
  topology_bound_meter work{q.units}, verify{q.verification};
  const auto start = clock_ns();
  uint64_t bytes{}, duration{};
  if (!q.target || !q.out || (!rounds && !donor) || (donor && (q.dual_shapes || q.star_shapes)) ||
      (q.dual_shapes && q.star_shapes) ||
      !start || !checked_mul(q.mib, 1ULL << 20, bytes) ||
      bytes > SIZE_MAX || bytes > UINT64_MAX / 2 || !checked_mul(q.seconds, 1'000'000'000, duration) ||
      !checked_add(start, duration, work.deadline_ns))
    return fail(err, errc::malformed, 0, "invalid frontier refit");
  verify.deadline_ns = work.deadline_ns;
  memory_budget memory{bytes};
  transaction tx{};
  report r{};
  r.campaign = &out;
  out.elapsed_ns = start;
  if (!tx.start(q, err) || !price(q, tx, r, memory, work, err) || !work.take(0) ||
      !replay(q, tx, r, memory, verify, err) || !work.take(0)) {
    if (err.code == errc::none || work.stop != topology_bound_stop::none)
      return fail(err, errc::resource_limit, work.used, "insufficient frontier refit budget");
    return false;
  }
  out.elapsed_ns = clock_ns() - start;
  out.peak_bytes = memory.peak() > r.peak ? memory.peak() : r.peak;
  out.starter_lower = r.before;
  out.improvement_work = work.used;
  out.improved = r.verified > r.before;
  out.improvement_status = out.improved ? "verified" : "unchanged";
  auto& d = out.discovery;
  d.restored = true;
  d.checkpointed = r.checkpoint;
  d.state_rows = r.final_rows;
  d.pack_n = r.numerator;
  d.pack_d = r.denominator;
  d.passes = r.proposals.rounds;
  d.solves = 1 + r.rounds;
  d.details.requested_portfolios = rounds != 0;
  d.details.portfolios = r.proposals;
  path file{};
  return filename(file, tx.root, "/RESULT.json", err) &&
         write_portfolio_result(file, out, err) && tx.publish(q.out, err);
}

int certificate_refit_cli(int argc, char** argv, io::byte_sink output, io::byte_sink diagnostics) noexcept {
  constexpr char usage[] =
      "usage: larch3 refit --resume DIR --out NEW [--bank BANK1 | --append BANK1] [--catalog]\n"
      "                    [--cold] [--rounds N]\n"
      "                    [--sweeps 1|2|4 [--nominate all|first|direct [--rescan]]] [--portable]\n"
      "                    [--donor DIR [--donor-bank BANK1] [--mode shapes|transfer|joint] [--allow-single]]\n"
      "                    [--fast] [--incremental] [--history] [--deduplicate]\n"
      "                    [--projections [--contacts | --mixed [--complements]] | --dual-shapes | --star-shapes]\n"
      "                    [--rotate N [--seed S] [--selective [--directional]]]\n"
      "                    [--work N] [--verify-work N] [--seconds N] [--memory-mib N]\n"
      "Price the complete checkpoint or receipt. With a donor, transfer checked rows by default.\n"
      "Use --catalog to save BANK1. Use --append to check an expanded catalog against a single parent.\n"
      "Use --rounds N to feed common prices back to each local separator and refit.\n"
      "Use --sweeps with --rounds for incidence-only batches on one bank, implying --incremental.\n"
      "Keep all by default, or nominate the first 64 or 64 largest checked price deficits per batch.\n"
      "With first or direct, --rescan checks omitted rows once at the smaller fit and adds violations.\n"
      "Use --fast for partial pricing with full checks and --history for HISTORY.tsv.\n"
      "Use --incremental with --rounds to try carrying the numerical basis across additions.\n"
      "Use --deduplicate during transfer. --rotate N creates a new partition from one input.\n"
      "Use --rotate 1 --selective to keep the current partition if no swap qualifies.\n"
      "Add --directional to probe the value of rows returning to the original partition.\n"
      "Add --portable for larger supports from alternating block partitions (--directional or --complements).\n"
      "Use --projections with --rounds on one bank to explore saved site hints.\n"
      "Use --dual-shapes with --rounds on one bank for contrast and four-site searches, then two cut passes.\n"
      "Use --star-shapes with --rounds on one bank for triples and up to six conflicting splits.\n"
      "Add --contacts to explore rare pairs and complete them to triples.\n"
      "Use --mixed to keep pairs alongside contact triples and --complements to diversify over prices.\n"
      "Use --allow-single in joint mode to issue an ordinary proof if just one part pays.\n"
      "Use --cold to discard basis and payment hints. Replay joint output with verify --joint NEW.\n";
  const auto problem = [&](const char* msg) noexcept {
    if (diagnostics.write("larch3: ") && diagnostics.write(msg) && diagnostics.write("\n"))
      (void)diagnostics.flush();
    return 2;
  };
  if (argc == 3 && string_view{argv[2]} == "--help") return output.write(usage) && output.flush() ? 0 : 2;
  options q{};
  if (!parse(argc, argv, q)) return problem(usage);
  topology_bound_meter work{q.units}, verify{q.verification};
  const auto start = clock_ns();
  uint64_t bytes{}, duration{};
  if (!start || !checked_mul(q.mib, 1ULL << 20, bytes) || bytes > SIZE_MAX || bytes > UINT64_MAX / 2 ||
      !checked_mul(q.seconds, 1'000'000'000, duration) || !checked_add(start, duration, work.deadline_ns))
    return problem("invalid refit limits");
  verify.deadline_ns = work.deadline_ns;
  error err{};
  memory_budget memory{bytes};
  transaction tx{};
  report r{};
  if (!tx.start(q, err) || !price(q, tx, r, memory, work, err) || !work.take(0) ||
      !replay(q, tx, r, memory, verify, err))
    return problem(err.code == errc::none ? "refit or verification limit reached" : err.message);
  r.used = work.used;
  if (memory.peak() > r.peak) r.peak = memory.peak();
  const auto end = clock_ns();
  if (!end || end >= work.deadline_ns) return problem("refit deadline reached");
  r.elapsed = end - start;
  if (!output_file(
          tx.root, "/RESULT.json", [&](io::byte_sink sink) noexcept { return r.write(q, sink); }, err) ||
      !tx.publish(q.out, err))
    return problem(err.message);
  return r.write(q, output) ? 0 : problem("cannot write refit report");
}
} // namespace matsen::larch3
