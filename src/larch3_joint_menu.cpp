#include "larch3_joint_menu.hpp"
#include <ogi/io/text_output.hpp>
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::portfolio {
namespace {
namespace io = ogi::io;

struct reader {
  char* next{};
  char* end{};

  bool open(const char* path, buffer<char>& text, error& err) noexcept {
    io::owned_readonly_file input;
    io::readonly_file_status s{};
    if (input.open_readonly(path, true) || input.inspect(s) || !s.regular || s.negative_size ||
        !s.bytes || s.bytes > (4U << 20) || input.map_readonly(s.bytes))
      return fail(err, errc::io, 0, "cannot read portfolio input (limit 4 MiB)");
    if (!text.resize(s.bytes + 1, err)) return false;
    next = text.data();
    end = next + s.bytes;
    for (size_t i = 0; i < s.bytes; ++i) {
      auto c = static_cast<char>(input.view().data[i]);
      if (!c) return fail(err, errc::malformed, i, "embedded NUL in portfolio input");
      next[i] = c == ' ' || c == '\n' || c == '\r' || c == '\t' ? 0 : c;
    }
    return true;
  }
  const char* token() noexcept {
    while (next < end && !*next) ++next;
    if (next == end) return nullptr;
    auto* p = next;
    while (*next) ++next;
    return p;
  }
  bool number(uint64_t& n) noexcept {
    const auto* field = token();
    return field && ogi::parse_decimal_u64(field, n);
  }
  bool size(size_t& n, size_t max, size_t min = 1) noexcept {
    uint64_t value{};
    if (!number(value) || value < min || value > max) return false;
    n = static_cast<size_t>(value);
    return true;
  }
  bool curve(trajectory& t, size_t stages) noexcept {
    if (!number(t.slot)) return false;
    for (size_t k = 0; k < stages; ++k)
      if (!number(t.score[k])) return false;
    return true;
  }
  bool parse(menu& data) noexcept {
    auto& m = data.forecast[0];
    const auto* header = token();
    if (!header) return false;
    data.annotated = ogi::string_view{header} == "portfolio2";
    if ((!data.annotated && ogi::string_view{header} != "portfolio1") ||
        !size(m.actions, 64) || !size(m.donors, 64) || !size(m.stages, 9) ||
        !size(m.match, m.stages)) return false;
    for (size_t d = 0; d < m.donors; ++d)
      if (!number(m.weights[d])) return false;
    for (size_t i = 0; i < m.actions; ++i) {
      auto& a = data.actions[i];
      if (!number(m.costs[i]) || !number(m.insurance[i]) || !size(a.count, 8, 0)) return false;
      for (size_t j = 0; j < a.count; ++j)
        if (!(a.paths[j] = token())) return false;
    }
    for (size_t d = 0; d < m.donors; ++d)
      for (size_t i = 0; i < m.actions; ++i) {
        auto& t = m.values[d][i];
        if (!curve(t, m.stages) ||
            (data.annotated && (!number(t.proof_utility) || !number(t.risk)))) return false;
        data.actions[i].sense_slot |= t.slot != 0;
      }
    return !token();
  }
};
} // namespace

bool menu::load(const char* path, const char* feedback, memory_budget& mem, error& err) noexcept {
  reader r{};
  if (!forecast.resize(1, err) || !r.open(path, text, err)) return false;
  if (!r.parse(*this)) return fail(err, errc::malformed, 0, "invalid portfolio model");
  if (!feedback) return true;
  buffer<char> rows{mem,true};
  if (!r.open(feedback, rows, err)) return false;
  for (size_t i = 0; i < forecast[0].actions; ++i) {
    uint64_t flag{};
    if (!r.number(flag) || flag > 1 || !r.curve(actions[i].response, forecast[0].stages))
      return fail(err, errc::malformed, i, "invalid portfolio feedback");
    actions[i].proof = flag != 0;
  }
  return !r.token() || fail(err, errc::malformed, 0, "extra portfolio feedback");
}

bool menu::trace(io::byte_sink out, const state& s, decision pick) const noexcept {
  const auto field = [&](const char* key, uint64_t value) noexcept {
    return out.write(key) && io::decimal_u64(out, value);
  };
  const auto& a = actions[pick.action];
  if (!field("portfolio_call action=", pick.action) || !field(" insurance=", pick.insurance) ||
      !field(" support=", s.support) || !field(" mass=", s.mass) || !field(" matching=", s.matching) ||
      !field(" stalls=", s.stalls) || !field(" work=", s.work) || !field(" proof=", a.proof) ||
      !field(" slot=", a.response.slot)) return false;
  for (size_t k = 0; k < forecast[0].stages; ++k)
    if (!field(" score_", k) || !field("=", a.response.score[k])) return false;
  return field(" total=", a.response.score[forecast[0].stages-1]) && out.write("\n") && out.flush();
}

} // namespace matsen::larch3::portfolio
