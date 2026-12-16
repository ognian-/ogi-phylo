// Unit all-tip projections. Every queried anchor gets its own random stream.
// Cost is counted in (tip, candidate, extension) inspections, including rejects.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

extern "C" int project(int n, int tips, const uint8_t* pattern,
                       const double* prices, int width, int count,
                       const int32_t* anchors, const uint64_t* seeds,
                       int32_t* output, uint64_t* work) {
  if (n < 1 || tips < 2 || width < 2 || width > 32 || count < 0 ||
      !pattern || !prices || !anchors || !seeds || !output || !work)
    return 1;
  for (int j=0; j<n; ++j) {
    if (!std::isfinite(prices[j])) return 2;
    for (int k=0; k<tips; ++k)
      if (pattern[j*tips+k] > 3) return 3;
  }
  std::vector<int> state(tips), labels(tips*4), marks(tips*4);
  for (int a=0; a<count; ++a) {
    const int first = anchors[a];
    if (first < 0 || first >= n) return 4;
    std::mt19937_64 random(seeds[a]);
    int* path = output + 34*a;
    std::fill(state.begin(), state.end(), 0);
    std::fill(marks.begin(), marks.end(), -1);
    int classes=1, stamp=0;
    double sum=0, best=1e-8;
    path[0]=path[1]=0;
    work[a]=0;
    for (int step=0; step<width; ++step) {
      int pick=first;
      if (step) {
        pick=-1;
        double level=-1.05;
        for (int j=0; j<n; ++j) {
          const auto* code = pattern+j*tips;
          int inc=-classes;
          ++stamp;
          for (int k=0; k<tips; ++k) {
            int& mark=marks[4*state[k]+code[k]];
            inc += mark!=stamp;
            mark=stamp;
          }
          if (!inc) continue;
          const double profit=inc-prices[j]+0.21*(random()>>11)*0x1p-53;
          if (profit>level) {
            pick=j;
            level=profit;
          }
        }
        work[a]+=static_cast<uint64_t>(n)*tips;
        if (pick<0) break;
      }
      path[1]=step+1;
      path[step+2]=pick;
      sum+=prices[pick];
      std::fill_n(labels.begin(),4*classes,0);
      classes=0;
      for (int k=0; k<tips; ++k) {
        int& cell=labels[4*state[k]+pattern[pick*tips+k]];
        if (!cell) cell=++classes;
        state[k]=cell-1;
      }
      work[a]+=tips;
      if (classes-1-sum>best) {
        best=classes-1-sum;
        path[0]=step+1;
      }
      if (classes==tips || (step>6 && classes-1 < sum-1.5)) break;
    }
  }
  return 0;
}
