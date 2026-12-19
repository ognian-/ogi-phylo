#!/usr/bin/env perl
# Reconcile R18 producer costs, independent R12 readbacks and proof replays.
use strict;
use warnings;
use Cwd qw(abs_path getcwd);
use JSON::PP qw(decode_json);
use Digest::SHA;
@ARGV==3 or die "usage: $0 RESULTS OUT NEW_REPORT_DIRECTORY\n";
my ($a,$base,$out)=(abs_path($ARGV[0]),abs_path($ARGV[1]),$ARGV[2]);
my $obs='d3546abc251dcf8e9619a4111544120e9f74f8efce585a6fdcdff8e9af30c65b';
my $ref='cda82fbabbb49c02998325494f1f32c8a004ef3d3a99d277389fafdcca5ab7cc';
my $raw='8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620';
my $bin='113594911cfcdafce71f9d44bb09d56e720c271e1a14e65ee3d30e7acd36173a';
my $e="$a/larch3-r18.5ojYkZo9";
sub sha {open my $f,'<:raw',$_[0] or die "$_[0] $!";return Digest::SHA->new(256)->addfile($f)->hexdigest}
sub data {open my $f,'<',$_[0] or die "$_[0] $!";local $/;return scalar <$f>}
sub lines {split /\n/,data($_[0])}
sub same {
    my ($x,$y,$name)=@_;
    die "$name: ".($x//'?')." vs ".($y//'?')."\n" unless defined($x) && defined($y) && $x eq $y;
}
sub verify {
    my $wd=getcwd;
    chdir $_[0] or die "$_[0] $!";
    system('sha256sum','-c','--quiet','SHA256SUMS','inputs.sha256')==0 or die "$_[0] checksums";
    chdir $wd or die $!;
}
sub times_s {
    my ($wall,$user,$sys)=split ' ',data($_[0]);
    return ($wall,sprintf('%.3f',$user+$sys));
}
sub receipt {
    my $path=shift;
    my $j=decode_json(data($path));
    same($j->{observations_sha256},$obs,"$path observations");
    same($j->{reference_sha256},$ref,"$path reference");
    return $j;
}
my (%tables,%tree);
sub row {
    my $key=shift;
    push @{$tables{$key}},join("\t",map {defined($_) ? $_ : '-'} @_)."\n";
}
row('checked',qw(group id first_path file_sha256 total ua work literal_sha256 topology_sha256));
row('costs',qw(job cpu rc wall_s cpu_s profile_work menu_work audit_work proof_work verify_work read_work));
row('events',qw(run stage path total ua stop products quotes work publication_work selection_work cumulative_work wall_ns file_sha256));
row('inputs',qw(run role path file_sha256));
sub inputs {
    my $name=shift;
    my @paths=grep {/\.pb$/} lines("$base/$name/inputs.sha256");
    # Drivers pin optional inputs first, then the source. Report in CLI order.
    unshift @paths,pop @paths;
    for my $i (0..$#paths) {
        my ($h,$path)=split /  /,$paths[$i],2;
        $path=~s{^\Q$base\E/}{comparison/} or $path=~s{^\Q$a\E/}{} or die "$name path";
        row('inputs',$name,$i?"donor-$i":'source',$path,$h);
    }
}
row('comparison',qw(trial start exchange indexed pairs current wide ua first_gain first_metered_work final_gain_work sum_metered_work merge_wall_s exchange_wall_s continuation_wall_s sum_wall_s sum_cpu_s final_sha256));
row('proofs',qw(trial lower upper ua gap version proof_sha256 witness_sha256 observations_sha256 reference_sha256));
sub cost {
    my ($name,$dir,$pre,@charges)=@_;
    my ($cpu)=data("$dir/affinity")=~/list: (\d+)\s*$/ or die "$name affinity";
    my ($rc)=lines("$dir/${pre}code");
    my ($wall,$time)=times_s("$dir/${pre}time");
    row('costs',$name,$cpu,$rc,$wall,$time,@charges[0..5]);
    return ($wall,$time);
}
my @families=qw(f2 f4 p0 ph p2 p4 q0 qh q2 q4);
for my $group ('pairs','inputs',@families) {
    my $d="$base/read-$group";
    verify($d);
    my (@checked,%seen);
    my $work=0;
    for (lines("$d/checked.tsv")) {
        my ($i,$score,$ua,$used,$o,$r,$lit,$topo)=split /\t/;
        same($i,scalar @checked,'readback index');
        same($o,$obs,'observations');
        same($r,$ref,'reference');
        $work+=$used;
        push @checked,[$score,$ua,$used,$lit,$topo];
    }
    for (lines("$d/files.tsv")) {
        my ($id,$hash,$file)=split /\t/;
        my $ck=$checked[$id] or die "$file missing";
        my $path=$file eq 'founder' ? "$e/cold/Startmat/solution/source.pb" :
                 $file=~m{^inputs/(.+)$} ? "$a/startmat-drift-delivery.sph8fovk/final-drift-s2000-420s-$1/final.native.pb" :
                 $file=~m{^union-\w+/comparison/(.+)$} ? "$base/$1" :
                 $file=~m{^union-\w+/(.+)$} ? "$a/$1" : "$base/".($file=~s{/}{/run/}r);
        same(sha($path),$hash,"$file bytes");
        if ($seen{$id}) {same($seen{$id},$hash,"$file duplicate")}
        else {
            row('checked',$group,$id,$file,$hash,@$ck);
            $seen{$id}=$hash;
        }
        die "$file duplicate file" if $tree{$file};
        $tree{$file}=[$hash,@$ck];
    }
    same(scalar keys %seen,scalar @checked,'readback coverage');
    cost("read-$group",$d,'',undef,undef,undef,undef,undef,$work);
}
same($tree{founder}[0],$raw,'raw source');
sub checked {
    my ($key,$x)=@_;
    my $t=$tree{$key} or die "$key missing";
    same($t->[1],$x->{total},"$key TOTAL");
    same($t->[2],$x->{actual_UA},"$key UA");
    return $t->[0];
}
sub optimizer {
    my $job=shift;
    my $dir="$base/$job";
    verify($dir);
    inputs($job);
    my ($h)=data("$dir/inputs.sha256")=~/^([0-9a-f]{64}) /;
    same($h,$bin,"$job binary");
    my $j=receipt("$dir/run/RESULT.json");
    same($j->{readback},'semantic',"$job readback");
    my $s=$j->{settings};
    same(join(',',@$s{qw(seed threads memory_mib seconds tbr_passes refine)}),'799403361,1,8192,1200,0,1',"$job settings");
    my $w=$tree{"$job/witness.pb"};
    same($w->[1],$j->{upper_bound},"$job witness");
    same($w->[2],$j->{actual_UA},"$job UA");
    same($w->[4],$j->{best_checked}{literal_sha256},"$job literal");
    return $j;
}
my @menu=qw(incumbent assignment indexed pairs current wide);
my %old=map {$_=>1} qw(66cbf3b858e369041d7c4e7408d4ac5909f3f7e9b3919ae608272f6f8e715e77
                       5c1c1747a1edb89ff078e5ba01c5514234df2c9c8f9f88664a3f978c632d318b
                       6318cf847c8392fe473de2af059a499dbc1e5d227ccb490c3228843d70766a6d);
for my $id (qw(a b aa bb ab ba c d cc dd cd dc),@families) {
    my $has_x=length($id)>1;
    my $job=($has_x?'continue':'direct')."-$id";
    my $xjob="exchange-$id";
    my ($merge_wall,$merge_cpu);
    my ($start,$exchange,$first,$to_first,$to_final,$xwall,$xcpu,$meter,$r);
    if ($has_x) {
        my $j=optimizer($xjob);
        my $d="$base/$xjob";
        $start=$tree{"$xjob/source.pb"}[1];
        my @inputs=lines("$d/inputs.sha256");
        my @initial=@inputs;
        shift @initial;
        my $source=pop @initial;
        same(substr($source,0,64),$tree{"$xjob/source.pb"}[0],"$id source");
        same(scalar @initial,$j->{settings}{donors},"$id donor count");
        for my $i (0..$#initial) {
            same(substr($initial[$i],0,64),sha("$d/run/input-$i.pb"),"$id donor $i");
        }
        if ($id=~/^([a-d])([a-d])$/) {
            my ($left,$right)=($1,$2);
            same($tree{"$xjob/source.pb"}[0],$tree{"direct-$left/source.pb"}[0],"$id first");
            same($tree{"$xjob/input-0.pb"}[0],$tree{"direct-$right/source.pb"}[0],"$id second");
            if ($left eq $right) {
                same($tree{"$xjob/exchange.pb"}[0],$tree{"direct-$left/founder-1.pb"}[0],"$id self");
                same($tree{"$xjob/exchange.pb"}[5],$tree{"$xjob/source.pb"}[5],"$id topology");
            }
        }
        if ($id=~/^q/) {
            my $u="$base/union-$id";
            verify($u);
            inputs("union-$id");
            ($merge_wall,$merge_cpu)=cost("union-$id",$u,'');
            same(sha("$u/source.pb"),sha("$d/run/input-0.pb"),"$id union");
            push @inputs,lines("$u/inputs.sha256");
        }
        if ($id=~/^[pq]/) {
            my @used=grep {$old{substr($_,0,64)}} @inputs;
            same(scalar @used,$id eq 'qh'?3:$id eq 'ph'?1:0,"$id older branch count");
            if ($id=~/([24])$/) {
                my $h=$tree{"continue-f$1/witness.pb"}[0];
                same(scalar(grep {index($_,"$h  ")==0} @inputs),1,"$id fresh tree");
            }
        }
        my $x=$j->{compact_exchange};
        $r=$j->{indexed_repair};
        die "missing exchange $id" unless $x->{verified};
        $meter=0;
        for my $item (['exchange',$x,'exchange.pb'],['indexed',$r,'repair.pb']) {
            my ($stage,$z,$path)=@$item;
            my $file=$z->{verified}?checked("$xjob/$path",$z):undef;
            same($z->{stop},'completed_declared_menu',"$xjob $stage") unless $file;
            $meter+=$z->{work}+($z->{publication_work}//0);
            row('events',$xjob,$stage,$file?$path:undef,@$z{qw(total actual_UA stop products quotes work publication_work)},0,$meter,undef,$file);
            if ($file && $z->{total}<$start) {
                ($first,$to_first)=($stage,$meter) unless $first;
                $to_final=$meter;
            }
        }
        $exchange=$x->{total};
        ($xwall,$xcpu)=cost($xjob,$d,'',$j->{profile_work},$meter,0);
        same($tree{"$job/source.pb"}[0],$tree{"$xjob/exchange.pb"}[0],"$job source");
    } else {
        $start=$tree{"$job/source.pb"}[1];
        $xcpu=$meter=0;
    }
    my $j=optimizer($job);
    my $t=$j->{trajectory};
    my $events=$j->{founders}{events};
    same(join(',',@$t{qw(arm literal_start audited work_limit)}),'single,1,1,12000000000',"$job policy");
    same($j->{founders}{round_limit},1,"$job rounds");
    same(scalar @$events,6,"$job calls");
    my ($spent,$best,$parent)=(0,$exchange//$start,0);
    for my $i (0..5) {
        my $z=$events->[$i];
        same($z->{id},$i,"$job id");
        same($z->{kind},$menu[$i],"$job kind");
        same(join(',',@{$z->{parents}}),$parent,"$job parent") if $i;
        $spent+=$z->{work}+$z->{publication_work}+$z->{selection_work};
        same($z->{work_at},$spent,"$job cost");
        my $file;
        if ($z->{verified}) {
            $file=checked("$job/$z->{path}",$z);
            if ($z->{total}<$best) {
                ($best,$parent)=($z->{total},$i);
                if ($best<$start) {
                    ($first,$to_first)=($z->{kind},$meter+$spent) unless $first;
                    $to_final=$meter+$spent unless $has_x && $i==2;
                }
            }
        } else {same($z->{stop},'completed_declared_menu',"$job $i")}
        same($z->{best_at},$best,"$job best");
        if ($has_x && $i==2) {
            same($z->{$_},$r->{$_},"$job indexed $_") for qw(verified stop work publication_work quotes);
            same($file,$tree{"$xjob/repair.pb"}[0],"$job indexed bytes") if $file;
        }
        row('events',$job,@$z{qw(kind path total actual_UA stop products quotes work publication_work selection_work work_at wall_ns)},$file);
    }
    same($spent,$t->{work},"$job menu charge");
    die "$job audit limit" if $spent+$t->{audit_work}>$t->{work_limit};
    same($best,$j->{upper_bound},"$job best");
    my ($wall,$cpu)=cost($job,"$base/$job",'',$j->{profile_work},$spent,$t->{audit_work});
    row('comparison',$id,$start,$exchange,(map {$events->[$_]{best_at}} 2..5),$j->{actual_UA},$first,$to_first,$to_final,$meter+$spent,
        $merge_wall,$xwall,$wall,sprintf('%.3f',$wall+($xwall//0)+($merge_wall//0)),sprintf('%.3f',$cpu+$xcpu+($merge_cpu//0)),$tree{"$job/witness.pb"}[0]);
}
row('acquisition',qw(run tree ua wall_s cpu_s tree_sha256 timer timer_sha256));
for my $tag (qw(cold repeat)) {
    my $name=$tag eq 'cold'?'c':'d';
    my $s="larch3-r18.5ojYkZo9/$tag/Startmat";
    my $j=receipt("$a/$s/solution/RESULT.json");
    same($j->{source_sha256},$raw,"$tag input");
    same($j->{witness_sha256},$tree{"direct-$name/source.pb"}[0],"$tag output");
    my (undef,$wall,$user,$sys)=split ' ',data("$a/$s/solve.time");
    row('acquisition',$name,@$j{qw(upper_bound actual_UA)},sprintf('%.6f',$wall/1e9),
        sprintf('%.6f',($user+$sys)/1e6),$j->{witness_sha256},"$s/solve.time",sha("$a/$s/solve.time"));
}
my $archive='startmat-drift-delivery.sph8fovk';
my $index=decode_json(data("$a/$archive/final-drift-s2000-comparison.json"));
for my $x (@{$index->{rows}}) {
    my $name="pair$x->{pair}-$x->{arm}";
    my $s="$archive/final-drift-s2000-420s-$name";
    my $m=decode_json(data("$a/$s/measurement.json"));
    same($m->{wall_seconds},$x->{wall_seconds},"$name timer");
    same($tree{"inputs/$name"}[0],$x->{native_sha256},"$name file");
    same($tree{"inputs/$name"}[1],$x->{total},"$name score");
    same($tree{"inputs/$name"}[2],$x->{ua},"$name UA");
    row('acquisition',$name,@$x{qw(total ua)},sprintf('%.6f',$m->{wall_seconds}),
        sprintf('%.6f',$m->{user_seconds}+$m->{system_seconds}),$x->{native_sha256},"$s/measurement.json",sha("$a/$s/measurement.json"));
}
for my $id (qw(ab dc)) {
    my $d="$base/certify-$id";
    verify($d);
    my $v=receipt("$d/verify.json");
    same($v->{verified},1,"$id verified");
    same($v->{lower_bound},52783,"$id lower");
    my $tree=$tree{"continue-$id/witness.pb"};
    same($v->{upper_bound},$tree->[1],"$id upper");
    same($v->{actual_ua},$tree->[2],"$id UA");
    same($v->{witness_sha256},$tree->[0],"$id witness");
    my $files=$id eq 'dc' ? "$d/run" : "$a/atg-ab.AcpRA1PF/proofs/Startmat/lower";
    same($v->{source_sha256},sha("$files/source.pb"),"$id source");
    same($v->{proof_sha256},sha("$files/proof.txt"),"$id proof");
    if ($id eq 'dc') {
        same($v->{source_sha256},$raw,'DC founder');
        my $j=receipt("$d/issue.json");
        same($j->{$_},$v->{$_},"DC issue $_") for qw(source_sha256 proof_sha256 witness_sha256 lower_bound upper_bound actual_ua);
        cost('issue-dc',$d,'issue.',undef,undef,undef,$j->{work},$j->{verify_work});
    }
    cost("verify-$id",$d,'verify.',undef,undef,undef,undef,$v->{verify_work});
    row('proofs',$id,@$v{qw(lower_bound upper_bound actual_ua gap proof_version proof_sha256 witness_sha256 observations_sha256 reference_sha256)});
}
mkdir $out or die "$out $!";
for my $k (sort keys %tables) {
    open my $g,'>',"$out/R19-startmat-$k.tsv" or die $!;
    print $g @{$tables{$k}};
    close $g or die $!;
}
