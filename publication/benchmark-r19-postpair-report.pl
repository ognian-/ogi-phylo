#!/usr/bin/env perl
# Replay R19 assisted Startmat costs and scores after both release jobs seal.
use strict;
use warnings;
use Cwd qw(abs_path getcwd);
use JSON::PP qw(decode_json);
use Digest::SHA;
@ARGV==3 or die "usage: $0 RESULTS OUT {select|NEW_REPORT_DIRECTORY}\n";
my ($a,$base,$out)=(abs_path($ARGV[0]),abs_path($ARGV[1]),$ARGV[2]);
my $obs='d3546abc251dcf8e9619a4111544120e9f74f8efce585a6fdcdff8e9af30c65b';
my $ref='cda82fbabbb49c02998325494f1f32c8a004ef3d3a99d277389fafdcca5ab7cc';
my $raw='8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620';
my $bin='21415e4d94072777ca9c51514c73a587b22a203ca97eee1f9ad70d48091a9c55';
my $e="$a/larch3-r19.FpyeaYQr";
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
row('comparison',qw(trial source donor exchange indexed pairs current wide ua first_gain first_metered_work final_gain_work sum_metered_work exchange_wall_s continuation_wall_s sum_wall_s sum_cpu_s final_sha256));
sub cost {
    my ($name,@charges)=@_;
    my $dir="$base/$name";
    my ($cpu)=data("$dir/affinity")=~/list: (\d+)\s*$/ or die "$name affinity";
    die "$name CPU" unless $cpu=~/^[0246]$/;
    my ($rc)=lines("$dir/code");
    my ($wall,$time)=times_s("$dir/time");
    row('costs',$name,$cpu,$rc,$wall,$time,@charges[0..5]);
    return ($wall,$time);
}
for my $group (qw(cr rc cc rr)) {
    my $d="$base/read-$group";
    verify($d);
    my (@checked,%seen);
    my $work=0;
    for (lines("$d/stdout")) {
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
        same(sha("$base/$file"),$hash,"$file bytes");
        if ($seen{$id}) {same($seen{$id},$hash,"$file duplicate")}
        else {
            row('checked',$group,$id,$file,$hash,@$ck);
            $seen{$id}=$hash;
        }
        $file=~s{/run/}{/} or die "$file path";
        die "$file duplicate file" if $tree{$file};
        $tree{$file}=[$hash,@$ck];
    }
    same(scalar keys %seen,scalar @checked,'readback coverage');
    cost("read-$group",undef,undef,undef,undef,undef,$work);
}
row('parents',qw(panel trial binary_sha256 source_sha256 witness_sha256 total ua lower solve_wall_s solve_cpu_s replay_wall_s replay_cpu_s));
my %parent;
for my $panel (qw(cold repeat)) {
    my $id=substr($panel,0,1);
    my $p="$e/$panel/Startmat";
    my $j=receipt("$p/replay.json");
    same($j->{verified},1,"$panel verified");
    same($j->{source_sha256},$raw,"$panel source");
    my ($header,$values)=lines("$p/run.tsv");
    my @keys=split /\t/,$header;
    my %q; @q{@keys}=split /\t/,$values;
    same($q{binary_sha256},$bin,"$panel executable");
    my $t=$tree{"direct-$id/source.pb"};
    same($t->[0],$j->{witness_sha256},"$panel witness");
    same($t->[1],$j->{witness_total},"$panel total");
    same($t->[2],$j->{actual_UA},"$panel UA");
    $parent{$id}=$t;
    row('parents',$panel,$q{trial},$bin,$raw,@$t[0..2],$j->{lower_bound},
        map {sprintf('%.6f',$_)} ($q{solve_wall_ns}/1e9,($q{solve_user_us}+$q{solve_system_us})/1e6,
            $q{replay_wall_ns}/1e9,($q{replay_user_us}+$q{replay_system_us})/1e6));
}
my ($winner,$lowest)=('none',$parent{c}[1]<$parent{r}[1]?$parent{c}[1]:$parent{r}[1]);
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
    ($winner,$lowest)=($job,$w->[1]) if $w->[1]<$lowest;
    return $j;
}
my @menu=qw(incumbent assignment indexed pairs current wide);
for my $id (qw(cr rc cc rr c r)) {
    my $has_x=length($id)>1;
    my $job=($has_x?'continue':'direct')."-$id";
    my $xjob="exchange-$id";
    my ($source,$donor);
    my ($start,$exchange,$first,$to_first,$to_final,$xwall,$xcpu,$meter,$r);
    if ($has_x) {
        my $j=optimizer($xjob);
        my ($l,$rgt)=split //,$id;
        same($j->{settings}{donors},1,"$id donor count");
        same($tree{"$xjob/source.pb"}[0],$parent{$l}[0],"$id first");
        same($tree{"$xjob/input-0.pb"}[0],$parent{$rgt}[0],"$id second");
        ($source,$donor)=($parent{$l}[1],$parent{$rgt}[1]);
        $start=$source<$donor?$source:$donor;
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
        ($xwall,$xcpu)=cost($xjob,$j->{profile_work},$meter,0);
        same($tree{"$job/source.pb"}[0],$tree{"$xjob/exchange.pb"}[0],"$job source");
    } else {
        $source=$start=$parent{$id}[1];
        $xcpu=$meter=0;
    }
    my $j=optimizer($job);
    same($j->{settings}{donors},0,"$id no donors");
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
    my ($wall,$cpu)=cost($job,$j->{profile_work},$spent,$t->{audit_work});
    row('comparison',$id,$source,$donor,$exchange,(map {$events->[$_]{best_at}} 2..5),$j->{actual_UA},$first,$to_first,$to_final,$meter+$spent,
        $xwall,$wall,sprintf('%.3f',$wall+($xwall//0)),sprintf('%.3f',$cpu+$xcpu),$tree{"$job/witness.pb"}[0]);
}
# The two eligible parents set the threshold. On equal best scores keep
# the first publication in the fixed comparison order above.
if ($out eq 'select') {
    print "$winner\n";
    exit 0;
}
system('sha256sum','-c','--quiet',"$base/parents.sha256")==0 or die "parent pins";
same(data("$base/selection"),"$winner\n",'issuance policy');
if ($winner ne 'none') {
    verify("$base/issue");
    verify("$base/verify");
    my $j=receipt("$base/issue/stdout");
    my $v=receipt("$base/verify/stdout");
    my $w=$tree{"$winner/witness.pb"};
    same($v->{verified},1,'proof replay');
    same($v->{source_sha256},$raw,'proof founder');
    same($v->{proof_sha256},sha("$base/issue/run/proof.txt"),'proof file');
    same($v->{witness_sha256},$w->[0],'proof witness');
    same($v->{upper_bound},$w->[1],'proof total');
    same($v->{actual_ua},$w->[2],'proof UA');
    same($j->{$_},$v->{$_},"issued $_") for qw(source_sha256 proof_sha256 witness_sha256 lower_bound upper_bound actual_ua);
    cost('issue',undef,undef,undef,$j->{work},$j->{verify_work});
    cost('verify',undef,undef,undef,undef,$v->{verify_work});
    row('proof',qw(trial lower upper ua gap version proof_sha256 witness_sha256 observations_sha256 reference_sha256));
    row('proof',$winner,@$v{qw(lower_bound upper_bound actual_ua gap proof_version proof_sha256 witness_sha256 observations_sha256 reference_sha256)});
} else {die 'unexpected proof' if -e "$base/issue" || -e "$base/verify"}
mkdir $out or die "$out $!";
for my $k (sort keys %tables) {
    open my $g,'>',"$out/R19-postpair-$k.tsv" or die $!;
    print $g @{$tables{$k}};
    close $g or die $!;
}
