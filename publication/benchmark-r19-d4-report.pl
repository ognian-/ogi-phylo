#!/usr/bin/env perl
# Offline comparison of v5 receipts. Receipt ordinals change when a donor
# moves between partitions. Compare m by debit, block site sets and tip labels,
# and q by its tips, sites and factors. Preserve multiplicity within a recipe.
use strict;
use warnings;
use Digest::SHA qw(sha256 sha256_hex);
use JSON::PP qw(decode_json);

sub load {
    my ($path) = @_;
    open my $h, '<:raw', $path or die "$path: $!";
    local $/;
    return <$h>;
}
sub eqv {
    my ($a, $b, $item) = @_;
    die "$item differs\n" unless defined($a) && defined($b) && $a eq $b;
}
sub tab {
    my ($file, @row) = @_;
    print $file join("\t", map { defined($_) ? $_ : '-' } @row), "\n" or die $!;
}
sub stamp {
    my $value = load(shift);
    chomp $value;
    die "malformed timestamp\n" unless $value =~ /^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$/;
    return $value;
}
sub fraction {
    my ($x, $y) = @_;
    die "invalid denominator\n" unless $y;
    my ($u,$v) = ($x,$y);
    ($u,$v) = ($v,$u%$v) while $v;
    return ($x/$u).'/'.($y/$u);
}
my $obs = '39859f36729feaf0015ecd3ae6c4f5e3c761123ca66c61876fffc5a629cca1e5';
my $ref = '8a49321f02d50d6cf184a79fe297595ce6911a50a5e57291b785a47bc621c2d4';
my $source = 'a48778e52e9efa10dd6fa376af52bb375cf3639aa686f258de8678e41a43eedc';
my %id;
sub key {
    my ($kind,$index,$blocks,$rows,@xy) = @_;
    my @labels;
    while (@xy) {
        my ($u,$v) = splice(@xy,0,2);
        $u = $blocks->[$u] // die "missing block\n" if $kind eq 'm';
        $u = $rows->[$u] // die "missing operand\n" if $kind eq 'g';
        push @labels, "$u:$v";
    }
    return $kind.sha256_hex(join(' ', $kind,$index,sort @labels));
}
sub receipt {
    my ($p) = @_;
    my $text = load("$p/proof.txt");
    my ($header) = $text =~ /^(topology_certify S .*)$/m;
    my %h = $header =~ /\b(\w+)=([^\s]+)/g;
    eqv($h{observations_sha256},$obs,'observations');
    eqv($h{reference_sha256},$ref,'reference');
    eqv($h{proof_version},5,'version');
    my (@parts,@rows,@blocks,%mass,%payments,%inputs,%direct,%paid,%shape,%shape_id,%wide);
    while ($text =~ /^topology_certify_structural_site S block=(\d+) ordinal=\d+ site=(\d+)/mg) {
        push @{$parts[$1]}, $2;
    }
    for my $block (@parts) {
        my $signature = join ',', sort {$a<=>$b} @$block;
        push @blocks, ($id{$signature} //= 1 + scalar keys %id);
    }
    eqv(scalar @blocks,$h{structural_rows},'blocks');
    while ($text =~ /^topology_certify_hybrid S (.*)$/mg) {
        my %r = $1 =~ /\b(\w+)=([^\s]+)/g;
        my ($i,$kind,$n,$d) = @r{qw(ordinal kind n d)};
        eqv($i,scalar @rows,'proof order');
        my @xy = split /[:,]/, $r{terms} // '';
        my $k = key($kind,$r{index},\@blocks,\@rows,@xy);
        if ($kind eq 'q') {
            # A shape has index tip labels, each keyed by zero. The
            # remaining labels carry one-based sites and their weights.
            my @sites = map { $xy[2*$_] } $r{index}..$#xy/2;
            $shape{$k} = join(',',sort {$a<=>$b} @sites);
            $shape_id{$k} = $i;
        } elsif ($kind eq 'm') {
            my %group = map { $xy[2*$_]=>1 } 0..$#xy/2;
            $wide{$k} = 1 if scalar(keys %group)>=8;
        }
        push @rows,$k;
        if ($n) {
            $mass{$i} = fraction($n,$d);
            push @{$payments{$k}},$mass{$i};
            $direct{$k} = 1;
            $paid{$k} = 1;
        }
        if ($kind eq 'g' && $n) {
            for (my $j=0; $j<@xy; $j+=2) {
                $inputs{$xy[$j]} = 1;
                $paid{$rows[$xy[$j]]} = 1;
            }
        }
    }
    eqv(scalar @rows,$h{hybrid_rows},'hybrid row count');
    for (0..$#rows) { die "unreferenced zero row\n" unless $mass{$_} || $inputs{$_}; }
    $payments{$_} = join(',',sort @{$payments{$_}}) for keys %payments;
    return {h=>\%h, path=>$p, rows=>\@rows, blocks=>\@blocks, mass=>\%mass, paid=>\%paid,
            direct=>\%direct, payments=>\%payments, shape=>\%shape, shape_id=>\%shape_id,
            wide=>\%wide, digest=>sha256_hex($text)};
}
sub catalog {
    my ($c,$bank) = @_;
    my $p = $c->{path};
    my (@rows,%mass,%groups);
    if ($bank) {
        my $text = load("$p/bank.txt");
        eqv(sha256_hex($text),'a5c31d39385a781530c19782bc378a7144f55b0d91720b600857f734213f96f8','BANK1');
        for (split /\n/,$text) {
            next unless /^[PK] /;
            my ($tag,@numbers) = split;
            my $kind = $tag eq 'P' ? substr('wcbmq',shift(@numbers),1) : 'g';
            my ($ix,$n,@xy) = @numbers;
            eqv(scalar @xy,2*$n,'BANK1 extent');
            push @rows,key($kind,$ix,$c->{blocks},\@rows,@xy);
        }
    } else {
        my $raw = load("$p/discovery.bin");
        my $check = substr($raw,-32,32,'');
        eqv(sha256($raw),$check,'state digest');
        my ($magic,$ob,$rf,@z) = unpack('a8H64H64x32Q<24',$raw);
        eqv($magic,'L3DISC01','state format');
        eqv($ob,$obs,'state observations');
        eqv($rf,$ref,'state reference');
        my ($np,$nl,$nc,$ni,$ns) = @z[12..16];
        my $pos = 296;
        for my $i (0..$np+$nc-1) {
            my ($kind,$ix,$n);
            if ($i < $np) {
                ($kind,$ix,$n) = unpack('Q<3',substr($raw,$pos,24));
                $kind = substr('wcbmq567rtufhp',$kind,1);
                $pos += 24;
            } else {
                ($ix,$n) = unpack('Q<2',substr($raw,$pos,16));
                $kind = 'g';
                $pos += 16;
            }
            my @xy = unpack('Q<*',substr($raw,$pos,16*$n));
            if ($kind eq 'q') {
                my @sites = map { $xy[2*$_] } $ix..$n-1;
                $groups{join(',',sort {$a<=>$b} @sites)} = 1;
            }
            push @rows,key($kind,$ix,$c->{blocks},\@rows,@xy);
            $pos += 16*$n;
        }
        eqv($pos,296+24*$np+16*($nl+$nc+$ni),'checkpoint extent');
        for (1..$ns) {
            my ($i,$n,$d) = unpack('Q<3',substr($raw,$pos,24));
            $mass{$i} = fraction($n,$d);
            $pos += 24;
        }
    }
    # The proof-only donor must contain every selected row, its cut inputs,
    # and nothing else. BANK1 stores no selections of its own.
    my %count;
    ++$count{$_} for @rows;
    $c->{catalog} = { %count };
    $c->{groups} = \%groups;
    for (@{$c->{rows}}) { die "missing receipt recipe $p\n" if --$count{$_}<0; }
    if (!$bank && !$c->{allow_saved_proof}) {
        my @check = sort map { $rows[$_].$mass{$_} } keys %mass;
        my @expected = sort map { $c->{rows}[$_].$c->{mass}{$_} } keys %{$c->{mass}};
        eqv(join(',',@check),join(',',@expected),'positive recipes and masses');
    }
    return scalar @rows;
}
sub families {
    my ($keys) = @_;
    my @out = (0,0);
    for (keys %$keys) {
        ++$out[0] if /^m/;
        ++$out[1] if /^q/;
    }
    return @out;
}
sub projections {
    my ($path) = @_;
    my ($header,@lines) = split /\n/,load($path);
    eqv($header,'PROJECTIONS1 3221 14','ATG final menu');
    my %menu;
    for (@lines) {
        my ($tag,$tips,$width,$debit,@xy) = split;
        eqv($tag,'Q','projection kind');
        eqv(scalar @xy,$tips+2*$width,'projection extent');
        my @terms;
        push @terms,(0,shift @xy) for 1..$tips;
        $menu{key('q',$tips,[],[],@terms,@xy)} = $width;
    }
    eqv(scalar keys %menu,14,'ATG additions');
    return \%menu;
}
sub fork_report {
    my ($base,$dir,$dest) = @_;
    my $src = "$base/larch3-r18.5ojYkZo9/cold/d4/solution";
    my $original = decode_json(load("$src/RUN.json"));
    my $history = receipt("$base/larch3-r13.0nYf7N7K/transfer/d4/combined");
    my $atg = receipt("$dir/../only-atg/shapes-atg/run");
    my $prior = receipt("$src/step-6");
    catalog($prior,0);
    my %missing = map { $_=>1 } grep { /^q/ && !$prior->{catalog}{$_} } keys %{$atg->{direct}};
    my @targets = sort { $atg->{shape_id}{$a} <=> $atg->{shape_id}{$b} } keys %missing;
    eqv(scalar @targets,6,'missing paid shapes');
    my @triples = grep { /^q/ && $history->{shape}{$_} =~ /^\d+,\d+,\d+$/ } keys %{$history->{direct}};
    eqv(scalar @triples,10,'R13 paid triples');
    my @wide = grep { $history->{wide}{$_} } keys %{$history->{direct}};
    eqv(scalar @wide,21,'R13 paid wide incidences');
    open my $f, '>', "$dest/R19-d4-forks.tsv" or die $!;
    open my $g, '>', "$dest/R19-d4-generators.tsv" or die $!;
    open my $s, '>', "$dest/R19-d4-shapes.tsv" or die $!;
    tab($s,qw(path atg_ordinal sites atg_mass best_overlap same_sites exact direct_mass));
    tab($f,qw(path step status cap work verify_work after_stage3 after_stage3_verify elapsed_ns
        lower best rows proof_n proof_d extra_n extra_d direct_m direct_q R13_triple_sets
        R13_wide_recipes atg_novel_q atg_exact atg_site_sets replay_work proof_sha256 state_sha256));
    my @metrics = qw(dual_scans dual_candidates dual_guards shape_offered shape_added shape_paid
        triples weighted four five six near shape_work incidence_added wide_added wide_paid cut_passes cut_added);
    tab($g,qw(path step rounds),@metrics);
    my $record = sub {
        my ($path,$tag,$root,$verified,$cap,$work,$verify,$totals,$elapsed) = @_;
        my $c = receipt($root);
        my $result = decode_json(load("$root/RESULT.json"));
        my $h = $c->{h};
        my $v = $verified ? decode_json(load("$verified/verified.json")) : $result;
        die "missing verification for $path/$tag\n" unless $result->{verified} && $v->{verified};
        eqv($result->{lower_bound},$v->{lower_bound},'bound');
        eqv($h->{lower_bound},$v->{lower_bound},'proof lower');
        eqv($v->{upper_bound},14227,'tree');
        eqv($v->{actual_ua},0,'tree UA');
        eqv($v->{proof_sha256},$c->{digest},'checked proof');
        eqv($v->{source_sha256},$source,'literal');
        eqv(sha256_hex(load("$root/source.pb")),$source,'published literal');
        eqv($v->{observations_sha256},$obs,'observations');
        eqv($v->{reference_sha256},$ref,'reference');
        if ($verified) {
            eqv(load("$verified/result.json"),load("$root/RESULT.json"),'command report');
            for (qw(source.pb proof.txt)) {
                eqv(load("$root/$_"),load("$verified/replay/$_"),'standalone input');
            }
            if ($result->{mode}) {
                die "incomplete pricing: $path/$tag\n" unless $result->{converged}
                    && !$result->{limited} && !$result->{violations} && $result->{full_scans};
                eqv(fraction(@{$result}{qw(numerator denominator)}),
                    fraction(@{$h}{qw(hybrid_numerator hybrid_denominator)}),'raw charge')
                    unless $result->{retained_prior};
            }
        }
        $c->{allow_saved_proof} = 1;
        my $rows = catalog($c,0);
        my $triple_sets = grep { $c->{groups}{$history->{shape}{$_}} } @triples;
        my $wide_recipes = grep { $c->{catalog}{$_} } @wide;
        my $matches = grep { $c->{catalog}{$_} } keys %missing;
        my $sites = grep { $c->{groups}{$atg->{shape}{$_}} } keys %missing;
        if ($path =~ /^star\d+$/ && $tag eq 'star') {
            # Compare a complete labeled projection with looser matches on
            # its sites. The overlap score ignores extra sites and labels.
            my @groups = grep { !$prior->{groups}{$_} } keys %{$c->{groups}};
            for my $k (@targets) {
                my $id = $atg->{shape_id}{$k};
                my $group = $atg->{shape}{$k};
                my %terms = map { $_=>1 } split /,/, $group;
                my $best = 0;
                for my $other (@groups) {
                    my $n = grep { $terms{$_} } split /,/, $other;
                    $best = $n if $n > $best;
                }
                my $mass = $c->{direct}{$k} ? $c->{mass}{$c->{shape_id}{$k}} : 0;
                tab($s,$path,$id,$group,$atg->{mass}{$id},$best,
                    $c->{groups}{$group} ? 1:0,$c->{catalog}{$k} ? 1:0,$mass);
            }
        }
        my ($lb,$ub) = @{$v}{qw(lower_bound upper_bound)};
        $totals->[0] += $work;
        $totals->[1] += $verify;
        $totals->[2] = $lb if $lb > $totals->[2];
        die "over budget: $path/$tag\n" if $work>$cap || $totals->[0]>218000000000 ||
            $totals->[1]+6256958483>120000000000;
        tab($f,$path,$tag,'checked',$cap,$work,$verify,@$totals[0,1],$elapsed,
            $lb,$totals->[2],$rows,@{$h}{qw(hybrid_numerator hybrid_denominator hybrid_extra_numerator
            hybrid_extra_denominator)},families($c->{direct}),$triple_sets,$wide_recipes,
            scalar(keys %missing),$matches,$sites,$verified ? $v->{verify_work} : undef,$c->{digest},
            sha256_hex(load("$root/discovery.bin")));
        my $stats = $result->{dual_shapes} || $result->{star_shapes} ? $result : $result->{discovery}{portfolios};
        if ($stats && ($tag eq 'side' || $tag eq 'star' || $tag eq 'again' || $tag eq '4')) {
            tab($g,$path,$tag,$stats->{shape_rounds}//$stats->{rounds},@{$stats}{@metrics});
        }
    };
    my @totals = (0,0,11047);
    my (@prefix,@longer);
    for my $i (4..8) {
        my $r = $original->{campaign}[$i];
        my $p = $i == $original->{winner} ? "$src/certificate" : "$src/step-$i";
        $record->('R18',$i,$p,undef,@{$r}{qw(cap work verify_work)},\@totals,$r->{elapsed_ns});
        @prefix = @totals if $i == 4;
        @longer = @totals if $i == 6;
    }
    for my $folder (sort grep { -d $_ } glob "$dir/*") {
        my ($name) = $folder =~ m{([^/]+)$};
        my @path = -d "$folder/star" && !-d "$folder/side" ? @longer : @prefix;
        # A previous wrapper failed after the independent replay. Recheck
        # the actual archived inputs here even if its final digest step failed.
        system('sha256sum','--quiet','-c',"$folder/inputs.sha256") == 0
            or die "changed inputs $name\n";
        my @limits = split /\n/,load("$folder/limits.tsv");
        splice @limits,0,2;
        for my $line (@limits) {
            my ($tag,$cap,$checks,$spent) = split /\t/,$line;
            my $p = "$folder/$tag";
            my $rc = load("$p/produce.code");
            if ($rc != 0 && $rc != 3 || !-f "$p/run/RESULT.json") {
                $path[0] += $cap;
                tab($f,$name,$tag,"exit-".int($rc),$cap,$cap,undef,$path[0],
                    undef,undef,undef,$path[2],(undef)x15);
                last;
            }
            my $r = decode_json(load("$p/result.json"));
            die "excess checks or duration $name/$tag\n" unless $r->{verify_work} <= $checks &&
                $spent + $r->{elapsed_ns} <= 3000000000000;
            $record->($name,$tag,"$p/run",$p,$cap,@{$r}{qw(work verify_work)},\@path,$r->{elapsed_ns});
        }
    }
}


my $forks = @ARGV && $ARGV[0] eq '--forks';
shift @ARGV if $forks;
@ARGV == 3 or die "usage: $0 [--forks] RESULTS_ROOT EXPERIMENT_DIR NEW_REPORT_DIR\n";
my ($base,$dir,$dest) = @ARGV;
mkdir $dest or die "$dest: $!";
if ($forks) { fork_report($base,$dir,$dest); exit 0; }
open my $donors,'>',"$dest/R19-d4-inputs.tsv" or die $!;
tab($donors,qw(case rows positive cut_inputs_only receipt_rows paid_m paid_q closure_m closure_q proof_sha256));
my %input;
for my $spec (['stage6','larch3-r18.5ojYkZo9/cold/d4/solution/step-6'],
              ['late','larch3-r12.SDetaCcP/d4late'],['atg','atg-resume.GAZBbePV/records/new/d4']) {
    my ($name,$path) = @$spec;
    my $c = $input{$name} = receipt("$base/$path");
    my $rows = catalog($c,$name eq 'atg');
    my $positive = scalar keys %{$c->{mass}};
    my $closure = scalar @{$c->{rows}};
    tab($donors,$name,$rows,$positive,$closure-$positive,$closure,
        families($c->{direct}),families($c->{paid}),$c->{digest});
    if ($name ne 'stage6') {
        for (qw(source.pb proof.txt)) {
            eqv(load("$dir/$name-proof/$_"), load("$base/$path/$_"), "proof-only $_");
        }
    }
}
close $donors or die $!;
my $menu = projections("$input{atg}{path}/pool.txt");
for (keys %$menu) { die "menu outside proof\n" unless $input{atg}{direct}{$_}; }


my @metrics = qw(prior donor_prior target_rows donor_rows shared_blocks connectors duplicate_primitives
    duplicate_cuts dropped_bridges dropped_incidence dropped_cuts dropped_other final_rows full_scans
    partial_scans pivots converged limited violations pricing_work work verify_work peak_bytes elapsed_ns);
open my $fits, '>', "$dest/R19-d4-transfer.tsv" or die $!;
open my $uses, '>', "$dest/R19-d4-payments.tsv" or die $!;
open my $banks, '>', "$dest/R19-d4-catalogs.tsv" or die $!;
tab($banks,qw(arm rows family distinct multiset_sha256));
tab($fits,qw(arm parent status mode lower upper numerator denominator),@metrics,
    qw(path_work path_verify replay_work proof_sha256 start_utc produced_utc charged_path_work));
tab($uses,qw(arm scope m q wide_m pair triple four five_or_more prior_m prior_q late_only_m late_only_q atg_only_m atg_only_q
    both_m both_q not_in_either_receipt_m not_in_either_receipt_q atg_final_pair atg_final_triples
    comparison added_m added_q removed_m removed_q changed_mass_m changed_mass_q));
my %totals = (stage6=>[0,0]);
my @jobs = (['control','stage6'],['late-paid','stage6'],['atg-paid','stage6'],
    ['atg-late-paid','atg-paid'],['late','stage6'],['atg','stage6'],
    ['atg-late','atg'],['late-atg','late']);
for my $tag (qw(late atg)) {
    my $aux = "$dir/../only-$tag";
    push @jobs,["shapes-$tag",'stage6',$aux] if -d $aux;
    my $retry = "$dir/../recover-$tag";
    push @jobs,["seed-$tag","$tag-paid",$retry] if -d $retry;
}
push @jobs,['seed-atg-late','seed-atg',"$dir/../recover-both"] if -d "$dir/../recover-both";
my (%seen,%failed,%proofs);
my %comparison = (late=>'late-paid',atg=>'atg-paid','seed-atg'=>'atg-paid','seed-late'=>'late-paid',
    'late-atg'=>'atg-late-paid','atg-late'=>'atg-late-paid','seed-atg-late'=>'atg-late-paid');
for my $job (@jobs) {
    my ($arm,$parent,$home) = @$job;
    $home //= $dir;
    unless ($seen{$home}++) {
        system('sha256sum','--quiet','-c',"$home/inputs.sha256") == 0
            or die "changed inputs $home\n";
    }
    my $path = "$home/$arm";
    if ($failed{$parent}) {
        tab($fits,$arm,$parent,'no-parent',(undef)x(12+@metrics));
        $failed{$arm}=1;
        next;
    }
    my $code = int(load("$path/produce.code"));
    my @when = map { stamp("$path/$_") } qw(start produced);
    if ($code && !-s "$path/run/proof.txt") {
        # A failed producer has no published work meter. Keep measurements
        # blank and charge the full per-call allowance to the path.
        my $cap = 400000000000;
        die "missing cap\n" unless load("$path/produce.cmd") =~ / --work $cap /;
        tab($fits,$arm,$parent,"exit-$code",(undef)x(9+@metrics),@when,$totals{$parent}[0]+$cap);
        $failed{$arm}=1;
        next;
    }
    eqv(load("$home/$arm.code"), "0\n", "$arm completed");
    eqv(load("$path/verify.code"), "0\n", "$arm independent replay");
    my $s = load("$path/result.json");
    eqv($s,load("$path/run/RESULT.json"),'producer output');
    my $r = decode_json($s);
    my $v = decode_json(load("$path/verified.json"));
    my $c = receipt("$path/run");
    my $h = $c->{h};
    for (qw(source.pb proof.txt)) {
        eqv(load("$path/run/$_"), load("$path/replay/$_"), "independent input $_");
    }
    eqv(sha256_hex(load("$path/run/source.pb")),$source,'recipient source');
    eqv($v->{source_sha256},$source,'replay source');
    eqv($v->{proof_sha256},$c->{digest},'replay proof');
    eqv($v->{observations_sha256},$obs,'replay observations');
    eqv($v->{reference_sha256},$ref,'replay reference');
    eqv($v->{upper_bound},14227,'tree');
    eqv($v->{actual_ua},0,'UA');
    eqv($v->{proof_version},5,'standalone v5');
    eqv($v->{lower_bound},$r->{lower_bound},'checked endpoint');
    # A numerical price audit can fail even while the selected integer
    # packing replays. Preserve both fields rather than claiming a ceiling.
    die "$arm incomplete\n" unless $v->{verified} && $r->{verified}
        && !$r->{retained_prior} && $r->{fast}
        && $r->{full_scans} && !$r->{rounds} && $r->{work} <= 400000000000
        && $r->{verify_work} <= 120000000000;
    eqv($r->{deduplicate}?1:0,$arm eq 'control'?0:1,'deduplication');
    eqv($r->{mode},$arm eq 'control'?'full':$arm =~ /^shapes/ ? 'shapes':'transfer','mode');
    my ($n,$d) = @{$h}{qw(hybrid_numerator hybrid_denominator)};
    eqv(fraction($r->{numerator},$r->{denominator}),fraction($n,$d),'exact charge');
    eqv($h->{hybrid_extra_numerator},0,'residual');
    eqv(int($n/$d)+($n%$d?1:0),$v->{lower_bound},'ceiling');
    my ($work,$verify) = @{$totals{$parent}};
    $work += $r->{work};
    $verify += $r->{verify_work};
    $totals{$arm} = [$work,$verify];
    tab($fits,$arm,$parent,'verified',@{$r}{qw(mode lower_bound upper_bound)},$n,$d,@{$r}{@metrics},
        $work,$verify,$v->{verify_work},$v->{proof_sha256},@when,$work);
    $proofs{$arm} = $c;
    if ($arm =~ /^(?:(?:seed-)?atg-late|late-atg)$/) {
        # Compare only directly portable m and q. The writer renumbers
        # virtual projections and emits them as w rows in a v5 receipt.
        my $bank = { %$c, allow_saved_proof=>1, rows=>[grep { /^[mq]/ } @{$c->{rows}}] };
        my $count = catalog($bank,0);
        eqv($count,$r->{final_rows},'merged catalog extent');
        for my $family (qw(m q)) {
            my @labels = sort grep { /^$family/ } keys %{$bank->{catalog}};
            my @expanded = map { ($_) x $bank->{catalog}{$_} } @labels;
            tab($banks,$arm,$count,$family,scalar(@labels),sha256_hex(join('',@expanded)));
        }
    }
    # Exclusive attribution by catalog membership. Only rows not present in
    # the starting bank are assigned to a donor. The last columns count a
    # subset of those novel rows absent even through cuts in both receipts.
    for my $mode (qw(direct paid)) {
        my $keys = $c->{$mode};
        my @sets = ({},{},{},{},{});
        for my $k (grep { /^[mq]/ } keys %$keys) {
            if ($input{stage6}{catalog}{$k}) { $sets[0]{$k}=1; next; }
            my $origin = ($input{late}{catalog}{$k}?1:0) + ($input{atg}{catalog}{$k}?2:0);
            die "$arm unclassified payment\n" unless $origin;
            $sets[$origin]{$k} = 1;
            $sets[4]{$k} = 1 unless $input{late}{paid}{$k} || $input{atg}{paid}{$k};
        }
        my @matches = grep { $keys->{$_} } keys %$menu;
        my $pairs = grep { $menu->{$_} == 2 } @matches;
        my $wide = grep { $c->{wide}{$_} } keys %$keys;
        my @width = (0,0,0,0);
        for (grep { /^q/ } keys %$keys) {
            my $n = split /,/, $c->{shape}{$_};
            die "invalid shape width\n" if $n < 2;
            ++$width[$n >= 5 ? 3 : $n-2];
        }
        my @diff = (undef)x7;
        if (my $other = $comparison{$arm}) {
            # Compare distinct m and q recipes on this same receiving frame.
            # Where both pay directly, compare the reduced mass multisets too.
            my $p = $proofs{$other};
            if ($p) {
                my $old = $p->{$mode};
                my %added = map { $_=>1 } grep { !$old->{$_} } keys %$keys;
                my %removed = map { $_=>1 } grep { !$keys->{$_} } keys %$old;
                my %changed = map { $_=>1 } grep { $p->{direct}{$_} &&
                    $c->{payments}{$_} ne $p->{payments}{$_} } keys %{$c->{direct}};
                @diff = ($other,families(\%added),families(\%removed),
                    $mode eq 'direct' ? families(\%changed) : (undef,undef));
            }
        }
        tab($uses,$arm,$mode eq 'direct'?'direct':'including_cuts',families($keys),$wide,@width,
            (map { families($_) } @sets),$pairs,scalar(@matches)-$pairs,@diff);
    }
}
