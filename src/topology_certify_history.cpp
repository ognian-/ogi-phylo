#include "topology_certify_history.hpp"
#include "topology_certify_complete.hpp"
#include "topology_certify_dependencies.hpp"
#include "topology_certify_verify_internal.hpp"

#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>
#include <ogi/io/owned_readonly_file.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {
using ogi::string_view;

// HISTORY.tsv v1. Fields are tab-separated, lists are comma-separated,
// '-' is an empty list. All ordinals are zero-based except original sites.
// Each pN primitive and gN cut is numbered separately so adding primitives
// never renumbers an earlier cut. wN denotes a checked weight premise.
// Frames start at zero. -1 denotes the input state, before partner changes.
//   H version mode observations reference sites leaves base input_count
//   P side input_receipt_sha256 columns primitives cuts
//   B side block first_occurrence_column count sorted_sites
//   W side wN excess_n excess_d site:n:d,...
//   R first_frame side id kind index rhs divisor column:signed,... dependencies labels
//   X donor_id receiver_id_or_dash
//   F frame cumulative_work pivots solve_work converged limited numerator denominator lower sides
//   D frame side column binary64_price_bits exact_unused_capacity_numerator
//   M frame side id mass_n mass_d
//   E frame_count
// The joint column order is sites then each side's occurrences. Output
// uses local column numbers, emitting shared sites only on side zero.
// M is sparse, missing rows have zero direct mass. Divide R coefficients
// and RHS by R.divisor before applying M. D uses the F denominator.
void hex(const ogi::sha256_digest& hash, char (&text)[65]) noexcept {
  constexpr char digits[] = "0123456789abcdef";
  for (size_t i = 0; i < sizeof(hash.bytes); ++i) {
    text[2 * i] = digits[hash.bytes[i] >> 4];
    text[2 * i + 1] = digits[hash.bytes[i] & 15];
  }
  text[64] = 0;
}

struct writer {
  ogi::io::prepared_output& file;
  topology_bound_meter& work;
  error& err;
  uint64_t& bytes;
  bool good{true};

  void text(string_view s) noexcept {
    if (!good) return;
    if (!work.take(s.size()) || !checked_add(bytes, s.size(), bytes)) {
      good = false;
      return;
    }
    if (file.raw({reinterpret_cast<const uint8_t*>(s.data()), s.size()}))
      good = fail(err, errc::io, bytes, "cannot write history");
  }
  void number(uint64_t u) noexcept {
    if (!good) return;
    char digits[20];
    const auto n = ogi::try_format_decimal_u64(digits, sizeof(digits), u);
    if (!n) {
      good = fail(err, errc::overflow, u, "history integer formatting failed");
      return;
    }
    text({digits, *n});
  }
  void field(uint64_t u) noexcept { text("\t"); number(u); }
  void frame(uint64_t t) noexcept {
    if (t == UINT64_MAX) text("\t-1");
    else field(t);
  }
  void rowid(size_t i, size_t n) noexcept {
    text(i < n ? "p" : "g");
    number(i < n ? i : i - n);
  }
  void hash(const ogi::sha256_digest& digest) noexcept {
    char value[65];
    hex(digest, value);
    text("\t");
    text(value);
  }
  void pair(size_t j, uint64_t a, uint64_t b) noexcept {
    if (j) text(",");
    number(a);
    text(":");
    number(b);
  }

  bool partition(const history_part& p, size_t side) noexcept {
    const auto& v = p.opening;
    const auto& bank = p.bank;
    if (!v.expected.identity || v.expected.sites != bank.sites || v.expected.base != bank.base ||
        !bank.sites || bank.sites > bank.columns || v.receipt.empty())
      return fail(err, errc::malformed, side, "history partition has no checked basis");
    ogi::sha256_digest receipt{};
    if (!work.take(v.receipt.size()) || !ogi::sha256({v.receipt.data(), v.receipt.size()}, receipt)) return false;
    text("P"); field(side); hash(receipt); field(bank.columns);
    field(p.rows.primitives.size()); field(p.rows.cuts.size()); text("\n");
    // A block key is its sorted set of original sites. Its occurrence
    // columns follow first appearances in named tip order, then UA.
    // Permuting sites within the block preserves those ranks.
    size_t offset = bank.sites;
    for (size_t i = 0; i < v.structure.blocks.size(); ++i) {
      const auto& b = v.structure.blocks[i];
      const auto n = b.block.count;
      if (!n || n > topology_projected_block::capacity || !b.distinct || b.distinct > bank.columns - offset)
        return fail(err, errc::malformed, i, "invalid history block extent");
      if (!work.take(n * n)) return false;
      uint64_t sorted[topology_projected_block::capacity]{};
      for (size_t j = 0; j < n; ++j) {
        size_t k = j;
        const auto id = b.block.sites[j];
        while (k && sorted[k - 1] > id) {
          sorted[k] = sorted[k - 1];
          --k;
        }
        if (!id || id > bank.sites || (k && sorted[k - 1] == id))
          return fail(err, errc::malformed, i, "invalid history block site");
        sorted[k] = id;
      }
      text("B"); field(side); field(i); field(offset); field(b.distinct); text("\t");
      for (size_t j = 0; j < n; ++j) {
        if (j) text(",");
        number(sorted[j]);
      }
      text("\n");
      if (!good) return false;
      offset += b.distinct;
    }
    if (offset != bank.columns) return fail(err, errc::malformed, side, "history column count differs");
    for (size_t i = 0; i < v.weights.rows.size(); ++i) {
      const auto& w = v.weights.rows[i];
      if (!w.count || w.first > v.weights.coordinates.size() ||
          w.count > v.weights.coordinates.size() - w.first)
        return fail(err, errc::malformed, i, "invalid history weight");
      text("W"); field(side); text("\tw"); number(i); field(w.excess.numerator); field(w.excess.denominator);
      text("\t");
      for (size_t j = 0; j < w.count && good; ++j) {
        const auto& term = v.weights.coordinates[w.first + j];
        pair(j, term.site, term.factor.numerator); text(":"); number(term.factor.denominator);
      }
      text("\n");
      if (!good) return false;
    }
    return true;
  }

  bool primitive(const history_part& p, size_t i) noexcept {
    const auto& r = p.rows;
    const auto& v = r.primitives[i];
    if (v.kind > hybrid_kind::paths || v.first > r.labels.size() || v.count > r.labels.size() - v.first)
      return fail(err, errc::malformed, i, "invalid history primitive labels");
    size_t count{};
    const auto operand = [&](uint64_t id) {
      const auto n = p.opening.weights.rows.size();
      if (count++) text(",");
      if (id < n) {
        text("w"); number(id);
      } else {
        const auto prior = id - n;
        if (prior >= i || !is_projection(r.primitives[prior].kind))
          return fail(err, errc::malformed, i, "missing projection operand in history");
        text("p"); number(prior);
      }
      text(":1");
      return good;
    };
    if (v.kind == hybrid_kind::weight) {
      if (!operand(v.index)) return false;
    } else if (v.kind == hybrid_kind::cycle || v.kind == hybrid_kind::triple ||
               v.kind == hybrid_kind::center || v.kind == hybrid_kind::fiber) {
      if (!v.count || !operand(r.labels[v.first].block)) return false;
      for (size_t j = 0; j < v.count; ++j)
        if (!operand(r.labels[v.first + j].tip)) return false;
    } else if (v.kind == hybrid_kind::hidden || v.kind == hybrid_kind::paths) {
      for (size_t j = 0; j < v.count; ++j) {
        const auto& l = r.labels[v.first + j];
        if (v.kind == hybrid_kind::paths && l.block) break;
        if (!operand(v.kind == hybrid_kind::paths ? l.tip : l.block)) return false;
      }
    }
    if (!count) text("-");
    text("\t");
    if (!v.count) text("-");
    for (size_t j = 0; j < v.count && good; ++j) {
      const auto& l = r.labels[v.first + j];
      pair(j, l.block, l.tip);
    }
    return good;
  }

  bool rows(const history_part& p, size_t side, uint64_t t, size_t first, size_t cuts) noexcept {
    const auto& bank = p.bank;
    const auto& r = p.rows;
    const auto n = r.primitives.size();
    if (n > bank.rows.size() || r.cuts.size() != bank.rows.size() - n || first > n || cuts > r.cuts.size())
      return fail(err, errc::malformed, side, "history requires append-only row identities");
    for (size_t i = first; i < bank.rows.size(); ++i) {
      if (i == n) {
        i += cuts;
        if (i == bank.rows.size()) break;
      }
      const auto& row = bank.rows[i];
      if (!row.count || !row.divisor || row.first > bank.coefficients.size() ||
          row.count > bank.coefficients.size() - row.first)
        return fail(err, errc::malformed, i, "invalid history row extent");
      text("R"); frame(t); field(side); text("\t"); rowid(i, n);
      field(i < n ? uint64_t(r.primitives[i].kind) : 14);
      field(i < n ? r.primitives[i].index : r.cuts[i - n].divisor);
      field(row.rhs); field(row.divisor); text("\t");
      for (size_t j = 0; j < row.count && good; ++j) {
        const auto& c = bank.coefficients[row.first + j];
        if (c.column >= bank.columns || !c.value)
          return fail(err, errc::malformed, i, "invalid history column");
        if (j) text(",");
        number(c.column); text(":");
        if (c.value < 0) text("-");
        number(c.value < 0 ? 0 - uint64_t(c.value) : uint64_t(c.value));
      }
      text("\t");
      if (i < n) {
        if (!primitive(p, i)) return false;
      } else {
        const auto& c = r.cuts[i - n];
        if (!c.count || c.first > r.inputs.size() || c.count > r.inputs.size() - c.first)
          return fail(err, errc::malformed, i, "invalid history cut extent");
        for (size_t j = 0; j < c.count && good; ++j) {
          const auto& in = r.inputs[c.first + j];
          if (in.row >= n || !in.multiplier)
            return fail(err, errc::malformed, i, "invalid history cut ingredient");
          if (j) text(",");
          rowid(in.row, n); text(":"); number(in.multiplier);
        }
        text("\t-");
      }
      text("\n");
      if (!good) return false;
    }
    for (const auto& m : r.selection) {
      if (m.row >= bank.rows.size() || !m.weight.numerator || !m.weight.denominator)
        return fail(err, errc::malformed, m.row, "invalid history payment");
      text("M"); frame(t); field(side); text("\t"); rowid(m.row, n);
      field(m.weight.numerator); field(m.weight.denominator); text("\n");
      if (!good) return false;
    }
    return true;
  }
};

bool checksum(const char* filename, const history_report& report, memory_budget& memory,
              topology_bound_meter& work, ogi::sha256_digest& hash, error& err) noexcept {
  if (!work.take(report.bytes) || !memory.charge(report.bytes, err)) return false;
  struct refund {
    memory_budget& memory;
    uint64_t bytes;
    ~refund() { memory.uncharge(bytes); }
  } debt{memory, report.bytes};
  // Seal the exact bytes that reached the staging file. The mapping is
  // temporary, has a fixed extent and counts against the same memory cap.
  ogi::io::owned_readonly_file mapped;
  ogi::io::readonly_file_status size{};
  if (mapped.open_readonly(filename, true) || mapped.inspect(size) || !size.regular ||
      size.negative_size || size.bytes != report.bytes || size.bytes > SIZE_MAX ||
      mapped.map_readonly(size_t(size.bytes)) || !ogi::sha256(mapped.view(), hash) || mapped.finish())
    return fail(err, errc::io, 0, "cannot hash history file");
  return work.take(0);
}
} // namespace

bool refit_history::settle(bool ok, uint64_t before, topology_bound_meter& work, error& err) noexcept {
  if (!checked_add(report.work, work.used - before, report.work))
    ok = fail(err, errc::overflow, 0, "history work overflow");
  if (ok && work.take(0)) return true;
  active = false;
  if (err.code == errc::none)
    fail(err, work.stop == topology_bound_stop::none ? errc::malformed : errc::resource_limit,
         work.used, "history export interrupted");
  return false;
}

bool refit_history::start(const char* root, string_view mode, history_part a, const history_part* b,
                          topology_bound_meter& work, error& err) noexcept {
  const auto before = work.used;
  joint = mode == "joint";
  importing = mode == "transfer" || mode == "shapes";
  if (!root || !*root || active || report.bytes || (!joint && !importing && mode != "full") ||
      bool(b) != (joint || importing))
    return fail(err, errc::malformed, 0, "invalid history source");
  const auto& x = a.opening.expected;
  if (b && (!same_digest(x.observation, b->opening.expected.observation) ||
            !same_digest(x.reference, b->opening.expected.reference) ||
            x.sites != b->opening.expected.sites || x.leaves != b->opening.expected.leaves ||
            x.base != b->opening.expected.base))
    return fail(err, errc::malformed, 0, "incompatible history partitions");
  const string_view path[]{root, "/HISTORY.tsv"}, temp[]{root, "/HISTORY.tsv.XXXXXX"};
  if (!ogi::try_build_c_string(target, sizeof(target), path, 2) ||
      !ogi::try_build_c_string(temporary, sizeof(temporary), temp, 2))
    return fail(err, errc::overflow, 0, "history path too long");
  if (!work.take(32768) || !scratch.resize(32768, err)) return settle(false, before, work, err);
  if (file.create_temporary(target, temporary) || file.bind_buffer({scratch.data(), scratch.size()}))
    return fail(err, errc::io, 0, "cannot stage history");
  writer w{file, work, err, report.bytes};
  w.text("H\t1\t"); w.text(mode); w.hash(x.observation); w.hash(x.reference);
  w.field(x.sites); w.field(x.leaves); w.field(x.base); w.field(b ? 2 : 1); w.text("\n");
  const history_part* parts[]{&a, b};
  for (size_t i = 0; i < (b ? 2u : 1u); ++i) {
    const auto& p = *parts[i];
    seen[i] = {p.rows.primitives.size(), p.rows.cuts.size(), p.bank.columns};
    if (!w.partition(p, i) || !w.rows(p, i, UINT64_MAX, 0, 0)) return settle(false, before, work, err);
  }
  active = true;
  return settle(w.good, before, work, err);
}

bool refit_history::transfer(const dependency_transfer& d, topology_bound_meter& work, error& err) noexcept {
  const auto before = work.used;
  if (!active || !importing || transferred || report.frames ||
      d.donor_rows.size() != seen[1].primitives + seen[1].cuts ||
      d.target_rows.size() != seen[0].primitives + seen[0].cuts)
    return fail(err, errc::malformed, 0, "invalid history transfer");
  writer w{file, work, err, report.bytes};
  const auto n = d.rows.primitives.size();
  for (size_t i = 0; i < d.donor_rows.size(); ++i) {
    const auto mapped = d.donor_rows[i];
    w.text("X\t"); w.rowid(i, seen[1].primitives); w.text("\t");
    if (mapped == SIZE_MAX) w.text("-");
    else {
      if (mapped >= n && mapped - n >= d.rows.cuts.size())
        return fail(err, errc::malformed, i, "invalid donor row mapping");
      w.rowid(mapped, n);
    }
    w.text("\n");
    if (!w.good) return settle(false, before, work, err);
  }
  transferred = true;
  return settle(true, before, work, err);
}

bool refit_history::record(history_part a, const history_part* b, const hybrid_repack& opt,
                           const completion_stats& stats, topology_bound_meter& work, error& err) noexcept {
  const auto before = work.used, t = report.frames;
  const auto& p = opt.packing;
  if (!active || bool(b) != joint || importing != transferred || !opt.available || !p.denominator ||
      a.bank.columns < a.bank.sites || a.bank.columns != seen[0].columns ||
      (b && (b->bank.columns != seen[1].columns || b->bank.sites != a.bank.sites)) ||
      opt.dual.size() < a.bank.columns || p.prices.size() < opt.dual.size() ||
      opt.dual.size() - a.bank.columns != (b ? b->bank.columns - b->bank.sites : 0))
    return fail(err, errc::malformed, t, "invalid history solve dimensions");
  writer w{file, work, err, report.bytes};
  w.text("F"); w.frame(t); w.field(before); w.field(stats.pivots); w.field(stats.work);
  w.field(stats.converged); w.field(stats.limited); w.field(p.numerator); w.field(p.denominator);
  w.field(p.lower); w.field(b ? 2 : 1); w.text("\n");
  const history_part* parts[]{&a, b};
  for (size_t i = 0; i < (b ? 2u : 1u); ++i) {
    const auto& side = *parts[i];
    auto& old = seen[i];
    if (!w.rows(side, i, t, old.primitives, old.cuts)) return settle(false, before, work, err);
    old.primitives = side.rows.primitives.size();
    old.cuts = side.rows.cuts.size();
    const auto skip = i ? a.bank.sites : 0;
    for (size_t col = skip; col < side.bank.columns; ++col) {
      const auto j = i ? col - skip + a.bank.columns : col;
      if (!__builtin_isfinite(opt.dual[j])) return fail(err, errc::malformed, j, "nonfinite history price");
      w.text("D"); w.frame(t); w.field(i); w.field(col);
      w.field(__builtin_bit_cast(uint64_t, opt.dual[j])); w.field(p.prices[j]); w.text("\n");
      if (!w.good) return settle(false, before, work, err);
    }
  }
  ++report.frames;
  return settle(w.good, before, work, err);
}

bool refit_history::finish(history_report& out, topology_bound_meter& work, error& err) noexcept {
  out = {};
  const auto before = work.used;
  if (!active || !report.frames)
    return fail(err, errc::malformed, 0, "empty or already closed history");
  active = false;
  writer w{file, work, err, report.bytes};
  w.text("E"); w.field(report.frames); w.text("\n");
  if (!w.good || file.finish())
    return fail(err, errc::io, 0, "cannot finish history file");
  ogi::sha256_digest hash{};
  if (!checksum(file.temporary_path(), report, memory, work, hash, err) ||
      !settle(true, before, work, err)) return false;
  hex(hash, report.sha256);
  if (file.publish_no_replace()) return fail(err, errc::io, 0, "cannot publish history without replacement");
  out = report;
  return true;
}
} // namespace matsen::larch3::topology_receipt_detail
