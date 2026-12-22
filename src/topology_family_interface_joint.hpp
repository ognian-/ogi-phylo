#pragma once

#include <larch3/topology_bound.hpp>

// Local binary resolutions on a compulsory junction. Profiles have two
// Fitch masks. All leaves remain named even when their profiles agree.
namespace matsen::family::joint_scores {

using bits = __uint128_t;
inline unsigned size(bits x) noexcept {
  return __builtin_popcountll(uint64_t(x)) + __builtin_popcountll(uint64_t(x >> 64));
}
inline unsigned first(bits x) noexcept {
  return uint64_t(x) ? unsigned(__builtin_ctzll(uint64_t(x))) : 64u + __builtin_ctzll(uint64_t(x >> 64));
}

struct meter {
  memory_budget& mem;
  topology_bound_meter& work;
  error& err;
  bool bad(const char* msg) noexcept { return fail(err,errc::invalid_graph,work.used,msg); }
  bool overflow() noexcept { return fail(err,errc::overflow,work.used,"joint arithmetic overflow"); }
  template<class T> bool push(buffer<T>& dst, const T& v) noexcept {
    return work.take(dst.size() == dst.capacity() ? dst.size()+1 : 1) && dst.push(v,err);
  }
};

// Inline signed accumulators keep short-lived polynomial updates out of
// the allocation pool. Check all carries, including those on cancellation.
struct integer {
  static constexpr unsigned capacity = 12;
  uint64_t limb[capacity]{};
  unsigned n{};
  bool neg{};

  static integer word(uint64_t x) noexcept {
    integer a{};
    a.limb[0] = x;
    a.n = bool(x);
    return a;
  }
  void trim() noexcept {
    while (n && !limb[n-1]) --n;
    if (!n) neg = false;
  }
  bool plus(meter& m, const integer& v, bool subtract = false) noexcept {
    if (!v.n) return true;
    const bool sign = v.neg != subtract;
    if (!n) { *this = v; neg = sign; return true; }
    const auto len = v.n > n ? v.n : n;
    if (!m.work.take(len*2)) return false;
    if (neg == sign) {
      uint64_t carry{};
      for (unsigned i = 0; i < len; ++i) {
        const bits t = bits(i < n ? limb[i] : 0) + (i < v.n ? v.limb[i] : 0) + carry;
        limb[i] = uint64_t(t);
        carry = uint64_t(t >> 64);
      }
      n = len;
      if (carry) {
        if (n == capacity) return m.overflow();
        limb[n++] = carry;
      }
    } else {
      auto k = len;
      if (n == v.n) while (k && limb[k-1] == v.limb[k-1]) --k;
      if (!k) { n = 0; neg = false; return true; }
      const bool reverse = n < v.n || (n == v.n && limb[k-1] < v.limb[k-1]);
      uint64_t borrow{};
      for (unsigned i = 0; i < k; ++i) {
        const bits x = i < n ? limb[i] : 0, y = i < v.n ? v.limb[i] : 0;
        const auto d = (reverse ? y-x : x-y) - borrow;
        limb[i] = uint64_t(d);
        borrow = unsigned(d >> 127);
      }
      if (borrow) return m.overflow();
      n = k;
      if (reverse) neg = sign;
      trim();
    }
    return true;
  }
  bool multiply(meter& m, const integer& a, const integer& b) noexcept {
    if (!m.work.take(1+a.n*b.n)) return false;
    if (!a.n || !b.n) { n = 0; neg = false; return true; }
    if (a.n+b.n > capacity+1) return m.overflow();
    integer z{};
    z.n = a.n+b.n;
    z.neg = a.neg != b.neg;
    for (unsigned i = 0; i < a.n; ++i) {
      uint64_t carry{};
      for (unsigned j = 0; j < b.n; ++j) {
        const auto p = bits(a.limb[i])*b.limb[j]+z.limb[i+j]+carry;
        z.limb[i+j] = uint64_t(p);
        carry = uint64_t(p >> 64);
      }
      if (i+b.n < capacity) z.limb[i+b.n] = carry;
      else {
        if (carry) return m.overflow();
        --z.n;
      }
    }
    z.trim();
    *this = z;
    return true;
  }
  bool scale(meter& m, int64_t k) noexcept {
    auto s = word(k < 0 ? 0-uint64_t(k) : uint64_t(k));
    s.neg = k < 0;
    return multiply(m,*this,s);
  }
  uint64_t divide(uint64_t d) noexcept {
    uint64_t residue{};
    for (unsigned i = n; i-- > 0;) {
      const auto x = (bits(residue)<<64) | limb[i];
      limb[i] = uint64_t(x/d);
      residue = uint64_t(x%d);
    }
    trim();
    return residue;
  }
};

struct range { size_t begin{}, end{}; };
inline uint64_t hash(uint64_t x) noexcept {
  x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL;
  x ^= x >> 27; x *= 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

// Tables can publish many disjoint ranges. Only the active range needs
// a hash index. Retire that index before beginning the next polynomial.
template<class T> struct table {
  struct entry { uint64_t key; uint32_t tag; T value; };
  meter& m;
  buffer<entry> data{m.mem,true};
  buffer<uint32_t> slots{m.mem,true};
  size_t start{};

  bool lookup(uint64_t key, uint32_t tag, T*& result, bool* fresh = nullptr) noexcept {
    if (!m.work.take()) return false;
    if ((data.size()-start+1)*2 > slots.size()) {
      size_t cap = slots.empty() ? 32 : 2*slots.size();
      if (!m.work.take(2*cap) || !slots.resize(cap,m.err)) return false;
      for (auto& s : slots) s = 0;
      for (size_t j = start; j < data.size(); ++j) {
        const auto& e = data[j];
        size_t k = hash(e.key ^ uint64_t(e.tag)*0x9e3779b97f4a7c15ULL) & (cap-1);
        while (slots[k]) {
          if (!m.work.take()) return false;
          k = (k+1)&(cap-1);
        }
        slots[k] = uint32_t(j+1);
      }
    }
    size_t i = hash(key ^ uint64_t(tag)*0x9e3779b97f4a7c15ULL) & (slots.size()-1);
    while (slots[i]) {
      auto& e = data[slots[i]-1];
      if (e.key == key && e.tag == tag) {
        result = &e.value;
        if (fresh) *fresh = false;
        return true;
      }
      if (!m.work.take()) return false;
      i = (i+1)&(slots.size()-1);
    }
    if (data.size() >= UINT32_MAX) return m.overflow();
    if (!m.push(data,entry{key,tag,{}})) return false;
    slots[i] = uint32_t(data.size());
    result = &data[data.size()-1].value;
    if (fresh) *fresh = true;
    return true;
  }
  bool finish(range& r) noexcept {
    if (!m.work.take(data.size()-start)) return false;
    size_t k = start;
    for (size_t j = start; j < data.size(); ++j) {
      if constexpr (ogi::is_same_v<T,integer>) {
        if (!data[j].value.n) continue;
      } else if (!data[j].value) continue;
      if (k != j) data[k] = data[j];
      ++k;
    }
    if (!data.resize(k,m.err)) return false;
    r = {start,k};
    start = k;
    slots.clear();
    return true;
  }
  bool add(uint64_t key, uint32_t tag, const integer& v, bool sub = false) noexcept {
    if (!v.n) return true;
    T* p{};
    return lookup(key,tag,p) && p->plus(m,v,sub);
  }
};

// Finalized ranges are immutable. Retain the used limbs only. Pages
// avoid the simultaneous old/new allocation of a growing chart.
template<class T> struct pages {
  meter& m;
  static constexpr unsigned shift = 15, page = 1u<<shift;
  buffer<T*> list{m.mem,true};
  size_t used{};
  ~pages() {
    for (auto block : list) m.mem.deallocate(block);
  }
  size_t size() const noexcept { return used; }
  bool empty() const noexcept { return !used; }
  const T& operator[](size_t i) const noexcept { return list[i>>shift][i&(page-1)]; }
  bool append(const T& value) noexcept {
    if (!(used&(page-1))) {
      auto p = static_cast<T*>(m.mem.allocate(page*sizeof(T),m.err,true));
      if (!p) return false;
      if (!m.push(list,p)) { m.mem.deallocate(p); return false; }
    }
    ::new(static_cast<void*>(list[used>>shift]+(used&(page-1)))) T(value);
    ++used;
    return true;
  }
};

struct frozen {
  struct record { uint64_t key; uint32_t tag, offset; };
  meter& m;
  pages<record> rows{m};
  pages<uint64_t> digits{m};
  size_t size() const noexcept { return rows.size(); }
  bool empty() const noexcept { return rows.empty(); }
  table<integer>::entry operator[](size_t i) const noexcept {
    auto r = rows[i];
    size_t off = r.offset;
    const auto flags = digits[off++];
    table<integer>::entry x{r.key,r.tag,{}};
    x.value.n = unsigned(flags>>1);
    x.value.neg = flags&1;
    for (unsigned j = 0; j < x.value.n; ++j) x.value.limb[j] = digits[off++];
    return x;
  }
  bool append(const table<integer>::entry& x) noexcept {
    if (digits.size() > UINT32_MAX) return m.overflow();
    if (!m.work.take(2+x.value.n) || !rows.append(record{x.key,x.tag,uint32_t(digits.size())}) ||
        !digits.append(2*x.value.n+x.value.neg)) return false;
    for (unsigned j = 0; j < x.value.n; ++j)
      if (!digits.append(x.value.limb[j])) return false;
    return true;
  }
};
struct polynomial {
  meter& m;
  table<integer> active{m};
  frozen data{m};
  bool add(uint64_t key, uint32_t tag, const integer& v, bool sub = false) noexcept {
    return active.add(key,tag,v,sub);
  }
  bool finish(range& out) noexcept {
    out.begin = data.size();
    if (!m.work.take(active.data.size())) return false;
    for (const auto& e : active.data)
      if (e.value.n && !data.append(e)) return false;
    out.end = data.size();
    active.data.clear();
    active.slots.clear();
    return true;
  }
};

constexpr unsigned states[6][2] = {{3,3},{3,2},{2,3},{1,2},{2,1},{2,2}};
constexpr uint64_t bit(unsigned i) noexcept { return uint64_t{1} << (8*i); }
struct join { unsigned state{}, a{}, b{}; };
constexpr join combine(unsigned x, unsigned y) noexcept {
  unsigned a = states[x][0] & states[y][0], b = states[x][1] & states[y][1];
  for (unsigned i = 0; i < 6; ++i)
    if (states[i][0] == (a ? a : 3) && states[i][1] == (b ? b : 3)) return {i,!a,!b};
  return {6,0,0};
}

#include "topology_family_interface_radicals.hpp"
#include "topology_family_interface_joint_chart.hpp"

} // namespace matsen::family::joint_scores
