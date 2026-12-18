// Read-only cross-pricing diagnostic. No production code, no proof credit.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "cross-pricing line %d failed: %s\n", __LINE__, #x); exit(1); } } while (0)

using U = unsigned long long;
double d[2][2][10649];
char line[1 << 20];

void load(const char* path, int arm) {
  FILE* in = fopen(path, "r");
  CHECK(in);
  size_t n[2]{};
  while (fgets(line, sizeof(line), in)) {
    unsigned frame, col;
    U bits;
    if (sscanf(line, "D %u 0 %u %llu", &frame, &col, &bits) != 3 || frame > 1 || col >= 10649) continue;
    CHECK(n[frame]++ == col);
    static_assert(sizeof(bits) == sizeof(double));
    memcpy(&d[arm][frame][col], &bits, sizeof(bits));
    CHECK(std::isfinite(d[arm][frame][col]));
  }
  CHECK(n[0] == 10649 && n[1] == 10649 && !ferror(in));
  fclose(in);
}

void evaluate(const char* path, int arm, FILE* out) {
  FILE* in = fopen(path, "r");
  CHECK(in);
  unsigned total{}, initial{}, cross{}, both{}, own{};
  auto name = arm ? "contacts" : "control";
  while (fgets(line, sizeof(line), in)) {
    unsigned a, b, c, x, y, z, rhs;
    char extra;
    if (sscanf(line, "R 1 0 %*s 4 %*u %u 1 %u:%u,%u:%u,%u:%u%c", &rhs, &a, &x, &b, &y, &c, &z, &extra) != 8 ||
        extra != '\t')
      continue;
    CHECK(a < b && b < c && c < 10649);
    auto gap = [&](int side, int frame) {
      auto price = d[side][frame];
      return rhs - (x * price[a] + y * price[b] + z * price[c]);
    };
    double g = gap(0, 0), h = gap(0, 1), k = gap(1, 1);
    bool still_violated = (arm ? k : h) > 1e-7;
    bool violated = (arm ? h : k) > 1e-7;
    ++total;
    initial += g > 1e-7;
    cross += violated;
    both += g > 1e-7 && violated;
    own += still_violated;
    fprintf(out, "%s\t%u:%u,%u:%u,%u:%u\t%u\t%.10g\t%.10g\t%.10g\n", name, a + 1, x, b + 1, y, c + 1, z, rhs,
            g, h, k);
  }
  CHECK(!ferror(in) && total);
  fclose(in);
  printf("%s\t%u\t%u\t%u\t%u\t%u\n", name, total, initial, cross, both, own);
}

int main(int argc, char** argv) {
  CHECK(argc == 4);
  load(argv[1], 0);
  load(argv[2], 1);
  CHECK(!memcmp(d[0][0], d[1][0], sizeof(d[0][0])));
  FILE* out = fopen(argv[3], "w");
  CHECK(out);
  puts("arm\ttriples\tviol_open\tviol_other\tviol_both\tviol_own");
  fputs("arm\tterms\trhs\tgap_open\tgap_control\tgap_contacts\n", out);
  evaluate(argv[1], 0, out);
  evaluate(argv[2], 1, out);
  CHECK(!ferror(out) && !fclose(out));
}
