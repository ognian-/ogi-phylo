  // Dictionary IDs are local to a single ordered panel and resolution.
  // Labels are assigned by exact comparison of sorted named child covers.
  bool print(const char* variant, size_t count, size_t parents) {
    if (parents!=2 || !work.take(lang.sets.size()) || !work.take((count+1)*rules.size())) return false;
    for (size_t s = 0; s < lang.sets.size(); ++s) {
      const auto owners = s == lang.root ? 3 : (s < sets.size() ? sets[s] & 3 : 0);
      for (auto r = lang.sets[s].first; r != none; r = lang.rules[r].next) {
        const auto mask = rules[r]&3;
        if (mask==3 || !mask) continue;
        if ((owners&mask)!=mask) return false;
        printf("%s\t%" PRIu64 "\t%zu\t%" PRIu64 "\t%" PRIu64 "\t%" PRIu64 "\t%d\t",
               variant, mask, s, r, lang.sets[s].leaves.count, lang.rules[r].parts.count, int(owners==3));
        for (size_t j=0; j<count; ++j) putchar((rules[r]&bit(j)) ? '1' : '0');
        putchar('\n');
      }
    }
    return true;
  }
