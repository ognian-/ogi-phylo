// Read and write an ACTIVE1 subset of an imported bank.
namespace {
constexpr size_t limit = 256U << 20;

bool pin(const wide_job& job, size_t count, char (&hex)[64], topology_bound_meter& work,
         error& err) noexcept {
  if (job.checkpoint.empty() || job.bank_rows != count)
    return fail(err, errc::malformed, count, "active index requires the matching full bank");
  if (!work.take(job.checkpoint.size())) return false;
  ogi::sha256_digest digest{};
  if (!ogi::sha256({job.checkpoint.data(), job.checkpoint.size()}, digest))
    return fail(err, errc::overflow, count, "active bank digest failed");
  constexpr char digits[] = "0123456789abcdef";
  for (size_t j = 0; j < 32; ++j) {
    hex[2 * j] = digits[digest.bytes[j] >> 4];
    hex[2 * j + 1] = digits[digest.bytes[j] & 15];
  }
  return work.take(0);
}

struct writer {
  buffer<uint8_t>& data;
  topology_bound_meter& work;
  error& err;

  bool raw(ogi::string_view text) noexcept {
    const auto n = data.size();
    if (text.size() > limit - n) return fail(err, errc::resource_limit, n, "active checkpoint too large");
    if (!work.take(text.size()) ||
        (n + text.size() > data.capacity() && (!work.take(n) || !data.reserve(n < 4096        ? 8192
                                                                              : n < limit / 2 ? 2 * n
                                                                                              : limit,
                                                                              err))) ||
        !data.resize(n + text.size(), err))
      return false;
    __builtin_memcpy(data.data() + n, text.data(), text.size());
    return true;
  }
  bool number(uint64_t n) noexcept {
    char text[21];
    auto k = sizeof(text);
    do {
      text[--k] = char('0' + n % 10);
      n /= 10;
    } while (n);
    text[--k] = ' ';
    return raw({text + k, sizeof(text) - k});
  }
};
} // namespace

bool load_retention(wide_job& job, buffer<uint8_t>& keep, topology_bound_meter& work, error& err) noexcept {
  char hex[64];
  if (!pin(job, keep.size(), hex, work, err)) return false;
  ogi::io::owned_readonly_file file{};
  ogi::io::readonly_file_status s{};
  if (!job.compact_in || file.open_readonly(job.compact_in, true) || file.inspect(s) || !s.regular ||
      s.negative_size || !s.bytes || s.bytes > limit || file.map_readonly(s.bytes))
    return fail(err, errc::io, 0, "cannot read active index (limit 256 MiB)");
  if (!work.take(s.bytes * 2 + keep.size())) return false;
  counter_tokens reader{{reinterpret_cast<const char*>(file.view().data), size_t(s.bytes)}};
  uint64_t n{}, count{};
  if (reader.next() != "ACTIVE1" || reader.next() != ogi::string_view{hex, sizeof(hex)} ||
      !reader.number(n) || n != keep.size() || !reader.number(count) || count > n)
    return fail(err, errc::malformed, reader.offset, "invalid or mismatched active index header");
  for (auto& v : keep) v = 0;
  uint64_t prev{};
  for (size_t j = 0; j < count; ++j) {
    uint64_t row{};
    if (reader.next() != "A" || !reader.number(row) || row >= n || (j && row <= prev))
      return fail(err, errc::malformed, reader.offset, "invalid active row ordinal");
    keep[row] = 1;
    prev = row;
  }
  if (!reader.next().empty()) return fail(err, errc::malformed, reader.offset, "trailing active data");
  job.compact_loaded += count;
  return work.take(0);
}

bool save_retention(wide_job& job, const buffer<uint8_t>& keep, topology_bound_meter& work,
                    error& err) noexcept {
  char hex[64];
  if (!pin(job, keep.size(), hex, work, err) || !work.take(2 * keep.size())) return false;
  uint64_t count{};
  for (auto bit : keep) count += bit != 0;
  auto& data = job.compact_index;
  data.clear();
  writer w{data, work, err};
  if (!w.raw("ACTIVE1 ") || !w.raw({hex, sizeof(hex)}) || !w.number(keep.size()) || !w.number(count) ||
      !w.raw("\n"))
    return false;
  for (size_t i = 0; i < keep.size(); ++i)
    if (keep[i] && (!w.raw("A") || !w.number(i) || !w.raw("\n"))) return false;
  job.compact_bytes = data.size();
  return true;
}
