#include "../../src/topology_family_packets.hpp"

#include <stdio.h>
#include <string.h>

namespace {
using namespace matsen;
using matsen::family::family_math;
using matsen::family::natural;
using namespace matsen::family::packets;
using ull = unsigned long long;

bool tiny() {
  memory_budget memory{1<<20};
  topology_bound_meter work{1'000'000};
  error err{};
  family_math math{memory,work,16,0,err};
  buffer<uint64_t> labels{memory}, masks{memory};
  buffer<rule> grammar{memory};
  constexpr auto top = uint64_t{1} << 63;
  constexpr uint64_t ones = 0x1111111111111111ULL;
  constexpr uint64_t names[]{1,2,4,3,5,6,7};
  constexpr rule tree[]{{3,0,1,1},{4,0,2,0},{5,1,2,0},{6,0,5,0},{6,1,4,top},{6,2,3,2}};
  for (auto v : names) if (!masks.push(v,err)) return false;
  for (auto r : tree) if (!grammar.push(r,err)) return false;
  for (size_t j = 0; j < 4; ++j) if (!labels.push(ones,err)) return false;
  const auto solve = [&](chart& c) { return c.solve(3,1,labels,masks,grammar); };
  const auto check = [&](chart& c, uint64_t mask, uint64_t expected) {
    natural n{}, v{};
    int cmp{};
    return c.counts.query(mask,n) && math.literal(expected,v) && math.compare(n,v,cmp) && !cmp;
  };
  chart c{memory,work,math,err};
  if (!solve(c) || c.score || c.pairs != 6 || !check(c,0,1) || !check(c,1,1) || !check(c,2,1) ||
      !check(c,3,2) || !check(c,top,2) || !check(c,top|3,3)) return false;
  buffer<term> projected{memory};
  if (!c.counts.project(top | 3,projected) || projected.size() != 3) return false;
  unsigned found{};
  for (auto v : projected) {
    if (v.required > 4) return false;
    found |= 1U << v.required;
  }
  if (found != 25) return false;
  // Root choice 0|12 is strictly better. Withholding its permission
  // removes all winners at price 1. A fresh restricted solve gives 2.
  labels[2] = labels[3] = ones + 1;
  grammar[3].bit = 4;
  chart low{memory,work,math,err};
  if (!solve(low) || low.score != 1 || !check(low,top|3,0) || !check(low,4,1)) return false;
  projected.clear();
  if (!low.counts.project(top|3,projected) || !projected.empty()) return false;
  grammar[3] = grammar[4];
  grammar[4] = grammar[5];
  grammar.pop();
  chart high{memory,work,math,err};
  if (!solve(high) || high.score != 2 || !check(high,top|3,2)) return false;
  const auto invalid = [&]() {
    err = {};
    chart bad{memory,work,math,err};
    return !solve(bad) && err.code == errc::invalid_graph;
  };
  grammar[4].bit = top;
  if (!invalid()) return false;
  grammar[4] = grammar[3];
  if (!invalid()) return false;
  grammar[4] = {6,3,4,0};
  if (!invalid()) return false;
  grammar[4] = tree[5];
  masks[5] = 5;
  if (!invalid()) return false;
  masks[5] = 6;
  labels[0] = 0;
  if (!invalid()) return false;
  labels[0] = ones;
  err = {};
  memory_budget none{0};
  chart oom{none,work,math,err};
  if (solve(oom) || err.code != errc::resource_limit) return false;
  topology_bound_meter stopped{1};
  chart halt{memory,stopped,math,err};
  return !solve(halt) && stopped.stop == topology_bound_stop::work_limit;
}

// A deterministic product of 96 independent two-choice triples. Eight
// choices are metered. Every one of the 256 bins must count 2^88 trees.
bool large(size_t limbs) {
  memory_budget memory{16<<20};
  topology_bound_meter work{1'000'000};
  error err{};
  family_math math{memory,work,limbs,0,err};
  buffer<state> nodes{memory};
  buffer<product> links{memory};
  histogram h{memory,work,math,err};
  const auto node = [&](size_t a, size_t b, uint64_t mark = 0) {
    return links.push({a,b,SIZE_MAX,mark},err) && nodes.push({links.size()-1},err);
  };
  for (size_t i = 0; i < 96; ++i) {
    const size_t j = nodes.size();
    if (!nodes.resize(j+3,err) || !node(j,j+1) || !node(j+1,j+2) || !node(j+2,j+3) ||
        !links.push({j,j+4,links.size()-1,i < 8 ? uint64_t{1} << i : 0},err)) return false;
    nodes[j+5].head = links.size()-1;
    if (i && !node(j-1,j+5)) return false;
  }
  const auto k = nodes.size()-1;
  nodes[k].live = true;
  if (!h.propagate(nodes,links,{k,k+1}))
    return limbs == 1 && err.code == errc::resource_limit && !h.result.end;
  if (limbs == 1 || h.result.end - h.result.begin != 256) return false;
  buffer<char> digits{memory};
  bool found[256]{};
  for (size_t j = h.result.begin; j < h.result.end; ++j) {
    const auto x = h.terms[j];
    digits.clear();
    if (x.required >= 256 || found[x.required] || !math.decimal(x.count,digits) ||
        !digits.push(0,err) || strcmp("309485009821345068724781056",digits.data())) return false;
    found[x.required] = true;
  }
  return true;
}

int next() {
  int c;
  do c = getchar(); while (c == ' ' || c == '\n' || c == '\t' || c == '\r');
  return c;
}
template<class T> bool number(T& result) {
  int c = next();
  if (c < '0' || c > '9') return false;
  uint64_t n{};
  do {
    if (!checked_mul(n,10,n) || !checked_add(n,uint64_t(c-'0'),n)) return false;
    c = getchar();
  } while (c >= '0' && c <= '9');
  result = T(n);
  return n == result && (c == ' ' || c == '\n' || c == '\t' || c == '\r' || c == EOF);
}
bool job(size_t n, size_t sites, const buffer<uint64_t>& labels) {
  memory_budget memory{uint64_t{256}<<20};
  topology_bound_meter work{500'000'000};
  error err{};
  family_math math{memory,work,4096,0,err};
  buffer<uint64_t> masks{memory};
  buffer<rule> rules{memory};
  size_t nc{}, nr{}, queries{}, offers{};
  size_t words = (n+63)/64;
  if (!number(nc) || nc <= n || nc > 1000000 || !number(nr) || nr > 1000000 ||
      !number(queries) || queries > 80 ||
      !masks.resize(nc*words,err) || !rules.resize(nr,err)) return false;
  // A positive number of projection masks follows the grammar if
  // the query code exceeds the sixteen scalar controls.
  if (queries > 16) {
    offers = queries-16;
    queries = 0;
  }
  for (size_t i = 0; i < n; ++i) masks[i*words+i/64] = uint64_t{1} << (i%64);
  for (size_t i = n*words; i < masks.size(); ++i)
    if (!number(masks[i])) return false;
  for (auto& r : rules)
    if (!number(r.parent) || !number(r.left) || !number(r.right) || !number(r.bit)) return false;
  uint64_t allowed[64]{};
  for (size_t j = 0; j < offers; ++j) if (!number(allowed[j])) return false;
  chart c{memory,work,math,err};
  const auto start = clock_ns();
  if (!c.solve(n,sites,labels,masks,rules)) {
    fprintf(stderr,"%s\n",work.stop != topology_bound_stop::none ? "work limit" : err.message);
    return false;
  }
  auto& h = c.counts;
  const auto pre = work.used;
  natural answers[16]{};
  for (size_t j = 0; j < queries; ++j)
    if (!h.query(j,answers[j])) return false;
  size_t offsets[65]{};
  buffer<term> projected{memory};
  for (size_t j = 0; j < offers; ++j) {
    if (!h.project(allowed[j],projected)) return false;
    offsets[j+1] = projected.size();
  }
  const auto elapsed = clock_ns() - start;
  if (printf("%llu %llu %llu %llu %llu %zu %llu %llu %llu %llu %llu",ull(c.score),ull(c.pairs),
             ull(h.live),ull(h.arcs),ull(h.products),h.terms.size(),ull(c.build_work),
             ull(pre-c.build_work),ull(work.used-pre),ull(memory.peak()),ull(elapsed)) < 0) return false;
  buffer<char> digits{memory};
  for (size_t i = h.result.begin; i < h.result.end; ++i) {
    digits.clear();
    if (!math.decimal(h.terms[i].count,digits) || !digits.push(0,err) ||
        printf(" %llu=%s",ull(h.terms[i].required),digits.data()) < 0) return false;
  }
  for (size_t j = 0; j < queries; ++j) {
    digits.clear();
    if (!math.decimal(answers[j],digits) || !digits.push(0,err) || printf(" %s",digits.data()) < 0)
      return false;
  }
  for (size_t j = 0; j < offers; ++j)
    for (size_t k = offsets[j]; k < offsets[j+1]; ++k) {
      digits.clear();
      if (!math.decimal(projected[k].count,digits) || !digits.push(0,err) ||
          printf(" %zu:%llu=%s",j,ull(projected[k].required),digits.data()) < 0) return false;
    }
  return putchar('\n') != EOF;
}

bool batch() {
  memory_budget memory{uint64_t{32}<<20};
  buffer<uint64_t> labels{memory};
  error err{};
  size_t n{}, sites{}, jobs{};
  if (!number(n) || n < 2 || n > 100000 || !number(sites) || !sites || sites > 100000 ||
      !number(jobs) || !jobs || jobs > 100000 ||
      !labels.resize((n+1)*((sites+15)/16),err)) return false;
  for (auto& word : labels) if (!number(word)) return false;
  for (size_t j = 0; j < jobs; ++j)
    if (!job(n,sites,labels)) return false;
  return next() == EOF && !ferror(stdin) && !fflush(stdout);
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 1) return tiny() && large(1) && large(16) ? 0 : 1;
  return argc == 2 && !strcmp(argv[1],"--batch") && batch() ? 0 : 1;
}
