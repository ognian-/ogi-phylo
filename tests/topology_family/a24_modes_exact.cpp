// Exact sparse +1 four-way joins and a separate stronger-debit screen.
#include "a24_modes.hpp"
#include <functional>

struct Oracle {
    const Input &in;
    const int n;
    Gap tests=0,steps=0,extensions=0;
    explicit Oracle(const Input &x):in(x),n(in.n) {}
    template<size_t N> bool joined(std::array<int,N> q) {
        ++tests;
        std::sort(q.begin(),q.end(),[&](int a,int b) {
            return std::pair{in.size(a),a}<std::pair{in.size(b),b};
        });
        int chosen[N];
        auto dfs = [&](auto &self,size_t depth)->bool {
            for (int x : in.events[q[depth]].choices) {
                ++steps;
                size_t d=0;
                while (d<depth && !in.bad(chosen[d],x)) ++d;
                if (d!=depth) continue;
                if (depth+1==N) return true;
                chosen[depth]=x;
                if (self(self,depth+1)) return true;
            }
            return false;
        };
        return dfs(dfs,0);
    }
    void sparse(){
        Graph graph(in);
        Gap rank=0;
        graph.scan([&](Quad q,Gap deficit,bool star){
            auto before=steps;
            bool absent=star || !joined(q);
            auto work=steps-before;
            std::cout << rank++ << ' ' << work << ' ' << absent << '\n';
            if (!absent) return;
            for (int omit:q){
                std::array<int,3> t{};
                int at=0;
                for (int x:q) if (x!=omit) t[at++]=x;
                if (!joined(t)) throw std::invalid_argument("missing triple premise");
            }
            if (deficit<=0) throw std::invalid_argument("not violated");
        });
        std::cerr << tests << ' ' << steps << '\n';
    }
    void stronger(){
        // All three-element subfamilies must fail for a debit of two.
        // On the complete-triple input their lightest triple already
        // costs at least one. All four gaps must be strictly below one.
        auto gap=[&](int i){return in.events[i].gap;};
        std::vector<std::vector<bool>> clash(n,std::vector<bool>(n));
        for (int i=0;i<n;++i) for (int j=i+1;j<n;++j) {
            if (gap(i)+gap(j)<UNIT) continue;
            clash[i][j]=!joined(std::array<int,2>{i,j});
        }
        auto triple=[&](int i,int j,int k) {
            return clash[i][j]||clash[i][k]||clash[j][k]||!joined(std::array<int,3>{i,j,k});
        };
        auto names=[&](int debit,int i,int j,int k,int l) {
            auto q=in.names({i,j,k,l});
            std::cout << debit;
            for (int x:q) std::cout << ' ' << x;
            std::cout << '\n';
        };
        for (int i=0;i<n;++i) for (int j=i+1;j<n;++j) {
            if (clash[i][j]) for (int k=j+1;k<n;++k) {
                if (!clash[i][k] || !clash[j][k]) continue;
                if (gap(i)+gap(j)+gap(k)<2*UNIT) {
                    std::array<int,3> a{in.events[i].name,in.events[j].name,in.events[k].name};
                    std::sort(a.begin(),a.end());
                    std::cout << 2 << ' ' << a[0] << ' ' << a[1] << ' ' << a[2] << '\n';
                }
                for (int l=k+1;l<n && gap(i)+gap(j)+gap(k)+gap(l)<3*UNIT;++l)
                    if (clash[i][l]&&clash[j][l]&&clash[k][l]) names(3,i,j,k,l);
            }
            if (gap(i)+3*gap(j)>=2*UNIT) continue;
            for (int k=j+1;k<n;++k) {
                Gap s=gap(i)+gap(j)+gap(k);
                if (s+gap(k)>=2*UNIT) break;
                if (s<UNIT || !triple(i,j,k)) continue;
                for (int l=k+1;l<n && s+gap(l)<2*UNIT;++l) {
                    ++extensions;
                    if (triple(i,j,l)&&triple(i,k,l)&&triple(j,k,l)) names(2,i,j,k,l);
                }
            }
        }
        std::cerr << tests << ' ' << steps << ' ' << extensions << '\n';
    }
};
int main(int argc,char** argv){
    std::ios::sync_with_stdio(false);
    Input input(std::cin);
    Oracle oracle(input);
    if (argc==2 && std::string(argv[1])=="strong") oracle.stronger();
    else oracle.sparse();
}
