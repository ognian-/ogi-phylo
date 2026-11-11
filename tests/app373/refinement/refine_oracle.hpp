#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ORIGINAL App373 test-only numeric model. This header has no producer includes
// or producer coordinates. The author has not compiled, run or scored it.
namespace refine373 {
constexpr unsigned max_leaves=32,max_nodes=2*max_leaves-1,max_patterns=8;
constexpr unsigned max_candidates=2*(max_leaves-2),max_keys=128;
constexpr unsigned max_key_words=2*max_nodes,max_prefix_neighborhoods=64;
constexpr uint64_t none=UINT64_MAX,infinity=uint64_t{1}<<48;
[[noreturn]] inline void failed(const char* text,int line) {
  fprintf(stderr,"refine373:%d %s\n",line,text);abort();
}
#define REFINE373_CHECK(x) do{if(!(x))::refine373::failed(#x,__LINE__);}while(false)

struct node {int parent{-1},left{-1},right{-1},leaf{-1};};
struct tree {
  node nodes[max_nodes]{};
  unsigned leaves{},count{};
  int root{-1},part{-1},anchor{-1};
  // leaf is a data-slot index; global[leaf] is the canonical global leaf rank.
  // A member array's position is never substituted for this value in a key.
  uint64_t global[max_leaves]{};
};
struct data {
  unsigned count{};
  uint64_t weights[max_patterns]{};
  uint8_t references[max_patterns]{},masks[max_patterns][max_leaves]{};
};
struct objective {
  uint64_t total{},ua{},pattern_total[max_patterns]{},pattern_ua[max_patterns]{};
};
struct key {uint64_t words[max_key_words]{};unsigned count{};};
struct member_set {uint64_t values[max_leaves]{};unsigned count{};};
struct protection {member_set required[max_leaves]{};unsigned count{};};
struct state_row {uint64_t state[4]{};};

inline uint64_t add(uint64_t a,uint64_t b) {
  REFINE373_CHECK(b<=none-a);return a+b;
}
inline uint64_t multiply(uint64_t a,uint64_t b) {
  REFINE373_CHECK(!a||b<=none/a);return a*b;
}
inline bool equal(const key& a,const key& b) {
  return a.count<=max_key_words&&b.count<=max_key_words&&a.count==b.count&&
    !memcmp(a.words,b.words,a.count*sizeof(uint64_t));
}
inline bool equal(const member_set& a,const member_set& b) {
  return a.count<=max_leaves&&b.count<=max_leaves&&a.count==b.count&&
    !memcmp(a.values,b.values,a.count*sizeof(uint64_t));
}
inline void validate_node(const tree& t,int id,int parent,uint8_t* seen,uint8_t* leaves) {
  REFINE373_CHECK(id>=0&&unsigned(id)<t.count&&!seen[unsigned(id)]);
  seen[unsigned(id)]=1;
  const auto& n=t.nodes[unsigned(id)];REFINE373_CHECK(n.parent==parent);
  if(n.leaf>=0) {
    REFINE373_CHECK(unsigned(n.leaf)<t.leaves&&n.left<0&&n.right<0&&!leaves[unsigned(n.leaf)]);
    leaves[unsigned(n.leaf)]=1;return;
  }
  REFINE373_CHECK(n.leaf==-1&&n.left>=0&&n.right>=0&&n.left!=n.right);
  validate_node(t,n.left,id,seen,leaves);validate_node(t,n.right,id,seen,leaves);
}
inline void validate(const tree& t) {
  REFINE373_CHECK(t.leaves&&t.leaves<=max_leaves&&t.count==2*t.leaves-1&&t.count<=max_nodes);
  REFINE373_CHECK(t.part>=0&&unsigned(t.part)<t.count&&t.anchor>=-1&&
    (t.anchor<0||unsigned(t.anchor)<t.count));
  uint8_t seen[max_nodes]{},leaves[max_leaves]{};
  validate_node(t,t.root,-1,seen,leaves);
  for(unsigned i=0;i<t.count;++i)REFINE373_CHECK(seen[i]);
  for(unsigned i=0;i<t.leaves;++i) {
    REFINE373_CHECK(leaves[i]&&t.global[i]!=none);
    for(unsigned j=0;j<i;++j)REFINE373_CHECK(t.global[j]!=t.global[i]);
  }
}
inline void validate(const tree& t,const data& d) {
  validate(t);REFINE373_CHECK(d.count&&d.count<=max_patterns);
  uint64_t sites{};
  for(unsigned p=0;p<d.count;++p) {
    REFINE373_CHECK(d.weights[p]&&d.references[p]<4);sites=add(sites,d.weights[p]);
    for(unsigned leaf=0;leaf<t.leaves;++leaf)
      REFINE373_CHECK(d.masks[p][leaf]&&d.masks[p][leaf]<=15);
  }
  REFINE373_CHECK(sites);
}
inline uint64_t sites(const data& d) {
  REFINE373_CHECK(d.count&&d.count<=max_patterns);uint64_t value{};
  for(unsigned p=0;p<d.count;++p){REFINE373_CHECK(d.weights[p]);value=add(value,d.weights[p]);}
  return value;
}
inline unsigned pattern(const data& d,uint64_t zero_based_site) {
  REFINE373_CHECK(zero_based_site<sites(d));
  for(unsigned p=0;p<d.count;++p) {
    if(zero_based_site<d.weights[p])return p;zero_based_site-=d.weights[p];
  }
  failed("unreachable pattern",__LINE__);
}
inline int join(tree& t,int left,int right) {
  REFINE373_CHECK(t.count<max_nodes&&left>=0&&right>=0&&left!=right&&
    unsigned(left)<t.count&&unsigned(right)<t.count);
  const int id=int(t.count++);t.nodes[unsigned(id)]={-1,left,right,-1};
  t.nodes[unsigned(left)].parent=id;t.nodes[unsigned(right)].parent=id;return id;
}
inline void collect_members(const tree& t,int id,member_set& out) {
  const auto& n=t.nodes[unsigned(id)];
  if(n.leaf>=0) {
    REFINE373_CHECK(out.count<max_leaves);out.values[out.count++]=t.global[unsigned(n.leaf)];return;
  }
  collect_members(t,n.left,out);collect_members(t,n.right,out);
}
inline void sort_members(member_set& out) {
  for(unsigned i=1;i<out.count;++i) {
    const auto v=out.values[i];unsigned at=i;
    while(at&&v<out.values[at-1]){out.values[at]=out.values[at-1];--at;}out.values[at]=v;
  }
  for(unsigned i=1;i<out.count;++i)REFINE373_CHECK(out.values[i-1]<out.values[i]);
}
inline member_set members(const tree& t,int id) {
  validate(t);REFINE373_CHECK(id>=0&&unsigned(id)<t.count);
  member_set out{};collect_members(t,id,out);sort_members(out);return out;
}
inline void key_node(const tree& t,int id,key& out) {
  REFINE373_CHECK(out.count+2<=max_key_words);const auto& n=t.nodes[unsigned(id)];
  out.words[out.count++]=n.leaf>=0?0:1;
  out.words[out.count++]=n.leaf>=0?t.global[unsigned(n.leaf)]:0;
  if(n.leaf<0){key_node(t,n.left,out);key_node(t,n.right,out);}
}
inline key topology_key(const tree& t,int root) {
  validate(t);REFINE373_CHECK(root>=0&&unsigned(root)<t.count);key out{};key_node(t,root,out);return out;
}
// Separate value decoder: ordered binary arity, complete unique leaf coverage,
// and exact GLOBAL member-set equality. It accepts no score or topology receipt.
inline bool canonical_key(const key& input,const member_set& expected) {
  if(!input.count||input.count>max_key_words||input.count%2||!expected.count||expected.count>max_leaves)return false;
  for(unsigned i=0;i<expected.count;++i)
    if(expected.values[i]==none||(i&&expected.values[i-1]>=expected.values[i]))return false;
  member_set actual{};unsigned pending=1;
  for(unsigned at=0;at<input.count;at+=2) {
    if(!pending)return false;
    const auto tag=input.words[at],value=input.words[at+1];--pending;
    if(tag==1){if(value||pending>max_nodes-2)return false;pending+=2;}
    else if(tag==0) {
      if(value==none||actual.count==max_leaves)return false;
      actual.values[actual.count++]=value;
    } else return false;
  }
  if(pending||actual.count!=expected.count||input.count!=2*(2*actual.count-1))return false;
  // Use a decoder-local insertion pass; reject duplicate leaves without abort.
  for(unsigned i=1;i<actual.count;++i) {
    const auto v=actual.values[i];unsigned at=i;
    while(at&&v<actual.values[at-1]){actual.values[at]=actual.values[at-1];--at;}actual.values[at]=v;
  }
  for(unsigned i=0;i<actual.count;++i)
    if(actual.values[i]!=expected.values[i]||(i&&actual.values[i-1]==actual.values[i]))return false;
  return true;
}

// Ordinary full-tree Sankoff DP. Every original weighted pattern participates;
// there are no cached producer rows, local pruning bounds or class receipts.
inline state_row states(const tree& t,const data& d,unsigned p,int id,int boundary=-1,int fixed=-1) {
  state_row out{};
  if(id==boundary) {
    REFINE373_CHECK(fixed>=0&&fixed<4);
    for(unsigned s=0;s<4;++s)out.state[s]=int(s)==fixed?0:infinity;return out;
  }
  const auto& n=t.nodes[unsigned(id)];
  if(n.leaf>=0) {
    for(unsigned s=0;s<4;++s)out.state[s]=(d.masks[p][unsigned(n.leaf)]&(1u<<s))?0:infinity;
    return out;
  }
  const auto a=states(t,d,p,n.left,boundary,fixed),b=states(t,d,p,n.right,boundary,fixed);
  for(unsigned s=0;s<4;++s) {
    uint64_t left=infinity,right=infinity;
    for(unsigned x=0;x<4;++x) {
      const auto av=a.state[x]+uint64_t(x!=s),bv=b.state[x]+uint64_t(x!=s);
      if(av<left)left=av;if(bv<right)right=bv;
    }
    out.state[s]=left+right;
  }
  return out;
}
inline uint64_t minimum(const state_row& r) {
  uint64_t out=r.state[0];for(unsigned s=1;s<4;++s)if(r.state[s]<out)out=r.state[s];return out;
}
inline uint64_t closed(const state_row& r,unsigned reference) {
  REFINE373_CHECK(reference<4);uint64_t out=infinity;
  for(unsigned s=0;s<4;++s){const auto value=r.state[s]+uint64_t(s!=reference);if(value<out)out=value;}
  return out;
}
inline objective score(const tree& t,const data& d) {
  validate(t,d);objective out{};
  for(unsigned p=0;p<d.count;++p) {
    const auto row=states(t,d,p,t.root);const auto best=minimum(row);
    out.pattern_total[p]=closed(row,d.references[p]);
    out.pattern_ua[p]=uint64_t(row.state[d.references[p]]!=best);
    REFINE373_CHECK(out.pattern_total[p]==best+out.pattern_ua[p]);
    out.total=add(out.total,multiply(out.pattern_total[p],d.weights[p]));
    out.ua=add(out.ua,multiply(out.pattern_ua[p],d.weights[p]));
  }
  REFINE373_CHECK(out.ua<=out.total);return out;
}
inline state_row outside(const tree& t,const data& d,unsigned p) {
  validate(t,d);REFINE373_CHECK(p<d.count);state_row out{};
  for(unsigned s=0;s<4;++s)out.state[s]=closed(states(t,d,p,t.root,t.part,int(s)),d.references[p]);
  return out;
}

struct move {int child{-1},parent{-1},sibling{-1};unsigned variant{},preorder{};};
struct neighbor {move operation{};objective value{};key local_key{};};
struct neighborhood {
  neighbor rows[max_candidates]{};unsigned count{},raw_edges{},eligible_edges{},excluded_edges{};
  objective seed{};int best{-1};
};
inline bool below(const tree& t,int id,int ancestor) {
  for(unsigned steps=0;id>=0&&steps<t.count;++steps) {
    if(id==ancestor)return true;id=t.nodes[unsigned(id)].parent;
  }
  return false;
}
inline void validate(const tree& t,const protection& protected_clades) {
  REFINE373_CHECK(protected_clades.count<=max_leaves);
  for(unsigned r=0;r<protected_clades.count;++r) {
    const auto& required=protected_clades.required[r];REFINE373_CHECK(required.count&&required.count<=t.leaves);
    for(unsigned i=0;i<required.count;++i)
      REFINE373_CHECK(required.values[i]!=none&&(!i||required.values[i-1]<required.values[i]));
    bool found{};for(unsigned id=0;id<t.count;++id)found=found||equal(members(t,int(id)),required);
    REFINE373_CHECK(found);
  }
}
inline tree interchange(const tree& source,move m) {
  validate(source);REFINE373_CHECK(m.child>=0&&unsigned(m.child)<source.count&&m.variant<2&&
    m.child!=source.part&&below(source,m.child,source.part));
  const auto v=source.nodes[unsigned(m.child)];
  REFINE373_CHECK(v.leaf<0&&m.parent==v.parent&&m.parent>=0&&unsigned(m.parent)<source.count);
  const auto p=source.nodes[unsigned(m.parent)];const bool child_left=p.left==m.child;
  REFINE373_CHECK(child_left||p.right==m.child);
  const int sibling=child_left?p.right:p.left;REFINE373_CHECK(m.sibling==sibling);
  const int displaced=m.variant==0?v.left:v.right;tree out=source;
  auto& changed=out.nodes[unsigned(m.child)];
  if(m.variant==0)changed.left=sibling;else changed.right=sibling;
  auto& parent=out.nodes[unsigned(m.parent)];
  if(child_left)parent.right=displaced;else parent.left=displaced;
  out.nodes[unsigned(sibling)].parent=m.child;out.nodes[unsigned(displaced)].parent=m.parent;
  // v retains its original child slot in p. For p=(v,C), v=(A,B):
  // variant0 gives ((C,B),A); variant1 gives ((A,C),B).
  // If v was RIGHT, the corresponding ordered results are (A,(C,B))
  // and (B,(A,C)); no implicit orientation normalization is performed.
  validate(out);return out;
}
inline void visit_neighbors(const tree& t,const data& d,const protection& protected_clades,
    int id,unsigned& preorder,neighborhood& out) {
  const unsigned source_order=preorder++;const auto& n=t.nodes[unsigned(id)];
  if(n.leaf>=0)return;
  if(id!=t.part) {
    ++out.raw_edges;bool excluded{};const auto central=members(t,id);
    for(unsigned r=0;r<protected_clades.count;++r)excluded=excluded||equal(central,protected_clades.required[r]);
    if(excluded)++out.excluded_edges;
    else {
      ++out.eligible_edges;const int parent=n.parent;REFINE373_CHECK(parent>=0);
      const auto& p=t.nodes[unsigned(parent)];const int sibling=p.left==id?p.right:p.left;
      for(unsigned variant=0;variant<2;++variant) {
        REFINE373_CHECK(out.count<max_candidates);auto& row=out.rows[out.count];
        row.operation={id,parent,sibling,variant,source_order};const auto candidate=interchange(t,row.operation);
        row.value=score(candidate,d);row.local_key=topology_key(candidate,candidate.part);
        REFINE373_CHECK(canonical_key(row.local_key,members(t,t.part)));
        if(row.value.total<out.seed.total&&(out.best<0||row.value.total<out.rows[unsigned(out.best)].value.total))
          out.best=int(out.count);
        ++out.count;
      }
    }
  }
  visit_neighbors(t,d,protected_clades,n.left,preorder,out);
  visit_neighbors(t,d,protected_clades,n.right,preorder,out);
}
// This oracle declares source order as current part root-first DFS, child0
// before child1, internal nonroot child edges only, variant0 then variant1.
// No assumption about a producer's physical node numbering is made.
inline neighborhood enumerate(const tree& t,const data& d,const protection& protected_clades={}) {
  validate(t,d);validate(t,protected_clades);neighborhood out{};out.seed=score(t,d);unsigned preorder{};
  visit_neighbors(t,d,protected_clades,t.part,preorder,out);
  REFINE373_CHECK(out.count==2*out.eligible_edges&&out.raw_edges==out.eligible_edges+out.excluded_edges);
  return out;
}

enum class prefix_stop : uint8_t {none,plateau,no_eligible,neighborhood_limit,key_limit};
struct prefix_step {
  unsigned first{},count{},raw_edges{},excluded_edges{};
  int selected{-1}; // absolute index into prefix.rows; -1 retains identity.
  objective before{},after{};
};
struct prefix {
  tree endpoint{};objective seed_value{},endpoint_value{};key seed_key{},endpoint_key{};
  // Together with seed_key/endpoint_key there are at most 128 stored keys.
  neighbor rows[max_keys-2]{};prefix_step steps[max_prefix_neighborhoods]{};
  unsigned row_count{},neighborhoods{},accepted{};
  prefix_stop stop{prefix_stop::none};bool plateau{},no_eligible{};
};
inline prefix descend(const tree& seed,const data& d,unsigned max_neighborhoods,
    const protection& protected_clades={}) {
  REFINE373_CHECK(max_neighborhoods<=max_prefix_neighborhoods);validate(seed,d);validate(seed,protected_clades);
  prefix out{};out.endpoint=seed;out.seed_value=out.endpoint_value=score(seed,d);
  out.seed_key=out.endpoint_key=topology_key(seed,seed.part);
  for(unsigned step=0;step<max_neighborhoods;++step) {
    const auto next=enumerate(out.endpoint,d,protected_clades);
    // A whole neighborhood is retained or none of it. This is oracle storage
    // headroom, not a claim about native WORK, visited-key or trial accounting.
    if(next.count>max_keys-2-out.row_count){out.stop=prefix_stop::key_limit;return out;}
    auto& record=out.steps[out.neighborhoods++];record.first=out.row_count;record.count=next.count;
    record.raw_edges=next.raw_edges;record.excluded_edges=next.excluded_edges;record.before=out.endpoint_value;
    for(unsigned i=0;i<next.count;++i)out.rows[out.row_count++]=next.rows[i];
    if(!next.count) {
      record.after=out.endpoint_value;out.no_eligible=true;out.stop=prefix_stop::no_eligible;return out;
    }
    if(next.best<0) {
      record.after=out.endpoint_value;out.plateau=true;out.stop=prefix_stop::plateau;return out;
    }
    record.selected=int(record.first)+next.best;const auto& selected=out.rows[unsigned(record.selected)];
    REFINE373_CHECK(selected.value.total<out.endpoint_value.total);
    out.endpoint=interchange(out.endpoint,selected.operation);out.endpoint_value=selected.value;
    out.endpoint_key=selected.local_key;record.after=out.endpoint_value;++out.accepted;
  }
  out.stop=prefix_stop::neighborhood_limit;return out;
}

// Seven globally ranked leaves: a=0,e=1,b=2,f=3,c=4,g=5,d=6.
// Full ordered tree is ((anchor4,e),(f,g)), anchor4=(((a,b),c),d).
// Primary members {0,2,4,6} deliberately differ from member-array indices.
inline tree literal_tree() {
  tree t{};t.leaves=t.count=7;
  for(unsigned i=0;i<t.leaves;++i){t.nodes[i].leaf=int(i);t.global[i]=i;}
  const int ab=join(t,0,2),abc=join(t,ab,4);t.part=join(t,abc,6);
  t.anchor=join(t,t.part,1);const int fg=join(t,3,5);t.root=join(t,t.anchor,fg);
  validate(t);return t;
}
inline data strict_data() {
  data d{};d.count=1;d.weights[0]=1;d.references[0]=1;
  constexpr uint8_t masks[7]{1,2,2,2,1,2,2};
  for(unsigned leaf=0;leaf<7;++leaf)d.masks[0][leaf]=masks[leaf];return d;
}
inline data tie_data() {
  data d{};d.count=2;d.weights[0]=d.weights[1]=1;d.references[0]=1;d.references[1]=0;
  constexpr uint8_t masks[2][7]{{1,2,2,2,1,2,2},{1,1,2,1,2,1,1}};
  for(unsigned p=0;p<2;++p)for(unsigned leaf=0;leaf<7;++leaf)d.masks[p][leaf]=masks[p][leaf];return d;
}
inline data invariant_data() {
  data d{};d.count=3;
  constexpr uint64_t weights[3]{5,11,3};constexpr uint8_t refs[3]{0,2,1},masks[3]{4,15,2};
  for(unsigned p=0;p<3;++p) {
    d.weights[p]=weights[p];d.references[p]=refs[p];
    for(unsigned leaf=0;leaf<7;++leaf)d.masks[p][leaf]=masks[p];
  }
  return d;
}
inline data weighted_data() {
  data d{};d.count=8;
  constexpr uint64_t weights[8]{7,3,5,19,11,13,2,17};
  constexpr uint8_t refs[8]{1,0,1,1,0,3,2,1};
  constexpr uint8_t masks[8][7]{
    {1,2,2,2,1,2,2},       // AC|BD quartet, frozen outside C.
    {2,1,1,1,2,1,1},       // Same quartet after exchanging A/C.
    {3,2,2,2,1,2,2},       // Ambiguous a permits either A or C; constant1.
    {15,1,15,2,15,2,15},   // Missing inside, e=A, f=g=C; outside cost1.
    {4,4,4,4,4,4,4},       // All G, reference A: TOTAL1, UA1.
    {9,9,9,9,9,9,9},       // All {A,T}, reference T: zero.
    {15,15,15,5,15,10,15}, // Disjoint ambiguous f={A,G},g={C,T}: cost1.
    {8,8,8,8,8,8,8}        // All T, reference C: TOTAL1, UA1.
  };
  for(unsigned p=0;p<8;++p) {
    d.weights[p]=weights[p];d.references[p]=refs[p];
    for(unsigned leaf=0;leaf<7;++leaf)d.masks[p][leaf]=masks[p][leaf];
  }
  return d;
}
inline protection protect_ab() {
  protection p{};p.count=1;p.required[0].count=2;p.required[0].values[0]=0;p.required[0].values[1]=2;return p;
}
inline protection protect_both_internal_children() {
  auto p=protect_ab();p.count=2;p.required[1].count=3;
  p.required[1].values[0]=0;p.required[1].values[1]=2;p.required[1].values[2]=4;return p;
}

// Tests-as-source only. All constants below were reasoned from the literal
// masks and the two displayed NNI substitutions; no scorer was executed by
// the ORIGINAL author. The caller decides when native execution is admitted.
inline void manual_controls() {
  const auto t=literal_tree();const auto strict=strict_data();
  constexpr uint64_t seed_words[]{1,0,1,0,1,0,0,0,0,2,0,4,0,6};
  constexpr uint64_t strict_words[]{1,0,1,0,1,0,0,0,0,4,0,2,0,6};
  constexpr uint64_t tie_words[]{1,0,1,0,1,0,0,4,0,2,0,0,0,6};
  const auto seed_key=topology_key(t,t.part);
  REFINE373_CHECK(seed_key.count==14&&!memcmp(seed_key.words,seed_words,sizeof seed_words));
  const auto member=members(t,t.part);REFINE373_CHECK(member.count==4&&member.values[0]==0&&
    member.values[1]==2&&member.values[2]==4&&member.values[3]==6&&canonical_key(seed_key,member));
  auto remapped=seed_key;remapped.words[9]=1;REFINE373_CHECK(!canonical_key(remapped,member));
  auto malformed=seed_key;malformed.words[1]=7;REFINE373_CHECK(!canonical_key(malformed,member));
  const auto whole_key=topology_key(t,t.root);REFINE373_CHECK(whole_key.count==26&&canonical_key(whole_key,members(t,t.root)));
  const auto baseline=score(t,strict);REFINE373_CHECK(baseline.total==2&&!baseline.ua);
  const auto frozen=outside(t,strict,0);REFINE373_CHECK(frozen.state[0]==1&&frozen.state[1]==0&&
    frozen.state[2]==1&&frozen.state[3]==1);
  const auto initial=enumerate(t,strict);constexpr uint64_t first_totals[4]{2,2,2,1};
  REFINE373_CHECK(initial.count==4&&initial.raw_edges==2&&!initial.excluded_edges&&initial.best==3);
  for(unsigned i=0;i<4;++i)REFINE373_CHECK(initial.rows[i].value.total==first_totals[i]&&!initial.rows[i].value.ua);
  REFINE373_CHECK(initial.rows[0].operation.child==t.nodes[unsigned(t.part)].left&&
    initial.rows[0].operation.preorder==1&&initial.rows[2].operation.preorder==2);
  const auto capped=descend(t,strict,1);REFINE373_CHECK(capped.accepted==1&&capped.neighborhoods==1&&
    capped.row_count==4&&capped.stop==prefix_stop::neighborhood_limit&&capped.endpoint_value.total==1&&
    capped.endpoint_key.count==14&&!memcmp(capped.endpoint_key.words,strict_words,sizeof strict_words));
  const auto done=descend(t,strict,2);REFINE373_CHECK(done.accepted==1&&done.neighborhoods==2&&
    done.row_count==8&&done.plateau&&done.stop==prefix_stop::plateau&&equal(done.endpoint_key,capped.endpoint_key));
  constexpr uint64_t second_totals[4]{1,1,2,2};
  for(unsigned i=0;i<4;++i)REFINE373_CHECK(done.rows[4+i].value.total==second_totals[i]);
  const auto protected_rows=enumerate(t,strict,protect_ab());
  REFINE373_CHECK(protected_rows.count==2&&protected_rows.raw_edges==2&&protected_rows.excluded_edges==1&&protected_rows.best<0);
  const auto blocked=descend(t,strict,2,protect_both_internal_children());
  REFINE373_CHECK(!blocked.row_count&&!blocked.accepted&&blocked.no_eligible&&blocked.stop==prefix_stop::no_eligible);
  const auto tied=enumerate(t,tie_data());constexpr uint64_t tie_totals[4]{4,4,3,3};
  REFINE373_CHECK(tied.seed.total==4&&tied.best==2&&tied.count==4);
  for(unsigned i=0;i<4;++i)REFINE373_CHECK(tied.rows[i].value.total==tie_totals[i]&&!tied.rows[i].value.ua);
  const auto tie_prefix=descend(t,tie_data(),2);REFINE373_CHECK(tie_prefix.accepted==1&&tie_prefix.plateau&&
    tie_prefix.endpoint_value.total==3&&!tie_prefix.endpoint_value.ua&&tie_prefix.endpoint_key.count==14&&
    !memcmp(tie_prefix.endpoint_key.words,tie_words,sizeof tie_words));
  const auto invariant=enumerate(t,invariant_data());REFINE373_CHECK(invariant.seed.total==5&&invariant.seed.ua==5&&invariant.best<0);
  for(unsigned i=0;i<invariant.count;++i)REFINE373_CHECK(invariant.rows[i].value.total==5&&invariant.rows[i].value.ua==5);
  const auto weighted=weighted_data();const auto multi=descend(t,weighted,2);
  REFINE373_CHECK(sites(weighted)==77&&multi.seed_value.total==74&&multi.seed_value.ua==28&&
    multi.endpoint_value.total==64&&multi.endpoint_value.ua==28&&multi.accepted==1&&multi.plateau&&
    equal(multi.endpoint_key,capped.endpoint_key));
  constexpr uint64_t before[8]{2,2,1,1,1,0,1,1},after[8]{1,1,1,1,1,0,1,1},ua[8]{0,0,0,0,1,0,0,1};
  for(unsigned p=0;p<8;++p)REFINE373_CHECK(multi.seed_value.pattern_total[p]==before[p]&&
    multi.endpoint_value.pattern_total[p]==after[p]&&multi.seed_value.pattern_ua[p]==ua[p]&&
    multi.endpoint_value.pattern_ua[p]==ua[p]);
  const auto external=outside(t,weighted,3);REFINE373_CHECK(external.state[0]==1&&external.state[1]==1&&
    external.state[2]==2&&external.state[3]==2);
}
} // namespace refine373
