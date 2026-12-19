#include "larch3_certificate_refit.hpp"
#include "larch3_certificate_cli.hpp"
#include "topology_certify_complete.hpp"
#include "topology_certify_dependencies.hpp"
#include "topology_certify_discovery_state.hpp"
#include "topology_certify_round.hpp"
#include "topology_certify_wide.hpp"
#include "topology_certify_wide_write.hpp"

#include <errno.h>
#include <fcntl.h>
#include <larch3/larch3_workspace.hpp>
#include <linux/fs.h>
#include <ogi/c_string_build.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/owned_temporary_directory.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/io/text_output.hpp>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifdef LARCH3_RESEARCH_CONTROLS
#include "larch3_certificate_join.hpp"
#include "topology_certify_history.hpp"
#include "topology_certify_rotate.hpp"
#include <ogi/io/json_writer.hpp>
#include <ogi/parse_decimal_u64.hpp>
#endif

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using namespace topology_receipt_detail;
using ogi::string_view;
using path = char[4096];

struct options {
  const char *target{}, *out{}, *donor{};
  uint64_t units{240'000'000'000ULL}, verification{120'000'000'000ULL}, mib{4096}, seconds{1200};
  uint64_t rounds{};
  uint8_t sweeps{};
  bool cold{}, fast{}, deduplicate{}, incremental{};
  bool dual_shapes{}, star_shapes{}, compact{}, repeated{}, weighted{}, round_cuts{}, proof_only{}, fresh_feedback{};
#ifdef LARCH3_RESEARCH_CONTROLS
  const char *bank{}, *other_bank{}, *append{};
  string_view mode{}, nominate{};
  uint64_t rotations{}, seed{};
  bool history{}, projections{}, allow_single{}, contacts{}, selective{}, catalog{};
  bool mixed{}, complements{}, directional{}, portable{}, rescan{}, propose_only{};
  bool joint() const noexcept { return mode == "joint"; }
#else
  static constexpr bool projections = false, contacts = false, mixed = false, complements = false;
  static constexpr bool joint() noexcept { return false; }
#endif

  bool custom_menu() const noexcept { return dual_shapes || star_shapes || compact || repeated || weighted; }
};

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

struct transaction {
  path root{};
#ifdef LARCH3_RESEARCH_CONTROLS
  path a{}, b{};
  bool stage_parts(error& err) noexcept;
  void clear_extras() noexcept;
#endif
  io::owned_temporary_directory temp{};
  bool done{};
  bool start(const options& q, error& err) noexcept {
    struct stat s{};
    if (!::lstat(q.out, &s) || errno != ENOENT || !filename(root, q.out, ".tmp.XXXXXX", err) ||
        temp.create(root))
      return fail(err, errc::io, 0, "refit requires a fresh output directory");
#ifdef LARCH3_RESEARCH_CONTROLS
    if (q.mode == "joint") return stage_parts(err);
#endif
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
#ifdef LARCH3_RESEARCH_CONTROLS
    clear_extras();
#endif
    clear_part(temp.descriptor());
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

#ifdef LARCH3_RESEARCH_CONTROLS
  bool read_catalog(const char*, memory_budget&, topology_bound_meter&, error&) noexcept;
#endif
  bool read(const char* dir, const options& q, memory_budget& memory, topology_bound_meter& work,
            error& err, bool donor = false) noexcept {
    path file{};
    if (!open_refit_input(dir, v, witness, plan, memory, work, err)) return false;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (const char* catalog = donor ? q.other_bank : q.bank)
      return read_catalog(catalog, memory, work, err);
#endif
    const bool proof_only = !donor && q.proof_only;
    if (!filename(file, dir, "/discovery.bin", err)) return false;
    struct stat s{};
    if (!proof_only && !::lstat(file, &s)) {
      return load_discovery(file, v.expected, v.input, v.structure, v.weights, data, memory, work, err, nullptr, q.fast);
    }
    if ((!proof_only && errno != ENOENT) || (v.expected.version != 5 && v.expected.version != 6))
      return fail(err, errc::malformed, 0, "refit needs a checkpoint or v5/v6 proof");
    return data.rows.decode(v.proof, memory, work, err) &&
           rebuild(v, data.rows, data.bank, memory, work, err);
  }
};

struct report {
  // Only the single-bank campaign needs the identity of the actual
  // bytes opened here. Never infer it from a parent's RESULT.json.
  certificate_result* campaign{};
  completion_stats fit{};
  portfolio_report proposals{};
  uint64_t before{}, numerator{}, denominator{}, lower{}, verified{}, peak{}, rounds{}, final_rows{};
  bool original{}, checkpoint{};
#ifdef LARCH3_RESEARCH_CONTROLS
  refit_history* log{};
  history_report history{}, parent_history{};
  rotation_report rotation{};
  uint64_t acquisition_work{}, opening_work{}, opening_check{};
  uint64_t appended{}, appended_cuts{}, shifted{}, append_work{}, catalog_bytes{};
  uint64_t duplicate_primitives{}, duplicate_cuts{}, retained_aliases{}, dedup_work{};
  uint64_t donor_lower{}, target_rows{}, donor_rows{}, shared{}, connectors{};
  uint64_t dropped_bridges{}, dropped_incidence{}, dropped_cuts{}, dropped_other{};
  uint64_t paid{}, other_paid{}, shared_sites{}, used{}, verification{}, elapsed{};
  bool from_donor{}, upper_known{};
  uint64_t initial{}, extra_pivots{}, extra_pricing{}, generated{}, payments{};
  uint64_t cut_passes{}, cut_candidates{}, cut_added{}, cut_refits{};
  uint64_t round_restarts{}, round_full{}, round_partial{}, round_priced{};
  uint64_t attempts{}, reused{}, fallback{}, reuse_work{}, reuse_basics{}, reuse_zero{}, reuse_slots{};
  uint64_t rescans{}, scanned{}, supplemented{}, scan_work{}, scan_pricing{}, scan_pivots{}, scan_reused{};
  uint64_t transfer_unpaid{}, transfer_unpaid_cuts{};
  uint64_t sole{}, sole_floor{};
  uint64_t upper{}, version{}, added_a{}, added_b{};
  bool write(const options&, io::byte_sink) const noexcept;
#endif
};

topology_weight_slate_view slate(const wide_recipe& r) noexcept {
  return {r.selection.data(), r.selection.size()};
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
                      "refit requires a positive contribution from each partition");
        hybrid_packing checked{memory};
        return check_hybrid_packing(d.bank, slate(d.rows), memory, work, checked, err) &&
               write_widened(sink, o.v.proof, o.v.expected, d.rows, checked, 0, 0, memory, work, err);
      },
      err);
}

#ifdef LARCH3_RESEARCH_CONTROLS
#include "larch3_research_refit_tools.inc"
#endif

bool prepare_transfer(opening& a, const opening& b, const options& q, report& r, memory_budget& memory,
                      topology_bound_meter& work, error& err) noexcept {
  dependency_transfer merged{memory};
  auto& d = a.data;
  bool shapes_only{};
#ifdef LARCH3_RESEARCH_CONTROLS
  shapes_only = q.mode == "shapes";
#endif
  if (!transfer_dependencies(a.v.input, a.source(), b.source(), &d.binding, memory, work, merged, err,
                             shapes_only, q.deduplicate))
    return false;
#ifdef LARCH3_RESEARCH_CONTROLS
  if (!audit_transfer(b, q, merged, r, work, err)) return false;
#endif
  d.rows = static_cast<wide_recipe&&>(merged.rows);
  d.binding = static_cast<buffer<hybrid_basis_index>&&>(merged.binding);
  d.bank = hybrid_bank{memory};
  // History points and leaves were checked on the old inequalities only.
  d.points = counter_points{memory};
  d.progress.temporal = {};
  return rebuild(a.v, d.rows, d.bank, memory, work, err);
}

bool distribute(opening& a, opening& b, hybrid_repack& opt, bool joint, topology_bound_meter& work,
                error& err) noexcept {
#ifdef LARCH3_RESEARCH_CONTROLS
  if (joint) return distribute_joint(a, b, opt, work, err);
#endif
  a.data.rows.selection = static_cast<buffer<topology_weight_selection>&&>(opt.selected);
  return true;
}

// The site dual is shared. Occurrence prices belong to one partition and
// must be returned to its original column order before local separation.
struct local_search {
  memory_budget& memory;
  portfolio_search search{memory};
  portfolio_report stats{};
#ifdef LARCH3_RESEARCH_CONTROLS
  wide_recipe deferred{memory};
#endif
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
#ifdef LARCH3_RESEARCH_CONTROLS
    if (rescan) {
      if (!rescan_depth(o.v.input, o.v.structure, o.v.weights, d.bank, d.rows, local, deferred,
                        search, stats, work, err)) return false;
    } else
#endif
    if (q.sweeps) {
      auto policy = depth_menu::all;
      wide_recipe* pending{};
#ifdef LARCH3_RESEARCH_CONTROLS
      if (q.nominate == "direct") policy = depth_menu::direct;
      if (q.nominate == "first") policy = depth_menu::first;
      if (q.rescan) pending = &deferred;
#endif
      uint64_t start{};
      if (!checked_add(d.progress.pass, stats.rounds, start))
        return fail(err, errc::overflow, pass, "separator pass overflow");
      if (!extend_depth(o.v.input, o.v.structure, o.v.weights, d.bank, d.rows, local, start,
                        q.sweeps, policy, search, stats, work, err, pending))
        return false;
    } else {
      wide_recipe menu{memory};
#ifdef LARCH3_RESEARCH_CONTROLS
      search.portable = q.portable && q.complements;
#endif
      search.dual_shapes = q.dual_shapes;
      search.star_shapes = q.star_shapes;
      search.compact = q.compact;
      search.repeated = q.repeated;
      search.weighted = q.weighted;
      if (!search.generate(o.v.input, o.v.structure, d.bank, d.rows, local, empty, d.progress.pass + pass,
                           {16, 12000, 1500}, menu, stats, work, err, true,
                           q.projections || q.dual_shapes || q.weighted ? &d.points : nullptr,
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
#ifdef LARCH3_RESEARCH_CONTROLS
    for (auto pick : rows.selection)
      r.payments += pick.row >= initial && pick.row < rows.primitives.size();
#endif
    return true;
  }
};

// Append to both local banks before another global solve. Both the basis
// rows and the exact payment slate move past inserted rows.
bool feedback(opening& a, opening& b, hybrid_bank& both, hybrid_repack& opt, hybrid_carry& carry,
              const options& q, report& r, memory_budget& memory, topology_bound_meter& work,
              error& err) noexcept {
  const bool joint = q.joint();
  auto& d = a.data;
  auto& bank = joint ? both : d.bank;
  local_search left{memory}, right{memory};
#ifdef LARCH3_RESEARCH_CONTROLS
  auto* history = r.log;
  const history_part ha{a.v, a.data.rows, a.data.bank}, hb{b.v, b.data.rows, b.data.bank};
  if (history && !history->record(ha, joint ? &hb : nullptr, opt, r.fit, work, err)) return false;
  r.initial = opt.packing.lower;
  // A rescan fits only the deferred rows that violate the smaller
  // solution. Carry the basis to both fits without reopening the bank.
  const uint64_t stages = q.rescan ? 2 : 1;
#else
  constexpr uint64_t stages = 1;
#endif
  wide_job rounding{memory};
  rounding.mod_limit = 64;
  rounding.mod_passes = q.dual_shapes || q.round_cuts ? 2 : 0;
  for (uint64_t turn = 0; turn < q.rounds * stages + rounding.mod_passes; ++turn) {
    const auto pass = turn / stages;
    const bool cuts = pass >= q.rounds;
    const bool rescan = turn % stages;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (rescan) {
      if (left.deferred.primitives.empty()) continue;
      ++r.rescans;
      r.scanned += left.deferred.primitives.size();
    }
    const auto before = work.used;
#endif
    const auto n = d.rows.primitives.size(), m = b.data.rows.primitives.size(), split = d.bank.rows.size();
    const auto offset = d.bank.columns - d.bank.sites;
    buffer<hybrid_basis_index> keys{memory, true};
    if (!discovery_keys(bank, carry, joint ? bank.rows.size() : n, keys, memory, work, err)) return false;
    size_t x{}, y{};
    if (cuts) {
      // Price each pass on the preceding checked fit. Rounding accepts
      // primitive operands only, so no cut depends on an earlier cut.
      if (!separate_modular(bank, d.rows, opt, rounding, memory, work, err)) return false;
#ifdef LARCH3_RESEARCH_CONTROLS
      r.cut_passes = rounding.mod_attempts;
      r.cut_candidates = rounding.mod_candidates;
      r.cut_added = rounding.mod_added;
      if (bank.rows.size() > split) ++r.cut_refits;
#endif
      if (bank.rows.size() > split) {
        d.points = counter_points{memory};
        d.progress.temporal = {};
      }
    } else if (!left.extend(a, opt, 0, pass, x, work, err, q, rescan) ||
               (joint && !right.extend(b, opt, offset, pass, y, work, err, q))) return false;
    if (!x && !y && bank.rows.size() == split) {
#ifdef LARCH3_RESEARCH_CONTROLS
      r.generated += work.used - before;
      if (rescan) r.scan_work += work.used - before;
#endif
      // Even a duplicate-only batch advances the parent cursors. Keep
      // moving within the requested horizon without pricing unchanged rows.
      if (q.sweeps || q.custom_menu()) continue;
      break;
    }
#ifdef LARCH3_RESEARCH_CONTROLS
    // A diagnostic fork can keep the newly checked rows for two independent
    // pricing runs. Primitive insertion already shifted the old cut indices.
    // The existing packing is still feasible, but its inverse is stale.
    if (q.propose_only) {
      carry = hybrid_carry{memory};
      r.generated += work.used - before;
      r.added_a += x;
      break;
    }
#endif
    // The incremental inverse only supports primitive insertion. Reset
    // it on cut appends but preserve the old named basis, including zeros.
    const bool fresh = q.fresh_feedback && !cuts;
    if (!q.incremental || cuts || fresh) carry = hybrid_carry{memory};
#ifdef LARCH3_RESEARCH_CONTROLS
    if (joint) {
      both = hybrid_bank{memory};
      if (!unite(d.bank, b.data.bank, both, work, err)) return false;
    }
#endif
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
#ifdef LARCH3_RESEARCH_CONTROLS
    r.generated += work.used - before;
#endif
    completion_stats stats{};
    const completion_append extension{n, x, joint ? split + m : 0, y};
    if (!complete_refit(bank, fresh ? topology_weight_slate_view{} : topology_weight_slate_view{warm.data(), warm.size()},
                        fresh || keys.empty() ? nullptr : &keys,
                        joint ? bank.rows.size() : d.rows.primitives.size(), memory, work, opt, stats, err,
                        &carry, q.fast, q.incremental && !cuts && !fresh ? &extension : nullptr))
      return false;
    if (!opt.available || !opt.packing.denominator)
      return fail(err, errc::malformed, pass, "no checked packing after separator feedback");
    if (!distribute(a, b, opt, joint, work, err)) return false;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (history && !history->record(ha, joint ? &hb : nullptr, opt, stats, work, err)) return false;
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
#endif
    ++r.rounds;
    if (!left.observe(a, r, work, err) || (joint && !right.observe(b, r, work, err))) return false;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (rescan) {
      r.supplemented += x;
      r.scan_work += work.used - before;
      r.scan_pricing += stats.work;
      r.scan_pivots += stats.pivots;
      r.scan_reused += stats.reused;
    }
#endif
  }
  r.proposals = left.stats;
  r.final_rows = bank.rows.size();
  return true;
}

bool finish_fit(const transaction& tx, const options& q, const char* base,
                opening& a, opening& b, hybrid_bank& both, hybrid_repack& opt,
                hybrid_carry& carry, report& r,
                memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  auto& d = a.data;
  if (!feedback(a, b, both, opt, carry, q, r, memory, work, err)) return false;
  r.numerator = opt.packing.numerator;
  r.denominator = opt.packing.denominator;
  r.lower = opt.packing.lower;
#ifdef LARCH3_RESEARCH_CONTROLS
  if (!finish_extras(q, tx, d, r, memory, work, err)) return false;
  if (q.joint()) return publish_joint(q, tx, a, b, r, memory, work, err);
  r.paid = d.rows.selection.size();
#endif
  d.progress.pass += q.sweeps || q.custom_menu() ? r.proposals.rounds : r.rounds;
  r.original = r.lower < r.before;
  if ((a.plan && !copy_input(base, "/plan.txt", tx.root, memory, work, err)) ||
      !part(a, base, tx.root, r.original, memory, work, err)) return false;
  d.progress.pack_n = r.numerator;
  d.progress.pack_d = r.denominator;
  d.progress.stale = 0;
  d.keep.clear();
  path file{};
  bool oversize{};
  if (!filename(file, tx.root, "/discovery.bin", err) ||
      !save_discovery(file, a.v.expected, d.rows, d.bank, carry, d.keep, d.history, d.points,
                      nullptr, d.progress, memory, work, err, a.v.weights.rows.size(), &oversize))
    return false;
  r.checkpoint = !oversize;
  return true;
}

#ifdef LARCH3_RESEARCH_CONTROLS
#include "larch3_research_refit_rotate.inc"
#endif

bool price(const options& q, const transaction& tx, report& r, memory_budget& memory,
           topology_bound_meter& work, error& err) noexcept {
  opening a{memory}, b{memory};
  const auto* base = q.target;
  bool paired = q.donor != nullptr;
#ifdef LARCH3_RESEARCH_CONTROLS
  rotation_stage stage{tx};
  if (q.rotations) {
    if (!b.read(q.target, q, memory, work, err) ||
        !acquire(stage, q, b, a, r, memory, work, err)) return false;
    if (!r.rotation.rotated)
      return stage.cleanup() || fail(err, errc::io, 0, "cannot remove rotation inputs");
    base = stage.pathname;
    r.acquisition_work = work.used;
    paired = true;
  } else
#endif
  if (!a.read(base, q, memory, work, err)) return false;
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
  if (q.donor && !b.read(q.donor, q, memory, work, err, true)) return false;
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
  const bool joint = q.joint();
  hybrid_bank both{memory};
#ifdef LARCH3_RESEARCH_CONTROLS
  r.target_rows = d.bank.rows.size();
  if (q.append && !append_catalog(a, q.append, r, memory, work, err)) return false;
  auto* history = r.log;
  const history_part ha{a.v, a.data.rows, a.data.bank}, hb{b.v, b.data.rows, b.data.bank};
  if (history && !history->start(tx.root, q.rotations ? string_view{"transfer"} : q.mode,
                                  ha, paired ? &hb : nullptr, work, err)) return false;
#endif
  if (paired) {
    const auto& x = a.v.expected;
    const auto& y = b.v.expected;
    if (!x.identity || !y.identity || !same_digest(x.observation, y.observation) ||
        !same_digest(x.reference, y.reference) || x.sites != y.sites || x.leaves != y.leaves ||
        x.base != y.base)
      return fail(err, errc::malformed, 0, "refit observation or reference mismatch");
#ifdef LARCH3_RESEARCH_CONTROLS
    r.donor_lower = y.lower;
    r.donor_rows = b.data.bank.rows.size();
    if (joint) {
      if (!unite(d.bank, b.data.bank, both, work, err) ||
          (!q.cold && !joint_warm(a, b, r, memory, work, err)))
        return false;
    } else
#endif
    if (!prepare_transfer(a, b, q, r, memory, work, err)) return false;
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
  if (!distribute(a, b, opt, joint, work, err) ||
      !finish_fit(tx, q, base, a, b, both, opt, carry, r, memory, work, err)) return false;
#ifdef LARCH3_RESEARCH_CONTROLS
  if (!stage.cleanup()) return fail(err, errc::io, 0, "cannot remove rotation inputs");
#endif
  return true;
}

bool replay(const options& q, const transaction& tx, report& r, memory_budget& memory,
            topology_bound_meter& work, error& err) noexcept {
#ifdef LARCH3_RESEARCH_CONTROLS
  if (q.joint() && !r.sole) return replay_joint(tx, r, memory, work, err);
#endif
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
  if (proof.peak_bytes > r.peak) r.peak = proof.peak_bytes;
  r.verified = proof.verified.lower_bound;
  auto prior = r.before;
#ifdef LARCH3_RESEARCH_CONTROLS
  r.verification = proof.verify_work;
  r.upper_known = proof.verified.upper_available;
  r.upper = proof.verified.upper_bound;
  r.version = proof.verified.proof_version;
  if (r.sole) prior = r.sole_floor;
#endif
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
  q.fast = q.incremental = true;
  q.cold = in.campaign.cold;
  q.fresh_feedback = in.campaign.fresh_feedback;
  q.dual_shapes = in.campaign.dual_shapes;
  q.star_shapes = in.campaign.star_shapes;
  q.compact = in.campaign.compact;
  q.repeated = in.campaign.repeated;
  q.weighted = in.campaign.weighted;
  q.round_cuts = in.campaign.round_cuts;
  q.proof_only = in.campaign.restore == restore_policy::proof;
  q.sweeps = q.custom_menu() || !rounds ? 0 : 4;
  q.rounds = rounds;
  q.units = in.work;
  q.verification = in.verify_work;
  q.mib = in.memory_mib;
  q.seconds = in.seconds;
  topology_bound_meter work{q.units}, verify{q.verification};
  const auto start = clock_ns();
  uint64_t bytes{}, duration{};
  if (!q.target || !q.out || (!rounds && !donor) || (donor && (q.custom_menu() || q.proof_only)) ||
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
  d.restored = !q.proof_only;
  d.details.restore = in.campaign.restore;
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

#ifdef LARCH3_RESEARCH_CONTROLS
#include "larch3_research_refit_cli.inc"
#endif
} // namespace matsen::larch3
