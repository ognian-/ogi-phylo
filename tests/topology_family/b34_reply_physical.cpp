// Second reader. No native chart, price or replay headers. Compute the
// ancestor closure and reachability for every history at once as bit sets.
// Address grants by the other daughter. Recount one paid branch over Z.
#include <bit>
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <gmpxx.h>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {
using U=uint32_t;
using Bits=uint64_t;
using N=mpz_class;
using std::string;
using std::vector;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
Bits key(U p,U x){return (Bits(p)<<32)|x;}

struct State {
    U label,begin,end;
    Bits demand{},declared{},live{},outside{},previous{};
    N i,o;
};
struct Product {U a,b,tag;};
struct Claim {
    U left;
    Bits active,old;
    vector<U> positions;
};
struct Role {
    U middle;
    bool lower;
    vector<N> expected,computed;
};
struct Record {
    string name;
    U parent,warm;
};
struct Bill {
    Bits products{},mark{},active{},down{},terms{},staticTerms{},rebuild{},fresh{},missing{};
    void add(const Bill& v){
        products+=v.products;mark+=v.mark;active+=v.active;down+=v.down;terms+=v.terms;
        staticTerms+=v.staticTerms;rebuild+=v.rebuild;fresh+=v.fresh;missing+=v.missing;
    }
};
struct Proof {
    vector<State> node;
    vector<Product> edge;
    vector<Claim> grants;
    vector<Record> jobs;
    std::unordered_map<string,U> first;
    std::unordered_map<Bits,U> lookup;
    std::unordered_map<Bits,Bill> sums;
    std::unordered_map<U,vector<Role>> roles;
    vector<U> parent;
    Bits all{},selected{},warm{};
    U n{},count{},choice{};

    // Bit 0 is the static envelope. Uncomputed old values are represented
    // separately from an old value of zero, including at the empty root.
    Bits earlier(Bits mask)const{
        Bits prior=0;
        for(U j=1;j<jobs.size();++j)if(jobs[j].warm&&((mask>>jobs[j].parent)&1))
            prior|=Bits(1)<<j;
        return prior;
    }
    void requests(const string& tmp,const string& output){
        std::ifstream input(tmp+"jobs.tsv"),packed(output+"mask.bin",std::ios::binary);
        U total;
        require(bool(input>>n>>count>>choice>>total)&&total>1&&total<64,"manifest");
        jobs.resize(total);
        all=(Bits(1)<<total)-1;
        selected=Bits(1)<<choice;
        node.resize(n);
        string line(n,'\0');
        for(U j=0;j<total;++j){
            Record& r=jobs[j];
            require(bool(input>>r.name>>r.parent>>r.warm)&&r.parent<=j&&r.warm<=1,"job");
            warm|=Bits(r.warm)<<j;
            require(bool(packed.read(line.data(),n)),"mask length");
            for(U k=0;k<n;++k){
                unsigned raw=line[k];
                require(raw<8&&(!raw||(raw&4)),"mark flags");
                if(raw&3)node[k].demand|=Bits(1)<<j;
                if(raw&4)node[k].declared|=Bits(1)<<j;
            }
        }
        require(packed.peek()==std::char_traits<char>::eof(),"trailing mask");
        for(auto& q:node)q.previous=earlier(q.declared);
    }
    static string label(const string& line,U expected){
        U index=0;
        auto found=std::from_chars(line.data(),line.data()+line.size(),index);
        auto p=found.ptr;
        require(index==expected&&found.ec==std::errc{}&&*p=='\t',"state order");
        auto offset=p-line.data()+1;
        return line.substr(offset,line.find('\t',offset)-offset);
    }
    void inventory(const string& source,const string& tmp){
        std::ifstream chart(source+"full/restricted.tsv"),claims(source+"claims.tsv"),owners(tmp+"owners.bin",std::ios::binary);
        string line;
        std::getline(chart,line);
        for(U i=0;i<n;++i){
            require(bool(std::getline(chart,line)),"short chart");
            auto [it,inserted]=first.try_emplace(label(line,i),i);
            node[i].label=it->second;
            require(inserted||(i>0&&node[i-1].label==it->second),"split label");
        }
        require(!std::getline(chart,line),"extra state");
        std::getline(claims,line);
        grants.push_back({0,all,warm,{}});
        string m,a,b;
        while(claims>>m>>a>>b){
            Bits value{};
            for(U k=0;k<8;++k){
                int byte=owners.get();require(byte>=0,"short grant mask");
                value|=Bits(byte)<<(8*k);
            }
            require((value&1)&&value<=all,"grant encoding");
            require(lookup.emplace(key(first.at(m),first.at(b)),grants.size()).second,"repeated grant");
            grants.push_back({first.at(a),value,earlier(value),{}});
        }
        require(claims.eof()&&owners.peek()==std::char_traits<char>::eof(),"claim masks");
    }

    void evaluate(const string& source){
        std::ifstream chart(source+"full/restricted.tsv");
        string line;
        std::getline(chart,line);
        edge.reserve(count);
        for(U i=0;i<n;++i){
            auto& v=node[i];
            require(bool(std::getline(chart,line))&&first.at(label(line,i))==v.label,"reader order");
            auto p=line.data()+line.rfind('\t')+1;
            const char* end=line.data()+line.size();
            v.begin=edge.size();
            if(*p=='-'){
                v.live=all;v.i=1;
            }else{
                while(p<end){
                    U a,b;
                    auto lo=std::from_chars((const char*)p,end,a);
                    require(lo.ec==std::errc{}&&lo.ptr<end&&*lo.ptr=='/',"first daughter");
                    auto hi=std::from_chars(lo.ptr+1,end,b);
                    require(hi.ec==std::errc{}&&a<i&&b<i&&(hi.ptr==end||*hi.ptr==','),"second daughter");
                    p=line.data()+(hi.ptr-line.data())+(hi.ptr!=end);
                    auto& x=node[a];auto& y=node[b];
                    U tag=0;
                    auto it=lookup.find(key(v.label,y.label));
                    if(it!=lookup.end()){
                        tag=it->second;
                        require(grants[tag].left==x.label,"complement mismatch");
                        grants[tag].positions.push_back(edge.size());
                    }
                    edge.push_back({a,b,tag});
                    auto& g=grants[tag];
                    if(g.active&selected)v.i+=x.i*y.i;
                    v.live|=g.active&x.live&y.live;
                    Bits test=all^v.demand;
                    ++sums[test].mark;
                    ++sums[test&g.active].active;
                    ++sums[g.active].products;
                    v.demand|=g.active&(x.declared|y.declared);
                    auto countChild=[&](const State& child){
                        Bits used=g.active&child.declared;
                        ++sums[used].terms;
                        if(child.declared&1)++sums[g.active].staticTerms;
                        ++sums[used&warm&~child.previous].rebuild;
                        if(tag){
                            auto added=used&warm&~g.old;
                            ++sums[added].fresh;
                            ++sums[added&child.previous&~v.previous].missing;
                        }
                    };
                    countChild(x);countChild(y);
                }
            }
            v.end=edge.size();
            // The previous rows have already passed this equality, so
            // this checks least fixed point by a topological induction.
            require(v.demand==v.declared,"wrong exact ancestor closure");
            require(!v.declared||(v.declared&1),"unsafe envelope");
            sums[v.declared].down+=v.end-v.begin;
            require(bool(v.live&selected)==(v.i>0),"inside support");
        }
        require(edge.size()==count,"chart extent");
        lookup.clear();
        node.back().o=1;node.back().outside=all;
        for(U i=n;i--;){
            auto& v=node[i];
            require(bool(v.outside&selected)==(v.o>0),"outside support");
            for(U k=v.begin;k<v.end;++k){
                auto [a,b,t]=edge[k];
                auto& x=node[a];auto& y=node[b];
                Bits active=grants[t].active;
                if(active&selected){
                    x.o+=v.o*y.i;
                    y.o+=v.o*x.i;
                }
                x.outside|=active&v.outside&y.live;
                y.outside|=active&v.outside&x.live;
            }
        }
        N paths=0;
        for(auto& v:node)paths+=v.i*v.o;
        require(paths==593*node.back().i,"d10 node mass");
    }

    void roleIndex(const string& output){
        std::ifstream file(output+"roles.tsv");
        string m;
        std::getline(file,m);
        U id,left,width,upper,k,p,sib,offset;
        std::unordered_map<Bits,vector<U>> placements;
        while(file>>id>>m>>left>>width>>upper>>k>>p>>sib>>offset){
            require(left==first.at(m)&&offset<width&&left+width<n&&node[left+width].label!=left&&
                    node[left+width-1].label==left,"span discrepancy");
            auto& v=node.at(p);
            auto [x,y,t]=edge.at(k);
            require(v.begin<=k&&k<v.end&&t==upper&&
                    ((x==sib&&y==left+offset)||(y==sib&&x==left+offset)),"bad upper placement");
            placements[key(upper,left)].push_back(k);
        }
        require(file.eof(),"bad upper index");
        for(auto& [key,items]:placements){
            auto expected=grants.at(key>>32).positions;
            std::sort(items.begin(),items.end());
            require(items==expected,"omitted upper term");
        }
    }

    static vector<N> numbers(const string& value){
        std::istringstream input(value);
        vector<N> r;
        string item;
        while(std::getline(input,item,','))r.emplace_back(item);
        return r;
    }
    void projection(const string& tmp){
        std::ifstream input(tmp+"vectors.tsv");
        U id;
        string m,i,o,l,u;
        Bits menus=0,occ=0,terms=0;
        while(input>>id>>m>>i>>o>>l>>u){
            ++menus;
            auto at=first.at(m);
            auto is=numbers(i),os=numbers(o);
            require(is.size()==os.size()&&!is.empty(),"basis width");
            for(U j=0;j<is.size();++j){
                auto& s=node.at(at+j);
                require(s.label==at&&s.i==is[j]&&s.o==os[j],"basis mismatch");
            }
            require(node.at(at+is.size()).label!=at,"truncated basis");
            for(bool lower:{false,true}){
                std::istringstream stream(lower?l:u);
                string piece;
                while(std::getline(stream,piece,'|')){
                    auto colon=piece.find(':');
                    U name=std::stoul(piece.substr(0,colon));
                    auto values=numbers(piece.substr(colon+1));
                    require(values.size()==is.size()&&!(grants.at(name).active&selected),"role width or ownership");
                    roles[name].push_back({at,lower,values,vector<N>(values.size())});
                    ++occ;
                }
            }
        }
        require(input.eof()&&menus>0,"bad projection");
        for(auto& [name,slots]:roles){
            for(U k:grants.at(name).positions){
                auto [a,b,t]=edge.at(k);
                auto it=std::upper_bound(node.begin(),node.end(),k,
                                         [](U index,const State& v){return index<v.end;});
                auto p=U(it-node.begin());
                require(it!=node.end()&&it->begin<=k&&t==name,"wrong incidence");
                for(auto& r:slots){
                    ++terms;
                    if(r.lower){
                        require(node[p].label==r.middle,"wrong lower");
                        r.computed.at(p-r.middle)+=node[a].i*node[b].i;
                    }else{
                        U x=a,y=b;
                        if(node[x].label!=r.middle)std::swap(x,y);
                        require(node[x].label==r.middle,"wrong upper");
                        r.computed.at(x-r.middle)+=node[p].o*node[y].i;
                    }
                }
            }
            for(auto& r:slots)require(r.computed==r.expected,"wrong reconstructed mass");
        }
        std::ofstream out(tmp+"projection.tsv");
        out<<"stage\tstates\tproducts\tmenus\tnames\troles\tterms\tcount\n";
        out<<jobs.at(choice).name<<'\t'<<n<<'\t'<<count<<'\t'<<menus<<'\t'<<roles.size()<<'\t'
           <<occ<<'\t'<<terms<<'\t'<<node.back().i<<'\n';
        require(bool(out.flush()),"projection ledger");
    }

    void report(const string& tmp){
        std::ofstream out(tmp+"closure.tsv");
        out<<"stage\tactive\tmark_reads\tactive_reads\tread_down\toutside\tenvelope\trestore_products\tnew_inputs"
             "\tnew_parents\tprior_positive\tnew_positive\tomitted_positive\tdropped_positive\n";
        for(U j=0;j<jobs.size();++j){
            auto& r=jobs[j];
            Bits bit=Bits(1)<<j,prev=r.parent?Bits(1)<<r.parent:0;
            Bill b;
            for(auto& [mask,value]:sums)if(mask&bit)b.add(value);
            Bits inherited=0,positive=0,revived=0,lost=0;
            if(prev)for(auto& v:node){
                if(v.declared&bit){
                    if(v.declared&prev)inherited+=bool(v.outside&prev);
                    else{
                        positive+=bool(v.outside&bit);
                        revived+=bool(v.outside&prev);
                    }
                }else if(v.declared&prev)lost+=bool(v.outside&prev);
            }
            out<<r.name;
            for(auto value:{b.products,b.mark,b.active,b.down,b.terms,b.staticTerms,b.rebuild,b.fresh,b.missing,
                            inherited,positive,revived,lost})out<<'\t'<<value;
            out<<'\n';
        }
        require(bool(out.flush()),"physical ledger");
    }
};
#include "b34_reply_extra.hpp"
}
int main(int argc,char** argv)try{
    require(argc==4,"SOURCE/ OUTPUT/ SCRATCH/");
    Proof p;
    p.requests(argv[3],argv[2]);
    p.inventory(argv[1],argv[3]);
    p.evaluate(argv[1]);
    p.roleIndex(argv[2]);
    p.projection(argv[3]);
    p.report(argv[3]);
    continuation(p,argv[3]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
