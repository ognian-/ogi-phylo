#!/usr/bin/env perl
# Replay one native horizon against independently checked R15 processes.
use strict;
use warnings;
use JSON::PP qw(decode_json);
use Digest::SHA;
use File::Basename qw(basename dirname);
use FindBin;
use Cwd qw(abs_path getcwd);

@ARGV == 2 or die "usage: $0 ARCHIVE_ROOT HORIZON_DIR\n";
my ($A, $d) = map { abs_path($_) } @ARGV;
my ($H,$run,$name) = (dirname($d),"$d/run",basename($d));
my ($g,$action) = $name =~ /^(late|frontier|portfolio|donors)-(horizon|reverse|13b)$/ or die "trial name";
my $family_limit=$action eq '13b' ? 13_000_000_000 : 12_000_000_000;
my $seconds=$action eq '13b' ? 1150 : 3600;
my $check = "$A/larch3-r14.Gf6cTdtK/founder/checker/check";
my $source = "$A/larch3-r12.SDetaCcP/startmat/founders/source.pb";
my $out = "$d-replay";
sub digest {
    open my $in,'<:raw',$_[0] or die "$_[0] $!";
    return Digest::SHA->new(256)->addfile($in)->hexdigest;
}
sub slurp {
    open my $in,'<',$_[0] or die "$_[0] $!";
    local $/;
    return scalar <$in>;
}
sub tab { join("\t",@_)."\n" }
sub eqv {
    my ($a,$b,$what)=@_;
    die "$name $what: ".($a//'?')." vs ".($b//'?')."\n" unless defined($a) && defined($b) && "$a" eq "$b";
}
sub validate {
    my $cwd=getcwd();
    chdir $_[0] or die "$_[0] $!";
    system('sha256sum','--quiet','-c','SHA256SUMS') == 0 or die 'trial manifest';
    system('sha256sum','--quiet','-c','inputs.sha256') == 0 or die 'trial inputs';
    chdir $cwd or die $!;
}
validate($d);
eqv(digest($source),'8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620','source');
eqv(digest($check),'02d5bf285eb428e5fcfcda17c53683ef8cd5263d9f6ebc9624d8eb168abe1b16','checker');
my $j = decode_json(slurp("$run/RESULT.json"));
my ($t,$f,$e,$s)=($j->{trajectory}, $j->{family}, $j->{founders}{events}, $j->{settings});
eqv($j->{observations_sha256},'d3546abc251dcf8e9619a4111544120e9f74f8efce585a6fdcdff8e9af30c65b','observations');
eqv($j->{reference_sha256},'cda82fbabbb49c02998325494f1f32c8a004ef3d3a99d277389fafdcca5ab7cc','reference');
eqv($t->{arm},'horizon','mode');
eqv($t->{work_limit},12000000000+$family_limit,'total cap');
eqv($f->{direct_limit},9600000000,'primary cap');
eqv($f->{work_limit},$family_limit,'family cap');
eqv($f->{direct_work}+$f->{work},$t->{work},'total work');
eqv($j->{founders}{round_limit},1,'rounds');
eqv($f->{horizon},3,'horizon');
eqv($f->{direct_start},0,'direct start');
die "conditions" unless $s->{refine} && $s->{threads}==1 && $s->{seconds}==$seconds && $s->{memory_mib}==8192 &&
    !$j->{plateau_ran} && $t->{literal_start} && $t->{audited} && !$t->{leader_drift} &&
    $f->{work}<=$f->{work_limit} && $f->{direct_work}<=$f->{direct_limit} &&
    $t->{audit_work}<=2400000000 && $f->{direct_measured} && $f->{screened};

my @labels = $g eq 'late' ? qw(- ascending wide) : qw(- 1 2);
my @order = ($g eq 'portfolio' || $g eq 'donors') ? (2,1) : (1,2);
@order=reverse @order if $action eq 'reverse';
push @order,3 if $g eq 'portfolio';
my @hash;
for (split /\n/, slurp("$FindBin::Bin/benchmark-r16-startmat-inputs.tsv")) {
    my ($group,$i,$h)=split /\t/;
    $hash[$i]=$h if $group eq $g;
}
eqv(scalar @order,scalar @{$f->{inputs}},'input count');
eqv(scalar @order,$s->{donors}+1,'donor count');
for my $k (0..$#order) {
    my $file="$run/".($k?'input-'.($k-1).'.pb':'source.pb');
    eqv(digest($file),$hash[$order[$k]],'tree identity');
    my $item=$f->{inputs}[$k];
    eqv($item->{id}, $k ? 5+$k : 0, 'panel position');
    eqv($item->{total},$e->[$item->{id}]{total},'panel score');
    my $base=$f->{inputs}[0];
    my $pred=$item->{private_partitions}-$base->{private_partitions}+2*($base->{total}-$item->{total});
    eqv($item->{forecast},$pred>0?$pred:0,'prediction');
}
my $work=0;
my @paths;
my $best=$e->[0]{total};
for my $i (0..$#$e) {
    my $x=$e->[$i];
    eqv($x->{id},$i,'id');
    eqv(0+$x->{side},$i>=6?1:0,'branch');
    $work+=$x->{work}+$x->{publication_work}+$x->{selection_work};
    eqv($work,$x->{work_at},'event work');
    if ($x->{verified}) {
        die 'unexpected path' unless $x->{path}=~/\A(?:source|input-\d+|founder-\d+)\.pb\z/;
        push @paths,[$i,$x->{path},$x->{total},$x->{actual_UA}];
        $best=$x->{total} if $x->{total}<$best;
    } elsif ($x->{stop} ne 'completed_declared_menu') {
        die 'unexpected censored step' unless $x->{side} && $f->{stop} eq 'paired_limit' &&
            grep { !$_->{complete} && $i==$_->{first}+$_->{calls} } ($f->{literal},$f->{normalized});
    }
    eqv($x->{best_at},$best,'best');
}
eqv($work,$t->{work},'charged events');
eqv($best,$j->{upper_bound},'incumbent');
eqv($e->[4]{work_at},$f->{direct_horizon_work},'direct checkpoint');
eqv($e->[4]{best_at},$f->{direct_total},'direct checkpoint total');
eqv($e->[5]{work_at},$f->{direct_work},'direct ledger');
eqv($e->[5]{best_at},$f->{endpoint_total},'endpoint');
eqv($e->[5+$#order]{selection_work},$f->{screen_work},'screen');
push @paths,['winner','witness.pb',$best,$j->{actual_UA}];

# Same work and result bytes as a fresh source-only process, including
# non-improving calls. Mapped parents keep the two continuations separate.
my @cmp;
sub compare_events {
    my ($key,$parent,$mode,$direct) = @_;
    my $ref="$H/$g-$labels[$parent]-$mode/run";
    validate(dirname($ref));
    validate(dirname($ref).'-replay');
    my $x=decode_json(slurp("$ref/RESULT.json"))->{founders}{events};
    my @ids=$direct ? (0..5) : ($f->{nominee},$f->{assignment},$f->{$key}{first}..($f->{$key}{first}+$f->{$key}{calls}-1));
    for my $i (0..$#ids) {
        my ($a,$b)=($e->[$ids[$i]],$x->[$i]);
        eqv($a->{kind},$b->{kind},"$key kind $i") if $direct || $i>0;
        eqv($a->{verified},$b->{verified},"$key verified $i");
        eqv($a->{stop},$b->{stop},"$key stop $i");
        eqv($a->{work}+$a->{publication_work},$b->{work}+$b->{publication_work},"$key work $i");
        eqv(join(',',@{$a->{parents}}),join(',',map {$ids[$_]} @{$b->{parents}}),"$key parent $i");
        if ($a->{verified}) {
            eqv($a->{total},$b->{total},"$key score $i");
            eqv(digest("$run/$a->{path}"),digest("$ref/$b->{path}"),"$key bytes $i");
        }
        push @cmp,tab($key,$i,$ids[$i],$a->{kind},$a->{work}+$a->{publication_work},$a->{total}//'-',$a->{stop});
    }
}
compare_events('direct',$order[0],'literal',1);
if ($f->{stop} eq 'compared' || $f->{stop} eq 'paired_limit') {
    eqv($f->{nominee},6,'forecast leader');
    eqv($f->{forecast},$f->{inputs}[1]{forecast},'nominee');
    die 'nonpositive' unless $f->{forecast} && $f->{inputs}[1]{distinct} && $f->{inputs}[1]{novel_partitions};
    my $assignment=$e->[$f->{assignment}];
    eqv($f->{lease},int(($f->{work_limit}-$f->{screen_work}-$assignment->{work}-$assignment->{publication_work})/2),'leases');
    for my $mode (qw(literal normalized)) {
        my $b=$f->{$mode};
        my $last=$mode eq 'literal' ? $f->{normalized}{first}-1 : $#$e;
        my $expected=$b->{calls}+($b->{complete}?0:1);
        eqv($last-$b->{first}+1,$expected,'paid attempts');
        die "invalid $mode" unless $b->{work}<=$f->{lease} &&
            ($b->{complete} ? $b->{calls}==3 : $b->{calls}<3 && $f->{stop} eq 'paired_limit');
        eqv($b->{work},$e->[$last]{work_at}-$e->[$b->{first}-1]{work_at},'paired charge');
        eqv($b->{total},$e->[$b->{end}]{total},'paired checkpoint');
        compare_events($mode,$order[1],$mode,0);
    }
} else {
    eqv($f->{stop},'no_positive_forecast','decline');
    eqv($f->{work},$f->{screen_work},'decline charge');
    eqv($f->{forecast},0,'zero forecast');
    eqv($f->{nominee},0,'no nominee');
    eqv(scalar @$e,6+$#order,'no extra events');
}
mkdir $out or die "$out $!";
open my $cmp,'>',"$out/matched.tsv" or die $!;
print $cmp tab(qw(mode control_event event kind work total stop)),@cmp;
close $cmp or die $!;
my $path=$ENV{PATH};
local $ENV{PATH}='/nonexistent';
open my $verify,'-|',$check,$source,map { "$run/$_->[1]" } @paths or die $!;
open my $log,'>',"$out/checked.tsv" or die $!;
my $n=0;
while (<$verify>) {
    chomp;
    my ($idx,$total,$ua,$cost,$obs,$ref,$lit,$topo)=split /\t/;
    eqv($idx,$n,'profile index');
    my ($id,$file,$score,$actual)=@{$paths[$n++]};
    eqv($total,$score,'literal total');
    eqv($ua,$actual,'literal UA');
    eqv($obs,$j->{observations_sha256},'literal observations');
    eqv($ref,$j->{reference_sha256},'literal reference');
    eqv($lit,$j->{best_checked}{literal_sha256},'winner') if $id eq 'winner';
    print $log tab($id,$file,$total,$ua,digest("$run/$file"),$cost,$lit,$topo);
}
close $log or die $!;
close $verify or die "checker $!";
eqv($n,scalar @paths,'profiles');
open my $summary,'>',"$out/summary.tsv" or die $!;
my $header=tab(qw(run forecast direct3 literal3 normalized3 direct4 winner ua stop intake direct_work screen family_work audit direct_s family_s wall_s cpu_s replayed));
my ($wall,$user,$sys)=split /\s+/,slurp("$d/time");
my ($direct,$extra)=(0,0);
for (@$e) { if ($_->{side}) { $extra+=$_->{wall_ns} } else { $direct+=$_->{wall_ns} } }
my $row=tab($name,$f->{forecast},$f->{direct_total},$f->{literal}{complete}?$f->{literal}{total}:'-',
    $f->{normalized}{complete}?$f->{normalized}{total}:'-',
    $f->{endpoint_total},$best,$j->{actual_UA},$f->{stop},$j->{profile_work},$f->{direct_work},$f->{screen_work},
    $f->{work},$t->{audit_work},sprintf('%.3f',$direct/1e9),sprintf('%.3f',$extra/1e9),$wall,sprintf('%.3f',$user+$sys),$n);
print $summary $header,$row;
close $summary or die $!;
$ENV{PATH}=$path;
chdir $out or die $!;
open my $manifest,'>','SHA256SUMS' or die $!;
for my $file (qw(matched.tsv checked.tsv summary.tsv),"$d/SHA256SUMS",$check,$source) {
    print $manifest digest($file),"  $file\n";
}
close $manifest or die $!;
print $header,$row;
