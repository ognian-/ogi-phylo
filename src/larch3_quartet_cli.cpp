#include "larch3_quartet.hpp"

#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/io/text_output.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using ogi::string_view;

constexpr string_view magic{"LARCH3-QUARTET-1\n"};
constexpr string_view ranked{"LARCH3-QUARTET-1 ranks\n"};
constexpr string_view shape_magic{"LARCH3-G4-1 shape\n"};
// Even dense payments over all 35 panels and all 2,080 block groups,
// followed by messages for every pair of panels, fit this mapping cap.
constexpr size_t max_document = 8U << 20;
constexpr const char* modes[]{"single", "plain", "pressure", "loose", "mixed"};

int invalid(io::byte_sink diagnostics, const char* message) noexcept {
  if (diagnostics.write("joint quartet failed, ") && diagnostics.write(message) && diagnostics.write("\n"))
    (void)diagnostics.flush();
  return 2;
}

bool positive(const char* arg, uint64_t& n) noexcept {
  return ogi::parse_decimal_u64(arg, n) && n && n < UINT64_MAX;
}

struct projection {
  size_t ranks[7]{}, count{};
  const size_t* data() const noexcept { return count ? ranks : nullptr; }

  bool parse(string_view line, char separator) noexcept {
    while (!line.empty() && count < 7) {
      const auto pos = line.find(separator);
      const auto token = line.substr(0, pos);
      uint64_t rank{};
      if (token.empty() || (token.size() > 1 && token[0] == '0') || !ogi::parse_decimal_u64(token, rank) ||
          rank > SIZE_MAX)
        return false;
      ranks[count++] = size_t(rank);
      if (pos == string_view::npos) return count >= 4;
      line = line.substr(pos + 1);
    }
    return false;
  }
};

bool map_file(const char* path, size_t cap, io::owned_readonly_file& f, topology_bound_meter& work,
              error& err) noexcept {
  io::readonly_file_status s{};
  if (f.open_readonly(path, true) || f.inspect(s) || !s.regular || s.negative_size)
    return fail(err, errc::io, 0, "cannot inspect quartet evidence");
  if (!s.bytes || s.bytes > cap)
    return fail(err, errc::malformed, s.bytes, "invalid quartet evidence extent");
  return work.take(s.bytes) &&
         (!f.map_readonly(s.bytes) || fail(err, errc::io, 0, "cannot map quartet evidence"));
}

struct pins {
  char source[65]{}, proof[65]{};

  // replay_g4 has already reconstructed the canonical G4 bytes, checking
  // line two against the digest of the *entire* source.pb. Also bind this
  // extension to every byte of the particular shape receipt, including the
  // ordered assignment of original site coordinates to block ordinals.
  bool read(const char* path, topology_bound_meter& work, error& err) noexcept {
    io::owned_readonly_file f;
    if (!map_file(path, 16384, f, work, err)) return false;
    const auto bytes = f.view();
    const string_view data{reinterpret_cast<const char*>(bytes.data), bytes.size()};
    ogi::sha256_digest hash{};
    if (!data.starts_with(shape_magic) || data.size() < shape_magic.size() + 65 ||
        data[shape_magic.size() + 64] != '\n' || !ogi::sha256(bytes, hash))
      return fail(err, errc::malformed, 0, "invalid G4 shape pin");
    constexpr char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < 32; ++i) {
      proof[2 * i] = digits[hash.bytes[i] >> 4];
      proof[2 * i + 1] = digits[hash.bytes[i] & 15];
    }
    for (size_t i = 0; i < 64; ++i) source[i] = data[shape_magic.size() + i];
    return !f.finish() || fail(err, errc::io, 0, "cannot close G4 shape evidence");
  }
};

struct encoder {
  buffer<uint8_t>& bytes;
  topology_bound_meter& work;
  error& err;

  bool text(string_view s) noexcept {
    const auto old = bytes.size();
    if (s.size() > max_document - old) return fail(err, errc::overflow, old, "oversized quartet output");
    const auto end = old + s.size();
    if (!work.take(s.size())) return false;
    if (end > bytes.capacity()) {
      const auto next = bytes.capacity() ? 2 * bytes.capacity() : 256;
      if (!work.take(old) || !bytes.reserve(next < end ? end : next, err)) return false;
    }
    if (!bytes.resize(end, err)) return false;
    __builtin_memcpy(bytes.data() + old, s.data(), s.size());
    return true;
  }
  template <class... T> bool row(T... values) noexcept {
    const uint64_t numbers[]{uint64_t(values)...};
    for (size_t i = 0; i < sizeof...(values); ++i) {
      char digits[20];
      const auto n = ogi::try_format_decimal_u64(digits, sizeof(digits), numbers[i]);
      if (!n || (i && !text(" ")) || !text({digits, *n})) return false;
    }
    return text("\n");
  }
  bool write(const pins& pin, size_t tips, const quartet_recipe& r, uint64_t lower,
             const projection& selected) noexcept {
    if (!text(selected.count ? ranked : magic) || !text(pin.source) || !text("\n") || !text(pin.proof) ||
        !text("\n"))
      return false;
    for (size_t i = 0; i < selected.count; ++i) {
      char digits[20];
      const auto n = ogi::try_format_decimal_u64(digits, sizeof(digits), selected.ranks[i]);
      if (!n || !text({digits, *n}) || !text(i + 1 == selected.count ? "\n" : " ")) return false;
    }
    if (!row(tips, r.denominator, r.pay.size(), r.messages.size(), lower)) return false;
    for (const auto& a : r.pay)
      if (!row(a.panel, a.a, a.b, a.units)) return false;
    for (const auto& m : r.messages)
      if (!row(m.left, m.right, m.shape, m.positive, m.negative)) return false;
    return true;
  }
};

struct decoder {
  string_view data;

  bool prefix(string_view s) noexcept {
    if (!data.starts_with(s)) return false;
    data = data.substr(s.size());
    return true;
  }
  template <class T> bool number(T& result, char delimiter) noexcept {
    size_t i{};
    while (i < data.size() && i < 20 && data[i] >= '0' && data[i] <= '9') ++i;
    uint64_t value{};
    if (!i || i == data.size() || data[i] != delimiter || (i > 1 && data[0] == '0') ||
        !ogi::parse_decimal_u64(data.substr(0, i), value) || uint64_t(T(value)) != value)
      return false;
    result = T(value);
    data = data.substr(i + 1);
    return true;
  }
  bool parse(const pins& pin, size_t& tips, projection& selected, quartet_recipe& r, uint64_t& lower,
             topology_bound_meter& work, error& err) noexcept {
    size_t np{}, nm{};
    const bool named = prefix(ranked);
    if ((!named && !prefix(magic)) || !prefix(pin.source) || !prefix("\n") || !prefix(pin.proof) ||
        !prefix("\n"))
      return fail(err, errc::malformed, 0, "missing quartet pins or changed G4 evidence");
    if (named) {
      const auto end = data.find('\n');
      if (end == string_view::npos || end > 146 || !selected.parse(data.substr(0, end), ' '))
        return fail(err, errc::malformed, 0, "invalid quartet rank list");
      data = data.substr(end + 1);
    }
    if (!number(tips, ' ') || (named && tips != selected.count) || tips < 4 || tips > 7 ||
        !number(r.denominator, ' ') || !r.denominator || !number(np, ' ') || !number(nm, ' ') ||
        !number(lower, '\n') || np > data.size() / 8 || nm > (data.size() - 8 * np) / 10)
      return fail(err, errc::malformed, 0, "invalid quartet header or changed G4 evidence");
    if (!work.take(np) || !r.pay.resize(np, err) || !work.take(nm) || !r.messages.resize(nm, err))
      return false;
    for (auto& a : r.pay) {
      if (!work.take()) return false;
      if (!number(a.panel, ' ') || !number(a.a, ' ') || !number(a.b, ' ') || !number(a.units, '\n'))
        return fail(err, errc::malformed, 0, "invalid quartet payment");
    }
    for (auto& m : r.messages) {
      if (!work.take()) return false;
      if (!number(m.left, ' ') || !number(m.right, ' ') || !number(m.shape, ' ') ||
          !number(m.positive, ' ') || !number(m.negative, '\n'))
        return fail(err, errc::malformed, 0, "invalid quartet message");
    }
    return data.empty() || fail(err, errc::malformed, 0, "trailing quartet data");
  }
};

bool publish(const char* path, const buffer<uint8_t>& bytes, topology_bound_meter& work,
             error& err) noexcept {
  if (!work.take(bytes.size())) return false;
  char tmp[4096];
  const string_view parts[]{path, ".XXXXXX"};
  uint8_t storage[4096];
  io::prepared_output file{};
  if (!ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) || file.create_temporary(path, tmp) ||
      file.bind_buffer({storage, sizeof(storage)}))
    return fail(err, errc::io, 0, "cannot prepare quartet output");
  size_t offset{};
  while (offset < bytes.size()) {
    if (!work.take(0)) return false;
    const auto left = bytes.size() - offset;
    const auto n = left < sizeof(storage) ? left : sizeof(storage);
    if (file.raw({bytes.data() + offset, n}))
      return fail(err, errc::io, offset, "cannot write quartet output");
    offset += n;
  }
  if (file.finish()) return fail(err, errc::io, offset, "cannot close quartet output");
  if (!work.take(0)) return false;
  return !file.publish_no_replace() || fail(err, errc::io, offset, "cannot publish quartet output");
}

struct task {
  memory_budget& memory;
  topology_bound_meter& work;
  error err{};
  g4_result prior{};
  pins pin{};
  buffer<uint8_t> candidate{memory, true};
  uint64_t intake{}, discovery{}, replay{}, writing{}, lower{}, denominator{};
  size_t tips{}, payments{}, messages{}, length{};
  bool published{};
  projection selected{};

  bool produce(const char* source, quartet_mode mode) noexcept {
    quartet_recipe recipe{memory};
    uint64_t claim{};
    return run_quartets(source, prior, tips, &mode, memory, work, recipe, claim, err, selected.data()) &&
           encoder{candidate, work, err}.write(pin, tips, recipe, claim, selected);
  }

  bool check(const char* source, const char* path) noexcept {
    // The generation recipe and all of its tables have been released.
    // Always decode the exact bytes that are to be written or verified.
    quartet_recipe recipe{memory};
    uint64_t claim{};
    io::owned_readonly_file input;
    byte_view bytes{};
    if (path) {
      if (!map_file(path, max_document, input, work, err)) return false;
      bytes = {input.view().data, input.view().size()};
    } else {
      if (!work.take(candidate.size())) return false;
      bytes = {candidate.data(), candidate.size()};
    }
    length = bytes.size;
    decoder reader{{reinterpret_cast<const char*>(bytes.data), bytes.size}};
    projection loaded{};
    if (!reader.parse(pin, tips, loaded, recipe, claim, work, err)) return false;
    if (path && input.finish()) return fail(err, errc::io, 0, "cannot close quartet input");
    if (!run_quartets(source, prior, tips, nullptr, memory, work, recipe, lower, err, loaded.data()))
      return false;
    if (lower != claim) return fail(err, errc::malformed, 0, "quartet lower endpoint differs");
    denominator = recipe.denominator;
    payments = recipe.pay.size();
    messages = recipe.messages.size();
    return work.take(0);
  }

  bool run(const char* source, const char* proof, const char* path, const quartet_mode* mode) noexcept {
    const bool ready = replay_g4(source, proof, memory, work, prior, err) && pin.read(proof, work, err);
    intake = work.used;
    if (!ready) return false;
    if (prior.method != g4_method::shape || prior.replay.status != topology_receipt_status::verified ||
        prior.replay.proof_version != 1 || !prior.replay.lower_available)
      return fail(err, errc::malformed, 0, "a verified G4 shape premise is required");
    if (mode) {
      const auto ok = produce(source, *mode);
      discovery = work.used - intake;
      if (!ok) return false;
    }
    const auto checked = check(source, mode ? nullptr : path);
    replay = work.used - intake - discovery;
    if (!checked || !mode) return checked;
    const auto before = work.used;
    published = publish(path, candidate, work, err);
    writing = work.used - before;
    return published;
  }

  const char* stop() const noexcept {
    switch (work.stop) {
    case topology_bound_stop::work_limit:
      return "work_limit";
    case topology_bound_stop::memory_limit:
      return "memory_limit";
    case topology_bound_stop::deadline:
      return "deadline";
    case topology_bound_stop::cancelled:
      return "cancelled";
    default:
      return err.code == errc::resource_limit ? "memory_limit" : nullptr;
    }
  }

  bool report(io::byte_sink out, bool ok) const noexcept {
    const auto field = [&](const char* name, uint64_t value) noexcept {
      return out.write(" ") && out.write(name) && out.write("=") && io::decimal_u64(out, value);
    };
    if (!out.write(ok ? "quartet status=verified" : "quartet status=unresolved") ||
        !field("published", published) || !out.write(" stop=") || !out.write(ok ? "none" : stop()))
      return false;
    const auto base = prior.replay.lower_bound;
    if (prior.replay.status == topology_receipt_status::verified && !field("prior", base)) return false;
    if (ok &&
        (!field("quartet", lower) || !field("lower", base > lower ? base : lower) || !field("tips", tips) ||
         !field("denominator", denominator) || !field("payments", payments) || !field("messages", messages)))
      return false;
    return field("candidate_bytes", length) && field("intake_work", intake) &&
           field("discovery_work", discovery) && field("replay_work", replay) &&
           field("write_work", writing) && field("work", work.used) && field("peak_bytes", memory.peak()) &&
           out.write("\n") && out.flush();
  }
};

} // namespace

bool replay_quartet(const char* source, const char* proof, const char* certificate, memory_budget& memory,
                    topology_bound_meter& work, g4_result& result, uint64_t& lower, error& err) noexcept {
  result = {};
  lower = 0;
  task job{memory, work};
  if (!job.run(source, proof, certificate, nullptr)) {
    err = job.err;
    return false;
  }
  result = job.prior;
  lower = job.lower;
  if (lower > result.replay.lower_bound) result.replay.lower_bound = lower;
  result.replay.work = work.used;
  result.replay.peak_bytes = memory.peak();
  return true;
}

int quartet_cli(int argc, char** argv, io::byte_sink out, io::byte_sink diagnostics) noexcept {
  const bool checking = argc >= 3 && string_view{argv[2]} == "--verify-quartet";
  const size_t k = checking ? 5 : 7;
  uint64_t n{}, units{}, bytes{}, millis{}, delta{}, deadline{};
  char source[4096], proof[4096];
  const auto member = [&](char (&dest)[4096], const char* leaf) noexcept {
    const string_view parts[]{argv[3], "/", leaf};
    return bool(ogi::try_build_c_string(dest, sizeof(dest), parts, 3));
  };
  const auto now = clock_ns();
  projection selected{};
  if (!checking && argc == 10) {
    if (string_view{argv[5]}.find(',') != string_view::npos) {
      if (!selected.parse(argv[5], ','))
        return invalid(diagnostics, "expected 4-7 comma-separated tip ranks");
      n = selected.count;
    } else if (!positive(argv[5], n))
      return invalid(diagnostics, "expected N or comma-separated tip ranks");
  }
  if (argc != (checking ? 8 : 10) || !*argv[3] || !*argv[4] || !member(source, "source.pb") ||
      !member(proof, "proof.txt") || (!checking && (string_view{argv[2]} != "--quartet" || n < 4 || n > 7)) ||
      !positive(argv[k], units) || !positive(argv[k + 1], bytes) || !positive(argv[k + 2], millis) || !now ||
      !checked_mul(millis, 1'000'000, delta) || !checked_add(now, delta, deadline))
    return invalid(diagnostics, checking ? "expected DIR CERTIFICATE WORK BYTES MILLIS"
                                         : "expected DIR OUTPUT N MODE WORK BYTES MILLIS");
  quartet_mode mode{};
  if (!checking) {
    size_t i{};
    constexpr size_t count = sizeof(modes) / sizeof(*modes);
    while (i < count && string_view{argv[6]} != modes[i]) ++i;
    if (i == count) return invalid(diagnostics, "expected single, plain, pressure, loose or mixed");
    mode = quartet_mode(i);
  }
  memory_budget memory{bytes};
  topology_bound_meter work{units};
  work.deadline_ns = deadline;
  task job{memory, work};
  job.tips = size_t(n);
  job.selected = selected;
  const bool ok = job.run(source, proof, argv[4], checking ? nullptr : &mode);
  if (!ok && !job.stop())
    return invalid(diagnostics, job.err.code == errc::none ? "quartet evidence rejected" : job.err.message);
  return job.report(out, ok) ? 0 : 2;
}

} // namespace matsen::larch3
