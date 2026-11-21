#pragma once
#include "../local_family_enrichment/joint.hpp"
#include <ogi_phylo/native_context_joint.hpp>
#include <ogi_phylo/native_context_chart.hpp>
namespace active_chart_original {
using namespace local_family_original;
// The two regions have different local pattern partitions; the fixed outside
// leaf splits those classes again. Sites5..7 contribute inactive TOTAL3,
// including a true UA change; site8 is all-G with a G reference.
inline fixture weighted_fixture(){auto f=local_family_original::joint_fixture();f.name="asymmetric-original-classes-and-inactive-UA";f.reference="AAAAAAAG";f.node_count=29;add(f,1,28,2);f.names[28]="outside";f.states[28]="ACCCCCCG";for(size_t side=0;side<2;++side){const size_t l=10+13*side;f.states[l]=f.states[l+1]="AAAAAACG";f.states[l+2]=f.states[l+3]="CCCCAACG";f.states[l+4]=side?"CGGCAACG":"CCCGAACG";}return f;}
inline fixture chosen_fixture(const fixture& f,bool l=false,bool r=false){return selected(f,local_family_original::joint_choice(f,l,r));}
inline region_model expected_parse(const fixture& f,bool l=false,bool r=false){const auto t=chosen_fixture(f,l,r);topology p{};p.edges=whole_edges(t);return labelled_parse(f,t,p);}
inline void raw_tree(const fixture& f,memory_budget& memory,graph& tree,error& err){build_fixture(chosen_fixture(f),memory,tree,err);}
inline region_score verified(const fixture& f,const graph& tree,error& err,const char* identity="ref"){return checked_whole(f,tree,err,identity);}
inline void check_selected(const fixture& f,const graph& tree,bool cc,error& err,const char* identity="ref"){const auto actual=verified(f,tree,err,identity);const auto expected=expected_parse(f,cc,cc),got=model_of(f,tree);NC_CHECK(same_tree(expected,expected.ua,got,got.ua)&&actual.total==(f.sites()==8?(cc?19:22):(cc?11:12)));}
inline void whole_receipt(const fixture& f,const graph& tree,const native_context_joint_report& r,error& err){const auto actual=verified(f,tree,err);NC_CHECK(r.published&&r.whole_verified&&r.best_total==actual.total&&r.best_ua==actual.ua);}
inline fixture capsule_fixture(){fixture f{"literal-hard-AACC-capsule-with-unary-wrapper","A",13};add(f,0,1,0);add(f,1,2,0);add(f,1,11,1);add(f,11,3,0);add(f,1,10,2);add(f,2,4,0);add(f,2,5,1);add(f,2,12,2);for(size_t k=0;k<4;++k)add(f,3,6+k,k);const size_t leaves[]{4,5,12,6,7,8,9,10};const char* names[]{"carrier-c1","carrier-c2","carrier-g","fixed-a1","fixed-a2","fixed-c1","fixed-c2","fixed-outside"};const char* states[]{"C","C","G","A","A","C","C","C"};for(size_t k=0;k<8;++k){f.names[leaves[k]]=names[k];f.states[leaves[k]]=states[k];}return f;}
inline fixture constant_fixture(){fixture f{"zero-active-columns-with-real-UA","A",6};add(f,0,1,0);add(f,1,2,0);add(f,1,3,1);add(f,2,4,0);add(f,2,5,1);for(size_t n=3;n<6;++n){f.names[n]=n==3?"outside-c":n==4?"inside-c1":"inside-c2";f.states[n]="C";}return f;}
}
