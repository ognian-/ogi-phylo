// Independent App366 scientific oracle. Author did not compile or execute it.
// Root builds/runs this only after review and the source-first gate.
//
// This file has its own bounded protobuf reader, topology validation, inherited
// raw-allele-mask projection and four-state Sankoff recurrence. It imports no
// project parser, scorer, class builder or production support-mask kernel.
// UA is the reference-closure increment over the minimum inside score. When
// a reference-root labeling and a minimum-inside-root labeling tie on TOTAL,
// the minimum-inside-root convention reports UA1; the optimum labeling need
// not be unique. Archived edge labels do not determine this attribution.
// Input is one complete, owned, binary native checkpoint, with a single UA
// above the real root and one full name per terminal. Internal archived labels
// are used ONLY to inherit terminal observations; internal optimization labels
// are free. Every reference coordinate is scored, without pattern compression.
//
// Usage: sankoff366 INPUT.pb VECTOR.tsv
// VECTOR.tsv is opened exclusively. A failed run may retain a partial vector;
// only exit0 plus the final PASS JSON qualifies it. Peak RSS/wall/CPU belong to
// the parent's wait4 measurement. All allocations use libc, not hosted C++.
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>

namespace {
constexpr uint64_t absent=UINT64_MAX;
constexpr size_t max_input=size_t{256}<<20;
constexpr size_t max_nodes=1000000,max_sites=1000000,tile=64;
constexpr uint64_t max_leaf_site_masks=uint64_t{4}<<30;
bool bad(const char* text){fprintf(stderr,"independent Sankoff: %s\n",text);return false;}
bool product(size_t a,size_t b,size_t& out){if(b&&a>SIZE_MAX/b)return bad("size overflow");out=a*b;return true;}
bool add(uint64_t& a,uint64_t b){if(a>UINT64_MAX-b)return bad("score/count overflow");a+=b;return true;}

template<class T> struct array {
  T* p{};size_t n{},capacity{};
  array()=default;array(const array&)=delete;array& operator=(const array&)=delete;
  ~array(){free(p);}
  bool reserve(size_t wanted){if(wanted<=capacity)return true;size_t bytes{};if(!product(wanted,sizeof(T),bytes))return false;
    void* next=realloc(p,bytes);if(!next)return bad("allocation refused");p=static_cast<T*>(next);capacity=wanted;return true;}
  bool resize(size_t wanted){if(!reserve(wanted))return false;n=wanted;return true;}
  bool push(T value){if(n==capacity){const size_t next=capacity?capacity+capacity/2+1:32;if(next<capacity||!reserve(next))return false;}p[n++]=value;return true;}
  T& operator[](size_t i){return p[i];}const T& operator[](size_t i)const{return p[i];}
};
struct slice{const uint8_t* p{};size_t n{};};
struct mapped {
  int fd{-1};const uint8_t* p{};size_t n{};
  ~mapped(){if(p)munmap(const_cast<uint8_t*>(p),n);if(fd>=0)close(fd);}
  bool open_file(const char* path){fd=open(path,O_RDONLY|O_CLOEXEC);if(fd<0)return bad("input open failed");struct stat st{};
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||uint64_t(st.st_size)>max_input)return bad("input type/size outside declared256MiB bound");
    n=size_t(st.st_size);void* data=mmap(nullptr,n,PROT_READ,MAP_PRIVATE,fd,0);if(data==MAP_FAILED)return bad("input mapping failed");p=static_cast<const uint8_t*>(data);return true;}
};
struct reader {
  slice s{};size_t at{};
  bool integer(uint64_t& value){value=0;for(unsigned shift=0;shift<70;shift+=7){if(at==s.n)return bad("truncated varint");const auto b=s.p[at++];
      if(shift==63&&(b&254))return bad("varint overflow");value|=uint64_t(b&127)<<shift;if(!(b&128))return true;}return bad("overlong varint");}
  bool bytes(slice& out){uint64_t count{};if(!integer(count)||count>s.n-at)return bad("truncated length-delimited field");out={s.p+at,size_t(count)};at+=size_t(count);return true;}
  bool key(uint64_t& field,unsigned& wire){uint64_t k{};if(!integer(k)||!(k>>3)||(k>>3)>0x1fffffff)return bad("invalid protobuf field key");field=k>>3;wire=unsigned(k&7);return true;}
  bool skip(unsigned wire){uint64_t ignored{};slice data{};if(wire==0)return integer(ignored);if(wire==2)return bytes(data);const size_t count=wire==1?8:wire==5?4:0;
    if(!count||count>s.n-at)return bad("unsupported/truncated protobuf field");at+=count;return true;}
};
bool scalar(reader& r,unsigned wire,uint64_t& value){return wire==0?r.integer(value):bad("wrong scalar wire type");}
bool message(reader& r,unsigned wire,slice& value){return wire==2?r.bytes(value):bad("wrong message wire type");}
struct change{uint64_t site{};uint8_t mask{};};
struct edge{uint64_t parent_id{},child_id{};size_t parent{},child{},begin{},count{};};
struct name{uint64_t id{};slice text{};};
struct node{size_t begin{},count{},incoming{},leaf{};};
struct model {
  slice reference{},reference_id{};array<uint64_t> ids;array<edge> edges;array<change> changes;array<name> names;
  array<node> nodes;array<size_t> children,order;size_t root{},real_root{},leaves{};uint64_t name_bytes{};
};
int compare_id(const void* a,const void* b){const auto x=*static_cast<const uint64_t*>(a),y=*static_cast<const uint64_t*>(b);return x<y?-1:x>y?1:0;}
int compare_name(const void* a,const void* b){const auto& x=*static_cast<const name*>(a);const auto& y=*static_cast<const name*>(b);const size_t n=x.text.n<y.text.n?x.text.n:y.text.n;
  const auto c=memcmp(x.text.p,y.text.p,n);return c?c:x.text.n<y.text.n?-1:x.text.n>y.text.n?1:0;}
bool mutation(slice s,model& m){reader r{s};change out{};while(r.at<r.s.n){uint64_t f{},v{};unsigned w{};if(!r.key(f,w))return false;
    if(f==1){if(!scalar(r,w,out.site))return false;}
    else if(f==3){if(w==2){slice packed{};if(!message(r,w,packed))return false;reader p{packed};while(p.at<p.s.n){if(!p.integer(v)||v>3)return bad("allele outside ACGT");out.mask|=uint8_t(1u<<v);}}
      else{if(!scalar(r,w,v)||v>3)return bad("allele outside ACGT");out.mask|=uint8_t(1u<<v);}}
    else if(!r.skip(w))return false;}
  if(!out.site||!out.mask)return bad("mutation lacks positive site/nonempty allowed mask");return m.changes.push(out);}
bool parse_edge(slice s,model& m){reader r{s};edge out{};out.begin=m.changes.n;while(r.at<r.s.n){uint64_t f{};unsigned w{};if(!r.key(f,w))return false;
    if(f==2){if(!scalar(r,w,out.parent_id))return false;}
    else if(f==4){if(!scalar(r,w,out.child_id))return false;}
    else if(f==5){slice nested{};if(!message(r,w,nested)||!mutation(nested,m))return false;}
    else if(!r.skip(w))return false;}
  out.count=m.changes.n-out.begin;if(out.parent_id==out.child_id)return bad("self edge");
  return m.ids.push(out.parent_id)&&m.ids.push(out.child_id)&&m.edges.push(out);}
bool parse_node(slice s,model& m){reader r{s};uint64_t id{};const size_t begin=m.names.n;while(r.at<r.s.n){uint64_t f{};unsigned w{};if(!r.key(f,w))return false;
    if(f==1){if(!scalar(r,w,id))return false;}else if(f==2){slice text{};if(!message(r,w,text)||!text.n||!m.names.push({0,text}))return bad("empty name or allocation failure");}
    else if(!r.skip(w))return false;}
  for(size_t i=begin;i<m.names.n;++i)m.names[i].id=id;return m.ids.push(id);}
bool parse(slice s,model& m){reader r{s};bool have_reference{};while(r.at<r.s.n){uint64_t f{};unsigned w{};slice nested{};if(!r.key(f,w))return false;
    if(f==1){if(!message(r,w,nested)||!parse_edge(nested,m))return false;}
    else if(f==2){if(!message(r,w,nested)||!parse_node(nested,m))return false;}
    else if(f==3){if(!message(r,w,m.reference_id))return false;}
    else if(f==4){if(have_reference)return bad("duplicate reference sequence");have_reference=true;if(!message(r,w,m.reference))return false;}
    else if(!r.skip(w))return false;}
  if(!have_reference||!m.reference.n||m.reference.n>max_sites||!m.ids.n)return bad("missing/excessive reference or nodes");
  for(size_t i=0;i<m.reference.n;++i){const auto b=m.reference.p[i];if(b!='A'&&b!='C'&&b!='G'&&b!='T'&&b!='a'&&b!='c'&&b!='g'&&b!='t')return bad("reference must be ACGT at every coordinate");}
  for(size_t i=0;i<m.changes.n;++i)if(m.changes[i].site>m.reference.n)return bad("mutation coordinate outside reference");return true;}
size_t find(const model& m,uint64_t id){size_t a{},b=m.ids.n;while(a<b){const size_t k=a+(b-a)/2;if(m.ids[k]<id)a=k+1;else b=k;}return a<m.ids.n&&m.ids[a]==id?a:SIZE_MAX;}
bool topology(model& m){qsort(m.ids.p,m.ids.n,sizeof(uint64_t),compare_id);size_t distinct{};for(size_t i=0;i<m.ids.n;++i)if(!distinct||m.ids[i]!=m.ids[distinct-1])m.ids[distinct++]=m.ids[i];m.ids.n=distinct;
  if(m.ids.n<4||m.ids.n>max_nodes||m.edges.n!=m.ids.n-1)return bad("checkpoint is not a bounded whole tree");
  if(!m.nodes.resize(m.ids.n)||!m.children.resize(m.edges.n)||!m.order.resize(m.ids.n))return false;
  for(size_t i=0;i<m.nodes.n;++i)m.nodes[i]={0,0,SIZE_MAX,SIZE_MAX};
  for(size_t i=0;i<m.edges.n;++i){auto& e=m.edges[i];e.parent=find(m,e.parent_id);e.child=find(m,e.child_id);if(e.parent==SIZE_MAX||e.child==SIZE_MAX||m.nodes[e.child].incoming!=SIZE_MAX)return bad("unknown endpoint or repeated parent");m.nodes[e.child].incoming=i;++m.nodes[e.parent].count;}
  size_t roots{},cursor{};for(size_t i=0;i<m.nodes.n;++i){auto& n=m.nodes[i];if(n.incoming==SIZE_MAX){m.root=i;++roots;}n.begin=cursor;cursor+=n.count;n.count=0;}
  if(roots!=1)return bad("expected exactly one UA root");
  for(size_t i=0;i<m.edges.n;++i){const auto& e=m.edges[i];auto& n=m.nodes[e.parent];m.children[n.begin+n.count++]=e.child;}
  if(m.nodes[m.root].count!=1)return bad("UA must have exactly one attachment edge");m.real_root=m.children[m.nodes[m.root].begin];
  size_t admitted=1;m.order[0]=m.root;for(size_t at=0;at<admitted;++at){const auto& n=m.nodes[m.order[at]];for(size_t j=0;j<n.count;++j){if(admitted>=m.order.n)return bad("cycle/duplicate traversal");m.order[admitted++]=m.children[n.begin+j];}}
  if(admitted!=m.nodes.n)return bad("disconnected cycle/tree");
  for(size_t i=0;i<m.nodes.n;++i){auto& n=m.nodes[i];if(i!=m.root&&n.count&&n.count!=2)return bad("whole witness has a unary/multiway internal node");if(!n.count)n.leaf=m.leaves++;}
  if(m.leaves>UINT64_MAX/m.reference.n||uint64_t(m.leaves)*m.reference.n>max_leaf_site_masks)return bad("leaf/site domain exceeds declared4Gi-mask bound");
  array<size_t> counts;if(!counts.resize(m.nodes.n))return false;memset(counts.p,0,counts.n*sizeof(size_t));
  for(size_t i=0;i<m.names.n;++i){const auto n=find(m,m.names[i].id);if(n==SIZE_MAX||m.nodes[n].count||++counts[n]!=1)return bad("names must identify distinct single-name terminals");if(!add(m.name_bytes,m.names[i].text.n))return false;}
  for(size_t i=0;i<m.nodes.n;++i)if(!m.nodes[i].count&&counts[i]!=1)return bad("unnamed terminal");
  if(m.names.n!=m.leaves)return bad("logical name/terminal count differs");qsort(m.names.p,m.names.n,sizeof(name),compare_name);
  for(size_t i=1;i<m.names.n;++i)if(!compare_name(&m.names[i-1],&m.names[i]))return bad("duplicate full logical name");return true;}
uint8_t reference(uint8_t b){return b=='A'||b=='a'?0:b=='C'||b=='c'?1:b=='G'||b=='g'?2:3;}
struct frame{size_t node{},next{};};
bool leaf_tile(const model& m,size_t start,size_t width,array<uint8_t>& leaves,array<uint8_t>& undo,array<frame>& stack,uint64_t (&histogram)[16]){
  uint8_t active[tile]{};for(size_t c=0;c<width;++c)active[c]=uint8_t(1u<<reference(m.reference.p[start+c]));
  size_t depth=1;stack[0]={m.root,0};while(depth){auto& f=stack[depth-1];const auto& n=m.nodes[f.node];
    if(f.next==0&&!n.count){uint8_t* out=leaves.p+n.leaf*tile;for(size_t c=0;c<width;++c){out[c]=active[c];if(!active[c]||active[c]>15)return bad("invalid inherited mask");if(!add(histogram[active[c]],1))return false;}}
    if(f.next<n.count){const size_t child=m.children[n.begin+f.next++];const auto& e=m.edges[m.nodes[child].incoming];
      for(size_t j=e.begin;j<e.begin+e.count;++j){const auto& x=m.changes[j];if(x.site>start&&x.site<=start+width){const size_t c=size_t(x.site)-start-1;undo[j]=active[c];active[c]=x.mask;}}
      if(depth==stack.n)return bad("DFS depth overflow");stack[depth++]={child,0};
    }else{if(f.node!=m.root){const auto& e=m.edges[n.incoming];for(size_t j=e.begin+e.count;j-- >e.begin;){const auto& x=m.changes[j];if(x.site>start&&x.site<=start+width)active[size_t(x.site)-start-1]=undo[j];}}--depth;}}
  return true;}
bool score(const model& m,FILE* vector,uint64_t& total,uint64_t& ua,uint64_t (&histogram)[16]){
  array<uint8_t> leaves,undo;array<frame> stack;array<uint32_t> costs;size_t cells{};
  if(!product(m.leaves,tile,cells)||!leaves.resize(cells)||!undo.resize(m.changes.n)||!stack.resize(m.nodes.n)||!product(m.nodes.n,tile*4,cells)||!costs.resize(cells))return false;
  const uint32_t infinity=uint32_t(m.nodes.n+1);
  if(fputs("site\treference\tinside_A\tinside_C\tinside_G\tinside_T\ttotal\tua\n",vector)==EOF)return bad("vector header write failed");
  for(size_t start=0;start<m.reference.n;start+=tile){const size_t width=m.reference.n-start<tile?m.reference.n-start:tile;
    if(!leaf_tile(m,start,width,leaves,undo,stack,histogram))return false;
    for(size_t at=m.order.n;at-- >0;){const size_t id=m.order[at];if(id==m.root)continue;const auto& n=m.nodes[id];uint32_t* out=costs.p+id*tile*4;
      for(size_t c=0;c<width;++c)for(unsigned state=0;state<4;++state){uint32_t value{};
        if(!n.count)value=(leaves[n.leaf*tile+c]&(1u<<state))?0:infinity;
        else for(size_t j=0;j<n.count;++j){const auto child=m.children[n.begin+j];const uint32_t* row=costs.p+(child*tile+c)*4;uint32_t best=UINT32_MAX;
          for(unsigned descendant=0;descendant<4;++descendant){const uint32_t candidate=row[descendant]+uint32_t(state!=descendant);if(candidate<best)best=candidate;}value+=best;}
        out[c*4+state]=value;}}
    for(size_t c=0;c<width;++c){const uint32_t* row=costs.p+(m.real_root*tile+c)*4;const unsigned ref=reference(m.reference.p[start+c]);uint32_t inside=UINT32_MAX,closed=UINT32_MAX;
      for(unsigned state=0;state<4;++state){if(row[state]<inside)inside=row[state];const auto candidate=row[state]+uint32_t(state!=ref);if(candidate<closed)closed=candidate;}
      if(closed<inside||closed-inside>1||!add(total,closed)||!add(ua,closed-inside))return bad("invalid UA closure or score overflow");
      if(fprintf(vector,"%llu\t%c\t%u\t%u\t%u\t%u\t%u\t%u\n",static_cast<unsigned long long>(start+c+1),"ACGT"[ref],row[0],row[1],row[2],row[3],closed,closed-inside)<0)return bad("vector row write failed");}}
  return !ferror(vector)||bad("vector stream failed");}
}
int main(int argc,char** argv){if(argc!=3){fprintf(stderr,"usage: sankoff366 INPUT.pb VECTOR.tsv\n");return 2;}
  mapped input;model m;if(!input.open_file(argv[1])||!parse({input.p,input.n},m)||!topology(m))return 1;
  FILE* vector=fopen(argv[2],"wx");if(!vector){fprintf(stderr,"independent Sankoff: vector exclusive open failed\n");return 1;}
  uint64_t total{},ua{},histogram[16]{};const bool scored=score(m,vector,total,ua,histogram);const bool flushed=fflush(vector)==0;const bool closed=fclose(vector)==0;if(!scored||!flushed||!closed)return 1;
  uint64_t observed{};for(unsigned mask=1;mask<16;++mask)if(!add(observed,histogram[mask]))return 1;if(observed!=uint64_t(m.leaves)*m.reference.n)return bad("full observation census differs"),1;
  printf("{\"status\":\"PASS\",\"method\":\"independent_four_state_sankoff_raw_allele_masks\",\"nodes\":%llu,\"edges\":%llu,\"leaves\":%llu,\"sites\":%llu,\"allowed_masks\":%llu,\"full_name_bytes\":%llu,\"input_bytes\":%llu,\"total\":%llu,\"ua\":%llu,\"tile_sites\":64,\"mask_histogram\":[",
    static_cast<unsigned long long>(m.nodes.n),static_cast<unsigned long long>(m.edges.n),static_cast<unsigned long long>(m.leaves),static_cast<unsigned long long>(m.reference.n),static_cast<unsigned long long>(observed),static_cast<unsigned long long>(m.name_bytes),static_cast<unsigned long long>(input.n),static_cast<unsigned long long>(total),static_cast<unsigned long long>(ua));
  for(unsigned i=0;i<16;++i)printf("%s%llu",i?",":"",static_cast<unsigned long long>(histogram[i]));puts("],\"vector_scope\":\"every original reference coordinate, unweighted unit-site contributions; no production pattern compression\",\"objective\":\"free internal labels, reference fixed above one UA edge counted once\",\"ua_convention\":\"reference closure increment over minimum inside score; inside-optimal root preferred in TOTAL ties\"}");return 0;
}
