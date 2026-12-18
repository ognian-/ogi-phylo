// Retrospective control only. Keep the inequality support of a verified
// split certificate and deliberately forget every split and leaf payment.
// Restart from an independently checked fractional packing of that support.
#include "larch3_certificate_cli.hpp"
#include "topology_certify_discovery_state.hpp"
#include "topology_certify_verify_internal.hpp"
#include "topology_certify_wide_write.hpp"

#include <stdio.h>

namespace {
using namespace matsen;
using namespace matsen::larch3;
using namespace matsen::larch3::topology_receipt_detail;

bool append(void* output, ogi::string_view bytes) noexcept {
  return fwrite(bytes.data(), 1, bytes.size(), static_cast<FILE*>(output)) == bytes.size();
}

bool prepare(const char* root, topology_bound_meter& work, error& err) noexcept {
  memory_budget memory{4096ULL << 20};
  verified_opening v{memory};
  bool witness{}, plan{};
  if (!open_refit_input(root, v, witness, plan, memory, work, err)) return false;
  if (v.expected.version != 6 || witness || plan)
    return fail(err, errc::unsupported, 0, "expected single-graph split receipt");
  fprintf(stderr, "checked %lu at %lu units\n", v.expected.lower, work.used);
  discovery_state data{memory};
  auto& r = data.rows;
  auto& bank = data.bank;
  if (!r.decode(v.proof, memory, work, err) ||
      !build_hybrid_rows(v.input, v.structure, v.weights, r.primitives.data(), r.primitives.size(),
                         r.labels.data(), r.labels.size(), memory, work, bank, err, nullptr, nullptr,
                         r.primitives.data(), r.primitives.size()))
    return false;
  for (const auto& cut : r.cuts)
    if (!append_hybrid_cut(bank, r.inputs.data() + cut.first, cut.count, cut.divisor, memory, work, err))
      return false;
  fprintf(stderr, "bank %zu x %zu at %lu units\n", bank.rows.size(), bank.columns, work.used);
  hybrid_carry cold{memory};
  hybrid_repack fit{memory};
  if (!repack_hybrid(bank, memory, work, fit, err, {}, 65536) || !fit.available) return false;
  r.selection = static_cast<decltype(r.selection)&&>(fit.selected);
  const auto& p = fit.packing;
  fprintf(stderr, "packed %lu/%lu in %lu pivots at %lu units\n", p.numerator,
          p.denominator, fit.pivots, work.used);
  if (!save_discovery("discovery.bin", v.expected, r, bank, cold, data.keep, data.history,
                      data.points, nullptr, {}, memory, work, err, v.weights.rows.size()))
    return false;
  FILE* out = fopen("proof.txt", "wx");
  if (!out) return false;
  const auto wrote = write_widened({out, append}, v.proof, v.expected, r, p, 0, 0, memory, work, err);
  return fclose(out) == 0 && wrote;
}
} // namespace

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  topology_bound_meter work{120'000'000'000ULL};
  error err{};
  if (!prepare(argv[1], work, err)) {
    fprintf(stderr, "preparation failed at %lu units, code %u, %s\n", work.used, unsigned(err.code),
            err.message);
    return 1;
  }
  fprintf(stderr, "complete at %lu units\n", work.used);
}
