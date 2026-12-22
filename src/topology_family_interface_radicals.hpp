#pragma once

// Included by topology_family_interface_joint.hpp. Count labelled rooted
// resolutions by both scores and both root states. Remove indifferent
// terminals, differentiate the resulting five-radical series, then restore
// the indifferent terminals by edge insertion.
struct radicals {
  static constexpr unsigned max_score = 6, max_tips = 96;
  static constexpr uint64_t origin = 0x4040404040ULL;
  static constexpr unsigned stride = max_tips+1;
  struct plan { range terms{}; bool ready{}, computing{}; };
  meter& m;
  plan polys[6][max_score+1][max_score+1]{};
  table<int64_t> monomials{m};
  buffer<integer> derivatives{m.mem,true}, choose{m.mem,true}, trees{m.mem,true};
  table<integer> coupled{m};
  polynomial coefficients{m};
  table<range> by_crisp{m}, profiles{m};
  struct response { unsigned mask; integer count; };
  buffer<response> values{m.mem,true};
  uint64_t combinations{};
  unsigned prepared{};

  static uint64_t unit(unsigned s) noexcept { return s ? bit(s-1) : 0; }
  static int exponent(uint64_t e, unsigned j) noexcept { return int((e>>(8*j))&255)-64; }
  static int64_t scale(unsigned i, unsigned j) noexcept {
    return int64_t{1} << (i+j ? i+j-1 : 0);
  }
  bool monomial(uint64_t key, int64_t x, int64_t y = 1, int64_t z = 1) noexcept {
    int64_t* c{};
    if (!monomials.lookup(key,0,c)) return false;
    int64_t k{};
    if (__builtin_mul_overflow(x,y,&k) || __builtin_mul_overflow(k,z,&k) ||
        __builtin_add_overflow(*c,k,c)) return m.overflow();
    return true;
  }
  bool series(unsigned s, unsigned i, unsigned j) noexcept {
    auto& p = polys[s][i][j];
    if (p.ready) return true;
    if (p.computing) return m.bad("cyclic score recurrence");
    p.computing = true;
    if (!m.work.take(72*(1+i)*(1+j))) return false;
    if (!(i+j)) {
      for (unsigned h = 0; h < 6; ++h) {
        const auto v = combine(h,s);
        if (v.a || v.b || v.state != s) continue;
        const int sign = ((states[h][0]==3)+(states[h][1]==3)+
                          (states[s][0]==3)+(states[s][1]==3)) % 2 ? -1 : 1;
        if (!monomial(origin,sign) || !monomial(origin+unit(h),-sign)) return false;
      }
    } else {
      // Complete the dependencies before opening this polynomial's
      // accumulator. Ordered children account for the factor of two.
      for (unsigned pass = 0; pass < 2; ++pass)
        for (unsigned x = 0; x < 6; ++x)
          for (unsigned y = x; y < 6; ++y) {
            const auto v = combine(x,y);
            if (v.state != s || v.a > i || v.b > j) continue;
            for (unsigned a = 0; a <= i-v.a; ++a)
              for (unsigned b = 0; b <= j-v.b; ++b) {
                unsigned c = i-v.a-a, d = j-v.b-b;
                if (x==y && (a>c || (a==c && b>d))) continue;
                if ((x==s && a==i && b==j) || (y==s && c==i && d==j)) continue;
                if (!pass) {
                  if (!series(x,a,b) || !series(y,c,d)) return false;
                  continue;
                }
                const auto denom = scale(a,b)*scale(c,d)*(1+(x==y && a==c && b==d));
                if (scale(i,j)%denom) return m.bad("inexact radical scaling");
                const auto k = scale(i,j)/denom;
                auto u = polys[x][a][b].terms, w = polys[y][c][d].terms;
                for (auto l = u.begin; l < u.end; ++l) {
                  auto t = monomials.data[l];
                  for (auto r = w.begin; r < w.end; ++r) {
                    auto z = monomials.data[r];
                    if (!monomial(t.key+z.key-origin-unit(s),t.value,z.value,k)) return false;
                  }
                }
              }
          }
    }
    if (!monomials.finish(p.terms)) return false;
    p.computing = false;
    p.ready = true;
    return true;
  }
  // Powers after differentiation have absolute value below 320 for
  // at most 96 leaves and scores of at most six in either component.
  static constexpr int radius = 320;
  const integer& diff(int power, unsigned degree) const noexcept {
    return derivatives[(power+radius)*stride+degree];
  }
  bool prepare(unsigned n) noexcept {
    if (prepared || !n || n > max_tips) return m.bad("unsupported profile width");
    prepared = n;
    if (!m.work.take(stride*(stride+2*radius+2)) ||
        !derivatives.resize(stride*(2*radius+1),m.err) || !choose.resize(stride*stride,m.err) ||
        !trees.resize(stride,m.err)) return false;
    const auto one = integer::word(1);
    trees[1] = one;
    for (unsigned i = 0; i <= n; ++i) {
      if (i>=2) {
        trees[i] = trees[i-1];
        if (!trees[i].scale(m,2*i-3)) return false;
      }
      for (unsigned j = 0; j <= i; ++j) {
        auto& v = choose[i*stride+j];
        if (!j || j == i) v = one;
        else {
          v = choose[(i-1)*stride+j];
          if (!v.plus(m,choose[(i-1)*stride+j-1])) return false;
        }
      }
    }
    // Only form the needed portion. Degrees plus the differentiated
    // negative power cannot both be maximal for a legal profile.
    for (int p = -radius; p <= radius; ++p) {
      auto* line = derivatives.data()+(p+radius)*stride;
      line[0] = one;
      for (unsigned i = 1; i <= n && int(2*i)-p <= int(2*n+64); ++i) {
        line[i] = line[i-1];
        if (!line[i].scale(m,2*int(i)-2-p)) return false;
      }
    }
    return true;
  }
  bool derivative(unsigned d, unsigned e, int p, int q, int r, integer*& result) noexcept {
    if (p < -radius || p > radius || q < -radius || q > radius || r < -radius || r > radius)
      return m.bad("radical exponent out of range");
    const int limit = int(2*prepared+64);
    if (int(2*d)-p > limit || int(2*e)-q > limit || int(2*(d+e))-r > limit)
      return m.bad("radical derivative out of range");
    const auto key = uint64_t(p+radius) | (uint64_t(q+radius)<<10) |
                     (uint64_t(r+radius)<<20) | (uint64_t(d)<<30) | (uint64_t(e)<<38);
    bool fresh{};
    if (!coupled.lookup(key,0,result,&fresh)) return false;
    if (!fresh) return true;
    if (!m.work.take((d+1)*(e+1))) return false;
    for (unsigned j = 0; j <= d; ++j)
      for (unsigned k = 0; k <= e; ++k) {
        const auto& x = diff(p,d-j);
        const auto& y = diff(q,e-k);
        const auto& z = diff(r,j+k);
        if (!x.n || !y.n || !z.n) continue;
        integer term{};
        if (!term.multiply(m,x,y) || !term.multiply(m,term,z) ||
            !term.multiply(m,term,choose[d*stride+j]) || !term.multiply(m,term,choose[e*stride+k]) ||
            !result->plus(m,term)) return false;
      }
    return true;
  }
  // Differentiate the three pure profiles first. Only the remaining
  // ambiguous counts vary across calls with the same five arguments.
  bool crisp(unsigned i, unsigned j, unsigned a, unsigned b, unsigned c, range& out) noexcept {
    const auto key = i | (j<<4) | (a<<8) | (b<<16) | (c<<24);
    range* saved{};
    bool fresh{};
    if (!by_crisp.lookup(key,0,saved,&fresh)) return false;
    if (fresh) {
      for (unsigned h = 0; h < 6; ++h) {
        if (!series(h,i,j)) return false;
        auto r = polys[h][i][j].terms;
        if (!m.work.take(r.end-r.begin)) return false;
        for (size_t t = r.begin; t < r.end; ++t) {
          const auto& v = monomials.data[t];
          const int x = exponent(v.key,2), y = exponent(v.key,3), z = exponent(v.key,4);
          const auto& l = diff(x,a);
          const auto& u = diff(y,b);
          const auto& w = diff(z,c);
          if (!l.n || !u.n || !w.n) continue;
          const auto code = uint64_t(exponent(v.key,0)+x+128) |
                           (uint64_t(exponent(v.key,1)+y+128)<<8) | (uint64_t(z+128)<<16);
          integer value{};
          if (!value.multiply(m,l,u) || !value.multiply(m,value,w) || !value.scale(m,v.value) ||
              !coefficients.add(code,h,value)) return false;
        }
      }
      if (!coefficients.finish(*saved)) return false;
    }
    out = *saved;
    return true;
  }
  bool counts(uint64_t code, unsigned i, unsigned j, range& out) noexcept {
    const unsigned f = code & 255, d = (code>>8)&255, e = (code>>16)&255;
    const unsigned a = (code>>24)&255, b = (code>>32)&255, c = (code>>40)&255;
    const auto n = d+e+a+b+c;
    if ((code>>48) || !(n+f) || n+f>prepared || i>max_score || j>max_score)
      return m.bad("invalid contracted profile");
    out = {};
    if ((!i && a && b+c+e) || (!j && b && a+c+d) ||
        i > a || i > b+c+e || j > b || j > a+c+d) return true;
    range* saved{};
    bool fresh{};
    if (!profiles.lookup(code,i|(j<<8),saved,&fresh)) return false;
    if (fresh) {
      saved->begin = values.size();
      if (!n) {
        if (!m.push(values,response{0,trees[f]})) return false;
      } else {
        range list{};
        if (!crisp(i,j,a,b,c,list) || !m.work.take(list.end-list.begin)) return false;
        integer results[6]{};
        combinations += list.end-list.begin;
        for (auto k = list.begin; k < list.end; ++k) {
          auto v = coefficients.data[k];
          const auto r = v.key;
          integer *w{}, term{};
          if (!derivative(d,e,int(r&255)-128-2*int(a),int((r>>8)&255)-128-2*int(b),
                          int((r>>16)&255)-128-2*int(c),w)) return false;
          if (!w->n) continue;
          if (!term.multiply(m,v.value,*w) || !results[v.tag].plus(m,term)) return false;
        }
        for (unsigned h = 0; h < 6; ++h) {
          auto& v = results[h];
          if (!v.n) continue;
          if (v.neg || v.divide(uint64_t(scale(i,j)))) return m.bad("invalid joint root response");
          for (unsigned k = n+1; k <= n+f; ++k)
            if (!v.scale(m,2*k-3)) return false;
          if (!m.push(values,response{h,v})) return false;
        }
      }
      saved->end = values.size();
    }
    out = *saved;
    return true;
  }
};
