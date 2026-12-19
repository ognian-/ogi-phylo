// Offline incidence and selection on a collection of verified TREEs.
bool measure_clades(const char* const* paths, size_t count, const uint64_t* totals,
                    size_t anchor, size_t winner, unsigned keep, const exchange_limits& limits,
                    clade_report& result, error& err, bool partitions, bool prune, bool families) noexcept {
  err = {};
  result = {};
  if (!paths || !totals || !count || count>64 || anchor>=count || winner>=count || keep>64 ||
      (prune && !partitions) || (families && (!prune || keep)))
    return invalid(err, "invalid named clade comparison");
  memory_budget memory{limits.memory_bytes};
  meter work{limits.work_limit, 0, limits.deadline_ns, clock_ns(), nullptr, err, limits.cancellation};
  struct receipt {
    meter& paid;
    clade_report& output;
    ~receipt() { output.work=paid.spent; }
  } charge{work, result};
  grammar lang{memory, work, err};
  graph basis{};
  buffer<uint64_t> names{memory,true}, incidence{memory,true}, rules{memory,true};
  if (!read(paths[0], basis, memory, work) || !ranked(basis, names, work)) return false;
  uint64_t paid{};
  const auto bit = [](size_t i) noexcept { return uint64_t{1}<<i; };
  for (size_t i=0; i<count; ++i) {
    graph donor{};
    buffer<uint64_t> ids{memory,true};
    if (i && (!read(paths[i], donor, memory, work) ||
              !matching(basis, names, donor, ids, memory, work))) return false;
    const graph& g = i ? donor : basis;
    if (g.edges.size()+1!=g.nodes.size())
      return invalid(err, "clade comparison requires literal trees");
    if (!lang.add(g, i ? ids : names, [&](uint64_t, uint64_t id, uint64_t rule) {
      if (partitions) {
        if (!work.take() || (rules.size()<lang.rules.size() && !rules.resize(lang.rules.size(),err)))
          return false;
        rules[rule] |= bit(i);
      }
      if (lang.sets[id].leaves.count<names.size()) {
        if (incidence.size()<lang.sets.size() && !incidence.resize(lang.sets.size(),err)) return false;
        incidence[id] |= bit(i);
      }
      return true;
    })) return false;
    if (totals[i]<totals[anchor]) paid |= bit(i);
  }
  // The interning dictionary compares sorted leaf ranks after hash
  // lookup. Leaf aliases and observed genomes have already been matched.
  if (!work.take((count+1)*incidence.size())) return false;
  for (auto mask : incidence) {
    if (!mask || (mask&bit(anchor))) continue;
    ++result.novel;
    if (mask&paid) ++result.productive;
    if ((mask&paid) && (mask&bit(winner))) ++result.retained;
    for (size_t i=0; i<count; ++i) if (mask&bit(i)) {
      ++result.introduced[i];
      if (mask&bit(winner)) ++result.survived[i];
    }
  }
  if (partitions) {
    if (!work.take((count+1)*rules.size())) return false;
    if (prune && !keep) {
      // Exact topology comparisons for subsequent matched continuations.
      // Ignore internal labels, sibling order and serialization differences.
      if (!work.take(count*rules.size())) return false;
      const auto all=count==64 ? UINT64_MAX : bit(count)-1;
      for (auto mask : rules) {
        for (size_t i=0; i<count; ++i)
          result.different[i] |= (mask&bit(i)) ? (all^mask) : mask;
      }
      // Repeated serializations of one topology are one family. A rule
      // stays private when all its owners have the same topology.
      if (families && !work.take((count+1)*rules.size())) return false;
      if (families) for (auto mask : rules)
        if (mask && !(result.different[__builtin_ctzll(mask)]&mask))
          for (size_t i=0; i<count; ++i) if (mask&bit(i)) ++result.private_partitions[i];
    }
    for (auto mask : rules) {
      if (mask&bit(anchor)) continue;
      ++result.novel_partitions;
      if (mask&paid) ++result.productive_partitions;
      if ((mask&paid) && (mask&bit(winner))) ++result.retained_partitions;
      for (size_t i=0; i<count; ++i) if (mask&bit(i)) {
        ++result.introduced_partitions[i];
        if (mask&bit(winner)) ++result.survived_partitions[i];
      }
    }
  }
  // Keep the strongest literal. Partition mode gives priority to a new
  // production at a named leaf set already reached by a selected tree.
  // New subtrees below those contacts break ties. Count the root as a
  // contact even though it is excluded from the proper-clade census.
  if (keep) result.selected=bit(winner);
  size_t order[64]{winner}, used=1;
  for (unsigned n=1; n<keep && n<count; ++n) {
    if (!work.take((count+1)*incidence.size())) return false;
    uint64_t gain[64]{};
    for (auto mask : incidence) if (!(mask&result.selected))
      for (size_t i=0; i<count; ++i) gain[i]+=bool(mask&bit(i));
    uint64_t alternatives[64]{}, added[64]{};
    if (partitions) {
      if (!work.take(lang.sets.size()) || !work.take((count+1)*rules.size())) return false;
      for (size_t j=0; j<lang.sets.size(); ++j) {
        const bool shared=j==lang.root || (j<incidence.size() && (incidence[j]&result.selected));
        for (auto k=lang.sets[j].first; k!=none; k=lang.rules[k].next) {
          if (rules[k]&result.selected) continue;
          for (size_t i=0; i<count; ++i) if (rules[k]&bit(i)) {
            ++added[i];
            if (shared) ++alternatives[i];
          }
        }
      }
    }
    size_t pick=count;
    const auto* coverage=partitions ? added : gain;
    for (size_t i=0; i<count; ++i) {
      if (!coverage[i]) continue;
      if (pick==count || alternatives[i]>alternatives[pick] ||
          (alternatives[i]==alternatives[pick] && (coverage[i]>coverage[pick] ||
           (coverage[i]==coverage[pick] && totals[i]<totals[pick])))) pick=i;
    }
    if (pick==count) break;
    order[used++]=pick;
    result.selected |= bit(pick);
    result.marginal[pick]=gain[pick];
    result.marginal_partitions[pick]=added[pick];
    result.alternatives[pick]=alternatives[pick];
  }
  if (prune && keep) {
    // Drop one parent at a time in reverse order. A simultaneous test
    // could remove every owner of a shared production. Keep the strongest
    // literal even when its topology is reproducible from the others.
    for (size_t n=used; n>1; --n) {
      const auto x=bit(order[n-1]);
      if (!work.take(rules.size())) return false;
      bool redundant=true;
      for (auto mask : rules)
        if ((mask&result.selected)==x) { redundant=false; break; }
      if (redundant) {
        result.selected^=x;
        result.pruned|=x;
      }
    }
    // Reattribute coverage in surviving order. In particular, a contact
    // may now be first reached by a different parent.
    uint64_t covered=bit(winner);
    for (size_t n=0; n<used; ++n) {
      const auto i=order[n];
      const auto x=bit(i);
      result.marginal[i]=result.marginal_partitions[i]=result.alternatives[i]=0;
      if (!(result.selected&x)) continue;
      if (!work.take(incidence.size()) || !work.take(lang.sets.size()) || !work.take(rules.size()))
        return false;
      for (auto mask : incidence) if ((mask&x) && !(mask&covered)) ++result.marginal[i];
      for (size_t j=0; j<lang.sets.size(); ++j) {
        const bool shared=j==lang.root || (j<incidence.size() && (incidence[j]&covered));
        for (auto k=lang.sets[j].first; k!=none; k=lang.rules[k].next) {
          if ((rules[k]&result.selected)==x) ++result.private_partitions[i];
          if ((rules[k]&x) && !(rules[k]&covered)) {
            ++result.marginal_partitions[i];
            if (shared) ++result.alternatives[i];
          }
        }
      }
      covered|=x;
    }
  }
  return work.take(0);
}
