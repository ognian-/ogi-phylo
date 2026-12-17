#define main split_driver
#include "horizons_signal.cpp"
#undef main
extern "C" int screen(const int *p, const int *cap, const int *raw, int n,
                      int *answer) {
  const int order[] = {372, 612, 495, 305, 621, 498, 162, 9,   661,
                       588, 384, 70,  385, 171, 411, 543, 459, 420};
  for (int z = 0; z < n; z++, p += 667 * 298, cap += 667, answer += 7) {
    std::vector<Anchor> data(667);
    int size[667] = {};
    for (int s = 0; s < 667; s++) {
      auto &d = data[s];
      d.fee = cap[s];
      for (int i = 0; i < 298; i++) {
        int block = p[s * 298 + i];
        if (block < 0 || block >= 298 || p[s * 298 + block] != block ||
            raw[s * 298 + block] != raw[s * 298 + i])
          return 0;
        d.p[i] = block;
        d.raw[i] = raw[s * 298 + i];
        size[s] += block == i;
      }
      if (size[s] < d.fee + 1) {
        answer[0] = s + 1;
        answer[1] = 1;
        answer[3] = size[s];
        break;
      }
      for (int i = 0; i < 298; i++)
        d.color[i] = size[s] == d.fee + 1 ? d.p[i] : d.raw[i];
    }
    if (answer[0])
      continue;
    for (int site : order) {
      int s = site - 1;
      if (size[s] > 50)
        continue;
      Trial trial(data, s);
      trial.maxstates = 800;
      trial.visit(1, 0, Trial::Partition());
      answer[2]++;
      if (trial.limit || trial.moves.size() > 256)
        continue;
      int low = trial.solve();
      if (!trial.limit && low > trial.target) {
        answer[0] = site;
        answer[1] = 2;
        answer[3] = size[s];
        answer[4] = int(trial.moves.size());
        answer[5] = int(trial.steps);
        answer[6] = low;
        break;
      }
    }
  }
  return 1;
}
