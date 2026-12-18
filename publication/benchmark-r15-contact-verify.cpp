// Verify both sides of each finite row LP. Reader checks all signed
// packing capacities and charges. The optional archived witness supplies
// a nonnegative rational cover. No reconstruction algorithm is trusted.
#include "benchmark-r15-forecast-cover.hpp"
using namespace discover;
using namespace std;

struct Nat {
  static constexpr uint64_t radix = 1000000000;
  array<uint32_t, 16> a{};
  Nat() = default;
  explicit Nat(string_view s) {
    check(!s.empty() && s.size() <= 100 && (s.size()==1 || s.front()!='0'), "integer length");
    for (char c : s) {
      check(c>='0' && c<='9', "nonnegative integer expected");
      uint64_t carry=c-'0';
      for (auto& v:a) {
        carry+=10ULL*v;
        v=carry%radix;
        carry/=radix;
      }
      check(!carry,"integer overflow");
    }
  }
  void append(const Nat& x,uint64_t m) {
    __uint128_t carry{};
    for (size_t j=0;j<a.size();++j) {
      carry+=__uint128_t(x.a[j])*m+a[j];
      a[j]=carry%radix;
      carry/=radix;
    }
    check(!carry,"integer overflow");
  }
  bool operator<(const Nat& y) const {
    return lexicographical_compare(a.rbegin(),a.rend(),y.a.rbegin(),y.a.rend());
  }
};

string exact(const Frame& f, uint64_t base, istream& in) {
  vector<Nat> price;
  string denominator;
  Nat sum;
  for (int j=0;j<f.b.columns;++j) {
    int t,k;
    string n,d;
    check(bool(in>>t>>k>>n>>d) && t==f.t && k==j, "missing or reordered coordinate");
    if (!j) denominator=d;
    check(d==denominator && d!="0", "inconsistent denominator");
    price.emplace_back(n);
    if (j<f.b.sites) sum.append(price.back(),1);
  }
  Nat scale(denominator);
  sum.append(scale,base);
  Nat left,right;
  left.append(sum,f.d);
  right.append(scale,f.n);
  check(left.a==right.a,"dual charge differs from checked packing");
  for (const auto& r:f.b.rows) {
    Nat lhs,rhs;
    rhs.append(scale,r.rhs);
    // Clear the positive row divisor. Negative occurrence terms move
    // to the right, so both sides are unsigned throughout.
    for (auto [j,c]:r.cells) {
      if (c<0) rhs.append(price.at(j),uint64_t(-Wide(c)));
      else lhs.append(price.at(j),uint64_t(c));
    }
    check(!(lhs<rhs),"uncovered inequality");
  }
  return denominator;
}

int main(int argc,char** argv) try {
  check(argc==3 || argc==4,"usage: audit HISTORY.tsv ARM [WITNESS]");
  Reader r;
  r.append(argv[1],"d1",argv[2]);
  ifstream in;
  if (argc==4) {
    in.open(argv[3]);
    string line;
    check(getline(in,line) && line=="frame\tcolumn\tnumerator\tdenominator","cover header");
  }
  cout<<"arm\tframe\trows\tn\td\trepaired_n\trepaired_d\texact_denominator\n";
  for (auto& f:r.frames) {
    const auto repaired=cap(f,r.base,repair(f.b));
    const auto d=argc==4?exact(f,r.base,in):"NA";
    cout<<argv[2]<<'\t'<<f.t<<'\t'<<f.b.rows.size()<<'\t'<<f.n<<'\t'<<f.d<<'\t'
        <<repaired<<'\t'<<scale<<'\t'<<d<<'\n';
  }
  if (argc==4) {
    string tail;
    check(!(in>>tail) && in.eof(),"trailing witness data");
  }
} catch(const exception& e) {
  cerr<<e.what()<<'\n';
  return 1;
}
