#include "larch3_joint_window.hpp"

namespace matsen::larch3::window {
namespace {
constexpr uint32_t none = UINT32_MAX;
struct word { uint64_t bit[4]{}; };
struct neighborhood { uint32_t side[3]{none,none,none}; };
struct arm { uint32_t node{}, from{}; };
struct patch {
  uint32_t inside[4]{}, anchor{};
  arm boundary[5]{};
  unsigned recipe{};
};
struct alternative {
  patch edit{};
  uint32_t distance{};
  uint64_t difference{}; // zero denotes an empty slot
};

// Subset chart for d labeled children with a fixed exterior. Every split
// is visited once. A recipe addresses two previously evaluated messages.
// For d=5 the 31 subsets require 5+10+30+75+105 entries in total.
struct layout {
  struct pair { unsigned left{}, right{}; };
  pair recipes[225]{};
  unsigned first[32]{}, count[32]{}, used{};
  void build(unsigned d) noexcept {
    const auto full=(1u<<d)-1;
    for (unsigned i=0;i<d;++i) {
      first[1u<<i]=used++;
      count[1u<<i]=1;
    }
    for (unsigned s=1;s<=full;++s) {
      if (count[s]) continue;
      first[s]=used;
      for (unsigned a=(s-1)&s;a;a=(a-1)&s) {
        const auto b=s^a;
        if (a>b) continue;
        for (unsigned x=0;x<count[a];++x)
          for (unsigned y=0;y<count[b];++y)
            recipes[used++]={first[a]+x,first[b]+y};
      }
      count[s]=used-first[s];
    }
  }
};

struct search {
  uint32_t tips;
  size_t sites;
  mode choice;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  const uint32_t ref{2*tips-1};
  const uint32_t arcs{tips+1+3*(tips-1)};
  const bool shift{choice==mode::shift};
  const unsigned d{tips < (choice==mode::larger ? 5u:4u) ? tips : (choice==mode::larger ? 5u:4u)};
  const size_t words{(sites+63)/64};
  const uint32_t scratch{shift ? arcs+6*(tips-1) : arcs};
  layout plan{};
  buffer<neighborhood> graph{memory};
  buffer<uint32_t> order{memory,true};
  buffer<alternative> selected{memory};
  buffer<word> masks{memory};
  buffer<uint64_t> price{memory};
  report result{};
  patch best[2]{};
  uint64_t best_change{};

  bool internal(uint32_t v) const noexcept { return v>=tips && v!=ref; }
  uint32_t id(uint32_t v, unsigned i=0) const noexcept {
    return internal(v) ? tips+1+3*(v-tips)+i : v==ref ? tips : v;
  }
  unsigned slot(uint32_t v, uint32_t u) const noexcept {
    return graph[v].side[0]==u ? 0u : graph[v].side[1]==u ? 1u : 2u;
  }
  uint32_t edge(uint32_t v, uint32_t u) const noexcept { return id(v,slot(v,u)); }
  uint32_t tail(uint32_t p) const noexcept { return 2*(p-tips-1); }
  word* ptr(uint32_t i) noexcept { return masks.data()+size_t(i)*words; }

  // With no destination, only the cost of connecting the two sides matters.
  bool join(uint32_t a,uint32_t b,uint32_t out,uint64_t& total) noexcept {
    if (!work.take(words)) return false;
    total=price[a]+price[b];
    auto* x=ptr(a);
    auto* y=ptr(b);
    auto* z=out==none ? nullptr : ptr(out);
    for (size_t w=0;w<words;++w) {
      uint64_t hit{},live{};
      for(unsigned j=0;j<4;++j) {
        hit|=x[w].bit[j]&y[w].bit[j];
        live|=x[w].bit[j];
      }
      total+=__builtin_popcountll(live&~hit);
      if(z) for(unsigned j=0;j<4;++j) {
        const auto l=x[w].bit[j], r=y[w].bit[j];
        z[w].bit[j]=(l&r)|((l|r)&~hit);
      }
    }
    return true;
  }
  bool join(uint32_t a,uint32_t b,uint32_t out) noexcept {
    return join(a,b,out,price[out]);
  }
  uint64_t difference(uint32_t a,uint32_t b) noexcept {
    auto* x=ptr(a);
    auto* y=ptr(b);
    uint64_t count{};
    for (size_t w=0;w<words;++w) {
      uint64_t different{};
      for (unsigned j=0;j<4;++j) different|=x[w].bit[j]^y[w].bit[j];
      count+=__builtin_popcountll(different);
    }
    return count;
  }

  bool prepare(const temporal::node* input, const uint8_t* alignment) noexcept {
    plan.build(d);
    const auto rows=scratch+plan.used+1;
    if (rows>SIZE_MAX/words) return fail(err,errc::overflow,rows,"window chart overflow");
    if (!work.take(8*ref+rows*(1+words)) ||
        !graph.resize(ref+1,err) || !order.resize(ref+1,err) ||
        (shift && !selected.resize(scratch-arcs,err)) ||
        !price.resize(rows,err) || !masks.resize(rows*words,err)) return false;
    for (uint32_t v=tips;v<ref;++v) {
      graph[v].side[0]=input[v-tips].left;
      graph[v].side[1]=input[v-tips].right;
      for (unsigned i=0;i<2;++i) {
        const auto u=graph[v].side[i];
        if (u>=v || graph[u].side[2]!=none)
          return fail(err,errc::malformed,v,"invalid window child");
        graph[u].side[2]=v;
      }
    }
    graph[ref].side[2]=ref-1;
    graph[ref-1].side[2]=ref;
    for (uint32_t i=0;i<=tips;++i) {
      auto* out=ptr(i ? i-1 : tips);
      for (size_t j=0;j<sites;++j) {
        if (!(j%1024) && !work.take(sites-j<1024 ? sites-j : 1024)) return false;
        const auto m=alignment[i*sites+j];
        if (!m || m>15) return fail(err,errc::malformed,j,"invalid window mask");
        for (unsigned k=0;k<4;++k)
          if (m&(1u<<k)) out[j/64].bit[k]|=uint64_t(1)<<(j%64);
      }
    }
    return walk(false) && join(id(ref-1,2),tips,none,result.start);
  }

  // Store at most two alternatives per directed separator. Keep the
  // farthest from baseline and a second separated from both. The
  // equality test is exact. The two-slot admission rule is heuristic.
  bool retain(uint32_t p, uint32_t candidate, const patch& edit, uint32_t distance) noexcept {
    if (!work.take(words)) return false;
    const auto delta=difference(p,candidate);
    if (!delta) return true;
    if (!distance) ++result.different;
    if (choice==mode::neutral && delta>best_change) {
      best_change=delta;
      best[0]=edit;
      result.offered=true;
      result.first=delta;
    }
    if (!shift) return true;
    auto i=tail(p);
    auto j=i+1;
    if (selected[i].difference<selected[j].difference) { const auto tmp=i;i=j;j=tmp; }
    if (selected[i].difference) {
      if (!work.take(words)) return false;
      const auto a=difference(arcs+i,candidate);
      if (!a) return true;
      if (selected[j].difference) {
        if (!work.take(2*words)) return false;
        const auto b=difference(arcs+j,candidate);
        if (!b) return true;
        const auto c=difference(arcs+i,arcs+j);
        const auto min=[](uint64_t u,uint64_t v) noexcept {return u<v?u:v;};
        if (delta>selected[i].difference) {
          if (min(b,selected[j].difference)>min(a,selected[i].difference)) j=i;
        } else if (min(a,delta)<=min(c,selected[j].difference)) return true;
      }
    }
    if (!work.take(words)) return false;
    selected[j]={edit,distance,delta};
    price[arcs+j]=price[candidate];
    __builtin_memcpy(ptr(arcs+j),ptr(candidate),words*sizeof(word));
    ++result.kept;
    if (distance) ++result.carried;
    return true;
  }

  bool evaluate(patch& f, bool reply) noexcept {
    const auto full=(1u<<d)-1;
    const auto p=edge(f.inside[0],f.anchor);
    const auto q=edge(f.anchor,f.inside[0]);
    if (!work.take(plan.used)) return false;
    uint32_t rows[225];
    for (unsigned i=0;i<d;++i) rows[i]=edge(f.boundary[i].node,f.boundary[i].from);
    for (unsigned i=d;i<plan.used;++i) {
      rows[i]=scratch+i;
      const auto step=plan.recipes[i];
      if (!join(rows[step.left],rows[step.right],rows[i])) return false;
    }
    if (!reply) ++result.windows;
    for (unsigned i=plan.first[full];i<plan.used;++i) {
      f.recipe=i;
      uint64_t value{};
      if (reply) {
        for (auto k=tail(q);k<tail(q)+2;++k) {
          const auto& a=selected[k];
          if (!a.difference) continue;
          if (!join(rows[i],arcs+k,none,value)) return false;
          ++result.replies;
          if (value<result.total) {
            result.total=value;
            result.shifted=result.offered=true;
            result.span=a.distance+1;
            result.first=a.difference;
            result.second=result.start-value;
            best[0]=a.edit; best[1]=f;
          }
        }
        continue;
      }
      if (!join(rows[i],q,none,value)) return false;
      ++result.shapes;
      if (value==result.start) {
        ++result.equal;
        if ((shift||choice==mode::neutral) && !retain(p,rows[i],f,0)) return false;
      } else if (choice!=mode::neutral && value<result.total) {
        result.total=value;
        result.offered=true;
        best[0]=f;
      }
    }
    return true;
  }

  // Grow every connected rooted window exactly once, in preorder.
  // The stack is bounded by the maximum number of local vertices (4).
  bool expand(patch f, unsigned size, unsigned begin, bool reply) noexcept {
    if (size==d) return evaluate(f,reply);
    if (size>=5) return fail(err,errc::invalid_graph,size,"window too large");
    if (!work.take(size)) return false;
    for (unsigned j=begin;j<size;++j) {
      const auto [v,u]=f.boundary[j];
      if (!internal(v)) continue;
      const auto s=slot(v,u);
      auto next=f;
      next.inside[size-1]=v;
      for (unsigned i=size;i>j+1;--i) next.boundary[i]=next.boundary[i-1];
      for (unsigned i=0;i<2;++i)
        next.boundary[j+i]={graph[v].side[(s+1+i)%3],v};
      if (!expand(next,size+1,j,reply)) return false;
    }
    return true;
  }
  bool windows(uint32_t v,uint32_t u,bool reply) noexcept {
    patch f{};
    f.anchor=u;
    f.boundary[0]={v,u};
    return expand(f,1,0,reply);
  }

  bool visit(uint32_t v,unsigned s,bool alternatives) noexcept {
    const auto* neighbors=graph[v].side;
    const auto u=neighbors[s];
    const auto p=id(v,s);
    const uint32_t inputs[]{edge(neighbors[(s+1)%3],v),edge(neighbors[(s+2)%3],v)};
    if (!alternatives) return join(inputs[0],inputs[1],p);
    if (!shift && choice!=mode::neutral && s!=2) return true;
    if (shift && internal(u)) {
      // Only one child can carry the first edit. Use its saved score
      // and the unmodified sibling. Identical masks need no propagation
      // since the initial move preserved the total cost.
      for (unsigned i=0;i<2;++i) if (inputs[i]>tips) {
        const auto start=tail(inputs[i]);
        for (auto k=start;k<start+2;++k) {
          const auto& a=selected[k];
          if (!a.difference) continue;
          if (!join(arcs+k,inputs[1-i],scratch) ||
              !retain(p,scratch,a.edit,a.distance+1)) return false;
        }
      }
    }
    if ((s==2 || internal(u) || choice==mode::neutral) && !windows(v,u,false)) return false;
    return true;
  }
  bool walk(bool alternatives) noexcept {
    if (!work.take(3*tips)) return false;
    for (auto v=tips;v<ref;++v) if (!visit(v,2,alternatives)) return false;
    for (auto v=ref;v-->tips;)
      for (unsigned i=0;i<2;++i) if (!visit(v,i,alternatives)) return false;
    return true;
  }

  bool attach(const patch& f, unsigned code, uint32_t parent, unsigned& used,
              uint32_t& vertex) noexcept {
    if (code<d) {
      const auto b=f.boundary[code];
      vertex=b.node;
      auto& target=graph[vertex].side[slot(vertex,b.from)];
      if (target!=b.from) return fail(err,errc::invalid_graph,vertex,"stale window boundary");
      target=parent;
      return true;
    }
    if (used>=d-1) return fail(err,errc::invalid_graph,used,"window traceback overflow");
    vertex=f.inside[used++];
    const auto step=plan.recipes[code];
    auto& a=graph[vertex];
    a.side[2]=parent;
    return attach(f,step.left,vertex,used,a.side[0]) &&
           attach(f,step.right,vertex,used,a.side[1]);
  }

  bool emit(temporal::node* dest) noexcept {
    if (!work.take(8*ref)) return false;
    for (unsigned i=0;i<=unsigned(result.shifted);++i) {
      unsigned used{};
      uint32_t vertex{};
      if (!attach(best[i],best[i].recipe,best[i].anchor,used,vertex)) return false;
      if (vertex!=best[i].inside[0] || used!=d-1)
        return fail(err,errc::invalid_graph,vertex,"incomplete window traceback");
    }
    // Orient once at the original reference. Reuse price as an ID map.
    for (uint32_t i=0;i<ref;++i) price[i]=none;
    const auto root=graph[ref].side[2];
    order[0]=root;
    price[root]=ref;
    size_t count=1;
    for (size_t j=0;j<count;++j) {
      const auto v=order[j];
      if (!internal(v)) continue;
      for (auto u:graph[v].side) if (u!=price[v]) {
        if (u>=ref || price[u]!=none || count>=ref)
          return fail(err,errc::invalid_graph,u,"cyclic window traceback");
        order[count++]=u;
        price[u]=v;
      }
    }
    if (count!=ref) return fail(err,errc::invalid_graph,count,"disconnected window traceback");
    uint32_t n=tips;
    while (count) {
      const auto v=order[--count];
      if (v<tips) { price[v]=v; continue; }
      const auto s=slot(v,uint32_t(price[v]));
      const auto* sides=graph[v].side;
      dest[n-tips]={uint32_t(price[sides[(s+1)%3]]),uint32_t(price[sides[(s+2)%3]])};
      price[v]=n++;
    }
    return true;
  }

  bool run(const temporal::node* input,temporal::node* dest) noexcept {
    result.total=result.start;
    if (!walk(true)) return false;
    if (shift) for (uint32_t v=tips;v<ref;++v) {
      if (!work.take(3)) return false;
      for (unsigned i=0;i<3;++i) {
        const auto u=graph[v].side[i];
        if (!internal(u)) continue;
        const auto k=tail(id(v,i));
        if ((selected[k].difference||selected[k+1].difference) && !windows(u,v,true)) return false;
      }
    }
    if (result.offered) return emit(dest);
    if (!work.take(tips-1)) return false;
    for (uint32_t v=0;v<tips-1;++v) dest[v]=input[v];
    return true;
  }
};
} // namespace

bool construct(size_t tips,size_t sites,const uint8_t* masks,const temporal::node* input,
               mode choice,temporal::node* dest,report& out,memory_budget& memory,
               topology_bound_meter& work,error& err) noexcept {
  out={}; err={};
  if (!input || !dest || !masks || tips<2 || tips>1'000'000 || !sites || sites>100'000'000 ||
      sites>SIZE_MAX/(tips+1) || (choice!=mode::shift && choice!=mode::single &&
      choice!=mode::larger && choice!=mode::neutral))
    return fail(err,errc::malformed,0,"invalid window arguments");
  search task{uint32_t(tips),sites,choice,memory,work,err};
  if (!task.prepare(input,masks) || !task.run(input,dest) || !work.take(0)) {
    if (err.code==errc::none) return fail(err,errc::resource_limit,work.used,"window search limit");
    return false;
  }
  out=task.result;
  return true;
}
} // namespace matsen::larch3::window
