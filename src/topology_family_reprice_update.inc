  // Preserve old IDs only for a pointwise identical ordered list of raw
  // (response, cost) representatives. Every parent uses exactly that list.
  // Descendant languages can change at stable IDs, so renew the accepting
  // traceback and all multiplicities unconditionally.
  bool renew(size_t m, stats& info, restricted_menu::counters& report) noexcept {
    auto& c = restricted.changed[m];
    const auto old = spans[m];
    bool dirty = c.added || c.outer;
    for (auto k = p.clades[m].head; !dirty && k != nil; k = p.splits[k].next) {
      if (!work.take()) return false;
      const auto& r = p.splits[k];
      dirty = restricted.changed[r.a].refresh || restricted.changed[r.b].refresh;
    }
    if (!dirty) {
      if (old.end - old.begin > info.peak) info.peak = old.end - old.begin;
      return old.end != old.begin || p.invalid("missing cached menu row");
    }
    ++report.repriced;
    if (!price(m, info)) return false;
    const auto now = spans[m];
    const auto size = now.end - now.begin;
    c.refresh = size != old.end - old.begin;
    for (size_t j = 0; j < size && !c.refresh; ++j) {
      const auto a = kept[old.begin + j], b = kept[now.begin + j];
      if (!work.take(p.width + 1)) return false;
      c.refresh = rows[a].cost != rows[b].cost || !equal(profile(a), profile(b), p.width);
    }
    if (!c.refresh) {
      ++report.stable;
      if (!work.take(size)) return false;
      for (size_t j = 0; j < size; ++j) {
        const auto a = kept[old.begin + j], b = kept[now.begin + j];
        rows[a].head = rows[b].head;
        restricted.charges[a] = restricted.charges[b];
      }
      spans[m] = old;
    }
    return true;
  }

  bool update(size_t previous, stats& info, restricted_menu::counters& report) noexcept {
    info.parents = p.parents;
    info.splits = p.splits.size();
    if (!work.take(order.size()) || !restricted.grow(spans, p.clades.size())) return false;
    for (auto i : order) rows[i].live = false;
    buffer<uint64_t> labels{memory, true};
    if (!ordered(labels) || !restricted.advance(labels, previous, report)) return false;
    for (auto m : labels) if (!work.take() || !renew(m, info, report)) return false;
    if (!choose_roots(info)) return false;
    // A reused ID can refer to a newly appended child. Follow the strict
    // span order, never the numerical order of the raw allocation IDs.
    for (size_t j = labels.size(); j--;) {
      const auto span = spans[labels[j]];
      if (!work.take(span.end - span.begin)) return false;
      for (size_t k = span.begin; k < span.end; ++k)
        if (!mark_live(kept[k])) return false;
    }
    original = links.size();
    return recount(info);
  }
