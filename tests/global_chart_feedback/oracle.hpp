#pragma once
#include "../ordinary_scaffold_round/oracle.hpp"
#include <ogi_phylo/native_enrichment_feedback.hpp>
namespace global_feedback_original {
using namespace ordinary_round_original;
inline fixture model_fixture(const fixture& observations,const region_model& model){fixture f{"literal-external-best-outside-captured-Source",observations.reference,0};uint64_t to[region_slots]{};NC_CHECK(model.ua<model.slots&&model.active[model.ua]);to[model.ua]=f.node_count++;for(uint64_t n=0;n<model.slots;++n)if(model.active[n]&&n!=model.ua)to[n]=f.node_count++;NC_CHECK(f.node_count<=max_nodes);for(uint64_t n=0;n<model.slots;++n)if(model.active[n]){if(model.leaf[n]>=0){const auto original=size_t(model.leaf[n]);NC_CHECK(original<observations.node_count&&observations.leaf(original));f.names[to[n]]=observations.names[original];f.states[to[n]]=observations.states[original];}uint64_t children[region_live]{};const auto count=model.children(n,children);for(size_t k=0;k<count;++k)add(f,to[n],to[children[k]],k);}return f;}
inline fixture external_eight(){const auto f=local_family_original::joint_fixture();auto m=local_family_original::expected_joint();for(size_t side=0;side<2;++side){const int a=side?23:10,b=side?24:11;uint64_t av=none,bv=none;for(uint64_t n=0;n<m.slots;++n)if(m.active[n]){if(m.leaf[n]==a)av=n;if(m.leaf[n]==b)bv=n;}NC_CHECK(av!=none&&bv!=none);m.select_region(local_family_original::clade_root(m,local_family_original::side_leaves(side)));NC_CHECK(regraft_root(m,bv,av,true));}return global_feedback_original::model_fixture(f,m);}
inline fixture real_zero_source(){auto f=local_family_original::joint_fixture();f.name="real-zero-objective-is-available-not-missing";for(size_t n=0;n<f.node_count;++n)if(f.leaf(n))f.states[n]="AAA";return f;}
inline void source_span_preserved(const fixture& f,const graph& before,const graph& after){ordinary_round_original::preserve_source_span(f,before,after);}
inline native_enrichment_checkpoint_policy checkpoint_policy(){native_enrichment_checkpoint_policy p{};p.chart_bytes=128*mib;p.role_bytes=32*mib;p.retained_bytes=64*mib;p.aggregate_bytes=2*1024*mib;p.chart.max_work=200000000;p.max_work=400000000;return p;}
}
