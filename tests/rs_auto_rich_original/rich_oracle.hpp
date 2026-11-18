#pragma once
// SOURCE-BLIND Original mathematical oracle. No new consumer API is assumed.
#include "closed/app386_original/fixture.hpp"
#include <ogi_phylo/rs_induced_grammar.hpp>
namespace rich_original {
using namespace ogi_phylo;
namespace b=app386;namespace old=app385;namespace math=app385_oracle;
template<class T>using list=b::sequence<T>;
using key=list<uint64_t>;using language=list<key>;
inline const char* phase="setup";
[[noreturn]]void fail(const char* text,int line){::fprintf(stderr,"Rich carrier Original:%d %s phase=%s\n",line,text,phase);::abort();}
#define IND(x) do{if(!(x))::rich_original::fail(#x,__LINE__);}while(false)
constexpr uint64_t none=UINT64_MAX,mib=uint64_t{1}<<20,work=4000000000ULL;
bool equal(const key& a,const key& z){if(a.size()!=z.size())return false;for(size_t n=0;n<a.size();++n)if(a[n]!=z[n])return false;return true;}
bool has(const key& values,uint64_t x){for(const auto value:values)if(value==x)return true;return false;}
void sort(key& values){for(size_t n=1;n<values.size();++n){const auto x=values[n];size_t p=n;while(p&&x<values[p-1]){values[p]=values[p-1];--p;}values[p]=x;}}
uint64_t minimum(const key& word){uint64_t out=none;for(size_t p=0;p<word.size();p+=2){IND(p+1<word.size());if(!word[p]&&word[p+1]<out)out=word[p+1];}return out;}
key leaf(uint64_t rank){key out{};out.push_back(0);out.push_back(rank);return out;}
key binary(const key& a,const key& z){if(!a.size())return z;if(!z.size())return a;IND(minimum(a)!=minimum(z));const key* left=&a;const key* right=&z;if(minimum(z)<minimum(a)){left=&z;right=&a;}key out{};out.push_back(1);out.push_back(0);for(const auto x:*left)out.push_back(x);for(const auto x:*right)out.push_back(x);return out;}
key tree_key(const math::tree& tree,int at){const auto& node=tree.nodes[at];if(node.leaf>=0)return leaf(uint64_t(node.leaf));return binary(tree_key(tree,node.left),tree_key(tree,node.right));}
key ranks(const key& word){key out{};for(size_t p=0;p<word.size();p+=2)if(!word[p]){IND(!has(out,word[p+1]));out.push_back(word[p+1]);}sort(out);return out;}
void unique(language& to,const key& word){for(const auto& old:to)if(equal(old,word))return;to.push_back(word);}
void same(const language& a,const language& z){IND(a.size()==z.size());for(const auto& x:a){unsigned matches{};for(const auto& y:z)matches+=equal(x,y);IND(matches==1);}}
key project_at(const key& source,size_t& p,const key& kept){IND(p+1<source.size());const auto kind=source[p++],value=source[p++];if(!kind)return has(kept,value)?leaf(value):key{};IND(kind==1&&value==0);const auto a=project_at(source,p,kept),z=project_at(source,p,kept);return binary(a,z);}
key project(const key& source,const key& kept){size_t p{};auto out=project_at(source,p,kept);IND(p==source.size()&&equal(ranks(out),kept));return out;}
language image(const language& source,const key& kept){language out{};for(const auto& tree:source)unique(out,project(tree,kept));IND(out.size());return out;}
int decode(math::tree& out,const key& word,size_t& p,unsigned ambient){IND(p+1<word.size()&&out.count<math::max_nodes);const auto kind=word[p++],value=word[p++];if(!kind){IND(value<ambient);const auto at=int(out.count++);out.nodes[at].leaf=int(value);return at;}IND(kind==1&&value==0);const auto a=decode(out,word,p,ambient),z=decode(out,word,p,ambient);return old::join(out,a,z);}
math::row inside(const key& word,const math::observations& input,unsigned pattern){if(!word.size())return {};math::tree tree{};tree.leaves=input.leaves;size_t p{};tree.root=decode(tree,word,p,input.leaves);IND(p==word.size());return math::detail::evaluate(tree,input,pattern,tree.root,-1,-1,0,0);}
math::score score(const key& word,const math::observations& input){math::score out{};for(unsigned p=0;p<input.patterns;++p){const auto row=inside(word,input,p);const auto free=math::detail::minimum(row);const auto closed=math::detail::close_ua(row,input.reference[p]);IND(free!=none&&closed!=none&&closed>=free);out.total=old::add(out.total,old::mul(closed,input.weights[p]));out.ua=old::add(out.ua,old::mul(closed-free,input.weights[p]));}return out;}
math::row envelope(const language& images,const math::observations& input,unsigned p){auto out=math::detail::impossible();for(const auto& tree:images){const auto row=inside(tree,input,p);for(unsigned s=0;s<4;++s)if(row.cost[s]<out.cost[s])out.cost[s]=row.cost[s];}return out;}
key splice_at(const key& current,size_t& at,const key& selected,const key& replacement,unsigned& replaced){IND(at+1<current.size());const auto kind=current[at++],value=current[at++];key out{};if(!kind)out=leaf(value);else{IND(kind==1&&value==0);const auto a=splice_at(current,at,selected,replacement,replaced),z=splice_at(current,at,selected,replacement,replaced);out=binary(a,z);}if(equal(ranks(out),selected)){++replaced;return replacement;}return out;}
key splice(const key& current,const key& selected,const key& replacement){IND(selected.size()&&selected.size()<ranks(current).size()&&equal(ranks(replacement),selected));size_t at{};unsigned replaced{};auto out=splice_at(current,at,selected,replacement,replaced);IND(at==current.size()&&replaced==1&&equal(ranks(out),ranks(current)));return out;}
bool contains(const language& words,const key& wanted){for(const auto& word:words)if(equal(word,wanted))return true;return false;}
uint64_t best(const language& words,const math::observations& observations){IND(words.size());uint64_t out=none;for(const auto& word:words){const auto value=score(word,observations);if(value.total<out)out=value.total;}return out;}
language fixed_scaffold(const language& restricted,const key& current,const key& selected){language out{};IND(equal(splice(current,selected,project(current,selected)),current));for(const auto& word:restricted)unique(out,splice(current,selected,word));IND(out.size()==restricted.size());unique(out,current);return out;}

} // namespace rich_original
