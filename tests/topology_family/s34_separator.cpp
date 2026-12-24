// S34 standalone optional-separator index. A requested physical edge or
// whole rule restricts the original optimum family before count and rank.
#include "s34_separator_query.hpp"

static int tag(int state,int a,int b) { return state+8*a+64*b; }
static int role(int s) { return s%8; }
static int half(int s,int c) { return (s>>(3+3*c))&7; }
static bool feasiblePair(int domain,int outside,int x,int y) {
    return (x|y)==domain && (pure(x) || pure(y|outside)) && (pure(y) || pure(x|outside));
}
using Key=std::array<int,4>;
using Selection=std::pair<int,Z>;

struct Arm {
    int slot,state;
    bool either=false;
    bool operator==(Arm const &) const=default;
};
#include "s34_separator_prefix.hpp"
enum Compression { INDIVIDUAL, GROUPED, PREFIX };
using Signature=std::tuple<Kind,int,int>;
struct Row {
    Kind kind;
    Key key;
    std::vector<Arm> loose;
    int jump;
    Z end;
};
struct Cell {
    Z count=0,adj=0;
    std::vector<Row> rows;
};
struct Bag {
    Z mask;
    int parent=-1,copies=0;
    int domain=0,external=0;
    Gate gate;
    std::array<V,2> tips;
    std::vector<int> child,bulk,loose;
    std::map<int,Cell> table;
    std::map<Signature,Polynomial> products;
    bool different=false;
    Signature which(int slot,Row const &r) const {
        return {r.kind,color(role(slot)),(r.kind==JUMP && r.key[2])?r.jump:0};
    }
    Z shown;
    Z cost(int s) const {
        auto it=table.find(s);
        if (it==table.end()) return 0;
        return it->second.count;
    }
    Z price(Arm a) const {
        Z x=cost(a.state);
        if (a.either) x+=cost(BOTH);
        return x;
    }
    bool canJump(int d) const {
        for (auto const &[s,c]:table) if (role(s)==Q0+d && c.count) return true;
        return false;
    }
};
static Arm regular(Kind k,int d,int j,int label,int jump) {
    if (!j) return {0,tag(HIDDEN,label,label)};
    if (j==1) return {1,d,k!=PIVOT};
    if (j==2) return {2,k==JUMP?jump:BOTH};
    return {3,1-d,true};
}
struct Tally {
    std::array<Counts,3> list{};
    int continuation=-1;
    void add(Kind k,int d,Arm a,Bag const &child,int index,int count=1) {
        if (!count) return;
        if (!a.slot) {
            for (int c:{0,1}) list[c].add(half(a.state,c),false,false,count);
        } else if (a.slot==1) list[d].add(child.domain,false,false,count);
        else if (a.slot==3) list[1-d].add(child.domain,false,false,count);
        else if (k==JUMP) {
            check(continuation<0 && count==1,"multiple continuation");
            continuation=index;
        } else if (k==MOVE) list[2].add(child.domain,false,false,count);
        else list[d].add(child.domain,true,false,count);
    }
    int exterior(int c,int outside) const {
        return outside | list[(c+1)%3].labels | list[(c+2)%3].labels;
    }
};
using Groups=std::array<Units,3>;

// Both the arithmetic pass and the named decoder use these rectangles. A
// lower pivot must not have a direct parent unit on both signal-side roots.
struct Block {
    std::array<Layout,2> side;
    Z mass;
    Block(Junction &j,Tally const &t,int outside,int d,int left,int right):
        side{Layout(j,t.list[0],t.exterior(0,outside),d?right:left),
             Layout(j,t.list[1],t.exterior(1,outside),d?left:right)},
        mass(side[0].mass*side[1].mass) {}
};
struct Resolution {
    Block first,second;
    Layout transfer;
    Z ways;
    Resolution(Junction &j,Tally const &t,int outside,int s,Kind k):
        first(j,t,outside,color(s),down(s)&&k==PIVOT?-1:0,0),
        second(j,t,outside,color(s),down(s)&&k==PIVOT?1:0,down(s)&&k==PIVOT?-1:0),
        transfer(j,t.list[2],t.exterior(2,outside),0) {
        if (k!=PIVOT || !down(s)) second.mass=0;
        if (k!=MOVE) transfer.mass=1;
        ways=(first.mass+second.mass)*transfer.mass;
    }
    Pair solve(Junction &j,Groups const &groups,Name *tree,Physical const *p,Z &code) const {
        check(ways>0,"empty local choice");
        Z g,x,y;
        if (!p) g=pop(code,transfer.mass);
        if (!groups[2].empty()) transfer.resolve(j,groups[2],tree,p,g);
        auto const *cell=&first;
        if (p) {
            if (!first.mass) cell=&second;
            else if (second.mass) {
                for (int d:{0,1}) if (groups[d][0].above && first.side[d].sign<0) {
                    Z whole=0;
                    for (auto const &u:groups[d]) whole|=u.mask;
                    auto b=p->split(whole);
                    if (b[0]==groups[d][0].mask || b[1]==groups[d][0].mask) cell=&second;
                }
            }
        } else {
            if (code>=first.mass) { code-=first.mass; cell=&second; }
            y=pop(code,cell->side[1].mass);
            x=code;
        }
        check(cell->mass>0,"pivot tie");
        Pair result{cell->side[0].resolve(j,groups[0],tree,p,x),
                    cell->side[1].resolve(j,groups[1],tree,p,y)};
        if (p) {
            code=combine(x,cell->side[1].mass,y);
            if (cell==&second) code+=first.mass;
            code=combine(code,transfer.mass,g);
        }
        return result;
    }
};

struct Index {
    int n,score=0,largestGroup=0;
    Z signal,total;
    Junction junction;
    Query filter;
    L cap,attempts=0,ranges=0,stored=0,cells=0,adds=0,limbs=0;
    std::vector<Bag> bags;
    Index(Instance const &in,Lock const &lock,L limit,Z const &a,Z const &b,Compression group):
        n(int(in.rows.size())-1),junction(n),filter(n,a,b),cap(limit) {
        parse(in,lock);
        for (int i=int(bags.size())-1;i>=0;--i) {
            cluster(bags[i],group);
            compile(i);
        }
        auto &root=bags[0];
        total=root.cost(O0)+root.cost(BOTH);
        root.table[O0].adj=root.table[BOTH].adj=1;
        for (auto &v:bags) support(v);
    }

    void parse(Instance const &in,Lock const &lock) {
        check(n>=2 && n<=2048,"tip limit");
        int width=int(in.rows.front().size());
        check(width>0 && width<=4096 && in.signal>=0 && in.signal<width,"site limit or signal absent");
        for (auto const &r:in.rows)
            check(int(r.size())==width && r.find_first_not_of("ACGT")==std::string::npos,"incomplete DNA");
        std::map<Z,int,std::greater<Z>> marks;
        for (int j=0;j<width;++j) {
            Z mask=0;
            std::map<char,int> counts;
            char a=in.rows[0][j];
            for (int i=0;i<=n;++i) {
                char b=in.rows[i][j];
                ++counts[b];
                if (b!=a) mpz_setbit(mask.get_mpz_t(),i-1);
            }
            int multi=0;
            for (auto [x,k]:counts) multi+=k>=2;
            if (j!=in.signal && multi<=1) { score+=int(counts.size())-1; continue; }
            check(counts.size()==2,"nonbinary active column");
            if (j==in.signal) signal=mask;
            else { ++marks[mask]; ++score; }
        }
        for (auto const &[mask,x]:lock.marker)
            check(marks.contains(mask) && !lock.all && (x==1 || x==-1),"unrecognized marker constraint");
        bags.resize(1+marks.size());
        bags[0].mask=bit(n)-1;
        int i=0;
        for (auto const &[m,r]:marks) {
            Bag &v=bags[++i];
            v.mask=m;
            v.copies=r;
            int request=lock.all<0 && r>1 ? 0 : lock.all;
            if (lock.marker.contains(m)) request=lock.marker.at(m);
            v.gate={request>=0,r==1 && request<=0};
            for (int p=0;p<i;++p) if ((m&bags[p].mask)!=0) {
                check(covers(bags[p].mask,m),"crossing markers");
                v.parent=p;
            }
            check(v.parent>=0,"missing root");
            bags[v.parent].child.push_back(i);
        }
        for (auto &v:bags) {
            Z local=v.mask;
            for (int child:v.child) local^=bags[child].mask;
            while (local) {
                int pos=first(local);
                v.tips[mpz_tstbit(signal.get_mpz_t(),pos)].push_back(bit(pos));
                mpz_clrbit(local.get_mpz_t(),pos);
            }
            check(!v.tips[0].empty() && !v.tips[1].empty(),"missing bag color");
            v.domain=filter.labels(v.mask);
            v.external=filter.labels(junction.U^v.mask);
            v.gate.show &= pure(v.domain) || pure(v.external);
        }
        score+=int(bags.size());
    }

    // One exchangeable class is enough for the exceptional-arm regression.
    // Equal masses alone do not suffice: the query labels must agree too.
    void cluster(Bag &v,Compression mode) {
        if (mode!=INDIVIDUAL && v.child.size()>=2) {
            using Type=std::pair<int,std::vector<Selection>>;
            std::map<Type,std::vector<int>> groups;
            std::map<int,std::vector<int>> pureParts;
            for (int i:v.child) {
                auto const &son=bags[i];
                if (!pure(son.domain)) continue;
                pureParts[son.domain].push_back(i);
                Type key{son.domain,{}};
                for (auto const &[s,c]:son.table) if (c.count) key.second.emplace_back(s,c.count);
                groups[key].push_back(i);
            }
            for (auto const &[key,group]:groups)
                if (group.size()>v.bulk.size() && group.size()>=2) v.bulk=group;
            std::vector<int> best;
            for (auto const &[label,group]:pureParts) if (group.size()>best.size()) best=group;
            if (best.size()>=2 && (mode==PREFIX || best.size()>v.bulk.size()+3)) {
                v.bulk=std::move(best);
                v.different=true;
            }
        }
        std::set_difference(v.child.begin(),v.child.end(),v.bulk.begin(),v.bulk.end(),
                            std::back_inserter(v.loose));
        largestGroup=std::max(largestGroup,int(v.bulk.size()));
    }
    Tally start(Bag const &v,int slot,Kind k) const {
        int s=role(slot),d=color(s);
        Tally t;
        for (int c:{0,1}) for (auto const &x:v.tips[c]) t.list[c].add(filter.labels(x));
        if (s==BOTH) t.list[2].add(v.external);
        if (s<=O1) t.list[d].add(v.external,k==PIVOT);
        if (down(s)) for (int c:{0,1}) t.list[c].add(half(slot,c),false,true);
        return t;
    }
    int exterior(Bag const &v,Kind k,Tally const &t) const {
        if (k==OFF) return v.external;
        if (k==JUMP) return bags[t.continuation].domain;
        return 0;
    }
    std::vector<Arm> choices(Bag const &son,int d,Kind k) const {
        std::vector<Arm> result;
        for (auto const &[s,c]:son.table) if (role(s)==HIDDEN && c.count) result.push_back({0,s});
        for (int j:{1,2,3}) {
            if (j==2 && k==OFF) continue;
            auto a=regular(k,d,j,0,Q0+d);
            if ((k==JUMP && j==2) ? son.canJump(d) : son.price(a)!=0) result.push_back(a);
        }
        return result;
    }
    Z permutations(int n,Key key) const {
        Z p=junction.even[n];
        for (int c:key) if (c) p/=junction.even[c];
        return p;
    }
    void layer(Bag &v,int slot,Kind k) {
        int s=role(slot),d=color(s),m=int(v.bulk.size());
        std::vector<std::vector<Arm>> menus;
        bool canContinue=false;
        for (int i:v.loose) {
            auto a=choices(bags[i],d,k);
            if (a.empty()) return;
            if (k==JUMP && bags[i].canJump(d)) canContinue=true;
            menus.push_back(std::move(a));
        }
        std::array<V,4> powers;
        std::set<int> destinations;
        if (v.different) {
            if (k!=JUMP || canContinue) destinations.insert(0);
            if (k==JUMP) for (int i:v.bulk) for (auto const &[tag,c]:bags[i].table)
                if (role(tag)==Q0+d && c.count) destinations.insert(tag);
            for (int target:destinations) {
                auto [it,created]=v.products.try_emplace({k,d,target});
                if (!created) continue;
                auto &poly=it->second;
                for (int id:v.bulk) {
                    auto const &child=bags[id];
                    std::array<Z,4> row{};
                    for (int j=0;j<4;++j) {
                        if (j==2 && (k==OFF || (k==JUMP && !target))) continue;
                        row[j]=child.price(regular(k,d,j,child.domain,target));
                    }
                    poly.weights.push_back(row);
                }
                poly.compile(k==JUMP,cap,cells,adds);
            }
            if (destinations.empty()) return;
            canContinue=true;
        } else if (m) {
            auto const &son=bags[v.bulk[0]];
            canContinue|=son.canJump(d);
            for (int j=0;j<4;++j) {
                if (j==2 && k==OFF) continue;
                Z w;
                if (j==2 && k==JUMP) w=son.canJump(d)?1:0;
                else w=son.price(regular(k,d,j,son.domain,0));
                if (!w) continue;
                auto &p=powers[j];
                p.push_back(1);
                for (int i=0;i<m;++i) p.push_back(p.back()*w);
            }
        }
        if (k==JUMP && !canContinue) return;
        std::vector<Arm> selected;
        auto finish=[&](Tally const &t,Z const &price,Key key,int target=0) {
            check(++attempts<=16*cap,"product limit");
            int state=slot,jump=0;
            Z w=price;
            if (k==OFF) state=tag(HIDDEN,t.list[0].labels,t.list[1].labels);
            if (k==JUMP) {
                if (t.continuation<0) return;
                jump=tag(Q0+d,t.list[0].labels,t.list[1].labels);
                if (target) {
                    if (target!=jump) return;
                } else w*=bags[t.continuation].cost(jump);
                if (!w) return;
            }
            Resolution plan(junction,t,exterior(v,k,t),s,k);
            if (!plan.ways) return;
            w*=plan.ways;
            if (m && !v.different) w*=permutations(m,key);
            check(++ranges<=cap,"range limit");
            stored+=selected.size();
            check(stored<=8*cap,"loose arm limit");
            Cell &cell=v.table[state];
            cell.count+=w;
            limbs+=mpz_size(cell.count.get_mpz_t());
            check(limbs<=(L(512)<<20)/sizeof(mp_limb_t),"endpoint size limit");
            cell.rows.push_back({k,key,selected,jump,cell.count});
        };
        // Choose occupancy counts of the repeated class. In the JUMP layer
        // exactly one contribution, ordinary or repeated, continues downward.
        auto bulk=[&](auto &self,int j,int left,Tally const &t,Z const &price,Key key)->void {
            if (j==4) {
                if (!left) finish(t,price,key);
                return;
            }
            int low=j==3?left:0,high=powers[j].empty()?0:left;
            if (k==JUMP && j==2) {
                low=t.continuation<0;
                high=std::min(high,low);
            }
            for (int count=low;count<=high;++count) {
                key[j]=count;
                if (!count) self(self,j+1,left,t,price,key);
                else {
                    Tally z=t;
                    int child=v.bulk[0];
                    auto const &son=bags[child];
                    z.add(k,d,regular(k,d,j,son.domain,Q0+d),son,child,count);
                    self(self,j+1,left-count,z,price*powers[j][count],key);
                }
            }
        };
        auto individual=[&](auto &self,int i,Tally const &t,Z const &price)->void {
            if (i==int(v.loose.size())) {
                if (v.different) {
                    for (int target:destinations) {
                        if (k==JUMP && bool(target)!=(t.continuation<0)) continue;
                        auto const &poly=v.products.at({k,d,target});
                        for (auto const &[key,b]:poly.prefix.back()) {
                            if (k==JUMP && key[2]!=int(bool(target))) continue;
                            Tally z=t;
                            int id=v.bulk[0];
                            auto const &son=bags[id];
                            for (int j=0;j<4;++j) if (key[j])
                                z.add(k,d,regular(k,d,j,son.domain,target),son,id,key[j]);
                            finish(z,price*b,key,target);
                        }
                    }
                } else if (m) bulk(bulk,0,m,t,price,{});
                else finish(t,price,{});
                return;
            }
            int child=v.loose[i];
            auto const &son=bags[child];
            for (auto a:menus[i]) {
                bool proceed=k==JUMP && a.slot==2;
                if (proceed && t.continuation>=0) continue;
                Tally z=t;
                z.add(k,d,a,son,child);
                selected.push_back(a);
                self(self,i+1,z,proceed?price:Z(price*son.price(a)));
                selected.pop_back();
            }
        };
        individual(individual,0,start(v,slot,k),Z(1));
    }
    void compile(int id) {
        Bag &v=bags[id];
        if (v.gate.show) {
            for (int s:{O0,O1}) if (id || s==O0) {
                layer(v,s,PIVOT);
                layer(v,s,JUMP);
            }
            layer(v,BOTH,MOVE);
        }
        if (id && v.gate.hide) {
            layer(v,HIDDEN,OFF);
            for (int a=1;a<=filter.full;++a) for (int b=1;b<=filter.full;++b)
                if (feasiblePair(v.external,v.domain,a,b)) for (int s:{Q0,Q1}) {
                    layer(v,tag(s,a,b),PIVOT);
                    layer(v,tag(s,a,b),JUMP);
                }
        }
    }

    void support(Bag &v) {
        Z all=0;
        std::map<int,Z> share;
        for (auto &[slot,cell]:v.table) {
            if (!cell.adj) continue;
            Z use=cell.count*cell.adj;
            all+=use;
            if (role(slot)<=BOTH) v.shown+=use;
            Z prev=0;
            for (auto const &r:cell.rows) {
                Z w=cell.adj*(r.end-prev);
                prev=r.end;
                int m=int(v.bulk.size());
                auto scatter=[&](Arm arm,int i,int count) {
                    auto &son=bags[i];
                    if (r.kind==JUMP && arm.slot==2) arm.state=r.jump;
                    Z num=w*(count?count:1),den=son.price(arm)*(count?m:1);
                    check(den>0 && num%den==0,"fractional outside");
                    Z derivative=num/den;
                    auto send=[&](int state) {
                        if (son.cost(state)) {
                            if (count) share[state]+=derivative;
                            else son.table.at(state).adj+=derivative;
                        }
                    };
                    send(arm.state);
                    if (arm.either) send(BOTH);
                };
                if (v.different) {
                    auto &poly=v.products.at(v.which(slot,r));
                    Z const &coefficient=poly.prefix.back().at(r.key);
                    check(w%coefficient==0,"fractional prefix");
                    poly.adj[r.key]+=w/coefficient;
                } else for (int j=0;j<4;++j) if (r.key[j]) {
                    int i=v.bulk[0];
                    scatter(regular(r.kind,color(role(slot)),j,bags[i].domain,r.jump),i,r.key[j]);
                }
                for (int i=0;i<int(v.loose.size());++i) scatter(r.loose[i],v.loose[i],0);
            }
        }
        for (auto &[key,poly]:v.products) {
            auto [k,d,target]=key;
            poly.reverse([&](int i,int j,Z const &derivative) {
                auto &son=bags[v.bulk[i]];
                Arm a=regular(k,d,j,son.domain,target);
                if (son.cost(a.state)) son.table.at(a.state).adj+=derivative;
                if (a.either && son.cost(BOTH)) son.table.at(BOTH).adj+=derivative;
            });
        }
        check(all==total,"incomplete outside cover");
        for (int i:v.bulk) for (auto const &[state,dx]:share) bags[i].table.at(state).adj+=dx;
    }

    int child(Bag const &v,int i) const {
        return i<int(v.bulk.size())?v.bulk[i]:v.loose[i-v.bulk.size()];
    }
    std::vector<Arm> unfold(Bag const &v,int slot,Row const &row,Z &ordinal,V &digits) const {
        std::vector<Arm> arms;
        Key left=row.key;
        int nleft=int(v.bulk.size()),d=color(role(slot));
        Z ways=1,q=0;
        if (v.different) {
            std::vector<int> assignment(nleft);
            v.products.at(v.which(slot,row)).decode(left,ordinal,assignment,digits);
            for (int i=0;i<nleft;++i)
                arms.push_back(regular(row.kind,d,assignment[i],bags[v.bulk[i]].domain,row.jump));
        } else {
            ways=permutations(nleft,left);
            q=pop(ordinal,ways);
        }
        if (!v.different) for (int id:v.bulk) {
            int j=0;
            for (;j<4;++j) if (left[j]) {
                Z w=ways*left[j]/nleft;
                if (q<w) { ways=w; --nleft; --left[j]; break; }
                q-=w;
            }
            check(j!=4,"missing permutation");
            arms.push_back(regular(row.kind,d,j,bags[id].domain,row.jump));
        }
        check(!q,"permutation remainder");
        for (auto a:row.loose) {
            if (row.kind==JUMP && a.slot==2) a.state=row.jump;
            arms.push_back(a);
        }
        return arms;
    }
    Z fold(Key key,int nleft,std::vector<Arm> const &arms) const {
        Z ways=permutations(nleft,key),number=0;
        for (auto const &a:arms) {
            if (!nleft) break;
            for (int j=0;j<a.slot;++j) number+=ways*key[j]/nleft;
            ways=ways*key[a.slot]/nleft;
            --key[a.slot];
            --nleft;
        }
        check(ways==1,"permutation underflow");
        return number;
    }
    Tally shape(Bag const &v,int slot,Kind k,std::vector<Arm> const &arms) const {
        Tally t=start(v,slot,k);
        for (int i=0;i<int(arms.size());++i) {
            int id=child(v,i);
            t.add(k,color(role(slot)),arms[i],bags[id],id);
        }
        return t;
    }
    Units named(V const &x) const {
        Units result;
        for (auto const &z:x) result.push_back({z,filter.labels(z)});
        return result;
    }
    Groups begin(Bag const &v,int slot,Kind k,Pair const &above) const {
        int s=role(slot),d=color(s);
        Groups g{named(v.tips[0]),named(v.tips[1]),{}};
        if (s<=BOTH) g[s==BOTH?2:d].push_back({junction.U^v.mask,v.external,k==PIVOT});
        if (down(s)) for (int c:{0,1}) {
            check(filter.labels(above[c])==half(slot,c),"exterior label mismatch");
            g[c].insert(g[c].begin(),Unit{above[c],half(slot,c),false,true});
        }
        return g;
    }
    void attach(Groups &g,int d,Kind k,Arm a,Bag const &v,Pair const &pair) const {
        if (a.slot==0) {
            for (int c:{0,1}) {
                check(filter.labels(pair[c])==half(a.state,c),"interior label mismatch");
                g[c].push_back({pair[c],half(a.state,c)});
            }
        } else if (a.slot!=2 || k!=JUMP) {
            int side=(a.slot==2 && k==MOVE)?2:a.slot==3?1-d:d;
            g[side].push_back({v.mask,v.domain,a.slot==2 && k==PIVOT});
        }
    }

    Pair expand(int id,int slot,Z r,Pair const &above,Name &tree) {
        auto const &v=bags[id];
        int s=role(slot),d=color(s);
        auto const &cell=v.table.at(slot);
        check(r>=0 && r<cell.count,"ordinal overflow");
        if (s<=BOTH) junction.emit(tree,v.mask);
        auto loc=std::upper_bound(cell.rows.begin(),cell.rows.end(),r,[](Z const &a,Row const &b){return a<b.end;});
        if (loc!=cell.rows.begin()) r-=std::prev(loc)->end;
        Kind k=loc->kind;
        V digits(v.child.size());
        auto arms=unfold(v,slot,*loc,r,digits);
        Tally t=shape(v,slot,k,arms);
        Resolution plan(junction,t,exterior(v,k,t),s,k);
        Z here=pop(r,plan.ways);
        Groups groups=begin(v,slot,k,above);
        int low=v.different?int(v.bulk.size()):0;
        for (int i=int(arms.size())-1;i>=low;--i) digits[i]=pop(r,bags[child(v,i)].price(arms[i]));
        check(!r,"production overflow");
        Z deferred=0;
        for (int i=0;i<int(arms.size());++i) {
            int j=child(v,i);
            int next=arms[i].state;
            if (arms[i].either && digits[i]>=bags[j].cost(next)) {
                digits[i]-=bags[j].cost(next);
                next=BOTH;
            }
            if (down(role(next))) deferred=digits[i];
            else {
                Pair roots=expand(j,next,digits[i],{},tree);
                attach(groups,d,k,arms[i],bags[j],roots);
            }
        }
        Pair result=plan.solve(junction,groups,&tree,nullptr,here);
        if (k==JUMP) return expand(t.continuation,loc->jump,deferred,result,tree);
        return result;
    }
    Name unrank(Z r) {
        check(r>=0 && r<total,"index out of range");
        Name tree;
        Z first=bags.front().cost(O0);
        if (r<first) expand(0,O0,r,{},tree);
        else expand(0,BOTH,r-first,{},tree);
        check(int(tree.size())==n-1 && filter.fits(tree),"tree failed condition");
        return tree;
    }

    struct Component {
        int top,pivot;
        std::vector<int> members;
        std::map<int,Selection> ports;
        Pair tips{},side{};
    };
    void collect(Component &c,int i,Physical const &p) {
        c.members.push_back(i);
        for (int d:{0,1}) for (auto const &x:bags[i].tips[d]) c.tips[d]|=x;
        for (int j:bags[i].child) {
            if (p.edge(bags[j].mask)) c.ports.emplace(j,read(j,p));
            else {
                check(bags[j].gate.hide,"missing mandatory marker");
                collect(c,j,p);
            }
        }
    }
    Selection read(int top,Physical const &p) {
        Component c{};
        c.top=c.pivot=top;
        collect(c,top,p);
        Z entry=junction.U^bags[top].mask;
        Pair lo{},hi{};
        auto inspect=[&](Z const &a) {
            if (!covers(a,c.tips[0]) || (a&c.tips[1])!=0) return;
            for (auto const &[id,child]:c.ports) if (child.first!=BOTH) {
                if (covers(a,bags[id].mask)!=(child.first==O0)) return;
            }
            int j=covers(a,entry)?0:1;
            if (!lo[j] || a<lo[j]) lo[j]=a;
            if (!hi[j] || a>hi[j]) hi[j]=a;
        };
        if (size(c.tips[0])==1) inspect(c.tips[0]);
        for (auto const &[mask,x]:p.branch) inspect(mask);
        check(lo[0] || lo[1],"no legal signal change");
        int s=lo[0] ? (lo[1]?BOTH:O0) : O1;
        if (s==BOTH) {
            c.side={hi[1],junction.U^lo[0]};
            check(p.edge(lo[0]^hi[1]),"no transfer unit");
        } else {
            c.side[0]=s==O0?lo[0]:hi[1];
            c.side[1]=junction.U^c.side[0];
            // If either outward child half is not an edge, every pivot is
            // inside that child. Taking the deepest forced turn prefers
            // the pivot nearest the entry when two adjacent pivots tie.
            for (int i:c.members) if (i!=top) {
                Z m=bags[i].mask;
                if (!p.edge(c.side[0]&m) || !p.edge(c.side[1]&m)) {
                    check(covers(bags[c.pivot].mask,m),"inconsistent pivots");
                    c.pivot=i;
                }
            }
        }
        return {s,readPart(c,top,s,p)};
    }
    Z readPart(Component const &c,int id,int slot,Physical const &p) {
        auto const &v=bags[id];
        int s=role(slot),d=color(s);
        Kind k=s==HIDDEN?OFF:s==BOTH?MOVE:id==c.pivot?PIVOT:JUMP;
        check(v.cost(slot)>0,"no state at boundary");
        auto const &cell=v.table.at(slot);
        Z ext=junction.U^v.mask;
        Groups group=begin(v,slot,k,{c.side[0]&ext,c.side[1]&ext});
        std::vector<Arm> arms,loose;
        V bulkDigits;
        Key key{};
        Z r=0;
        int jump=0;
        for (int i=0;i<int(v.child.size());++i) {
            int j=child(v,i);
            Bag const &son=bags[j];
            Z m=son.mask;
            Pair pair{c.side[0]&m,c.side[1]&m};
            Selection selected;
            Arm a;
            if (c.ports.contains(j)) {
                selected=c.ports.at(j);
                int side=covers(c.side[0],m)?0:covers(c.side[1],m)?1:2;
                int category=side==2 || (side==d && selected.first==BOTH && k==PIVOT)?2:side==d?1:3;
                a=regular(k,d,category,son.domain,0);
                check(selected.first==a.state || (a.either && selected.first==BOTH),"conflicting port");
            } else {
                if (covers(m,bags[c.pivot].mask)) {
                    Z entry=junction.U^m;
                    jump=tag(Q0+d,filter.labels(c.side[0]&entry),filter.labels(c.side[1]&entry));
                    a={2,jump};
                } else a={0,tag(HIDDEN,filter.labels(pair[0]),filter.labels(pair[1]))};
                selected={a.state,readPart(c,j,a.state,p)};
            }
            Z digit=selected.second;
            if (a.either && selected.first==BOTH) digit+=son.cost(a.state);
            if (v.different && i<int(v.bulk.size())) bulkDigits.push_back(digit);
            else r=combine(r,son.price(a),digit);
            attach(group,d,k,a,son,pair);
            arms.push_back(a);
            if (i<int(v.bulk.size())) ++key[a.slot];
            else {
                if (k==JUMP && a.slot==2) a.state=Q0+d;
                loose.push_back(a);
            }
        }
        auto loc=std::find_if(cell.rows.begin(),cell.rows.end(),[&](Row const &w) {
            return w.kind==k && w.key==key && w.loose==loose && w.jump==jump;
        });
        check(loc!=cell.rows.end(),"not an allowed term");
        Tally t=shape(v,slot,k,arms);
        Resolution plan(junction,t,exterior(v,k,t),s,k);
        Z here;
        plan.solve(junction,group,nullptr,&p,here);
        r=combine(r,plan.ways,here);
        int bulk=int(v.bulk.size());
        if (v.different) r=v.products.at(v.which(slot,*loc)).encode(r,arms,bulkDigits);
        else r=combine(r,permutations(bulk,key),fold(key,bulk,arms));
        if (loc!=cell.rows.begin()) r+=std::prev(loc)->end;
        check(r<loc->end,"rank exceeds interval");
        return r;
    }
    Z rank(Name const &tree) {
        Physical p(n,tree);
        check(filter.fits(tree),"condition absent");
        auto [s,r]=read(0,p);
        check(s==O0 || s==BOTH,"UA color prohibited");
        if (s==BOTH) r+=bags.front().cost(O0);
        check(unrank(r)==tree,"rank is not a family member");
        return r;
    }
};

static void batch(std::string const &path,Instance const &in,Lock const &lock,L cap,Compression grouped,bool probe) {
    std::ifstream input(path);
    check(bool(input),"missing query file");
    std::string line,x,y,surplus;
    while (std::getline(input,line)) {
        std::istringstream row(line);
        check((row>>x>>y) && !(row>>surplus),"expected two query masks");
        Z a=mask(x),b=mask(y);
        check(a>0,"empty clade");
        Index index(in,lock,cap,a,b,grouped);
        Name tree;
        if (probe && index.total) {
            Z r=index.total/2;
            tree=index.unrank(r);
            check(index.rank(tree)==r,"batch inverse");
        }
        std::cout<<x<<'\t'<<y<<'\t'<<index.score<<'\t'<<index.total
                 <<'\t'<<index.attempts<<'\t'<<index.ranges<<'\t'<<index.largestGroup<<'\t';
        if (!tree.empty()) print(tree);
        else std::cout<<'-';
        std::cout<<'\n';
    }
}

int main(int argc,char **argv) {
    try {
        check(argc>=2,"need alignment file");
        auto in=readRows(argv[1]);
        Lock lock;
        L cap=1500000;
        Compression grouped=GROUPED;
        bool sample=false,concise=false;
        int all=0;
        V queries;
        std::vector<Name> inspect;
        std::string queue;
        Z a=0,b=0;
        for (int i=2;i<argc;++i) {
            std::string op=argv[i];
            if (op=="--ungrouped" || op=="--prefix") {
                check(grouped==GROUPED,"duplicate compression");
                grouped=op=="--prefix"?PREFIX:INDIVIDUAL;
                continue;
            }
            if (op=="--sample") { sample=true; continue; }
            if (op=="--concise") { concise=true; continue; }
            if (op=="--separated" || op=="--hidden") {
                check(!lock.all,"duplicate setting");
                lock.all=op=="--separated"?1:-1;
                continue;
            }
            check(++i<argc,"missing option value");
            std::string arg=argv[i];
            if (op=="--tree" || op=="--all" || op=="--cap")
                check(!arg.empty() && arg.find_first_not_of("0123456789")==std::string::npos,"bad integer");
            if (op=="--present" || op=="--absent") {
                check(lock.marker.emplace(mask(arg),op=="--present"?1:-1).second,"duplicate marker");
            } else if (op=="--clade" || op=="--rule") {
                check(!a,"one query per index");
                auto k=arg.find(',');
                if (op=="--rule") {
                    check(k!=std::string::npos,"expected two masks");
                    b=mask(arg.substr(k+1));
                    check(b>0,"empty daughter");
                } else check(k==std::string::npos,"expected one mask");
                a=mask(arg.substr(0,k));
                check(a>0,"empty clade");
            } else if (op=="--batch") {
                check(queue.empty() && !arg.empty(),"bad queue");
                queue=arg;
            } else if (op=="--cap") {
                cap=std::stoull(arg);
                check(cap>=1 && cap<=1500000,"invalid cell limit");
            } else if (op=="--tree") queries.emplace_back(arg,10);
            else if (op=="--rank") inspect.push_back(parseName(arg));
            else if (op=="--all") {
                all=std::stoi(arg);
                check(all>0,"invalid enumeration cap");
            } else throw std::runtime_error("unknown option");
        }
        if (!queue.empty()) {
            check(!a && !all && queries.empty() && inspect.empty(),"conflicting batch request");
            batch(queue,in,lock,cap,grouped,sample);
            return 0;
        }
        Index index(in,lock,cap,a,b,grouped);
        check(!all || index.total<=all,"enumeration limit");
        if (sample && index.total) {
            std::set<Z> wanted{0,Z(index.total/2),Z(index.total-1)};
            queries.insert(queries.end(),wanted.begin(),wanted.end());
        }
        std::vector<std::pair<Z,Name>> answers;
        for (auto const &tree:inspect) answers.emplace_back(index.rank(tree),tree);
        for (auto const &r:queries) {
            auto tree=index.unrank(r);
            check(index.rank(tree)==r,"rank round trip");
            answers.emplace_back(r,std::move(tree));
        }
        std::cout<<"summary\t"<<index.score<<'\t'<<index.total<<'\t'<<index.bags.size()
                 <<'\t'<<index.attempts<<'\t'<<index.ranges<<'\t'<<index.stored<<'\t'<<index.largestGroup
                 <<'\t'<<index.cells<<'\t'<<index.adds<<'\n';
        if (!concise) for (auto const &v:index.bags) if (v.parent>=0)
            std::cout<<"support\t"<<v.mask.get_str(16)<<'\t'<<v.copies<<'\t'<<v.shown<<'\t'<<index.total-v.shown<<'\n';
        auto output=[&](Z const &r,Name const &tree) {
            std::cout<<"tree\t"<<r<<'\t';
            print(tree);
            std::cout<<'\n';
        };
        for (auto const &[r,tree]:answers) output(r,tree);
        if (all) for (int i=0;i<index.total;++i) output(i,index.unrank(i));
    } catch (std::exception const &e) {
        std::cerr<<"rejected: "<<e.what()<<'\n';
        return 2;
    }
}
