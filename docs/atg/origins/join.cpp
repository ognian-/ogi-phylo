// Research checker for the sum of two v5 packings over the same site costs.
// Uses the verifier's own exact residual capacities. No bank or LP inputs.
#include "larch3_certificate_cli.hpp"
#include "topology_certify_verify_internal.hpp"
#include <stdio.h>
#include <string.h>

namespace {
using namespace matsen;
using namespace matsen::larch3;
namespace td = matsen::larch3::topology_receipt_detail;

struct part {
  certificate_result result{};
  buffer<uint64_t> remaining;
  uint64_t base{}, numerator{}, denominator{}, scale{};

  explicit part(memory_budget& m) : remaining{m, true} {}

  bool replay(const char* source, const char* proof, memory_budget& memory) noexcept {
    buffer<uint8_t> raw{memory, true};
    topology_bound_meter meter{120'000'000'000ULL};
    error err{};
    if (!td::load_bytes(proof, raw, meter, err) || !meter.take(raw.size())) return false;
    ogi::sha256_digest hash{};
    if (!ogi::sha256({raw.data(), raw.size()}, hash)) return false;
    ogi::string_view text{reinterpret_cast<const char*>(raw.data()), raw.size()};
    td::fields fields{memory};
    bool found{};
    while (!text.empty()) {
      size_t n = text.find('\n');
      if (n == ogi::string_view::npos) n = text.size();
      auto line = text.substr(0, n);
      text = text.substr(n + (n < text.size()));
      if (td::token(line) != "topology_certify") continue;
      if (found) return false;
      found = true;
      (void)td::token(line);
      if (!fields.parse(line, 0, meter, err)) return false;
    }
    uint64_t sites{}, prime{}, extra{};
    if (!found || fields.find("scope") != "all_topologies" ||
        fields.find("scoring") != "unit_free_internal_fixed_reference_ua" ||
        !fields.number("sites", sites, err) || !sites || sites > SIZE_MAX ||
        !fields.number("distinct_floor", base, err) ||
        !fields.number("hybrid_numerator", numerator, err) ||
        !fields.number("hybrid_denominator", denominator, err) || !denominator ||
        !fields.number("hybrid_prime", prime, err) || prime ||
        !fields.number("hybrid_extra_numerator", extra, err) || extra ||
        !remaining.resize(size_t(sites), err))
      return false;
    topology_site_prices prices{remaining.data(), remaining.size(), 0, &meter};
    certificate_options options{};
    options.source = source;
    options.proof = proof;
    options.prices = &prices;
    options.memory_mib = 4096;
    options.verify_work = 120'000'000'000ULL;
    options.seconds = 1200;
    if (!verify_certificate(options, result, err) ||
        result.verified.status != topology_receipt_status::verified ||
        result.verified.proof_version != 5 || !result.verified.lower_available ||
        !prices.denominator)
      return false;
    // Bind the header parsed above to the exact proof consumed by replay.
    constexpr char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof(hash.bytes); ++i) {
      if (result.proof_sha256[2*i] != hex[hash.bytes[i] >> 4] ||
          result.proof_sha256[2*i+1] != hex[hash.bytes[i] & 15]) return false;
    }
    scale = prices.denominator;
    return numerator / denominator >= base;
  }
};

uint64_t gcd(uint64_t a, uint64_t b) {
  while (b) {
    auto r = a % b;
    a = b;
    b = r;
  }
  return a;
}

bool join(const part& a, const part& b) {
  if (a.remaining.size() != b.remaining.size() || a.base != b.base ||
      strcmp(a.result.observations_sha256, b.result.observations_sha256) ||
      strcmp(a.result.reference_sha256, b.result.reference_sha256)) {
    fprintf(stderr, "Different observation or reference systems\n");
    return false;
  }
  // Each part separately checked all of its own occurrence loads <= 0.
  // On each site we need (1 - ra/da) + (1 - rb/db) <= 1.
  size_t shared{};
  for (size_t j = 0; j < a.remaining.size(); ++j) {
    auto ra = a.remaining[j], rb = b.remaining[j];
    if (ra > a.scale || rb > b.scale ||
        __uint128_t(ra) * b.scale < __uint128_t(b.scale - rb) * a.scale) {
      fprintf(stderr, "Incompatible site payments at site %zu\n", j+1);
      return false;
    }
    if (ra < a.scale && rb < b.scale) ++shared;
  }
  // Count the singleton floor once and round once. Neither individual
  // integer lower bound nor any residue correction enters this sum.
  uint64_t den{}, left{}, right{}, total{};
  if (!checked_mul(a.denominator / gcd(a.denominator, b.denominator), b.denominator, den) ||
      !checked_mul(a.numerator, den / a.denominator, left) ||
      !checked_mul(b.numerator - b.base * b.denominator, den / b.denominator, right) ||
      !checked_add(left, right, total)) return false;
  auto bound = total / den + uint64_t(total % den != 0);
  if ((a.result.verified.upper_available && a.result.verified.upper_bound < bound) ||
      (b.result.verified.upper_available && b.result.verified.upper_bound < bound)) return false;
  printf("first=%s second=%s observations=%s reference=%s sites=%zu shared=%zu "
         "base=%llu numerator=%llu denominator=%llu lower=%llu\n",
         a.result.proof_sha256, b.result.proof_sha256, a.result.observations_sha256,
         a.result.reference_sha256, a.remaining.size(), shared,
         (unsigned long long)a.base, (unsigned long long)total,
         (unsigned long long)den, (unsigned long long)bound);
  return true;
}
} // namespace

int main(int argc, char** argv) {
  if (argc != 5) {
    fprintf(stderr, "Usage: origins-join SOURCE_A PROOF_A SOURCE_B PROOF_B\n");
    return 2;
  }
  matsen::memory_budget memory{1ULL << 30};
  part a{memory}, b{memory};
  if (!a.replay(argv[1], argv[2], memory) || !b.replay(argv[3], argv[4], memory)) {
    fprintf(stderr, "Expected two fully verified v5 receipts with no residue bonus\n");
    return 1;
  }
  return join(a, b) ? 0 : 1;
}
