// Import a file of rounded cuts against the current primitive order.
namespace {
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
} // namespace

bool import_rounded(hybrid_bank& bank, wide_recipe& rows, wide_job& job, memory_budget& memory,
                    topology_bound_meter& work, error& err) noexcept {
  rounded_reader parser{{bank, rows, job, memory, work, err}};
  if (!parser.ready() || !parser.read()) return parser.rollback();
  job.round_read = rows.cuts.size() - parser.nk;
  job.round_terms = rows.inputs.size() - parser.nt;
  return true;
}
