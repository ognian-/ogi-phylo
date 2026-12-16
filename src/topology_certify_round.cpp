#include "topology_certify_round.hpp"
#include "topology_certify_counter.hpp"
#include "topology_certify_wide.hpp"
#include "topology_certify_wide_cuts.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

struct cut_batch {
  hybrid_bank& bank;
  wide_recipe& rows;
  wide_job& job;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  const size_t nr{bank.rows.size()}, nc{bank.coefficients.size()};
  const size_t nk{rows.cuts.size()}, nt{rows.inputs.size()};

  bool ready() const noexcept {
    return (nr >= nk && nr - nk == rows.primitives.size()) ||
           fail(err, errc::invalid_graph, nr, "incomplete bank for rounded proposals");
  }

  bool rollback() noexcept {
    // All changes were appends, so restoring lengths cannot allocate.
    bank.rows.resize(nr, err);
    bank.coefficients.resize(nc, err);
    rows.cuts.resize(nk, err);
    rows.inputs.resize(nt, err);
    return false;
  }

  template<class T> bool push(buffer<T>& dst, const T& v) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(v, err);
  }
};

struct rounded_reader : cut_batch {
  counter_tokens reader{};

  bool match(uint64_t expected) noexcept {
    uint64_t value{};
    return reader.number(value) && value == expected;
  }

  bool coefficient(int64_t expected) noexcept {
    if (expected >= 0) return match(uint64_t(expected));
    const auto token = reader.next();
    uint64_t value{};
    return token.size() > 1 && token.data()[0] == '-' &&
           ogi::parse_decimal_u64({token.data() + 1, token.size() - 1}, value) &&
           value == uint64_t(0) - uint64_t(expected);
  }

  bool cut() noexcept {
    uint64_t divisor{}, count{};
    if (reader.next() != "K" || !reader.number(divisor) || divisor < 2 ||
        !reader.number(count) || !count || count > rows.primitives.size())
      return fail(err, errc::malformed, reader.offset, "invalid rounded proposal");
    const auto first = rows.inputs.size();
    uint64_t last{};
    for (size_t j = 0; j < count; ++j) {
      uint64_t index{}, multiplier{};
      if (!reader.number(index) || index >= rows.primitives.size() || (j && index <= last) ||
          !reader.number(multiplier) || !multiplier || multiplier >= divisor)
        return fail(err, errc::malformed, reader.offset, "invalid rounded primitive or multiplier");
      if (!push(rows.inputs, {size_t(index), multiplier})) return false;
      last = index;
    }

    // Match the entire sparse image, including signed occurrence columns.
    // The supplied image is a consistency check, never the source of a row.
    if (!append_hybrid_cut(bank, rows.inputs.data() + first, count, divisor, memory, work, err))
      return false;
    const auto& row = bank.rows[bank.rows.size() - 1];
    if (!work.take(row.count)) return false;
    if (reader.next() != "R" || !match(row.rhs) || !match(row.divisor) || !match(row.count))
      return fail(err, errc::malformed, reader.offset, "rounded proposal debit or width mismatch");
    for (size_t j = 0; j < row.count; ++j) {
      const auto& c = bank.coefficients[row.first + j];
      if (!match(c.column) || !coefficient(c.value))
        return fail(err, errc::malformed, reader.offset, "rounded proposal coefficient mismatch");
    }
    return push(rows.cuts, {first, size_t(count), divisor});
  }

  bool read() noexcept {
    ogi::io::owned_readonly_file file{};
    ogi::io::readonly_file_status s{};
    if (file.open_readonly(job.round_path, true) || file.inspect(s) || !s.regular ||
        s.negative_size || !s.bytes || s.bytes > (64U << 20) || file.map_readonly(s.bytes))
      return fail(err, errc::io, 0, "cannot read rounded proposals (limit 64 MiB)");
    job.round_bytes = s.bytes;
    if (!work.take(s.bytes * 2)) return false;
    reader.text = {reinterpret_cast<const char*>(file.view().data), size_t(s.bytes)};
    uint64_t count{};
    if (reader.next() != "ROUNDED1" || !match(bank.sites) || !match(bank.columns) ||
        !match(bank.base) || !match(rows.primitives.size()) ||
        !reader.number(count) || !count || count > 65536 || count > s.bytes)
      return fail(err, errc::malformed, 0, "invalid rounded proposal header");
    for (size_t i = 0; i < count; ++i)
      if (!cut()) return false;
    return reader.next().empty() || fail(err, errc::malformed, reader.offset, "trailing rounded data");
  }
};

struct ingredient {
  bool paid{}, used{};
};

struct modular_batch : cut_batch {
  buffer<ingredient> marks{memory, true};
  buffer<bool> chosen{memory, true};

  // The checked selection includes cuts. Use their ingredients to guide
  // scheduling, without allowing a cut to be an ingredient of a new cut.
  bool mark_paid() noexcept {
    if (!work.take(rows.primitives.size()) || !marks.resize(rows.primitives.size(), err))
      return false;
    for (const auto& pick : rows.selection) {
      if (!work.take()) return false;
      if (pick.row >= nr) return fail(err, errc::invalid_graph, pick.row, "missing priced row");
      if (pick.row < marks.size()) {
        marks[pick.row].paid = true;
        continue;
      }
      const auto& cut = rows.cuts[pick.row - marks.size()];
      if (cut.first > nt || cut.count > nt - cut.first)
        return fail(err, errc::invalid_graph, cut.first, "missing priced ingredients");
      for (size_t j = 0; j < cut.count; ++j) {
        if (!work.take()) return false;
        const auto i = rows.inputs[cut.first + j].row;
        if (i >= marks.size()) return fail(err, errc::invalid_graph, i, "nested priced cut");
        marks[i].paid = true;
      }
    }
    return true;
  }

  // Re-rank across primes when a budget binds. Prefer a large violated
  // gap, paid ingredients and little overlap with the current batch.
  // Eight terms halve the score, with no fixed minimum paid fraction.
  bool next(const wide_cuts& offers, size_t& best) noexcept {
    double high{};
    best = SIZE_MAX;
    for (size_t i = 0; i < offers.cuts.size(); ++i) {
      if (!work.take()) return false;
      if (chosen[i]) continue;
      const auto& cut = offers.cuts[i];
      size_t paid{}, fresh{};
      if (!work.take(cut.count)) return false;
      for (size_t j = 0; j < cut.count; ++j) {
        const auto& flag = marks[offers.terms[cut.first + j].row];
        paid += flag.paid;
        fresh += !flag.used;
      }
      const auto n = double(cut.count);
      const auto score = cut.gap * (1. + paid / n) * (1. + fresh / n) / (8. + n);
      if (best == SIZE_MAX || score > high) {
        high = score;
        best = i;
      }
    }
    if (best == SIZE_MAX) return fail(err, errc::invalid_graph, 0, "missing modular candidate");
    chosen[best] = true;
    return true;
  }

  bool admit(const wide_cuts& offers) noexcept {
    const bool sparse = offers.cuts.size() > job.mod_limit;
    if (sparse && (!mark_paid() || !work.take(offers.cuts.size()) ||
                   !chosen.resize(offers.cuts.size(), err)))
      return false;
    for (size_t i = 0; i < job.mod_limit && i < offers.cuts.size(); ++i) {
      auto index = i;
      if (sparse && !next(offers, index)) return false;
      const auto& cut = offers.cuts[index];
      const auto first = rows.inputs.size();
      for (size_t j = 0; j < cut.count; ++j) {
        const auto& term = offers.terms[cut.first + j];
        if (!push(rows.inputs, term)) return false;
        if (sparse) marks[term.row].used = true;
      }
      // Reconstruct from the cleared integer rows. Neither the candidate
      // gap nor any coordinates omitted by elimination enter the receipt.
      if (!append_hybrid_cut(bank, rows.inputs.data() + first, cut.count, cut.divisor, memory, work, err) ||
          !push(rows.cuts, {first, cut.count, cut.divisor}))
        return false;
    }
    return true;
  }
};

} // namespace

bool import_rounded(hybrid_bank& bank, wide_recipe& rows, wide_job& job, memory_budget& memory,
                    topology_bound_meter& work, error& err) noexcept {
  rounded_reader parser{{bank, rows, job, memory, work, err}};
  if (!parser.ready() || !parser.read()) return parser.rollback();
  job.round_read = rows.cuts.size() - parser.nk;
  job.round_terms = rows.inputs.size() - parser.nt;
  return true;
}

bool separate_modular(hybrid_bank& bank, wide_recipe& rows, const hybrid_repack& opt,
                      wide_job& job, memory_budget& memory, topology_bound_meter& work,
                      error& err) noexcept {
  if (!job.mod_limit || job.mod_limit > 200 || job.mod_passes > 16 || job.mod_attempts >= job.mod_passes)
    return fail(err, errc::malformed, job.mod_attempts, "invalid modular separation limits");
  modular_batch batch{{bank, rows, job, memory, work, err}};
  wide_cuts offers{memory};
  const auto seed = 6131140 + job.mod_attempts++;
  if (!batch.ready() ||
      !propose_wide_cuts(bank, rows.primitives.size(), opt.dual.data(), opt.dual.size(), seed,
                         memory, work, offers, err))
    return false;
  job.mod_candidates += offers.cuts.size();
  job.mod_priced += offers.priced;
  if (!batch.admit(offers)) return batch.rollback();
  job.mod_added += rows.cuts.size() - batch.nk;
  job.mod_terms += rows.inputs.size() - batch.nt;
  job.cuts += rows.cuts.size() - batch.nk;
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
