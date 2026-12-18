#include "larch3_certificate_refit.hpp"
#include "larch3_certificate_cli.hpp"
#include "larch3_certificate_join.hpp"
#include "topology_certify_complete.hpp"
#include "topology_certify_dependencies.hpp"
#include "topology_certify_discovery_state.hpp"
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
  const char *target{}, *out{}, *bank{}, *donor{}, *other_bank{};
  string_view mode{};
  uint64_t units{240'000'000'000ULL}, verification{120'000'000'000ULL}, mib{4096}, seconds{1200};
  uint64_t rounds{};
  bool cold{};
};

bool parse(int argc, char** argv, options& q) noexcept {
  bool units{}, verification{}, memory{}, time{};
  for (int i = 2; i < argc; ++i) {
    const string_view k{argv[i]};
    if (k == "--cold" && !q.cold) {
      q.cold = true;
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
    else if (k == "--donor" && !q.donor)
      q.donor = v;
    else if (k == "--donor-bank" && !q.other_bank)
      q.other_bank = v;
    else if (k == "--mode" && q.mode.empty())
      q.mode = v;
    else {
      uint64_t n{};
      if (!ogi::parse_decimal_u64(v, n) || !n || n == UINT64_MAX) return false;
      if (k == "--work" && !units) {
        units = true;
        q.units = n;
      } else if (k == "--rounds" && !q.rounds)
        q.rounds = n;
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
  if (q.mode.empty()) q.mode = q.donor ? "transfer" : "full";
  return q.target && q.out && (!q.other_bank || q.donor) &&
         (q.donor ? q.mode == "shapes" || q.mode == "transfer" || q.mode == "joint" : q.mode == "full");
}

bool filename(path& p, string_view base, const char* tail, error& err) noexcept {
  const string_view parts[]{base, tail};
  return bool(ogi::try_build_c_string(p, sizeof(p), parts, 2)) ||
         fail(err, errc::overflow, 0, "refit path too long");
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
      if (!filename(a, root, "/part-0", err) || !filename(b, root, "/part-1", err) || ::mkdir(a, 0700) ||
          ::mkdir(b, 0700))
        return fail(err, errc::io, 0, "cannot stage joint parts");
    } else if (!filename(a, root, "", err))
      return false;
    return true;
  }
  bool publish(const char* dest, error& err) noexcept {
    if (::syscall(SYS_renameat2, AT_FDCWD, root, AT_FDCWD, dest, RENAME_NOREPLACE))
      return fail(err, errc::io, 0, "cannot publish refit directory");
    temp.retain();
    done = true;
    return true;
  }
  ~transaction() {
    if (done || temp.descriptor() < 0) return;
    const char* dirs[]{a, b};
    for (auto dir : dirs) {
      if (!*dir) continue;
      const int fd = ::open(dir, O_DIRECTORY | O_NOFOLLOW | O_RDONLY | O_CLOEXEC);
      if (fd < 0) continue;
      const char* names[]{"source.pb", "proof.txt", "witness.pb", "plan.txt", "discovery.bin"};
      for (auto f : names)
        (void)io::remove_child(fd, f);
      (void)::close(fd);
      if (*b) (void)::rmdir(dir);
    }
    (void)io::remove_child(temp.descriptor(), "JOIN.txt");
    (void)io::remove_child(temp.descriptor(), "RESULT.json");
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

  bool read(const char* dir, const char* catalog, memory_budget& memory, topology_bound_meter& work,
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
      return load_discovery(file, v.expected, v.input, v.structure, v.weights, data, memory, work, err);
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
  completion_stats fit{};
  uint64_t before{}, donor_lower{}, target_rows{}, donor_rows{}, shared{}, connectors{};
  uint64_t dropped_bridges{}, dropped_incidence{}, dropped_cuts{}, dropped_other{};
  uint64_t numerator{}, denominator{}, lower{}, verified{}, paid{}, other_paid{}, shared_sites{};
  uint64_t used{}, verification{}, peak{}, elapsed{};
  bool original{}, from_donor{}, checkpoint{}, upper_known{};
  uint64_t initial{}, rounds{}, extra_pivots{}, extra_pricing{}, generated{}, payments{};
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
    if (upper_known)
      j.field("upper_bound", upper).field("gap", upper - verified);
    else
      j.key("upper_bound").null().key("gap").null();
    return j.field("initial_packing_lower", initial)
        .field("rounds", rounds)
        .field("final_rows", final_rows)
        .field("added", added_a)
        .field("other_added", added_b)
        .field("new_paid", payments)
        .field("generation_work", generated)
        .field("round_pivots", extra_pivots)
        .field("round_pricing_work", extra_pricing)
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

bool prepare_transfer(opening& a, const opening& b, bool shapes, report& r, memory_budget& memory,
                      topology_bound_meter& work, error& err) noexcept {
  dependency_transfer merged{memory};
  auto& d = a.data;
  if (!transfer_dependencies(a.v.input, a.source(), b.source(), &d.binding, memory, work, merged, err,
                             shapes))
    return false;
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
  size_t initial{};
  bool extend(opening& o, const hybrid_repack& opt, size_t offset, uint64_t pass, size_t& added,
              topology_bound_meter& work, error& err) noexcept {
    auto& d = o.data;
    const auto first = d.rows.primitives.size();
    if (!pass) initial = first;
    buffer<double> local{memory, true}, empty{memory, true};
    if (!work.take(d.bank.columns) || !local.resize(d.bank.columns, err)) return false;
    if (offset > opt.dual.size() || local.size() > opt.dual.size() - offset)
      return fail(err, errc::malformed, offset, "insufficient joint prices");
    for (size_t j = 0; j < local.size(); ++j)
      local[j] = opt.dual[j < d.bank.sites ? j : j + offset];
    wide_recipe menu{memory};
    if (!search.generate(o.v.input, o.v.structure, d.bank, d.rows, local, empty, d.progress.pass + pass,
                         {16, 12000, 1500}, menu, stats, work, err, true) ||
        !extend_portfolio(d.rows, menu, memory, work, err) ||
        !search.admitted(d.rows, first, stats, work, err))
      return false;
    added = d.rows.primitives.size() - first;
    if (!added) return true;
    d.bank = hybrid_bank{memory};
    d.points = counter_points{memory};
    d.progress.temporal = {};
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
              const options& q, report& r, memory_budget& memory, topology_bound_meter& work,
              error& err) noexcept {
  const bool joint = q.mode == "joint";
  auto& d = a.data;
  auto& bank = joint ? both : d.bank;
  local_search left{memory}, right{memory};
  r.initial = opt.packing.lower;
  for (uint64_t pass = 0; pass < q.rounds; ++pass) {
    const auto before = work.used;
    const auto n = d.rows.primitives.size(), m = b.data.rows.primitives.size(), split = d.bank.rows.size();
    const auto offset = d.bank.columns - d.bank.sites;
    buffer<hybrid_basis_index> keys{memory, true};
    if (!discovery_keys(bank, carry, joint ? bank.rows.size() : n, keys, memory, work, err)) return false;
    size_t x{}, y{};
    if (!left.extend(a, opt, 0, pass, x, work, err) ||
        (joint && !right.extend(b, opt, offset, pass, y, work, err)))
      return false;
    if (!x && !y) {
      r.generated += work.used - before;
      break;
    }
    carry = hybrid_carry{memory};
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
    if (!complete_refit(bank, {warm.data(), warm.size()}, keys.empty() ? nullptr : &keys,
                        joint ? bank.rows.size() : d.rows.primitives.size(), memory, work, opt, stats, err,
                        &carry))
      return false;
    if (!opt.available || !opt.packing.denominator)
      return fail(err, errc::malformed, pass, "no checked packing after separator feedback");
    if (!distribute(a, b, opt, joint, work, err)) return false;
    ++r.rounds;
    r.added_a += x;
    r.added_b += y;
    r.payments = 0;
    r.extra_pivots += stats.pivots;
    r.extra_pricing += stats.work;
    r.fit.converged &= stats.converged;
    r.fit.limited |= stats.limited;
    r.fit.violations += stats.violations;
    if (!left.observe(a, r, work, err) || (joint && !right.observe(b, r, work, err))) return false;
  }
  r.final_rows = bank.rows.size();
  return true;
}

bool price(const options& q, const transaction& tx, report& r, memory_budget& memory,
           topology_bound_meter& work, error& err) noexcept {
  opening a{memory}, b{memory};
  if (!a.read(q.target, q.bank, memory, work, err)) return false;
  auto& d = a.data;
  r.before = a.v.expected.lower;
  r.target_rows = d.bank.rows.size();
  const bool joint = q.mode == "joint";
  hybrid_bank both{memory};
  if (q.donor) {
    if (!b.read(q.donor, q.other_bank, memory, work, err)) return false;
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
    } else if (!prepare_transfer(a, b, q.mode == "shapes", r, memory, work, err))
      return false;
  }
  hybrid_repack opt{memory};
  hybrid_carry carry{memory};
  const auto* binding = q.cold || d.binding.empty() ? nullptr : &d.binding;
  if (!complete_refit(joint ? both : d.bank, q.cold ? topology_weight_slate_view{} : slate(d.rows), binding,
                      joint ? both.rows.size() : d.rows.primitives.size(), memory, work, opt, r.fit, err,
                      joint && !q.rounds ? nullptr : &carry))
    return false;
  if (!opt.available || !opt.packing.denominator)
    return fail(err, errc::malformed, 0, "no checked packing available for refit");
  if (!distribute(a, b, opt, joint, work, err) || !feedback(a, b, both, opt, carry, q, r, memory, work, err))
    return false;
  r.numerator = opt.packing.numerator;
  r.denominator = opt.packing.denominator;
  r.lower = opt.packing.lower;
  if (joint) {
    r.paid = d.rows.selection.size();
    r.other_paid = b.data.rows.selection.size();
    return part(a, q.target, tx.a, false, memory, work, err) &&
           part(b, q.donor, tx.b, false, memory, work, err);
  }
  d.progress.pass += r.rounds;
  r.paid = d.rows.selection.size();
  r.original = r.lower < r.before;
  if ((a.plan && !copy_input(q.target, "/plan.txt", tx.a, memory, work, err)) ||
      !part(a, q.target, tx.a, r.original, memory, work, err)) return false;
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
  return true;
}

bool replay(const options& q, const transaction& tx, report& r, memory_budget& memory,
            topology_bound_meter& work, error& err) noexcept {
  if (q.mode == "joint") {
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
  checked.out = tx.a;
  checked.verify_work = q.verification;
  checked.seconds = 1 + (work.deadline_ns - now - 1) / 1'000'000'000;
  checked.memory_mib = q.mib;
  if (!verify_certificate(checked, proof, err)) return false;
  r.verification = proof.verify_work;
  r.peak = proof.peak_bytes;
  r.verified = proof.verified.lower_bound;
  r.upper_known = proof.verified.upper_available;
  r.upper = proof.verified.upper_bound;
  r.version = proof.verified.proof_version;
  return (proof.verified.lower_available && r.verified == (r.original ? r.before : r.lower)) ||
         fail(err, errc::malformed, 0, "standalone proof disagrees with refit");
}
} // namespace

int certificate_refit_cli(int argc, char** argv, io::byte_sink output, io::byte_sink diagnostics) noexcept {
  constexpr char usage[] =
      "usage: larch3 refit --resume DIR --out NEW [--bank BANK1] [--cold] [--rounds N]\n"
      "                    [--donor DIR [--donor-bank BANK1] [--mode shapes|transfer|joint]]\n"
      "                    [--work N] [--verify-work N] [--seconds N] [--memory-mib N]\n"
      "Price the complete checkpoint or receipt. With a donor, transfer checked rows by default.\n"
      "Use --rounds N to feed common prices back to each local separator and refit.\n"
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
