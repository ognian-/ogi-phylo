#include "larch3_root_rank_math.hpp"
#include "larch3_root.hpp"

namespace matsen::larch3::root_detail {
namespace {
constexpr size_t width = 12;
static_assert(sizeof(rank_summary::matrix) == width * width * sizeof(int64_t));

uint64_t magnitude(int64_t x) noexcept {
  return x < 0 ? uint64_t{} - uint64_t(x) : uint64_t(x);
}

double absolute(double x) noexcept { return x < 0 ? -x : x; }

// Every rotation rescales its arguments so the only square roots we
// need are on [1,2]. Six Newton steps suffice without a libm dependency.
double root(double x) noexcept {
  double y = 1;
  for (unsigned i = 0; i < 6; ++i) y = 0.5 * (y + x / y);
  return y;
}

constexpr auto primes = [] {
  struct list { uint16_t values[53]{}; } result;
  size_t count{};
  for (unsigned p = 65535; count < 53 && p > 32768; p -= 2) {
    unsigned d = 3;
    while (d*d <= p && p%d) d += 2;
    if (d*d > p) result.values[count++] = uint16_t(p);
  }
  return result;
}();
static_assert(primes.values[52] > 32768 && 53 * 15 >= width * 66);

struct spectrum {
  problem& p;
  const size_t n;
  int64_t a[width][width]{};
  double m[width][width]{};
  uint64_t high{}, mass{}, distinct{}, modular{}, positive{}, negative{};
  uint64_t participation{}, stable{}, largest{};

  bool prepare(const rank_summary& input) noexcept {
    if (!n || n > width) return p.invalid("invalid rank panel width");
    if (!p.work.take(4*n*n + n*n*n)) return false;
    uint64_t divisor{};
    for (size_t i = 0; i < n; ++i) {
      if (input.matrix[i][i] <= 0 || uint64_t(input.matrix[i][i]) != input.gains[i])
        return p.invalid("invalid rank diagonal");
      if (!checked_add(mass, input.gains[i], mass))
        return fail(p.err, errc::overflow, i, "rank gain sum overflow");
      for (size_t j = 0; j < n; ++j) {
        const auto x = input.matrix[i][j];
        if (input.matrix[j][i] != x) return p.invalid("asymmetric rank matrix");
        auto v = magnitude(x);
        if (v > high) high = v;
        if (divisor == 1) continue;
        while (v) {
          if (!p.work.take()) return false;
          const auto r = divisor % v;
          divisor = v;
          v = r;
        }
      }
      bool seen{};
      for (size_t k = 0; k < i && !seen; ++k) {
        size_t j{};
        while (j < n && input.matrix[k][j] == input.matrix[i][j]) ++j;
        seen = j == n;
      }
      distinct += !seen;
    }
    // Dividing by the common gain unit preserves all ranks, even when
    // every entry of the original matrix vanished modulo the first prime.
    high /= divisor;
    for (size_t i = 0; i < n; ++i) {
      for (size_t j = 0; j < n; ++j) {
        a[i][j] = input.matrix[i][j] / int64_t(divisor);
        m[i][j] = double(a[i][j]) / double(high);
      }
    }
    return true;
  }

  // Eliminate by scaling each changed row by the nonzero pivot before
  // subtraction. No inverses, and all products fit comfortably in 64 bits.
  size_t field_rank(int64_t prime) const noexcept {
    uint64_t r[width][width]{};
    for (size_t i = 0; i < n; ++i) {
      for (size_t j = 0; j < n; ++j) {
        const auto x = a[i][j] % prime;
        r[i][j] = uint64_t(x < 0 ? x + prime : x);
      }
    }
    const auto q = uint64_t(prime);
    size_t rank{};
    for (size_t j = 0; j < n; ++j) {
      size_t k = rank;
      while (k < n && !r[k][j]) ++k;
      if (k == n) continue;
      if (k != rank)
        for (size_t t = j; t < n; ++t) ogi::swap(r[k][t], r[rank][t]);
      for (size_t i = rank+1; i < n; ++i) {
        if (!r[i][j]) continue;
        for (size_t t = j+1; t < n; ++t)
          r[i][t] = (q*q + r[rank][j]*r[i][t] - r[i][j]*r[rank][t]) % q;
      }
      ++rank;
    }
    return rank;
  }

  bool exact_rank() noexcept {
    // Every nonzero minor mod p is nonzero over Q. Conversely, if the
    // largest field rank so far is r, every (r+1)-minor is divisible by
    // ALL primes tried. Hadamard bounds a minor of size d by (4*high)^d
    // since d <= 12. Once the product exceeds that bound each such minor
    // must vanish. Count bits without constructing the product or minors.
    const auto bits = 66u - unsigned(__builtin_clzll(high));
    unsigned covered{};
    for (auto prime : primes.values) {
      if (!p.work.take(3*n*n + n*n*n)) return false;
      const auto rank = field_rank(prime);
      if (rank > modular) modular = rank;
      covered += 15;
      if (modular == n || covered >= bits * (modular + 1)) return true;
    }
    return p.invalid("insufficient rank moduli");
  }

  // Orthogonal Jacobi similarity on the signed matrix itself. Equal
  // magnitude eigenvalues of opposite signs must remain distinguishable.
  bool diagonalize() noexcept {
    for (unsigned sweep = 0; sweep < 48; ++sweep) {
      if (!p.work.take(n*n)) return false;
      bool changed{};
      for (size_t i = 0; i < n; ++i) {
        for (size_t j = i+1; j < n; ++j) {
          const double b = m[i][j];
          if (absolute(b) <= 0x1p-48) continue;
          if (!p.work.take(48 + 6*n)) return false;
          changed = true;
          const double d = 0.5 * (m[j][j] - m[i][i]);
          const double h = absolute(d) > absolute(b) ? absolute(d) : absolute(b);
          const double x = d/h, y = b/h, radius = root(x*x + y*y);
          const double t = y / (x < 0 ? x-radius : x+radius);
          const double c = 1 / root(1 + t*t), s = t*c;
          m[i][i] -= t*b;
          m[j][j] += t*b;
          m[i][j] = m[j][i] = 0;
          for (size_t k = 0; k < n; ++k) {
            if (k == i || k == j) continue;
            const double u = m[k][i], v = m[k][j];
            m[i][k] = m[k][i] = c*u - s*v;
            m[j][k] = m[k][j] = s*u + c*v;
          }
        }
      }
      if (!changed) return true;
    }
    return p.stop("rank_sweep_cap");
  }

  bool summarize() noexcept {
    if (!p.work.take(8*n)) return false;
    double peak{}, energy{}, fourth{};
    for (size_t i = 0; i < n; ++i) {
      const auto x = absolute(m[i][i]);
      if (peak < x) peak = x;
      energy += x*x;
      fourth += (x*x)*(x*x);
    }
    for (size_t i = 0; i < n; ++i) {
      positive += m[i][i] > rank_relative_tolerance * peak;
      negative += m[i][i] < -rank_relative_tolerance * peak;
    }
    const auto ppm = [](double x) { return uint64_t(1'000'000*x + 0.5); };
    stable = ppm(energy / (peak*peak));
    largest = ppm((peak*peak) / energy);
    if (high > (1u << 23)) {
      participation = ppm((energy*energy) / fourth);
      return true;
    }
    // Exact trace ratio for small entries. The largest rounded numerator
    // fits in 128 bits: 10^6 * 12^4 * 2^92 < 2^127. The symmetric matrix
    // gives tr(A^4) = ||A^2||_F^2, including indefinite cases.
    if (!p.work.take(n*n*(n+2))) return false;
    using wide = __uint128_t;
    wide second{}, denominator{};
    for (size_t i = 0; i < n; ++i) {
      for (size_t j = 0; j < n; ++j) {
        int64_t dot{};
        for (size_t k = 0; k < n; ++k) dot += a[i][k]*a[j][k];
        if (i == j) second += uint64_t(dot);
        denominator += wide(magnitude(dot)) * magnitude(dot);
      }
    }
    participation = uint64_t((1'000'000*second*second + denominator/2) / denominator);
    return true;
  }
};
} // namespace

bool rank_spectrum(problem& p, rank_summary& summary) noexcept {
  spectrum s{p, summary.count};
  if (!s.prepare(summary) || !s.exact_rank() || !s.diagonalize() || !s.summarize() ||
      !p.work.take(0)) return false;
  summary.rank = s.positive + s.negative;
  summary.positive = s.positive;
  summary.negative = s.negative;
  summary.modular = s.modular;
  summary.distinct = s.distinct;
  summary.mass = s.mass;
  summary.participation_ppm = s.participation;
  summary.stable_ppm = s.stable;
  summary.largest_ppm = s.largest;
  return true;
}
} // namespace matsen::larch3::root_detail
