#!/usr/bin/env perl
# Reconcile the Startmat optimizer receipts, independent readbacks and
# paired censuses. All input paths refer to the original research archive.
use strict;
use warnings;
use Cwd qw(abs_path getcwd);
use JSON::PP qw(decode_json);
@ARGV == 2 or die "usage: $0 STARTMAT_DIRECTORY NEW_DIRECTORY\n";
my ($base,$out) = (abs_path($ARGV[0]),$ARGV[1]);
sub read_all {open my $f,'<',$_[0] or die "$_[0] $!";local $/;return scalar <$f>}
sub lines {split /\n/,read_all($_[0])}
sub same {
    my ($x,$y,$name)=@_;
    die "$name mismatch\n" unless defined($x) && defined($y) && $x eq $y;
}
sub check {
    my $wd=getcwd;
    chdir $_[0] or die "$_[0] $!";
    my @lists=('SHA256SUMS');
    push @lists,'inputs.sha256' if -f 'inputs.sha256';
    system('sha256sum','-c','--quiet',@lists)==0 or die "$_[0] checksums";
    chdir $wd or die $!;
}
my %tables;
sub row {
    my $key=shift;
    push @{$tables{$key}},join("\t",map {defined($_) ? $_ : '-'} @_)."\n";
}
row('',qw(run cpus binary_sha256 input current wide winner ua stop intake_work trajectory_work audit_work wall_s cpu_s replayed replay_work witness_sha256));
row('-events',qw(run id parents kind side total ua best_at stop work selection_work publication_work work_at wall_ns literal_sha256 topology_sha256));
my @worker=qw(leader slot seed width input_total TOTAL actual_UA checked capped censored lease_ns scan_ns wall_ns radius
              effective_radius full_passes pulse_limit drift_started drift_completed pairs_considered strict_gains);
row('-workers','run','requested_leader_s',@worker);
row('-census',qw(scout view side mode producer shared_alternatives retained opposite neither opposite_cover_ids));
my @details=qw(rank alternatives contracted_changes contracted_change leaves cover_hash original_arity donor_arity original_contracted donor_contracted);
row('-rules','run',@details,qw(contracted_cover leader_presence scout_presence screen_work replacement_work assignment_work
                               path_limit literal_work literal_current normalized_work normalized_current family_work stop));
my (%receipt,%readback);
for my $name (qw(leader-literal leader-normalized scout1-literal scout1-normalized scout2-literal scout2-normalized
                 short long scout1-r1 scout1-r2 scout2-r1 scout2-r2)) {
    my $d="$base/$name";
    check($d);
    check("$d-replay");
    my $j=$receipt{$name}=decode_json(read_all("$d/run/RESULT.json"));
    my $t=$j->{trajectory};
    my $e=$j->{founders}{events};
    same($j->{observations_sha256},'d3546abc251dcf8e9619a4111544120e9f74f8efce585a6fdcdff8e9af30c65b',"$name observations");
    same($j->{reference_sha256},'cda82fbabbb49c02998325494f1f32c8a004ef3d3a99d277389fafdcca5ab7cc',"$name reference");
    same($j->{settings}{seed},799403361,"$name seed");
    same($j->{founders}{round_limit},1,"$name rounds");
    same($t->{audited},1,"$name audit");
    my ($hash)=read_all("$d/inputs.sha256")=~/^([0-9a-f]{64})  / or die "$name binary";
    my ($cpus)=read_all("$d/affinity")=~/list: ([0-9,-]+)\n\z/ or die "$name affinity";
    my ($wall,$user,$sys)=split ' ',read_all("$d/time");
    my %checked;
    my $replay_work=0;
    for (lines("$d-replay/checked.tsv")) {
        my ($key,$file,$score,$ua,$bytes,$cost,$literal,$topology)=split /\t/;
        $key=~s/^event-/e/;
        die "duplicate $name $key" if $checked{$key};
        die "missing readback charge $name $key" unless $cost=~/^[0-9]+$/;
        $replay_work+=$cost;
        $checked{$key}=[$file,$score,$ua,$bytes,$literal,$topology];
    }
    $readback{$name}=\%checked;
    my ($best,$spent)=(59466,0);
    for my $i (0..$#$e) {
        my $x=$e->[$i];
        die "$name incomplete event $i" unless $x->{verified} && $i==$x->{id};
        my $r=$checked{"e$i"} or die "unverified $name $i";
        same(join("\t",@$r[0..2]),join("\t",@$x{qw(path total actual_UA)}),"$name $i");
        $spent+=$x->{work}+$x->{selection_work}+$x->{publication_work};
        $best=$x->{total} if $x->{total}<$best;
        same($x->{work_at},$spent,"$name cost");
        same($x->{best_at},$best,"$name best");
        my $parents=@{$x->{parents}} ? join(',',@{$x->{parents}}) : '-';
        row('-events',$name,$i,$parents,
            @$x{qw(kind side total actual_UA best_at stop work selection_work publication_work work_at wall_ns)},@$r[4,5]);
    }
    same($spent,$t->{work},"$name trajectory");
    same($best,$j->{upper_bound},"$name final");
    same($checked{winner}[1],$best,"$name replay");
    same($checked{winner}[2],$j->{actual_UA},"$name UA");
    same($checked{winner}[4],$j->{best_checked}{literal_sha256},"$name literal");
    my $i=$j->{plateau_ran}?3:4;
    same($e->[$i]{kind},'current',"$name third producer");
    same($e->[$i+1]{kind},'wide',"$name fourth producer");
    row('',$name,$cpus,$hash,$e->[0]{total},$e->[$i]{total},$e->[$i+1]{total},$best,
        @$j{qw(actual_UA stop profile_work)},@$t{qw(work audit_work)},$wall,sprintf('%.3f',$user+$sys),
        scalar keys %checked,$replay_work,$checked{winner}[3]);
    if ($j->{plateau_ran}) {
        for (lines("$d/run/search/LEDGER.jsonl")) {
            my $w=decode_json($_);
            next unless $w->{event} eq 'spr-worker';
            row('-workers',$name,$j->{settings}{leader_seconds},@$w{@worker});
        }
    }
}

# The census dictionary is local to each scout pair and view. A cover with
# two differing named child partitions contributes one row per owner.
for my $scout (qw(scout1 scout2)) {
    my $d="$base/$scout-census";
    my @files=lines("$d/files.tsv");
    my @work=lines("$d/work");
    my @names=("leader-literal-0","$scout-literal-0","leader-normalized-1","$scout-normalized-1");
    for my $side ('leader',$scout) {
        for my $mode (qw(literal normalized)) {push @names,map {"$side-$mode-$_"} 2..5}
    }
    same(scalar @files,scalar @names,"$scout entries");
    for my $i (0..$#names) {
        my ($col,$label,$path,$score,$ua,$sha,$top)=split /\t/,$files[$i];
        same("$col $label","$i $names[$i]","$scout columns");
        my ($name,$num)=$label=~/^(.*)-(\d+)$/;
        my $r=$readback{$name}{"e$num"};
        same("$score $ua $sha $top",join(' ',@$r[1,2,3,5]),"$scout $label");
        same($work[$i],join("\t",$i+1,$score,$ua),"$scout census score");
    }
    my %pair;
    for (lines("$d/rows.tsv")) {
        next if /^view\t/;
        my ($view,$owner,$cover,$rule,$n,$arity,$shared,$mask)=split /\t/;
        next unless $shared;
        die "bad mask $scout" unless $mask=~/^[01]{20}$/ && substr($mask,0,2) eq ($owner==1?'10':'01');
        die "duplicate $cover" if $pair{$view}{$cover}{$owner};
        $pair{$view}{$cover}{$owner}={names=>$n,arity=>$arity,mask=>$mask};
    }
    for my $view (qw(raw contracted)) {
        my $pairs=$pair{$view};
        for my $i (4..$#names) {
            my ($side,$mode,$step)=split /-/,$names[$i];
            my $owner=$side eq 'leader'?1:2;
            my ($own,@other)=(0);
            for my $id (sort {$a<=>$b} keys %$pairs) {
                my $p=$pairs->{$id};
                same($p->{1}{names},$p->{2}{names},"$scout cover $id");
                my ($x,$y)=map {substr($p->{$_}{mask},$i,1)} ($owner,3-$owner);
                die "two partitions at $id" if $x && $y;
                $own+=$x;
                push @other,$id if $y;
            }
            my $count=scalar keys %$pairs;
            row('-census',$scout,$view,$side,$mode,$step-1,$count,$own,scalar @other,
                $count-$own-@other,@other?join(',',@other):'-');
        }
    }
    for my $rank (1,2) {
        my $name="$scout-r$rank";
        my $j=$receipt{$name};
        my ($f,$e)=($j->{family},$j->{founders}{events});
        my $r=$f->{replacement};
        same($r->{rank},$rank,"$name rank");
        same($r->{alternatives},scalar keys %{$pair{raw}},"$name alternatives");
        same($f->{stop},'compared',"$name comparison");
        for my $i (0..5) {
            same($readback{$name}{"e$i"}[3],$readback{'leader-literal'}{"e$i"}[3],"$name direct bytes $i");
        }
        same($readback{$name}{e6}[3],$readback{"$scout-literal"}{e0}[3],"$name donor");
        same($readback{$name}{e7}[5],$readback{$name}{e8}[5],"$name reassignment topology");
        same($f->{direct_work}+$f->{work},$j->{trajectory}{work},"$name direct and family");
        same($f->{work},$f->{screen_work}+$e->[7]{work}+$e->[8]{work}+
             $f->{literal}{work}+$f->{normalized}{work},"$name family charges");
        # Only identify the cover if exactly one contracted pair has this
        # size and these two arities. Dictionary IDs are never hash values.
        my $p=$pair{contracted};
        my @hits=grep {$r->{contracted_change} && $p->{$_}{1}{names}==$r->{leaves} &&
                       $p->{$_}{1}{arity}==$r->{original_contracted} &&
                       $p->{$_}{2}{arity}==$r->{donor_contracted}} keys %$p;
        my @link=@hits==1 ? ($hits[0],map {$p->{$hits[0]}{$_}{mask}} 1,2) : ('-') x 3;
        row('-rules',$name,@$r{@details},@link,$f->{screen_work},$e->[7]{work},$e->[8]{work},$f->{lease},
            @{$f->{literal}}{qw(work total)},@{$f->{normalized}}{qw(work total)},@$f{qw(work stop)});
    }
}
mkdir $out or die "$out $!";
for my $key (sort keys %tables) {
    open my $f,'>',"$out/R18-founder$key.tsv" or die $!;
    print $f @{$tables{$key}};
    close $f or die $!;
}
