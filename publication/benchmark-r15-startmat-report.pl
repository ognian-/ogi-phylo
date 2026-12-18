#!/usr/bin/env perl
# Reconcile R12 semantic replays with the R14 and R15 event streams.
use strict;
use warnings;
use JSON::PP qw(decode_json);
use Digest::SHA;
use Cwd qw(abs_path getcwd);

my ($r14,$root,$out,$mode) = @ARGV;
die "usage: $0 R14 ROOT NEW_DIR [partial|full]\n" unless @ARGV==3 || (@ARGV==4 && $mode =~ /^(partial|full)$/);
my $partial=($mode//'') eq 'partial';
my $full=($mode//'') eq 'full';
$r14=abs_path($r14).'/founder';
$root=abs_path($root);
mkdir $out or die "$out: $!";
$out=abs_path($out);
sub data { open my $f, '<', $_[0] or die "$_[0]: $!"; local $/; return <$f> }
sub hashfile {
    open my $in,'<',$_[0] or die "$_[0]: $!";
    return Digest::SHA->new(256)->addfile($in)->hexdigest;
}
sub row { my $file=shift; print {$file} join("\t",@_),"\n" or die $! }
sub sheet {
    my $name=shift;
    open my $f,'>',"$out/$name.tsv" or die $!;
    row($f,@_);
    return $f;
}
open my $pins,'>',"$out/inputs.sha256" or die $!;
sub pin { for my $p (@_) {print {$pins} hashfile($p),"  $p\n" or die $!} }
sub validated {
    my ($dir)=@_; my $cwd=getcwd();
    chdir $dir or die "$dir: $!";
    system(qw(sha256sum --quiet -c SHA256SUMS))==0 or die "manifest $dir";
    system(qw(sha256sum --quiet -c inputs.sha256))==0 or die "inputs $dir";
    chdir $cwd or die $!;
    pin("$dir/SHA256SUMS");
}
sub group {
    return 'first' if $_[0] =~ /^(founder-(5|9)|omit-[78])$/;
    return 'second' if $_[0] =~ /^founder-(12|18)$/;
    return 'literal' if $_[0] =~ /^literal-/;
    return 'scouts' if $_[0] =~ /^scout-/;
    return 'other' if $_[0] =~ /^other-/;
    return 'control' if $_[0] =~ /^control-/;
    return 'founders';
}
my %source=(
    founders=>'cf40275bfa8f934d32fd5f4847e0b7668a55f40e9d013d13756b24d0fcffbefc',
    control=>'3f9e06c7e4ae3f8f5603fe7168fc66f9051490ee8e7904d1fb377181b950c39c',
    'scout-middle'=>'da8b0e7b213f2a33fbc68750f79fa214ec5fa57bea60d93acd8e92215492a6e0',
    'scout-wide'=>'2364762808adf4901a6b0e313e3fd2cbff51592929fda9af6506366edea88fa5',
    'other-5'=>'6f2c3b43ed8264cee4070eb58f3b7362268071818f58df3c0dd5a682522b107f',
    'other-9'=>'b3fc1be1315726b78519059af48861cf8a25580337a87aa1018179cebf955cae',
);
my $deck="$r14/live-replay/literals.tsv";
die 'changed R14 deck' unless hashfile($deck) eq 'f00659493afc8e12e07e4574d7613dc26ed3a97dd0e1d8cb25fd18a54d8f57c8';
pin($deck);
for(split /\n/,data($deck)) {
    my (undef,$path,undef,undef,$hash)=split /\t/;
    $path=~s/\.pb$//;
    $source{$path}=$hash;
}
my $summary=sheet('summary',qw(group run input tree ua gain gap stop search_work audit_work intake_work wall_s cpu_s profile_checks witness_sha256));
my $ties=sheet('ties',qw(group run start ua literal_changed first_parent indexed pairs current wide indexed2 endpoint work topology final_topology));
my $rounds=sheet('rounds',qw(run round direct direct_tree measured reserve work_at side_work disposition exchange_id selected pruned private_rules tie distinct exchange_tree));
my $curve=sheet('checkpoints',qw(group run budget event tree));
my $usage=sheet('incidence',qw(group run owner private at_shared at_start start_shared at_end end_shared retained retained_shared acquired));
my $shared=sheet('shared',qw(run baseline round kind event baseline_event same_parent same_output same_work));
my (%events,%hashes,%topos,%final);
my @runs=qw(founders-single founders-live founders-protected control-single control-protected founder-5 founder-9 omit-7 omit-8 literal-5 literal-9 founder-12 founder-18 scout-middle scout-wide);
push @runs,qw(other-5 other-9) if $full;
for my $name (@runs) {
    my $old = ($name eq 'founders-single'||$name eq 'founders-live');
    my $base=$old ? "$r14/".substr($name,9) : "$root/$name";
    my $replay="$base-replay";
    next if $partial && !-s "$replay/SHA256SUMS";
    validated($replay);
    my $r=decode_json(data("$base/run/RESULT.json"));
    my $e=$events{$name}=$r->{founders}{events};
    my $t=$r->{trajectory};
    my $g=group($name);
    my $is_tie=($g ne 'control' && $g ne 'founders');
    my $label=$is_tie?$name:$g;
    $label=~s/^literal-/founder-/;
    die "source $name" unless hashfile("$base/run/source.pb") eq $source{$label};
    if (!$old && !$is_tie) {
        my $pin=$name eq 'control-single'?"$base-proof":"$replay/proof-replay";
        validated($pin);
        my $check=decode_json(data("$pin/checked.json"));
        die "witness $name" unless $check->{verified} && $check->{upper_bound}==$r->{upper_bound} &&
            $check->{actual_ua}==$r->{actual_UA} && $check->{witness_sha256} eq hashfile("$base/run/witness.pb") &&
            $check->{observations_sha256} eq $r->{observations_sha256} &&
            $check->{reference_sha256} eq $r->{reference_sha256};
    }
    my $cap=$is_tie?12_000_000_000:30_000_000_000;
    die "budget $name" unless $t->{work_limit}==$cap && $r->{founders}{round_limit}==($g eq 'other'?1:$is_tie?3:6);
    my @profile=split /\n/,data("$replay/profiles.tsv");
    my @literals=split /\n/,data("$replay/literals.tsv");
    die "replay count" unless @profile==@literals;
    my %semantic;
    for my $i (0..$#profile) {
        my ($label,$path,$total,$ua,$hash)=split /\t/,$literals[$i];
        my ($index,$score,$charge,undef,undef,undef,$literal,$topology)=split /\t/,$profile[$i];
        die "score $label" unless $index==$i && $score==$total && $charge==$ua;
        next unless $label=~/^event-(\d+)$/;
        my $id=$1;
        die "event $id" unless $e->[$id]{verified} && $e->[$id]{total}==$total && $e->[$id]{actual_UA}==$ua;
        $semantic{$id}=$literal; $topos{$name}{$id}=$topology; $hashes{$name}{$id}=$hash;
    }
    my ($wall,$user,$sys)=split ' ',data("$base/time");
    my $score=$final{$name}=$r->{upper_bound};
    row($summary,$g,$name,$e->[0]{total},$score,$r->{actual_UA},$e->[0]{total}-$score,$score-52783,$r->{stop},
        $t->{work},$t->{audit_work},$r->{profile_work},$wall,sprintf('%.3f',$user+$sys),scalar @profile,hashfile("$base/run/witness.pb"));
    my @budgets=$is_tie ? (2e9,4e9,6e9,8e9,9.6e9) : map {2e9*$_} 0..12;
    my ($at,$cost,$best)=(0,0,$e->[0]{total});
    for my $budget (@budgets) {
        while ($at<@$e) {
            my $item=$e->[$at];
            my $paid=$item->{work}+$item->{selection_work}+$item->{publication_work};
            last if $cost+$paid>$budget;
            $cost+=$paid;
            $best=$item->{total} if $item->{verified} && $item->{total}<$best;
            die "prefix $name $at" if exists $item->{best_at} && ($best!=$item->{best_at} || $cost!=$item->{work_at});
            ++$at;
        }
        row($curve,$g,$name,sprintf('%.0f',$budget),$at-1,$best);
    }
    die "unaccounted event $name" unless $at==@$e && $best==$score && $cost==$t->{work};
    if ($is_tie) {
        my $start=($g eq 'literal' || $g eq 'other')?0:1;
        die "incorrect literal option $name" unless !!$t->{literal_start}==($start==0);
        die "unexpected assignment" if $topos{$name}{0} ne $topos{$name}{1} ||
            $e->[1]{total}!=$e->[0]{total} || $e->[2]{parents}[0]!=$start;
        my @menu=qw(indexed pairs current wide);
        my @s=map {my $k=$_; my $v=$e->[$k]; die "sequence" if $v && $v->{kind} ne $menu[($k-2)%4];
            (!$v || (!$v->{verified} && $v->{stop} ne 'completed_declared_menu'))?'-':$v->{best_at}} 2..6;
        my $end=(split /\t/,$profile[-1])[7];
        row($ties,$g,$name,$e->[0]{total},$e->[0]{actual_UA},0+($semantic{0} ne $semantic{1}),$start,
            @s,$score,$cost,$topos{$name}{0},$end);
    }
    if ($t->{arm} eq 'protected') {
        my $prior=$e->[1]{work_at};
        my $peak=0;
        for my $c (@{$r->{protected_rounds}}) {
            my $round=$c->{round};
            my ($d,$measured,$reserve,$after,$side)=@$c{qw(direct direct_measured_work direct_reserve_work work_at side_work)};
            $peak=$measured if $measured>$peak;
            my @jobs=grep {$_->{round}==$round && ($_->{side} || $_->{kind} eq 'exchange')} @$e;
            my $charged=0;
            for (@jobs) {
                die "inconsistent reservation" if $_->{direct_reserve_work}!=$reserve;
                $charged+=$_->{work}+$_->{selection_work}+$_->{publication_work};
            }
            die "reserve $name $round" unless $after==$prior+$measured && $charged==$side &&
                (!$reserve || $peak==$reserve) && (!$side || $after+$side+$reserve<=24e9);
            $prior=$after+$side;
            my ($x)=grep {$_->{kind} eq 'exchange'} @jobs;
            my @ex=('-') x 7;
            if ($x) {
                @ex[0..3]=($x->{id},map { @{$x->{$_}} ? join(',',@{$x->{$_}}) : '-' } qw(parents pruned private_partitions));
                if ($x->{verified}) {
                    my $expected=0+($x->{total}==$e->[$d]{total});
                    my $changed=0+($topos{$name}{$d} ne $topos{$name}{$x->{id}});
                    die 'exchange mismatch' if $x->{direct}!=$d || $x->{tied_direct}!=$expected ||
                        ($t->{audited} && $x->{different_topology}!=$changed);
                    @ex[4..6]=($expected,$changed,$x->{total});
                }
            }
            row($rounds,$name,$round,$d,$e->[$d]{total},$measured,$reserve,$after,$side,$c->{disposition},@ex);
        }
        for my $v (@$e) {
            # The post-pilot build permits a retry after a censored sibling.
            # Flag such cases for manual review if any occur in the pilot.
            next unless $v->{side} && !$v->{verified} && $v->{stop} ne 'completed_declared_menu';
            warn "$name: inspect censored sibling $v->{id} ($v->{stop}) before transferring result\n";
        }
        my $ref="$g-single";
        for my $v (@$e) {
            next if $v->{side} || !$v->{id} || $v->{kind} eq 'exchange';
            my ($u)=grep {$_->{round}==$v->{round} && $_->{kind} eq $v->{kind}} @{$events{$ref}};
            next unless $u;
            my $same=$hashes{$ref}{$u->{parents}[0]} eq $hashes{$name}{$v->{parents}[0]};
            my $match=($v->{verified} && $u->{verified}) ? $hashes{$ref}{$u->{id}} eq $hashes{$name}{$v->{id}} : $v->{stop} eq $u->{stop};
            my $paid=($v->{work}+$v->{publication_work})==($u->{work}+$u->{publication_work});
            row($shared,$name,$ref,$v->{round},$v->{kind},$v->{id},$u->{id},0+$same,0+$match,0+$paid);
        }
    }
}
for my $g (qw(first literal second scouts other)) {
    next if !$full && $g eq 'other';
    my $dir="$root/$g-history";
    next if $partial && !-s "$dir/SHA256SUMS";
    validated($dir);
    my (%starts,%ends,%counts,%distinct);
    for (split /\n/,data("$dir/history.tsv")) {
        next if /^group\t/;
        my @v=split /\t/;
        my ($group,$run,$id,$score,$owner)=@v;
        die 'history' unless $group eq $g && $events{$run}[$id]{total}==$score;
        $starts{$run}{$owner}=[@v[5..8]] if !$id;
        $ends{$run}{$owner}=[@v[7..11]];
        $counts{$run}=$score;
    }
    for my $run (sort keys %starts) {
        die 'terminal' unless $counts{$run}==$final{$run};
        die 'duplicate topology' if $distinct{$topos{$run}{0}}++;
        for my $owner (sort keys %{$starts{$run}}) {
            row($usage,$g,$run,$owner,@{$starts{$run}{$owner}},@{$ends{$run}{$owner}});
        }
    }
}
