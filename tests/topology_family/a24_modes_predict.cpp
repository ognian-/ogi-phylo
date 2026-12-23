// Predict quartets without evaluating the four-way join.
#include "a24_modes.hpp"
#include <ctime>
struct Basis {
    std::vector<double> u;
    double node[2]{}, prob[2]{1.,0.};
};
struct Matrix {
    double density=1.;
    std::vector<double> row;
    double compressed[4]{1.,1.,1.,1.};
    double given(int i) const { return row.empty()?1.:row[i]; }
};
struct Forecast {
    const Input &in;
    const Graph &g;
    std::vector<Basis> basis;
    std::vector<std::vector<Matrix>> edges;
    Gap products=0,probes=0,factors=0;
    explicit Forecast(const Graph &graph):in(graph.in),g(graph),basis(in.n),
        edges(in.n,std::vector<Matrix>(in.n)) {
        for (int i=0;i<in.n;++i) axis(i);
        for (int i=0;i<in.n;++i)
            for (int j=i+1;j<in.n && in.events[i].gap+in.events[j].gap<UNIT;++j)
                if (g.arcs[i][j].pairs<in.size(i)*in.size(j)) factor(i,j);
    }
    void axis(int i) {
        auto &b=basis[i];
        const int a=in.size(i);
        b.u.resize(a,0.);
        if (a==1) return;
        std::vector<double> gram(a*a),col(a),next(a);
        for (int j=0;j<in.n;++j) {
            if (i==j || in.events[i].gap+in.events[j].gap>=UNIT) continue;
            const int size=in.size(j);
            if (g.arcs[i][j].pairs==a*size) continue;
            for (int y:in.events[j].choices) {
                for (int x=0;x<a;++x) col[x]=!in.bad(in.events[i].choices[x],y);
                double mean=std::accumulate(col.begin(),col.end(),0.)/a;
                if (mean==0. || mean==1.) continue;
                for (double &v:col) v-=mean;
                for (int x=0;x<a;++x)
                    for (int z=0;z<a;++z) gram[x*a+z]+=col[x]*col[z]/size;
                products+=a*a;
            }
        }
        // Deterministic power iteration on the sum of centered relation Grams.
        for (int x=0;x<a;++x) b.u[x]=double(((x+17)*2654435761U)%10007)-5003.;
        for (int iter=0;iter<20;++iter) {
            for (int x=0;x<a;++x)
                next[x]=std::inner_product(b.u.begin(),b.u.end(),gram.begin()+x*a,0.);
            products+=a*a;
            double m=std::accumulate(next.begin(),next.end(),0.)/a;
            for (auto &x:next) x-=m;
            double norm=std::sqrt(std::inner_product(next.begin(),next.end(),next.begin(),0.)/a);
            if (norm<1e-12) {
                next.assign(a,-1./std::sqrt(a-1.));
                next[0]=std::sqrt(a-1.);
                norm=1.;
            }
            for (int x=0;x<a;++x) b.u[x]=next[x]/norm;
        }
        double skew=0.;
        for (double x:b.u) skew+=x*x*x/a;
        const double d=std::hypot(skew,2.);
        b.node[0]=(skew-d)/2;
        b.node[1]=(skew+d)/2;
        b.prob[0]=b.node[1]/d;
        b.prob[1]=-b.node[0]/d;
    }
    void factor(int i,int j) {
        Matrix &f=edges[i][j], &r=edges[j][i];
        const int a=in.size(i),b=in.size(j);
        f.row.resize(a,0.);
        r.row.resize(b,0.);
        double left=0.,right=0.,cross=0.;
        for (int x=0;x<a;++x) for (int y=0;y<b;++y) {
            if (in.bad(in.events[i].choices[x],in.events[j].choices[y])) continue;
            f.row[x]+=1./b;
            r.row[y]+=1./a;
            left+=basis[i].u[x];
            right+=basis[j].u[y];
            cross+=basis[i].u[x]*basis[j].u[y];
        }
        probes+=a*b;
        f.density=r.density=double(g.arcs[i][j].pairs)/(a*b);
        for (int x=0;x<2;++x) for (int y=0;y<2;++y) {
            const double u=basis[i].node[x],v=basis[j].node[y];
            f.compressed[2*x+y]=f.density+(u*left+v*right+u*v*cross)/(a*b);
        }
    }
    static long long quantize(double x) {
        return std::llround(std::min(std::abs(x),1e3)*1.e12);
    }
    void score(Quad q,Gap deficit,bool star) {
        for (auto i:in.names(q)) std::cout << i << ' ';
        if (star) { std::cout << deficit << " 0 0 0 0\n"; return; }
        double mass=1.,marginal=1.;
        int largest=0;
        for (int i:q) {
            largest=std::max(largest,in.size(i));
            double rate=0.;
            for (int x=0;x<in.size(i);++x) {
                double term=1.;
                for (int j:q) if (j!=i) term*=edges[i][j].given(x);
                rate+=term;
            }
            marginal*=rate/in.size(i);
            for (int j:q) if (i<j) mass*=edges[i][j].density;
        }
        marginal/=mass;
        double spectral=0.;
        for (int a=0;a<2;++a) for (int b=0;b<2;++b) for (int c=0;c<2;++c) for (int d=0;d<2;++d) {
            int state[4]={a,b,c,d};
            double term=basis[q[0]].prob[a]*basis[q[1]].prob[b]*basis[q[2]].prob[c]*basis[q[3]].prob[d];
            if (term==0.) continue;
            for (int i=0;i<4;++i)
                for (int j=i+1;j<4;++j)
                    term*=edges[q[i]][q[j]].compressed[2*state[i]+state[j]];
            ++factors;
            spectral+=term;
        }
        std::cout << deficit << ' ' << largest << ' ' << quantize(mass) << ' ' <<
                     quantize(marginal) << ' ' << quantize(spectral) << '\n';
    }
};
int main(){
    std::ios::sync_with_stdio(false);
    Input in(std::cin);
    Graph g(in);
    Forecast f(g);
    g.scan([&](Quad q,Gap deficit,bool star){f.score(q,deficit,star);});
    auto &s=g.stats;
    std::cerr << in.n << ' ' << in.options << ' ' << in.remain << ' ' << s.edges << ' ' <<
        s.triples << ' ' << s.admissible << ' ' << s.cover << ' ' << s.easy << ' ' << s.star <<
        ' ' << s.hard << ' ' << f.probes << ' ' << f.products << ' ' << f.factors << '\n';
}
