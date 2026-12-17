// Research scan of all candidate pairs against a fixed training set.
// Reuse the archived priority kernel for this finite d10 instance.
#include "cursors_branch.cpp"
#include <cstdlib>
extern "C" int screen(const uint8_t* obs, const int* words, const int16_t* gap,
                       int count, int left, int minSlack, int training,
                       int capacity, int* answer, int64_t* stats) {
  if (count < 1 || left < 1 || left > count || capacity < 0 || training < 1)
    return -1;
  std::vector<Group> group(count);
  for (int i=0; i<count; ++i)
    if (!group[i].init(obs, words+i*(Max+1))) return -1;
  int written=0;
  for (int i=0; i<left; ++i) {
    for (int j=i+1; j<count; ++j) {
      ++stats[0];
      int value=fast_rank(group[i],group[j]);
      if (!value) continue;
      ++stats[1];
      int best=-1000000;
      for (int t=0; t<training; ++t)
        best=std::max(best,value-gap[i*training+t]-gap[j*training+t]);
      if (best<minSlack) continue;
      ++stats[2];
      if (best>0) ++stats[3];
      if (best>0 && reference_rank(group[i],group[j])!=value) return -1;
      if (written<capacity) {
        auto z=answer+4*written;
        z[0]=i; z[1]=j; z[2]=value; z[3]=best;
        ++written;
      }
    }
  }
  return written;
}
