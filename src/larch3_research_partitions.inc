// Shared-partition interventions, included beside the exchange grammar.
struct binding { uint64_t rule{none}; bool visible{}; };

// A zero-change edge is invisible only for ranking. Compare the exact
// child covers reached after expanding all neutral descendants. A cover
// that itself disappeared receives no contracted partition.
bool contracted(grammar& lang, const buffer<binding>& trace, uint64_t cover_id,
                buffer<uint64_t>& pending, buffer<uint64_t>& out) noexcept {
  out.clear();
  if (!trace[cover_id].visible) return true;
  pending.clear();
  if (!pending.push(cover_id,lang.err)) return false;
  for (size_t i=0;i<pending.size();++i) {
    const auto parts=lang.rules[trace[pending[i]].rule].parts;
    if (!lang.work.take(parts.count+1)) return false;
    for (size_t j=0;j<parts.count;++j) {
      const auto child=lang.slots[parts.begin+j];
      auto& queue=lang.sets[child].leaves.count==1 || trace[child].visible ? out : pending;
      if (!queue.push(child,lang.err)) return false;
    }
  }
  if (!lang.work.take(20*out.size())) return false;
  ogi::sort(out.begin(),out.end(),[](auto a,auto b) {return a<b;});
  return true;
}

bool replace_partition(grammar& lang, const buffer<binding>& base, const buffer<binding>& donor,
                       uint64_t rank, replacement_report& receipt) noexcept {
  struct choice { uint64_t id{}, a{}, b{}; bool change{}; };
  buffer<choice> options{lang.memory,true};
  buffer<uint64_t> queue{lang.memory,true},a{lang.memory,true},b{lang.memory,true};
  if (!lang.work.take(2*lang.sets.size())) return false;
  for (size_t i=0;i<lang.sets.size() && i<base.size();++i) {
    if (base[i].rule==none || donor[i].rule==none || base[i].rule==donor[i].rule) continue;
    if (!contracted(lang,base,i,queue,a) || !contracted(lang,donor,i,queue,b)) return false;
    bool change=false;
    if (!a.empty() && !b.empty()) {
      change=a.size()!=b.size();
      for (size_t j=0;!change && j<a.size();++j) change=a[j]!=b[j];
    }
    receipt.contracted_changes+=change;
    if (!options.push({i,a.size(),b.size(),change},lang.err)) return false;
  }
  receipt.alternatives=options.size();
  if (rank>options.size())
    return fail(lang.err,errc::unsupported,rank,"no such shared partition alternative");
  if (!lang.work.take(20*options.size())) return false;
  ogi::sort(options.begin(),options.end(),[&](choice x,choice y) {
    if (x.change!=y.change) return x.change;
    const auto& left=lang.sets[x.id];
    const auto& right=lang.sets[y.id];
    if (left.leaves.count!=right.leaves.count) return left.leaves.count<right.leaves.count;
    return left.hash!=right.hash ? left.hash<right.hash : x.id<y.id;
  });
  const auto picked=options[rank-1];
  const auto& parent=lang.sets[picked.id];
  receipt.leaves=parent.leaves.count;
  receipt.cover_hash=parent.hash;
  receipt.original_arity=lang.rules[base[picked.id].rule].parts.count;
  receipt.donor_arity=lang.rules[donor[picked.id].rule].parts.count;
  receipt.original_contracted=picked.a;
  receipt.donor_contracted=picked.b;
  receipt.contracted_change=picked.change;
  // All ancestors keep the base choice, so this cover cannot be bypassed.
  // Donor-only descendants fill gaps until a shared cover is reached.
  for (const auto& option:options) {
    const auto id=option.id;
    const auto rule=id==picked.id ? donor[id].rule : base[id].rule;
    lang.sets[id].first=rule;
    lang.rules[rule].next=none;
  }
  return true;
}

// Both TREEs use the same dictionary as ordinary multi-input exchange.
// Keep the two traces alive until the resulting chart is released.
struct partition_trial {
  grammar& lang;
  const exchange_limits& limits;
  buffer<binding> base{lang.memory,true}, alternative{lang.memory,true};

  bool add(const graph& g, const buffer<uint64_t>& leaves) noexcept {
    if (!limits.replace_rule) return lang.add(g, leaves);
    if (g.edges.size()+1!=g.nodes.size())
      return invalid(lang.err, "partition replacement requires literal TREEs");
    auto& trace=lang.root==none ? base : alternative;
    const auto size=lang.sets.size()+g.nodes.size();
    if (!lang.work.take(size) || !trace.resize(size,lang.err)) return false;
    return lang.add(g, leaves, [&](uint64_t u, uint64_t id, uint64_t rule) {
      const auto& parent=g.nodes[u];
      const auto above=g.edges[g.incoming[parent.incoming_begin]].parent;
      int cmp{};
      if (above!=g.root && (!lang.work.take(1+parent.genome.count+g.nodes[above].genome.count) ||
          !g.genome_storage.compare(parent.genome,g.nodes[above].genome,cmp,lang.err))) return false;
      trace[id]={rule,above==g.root || cmp!=0};
      return true;
    });
  }

  bool constrain(exchange_result& result) noexcept {
    return !limits.replace_rule ||
           replace_partition(lang,base,alternative,limits.replace_rule,result.replacement);
  }
};
