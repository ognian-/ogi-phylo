#!/usr/bin/env bash
# Audit the five fixed R17 literal-tree trials. The continuation inherits the
# last split trial's receipts and all three counters, including failed gains.
set -euo pipefail
export LC_ALL=C
[[ $# == 1 || ($# == 2 && $2 == --paired) ]] || { echo 'usage: benchmark-r17-integer-summary.sh ROOT [--paired]' >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(realpath -e -- "$1")
field(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
digest(){ sha256sum -- "$1" | cut -d' ' -f1; }
line(){ (IFS=$'\t'; printf '%s\n' "$*"); }
seconds(){ awk '{for(i=1;i<NF;i++) if($i=="--seconds") {s=$(i+1); n++}} END{if(n!=1 || s!~/^[1-9][0-9]*$/)exit 1;print s}' "$1"; }
cmd(){ printf '%q ' "$@"; }
identity='verified proof_version lower_bound upper_bound actual_ua observations_sha256 reference_sha256 source_sha256 proof_sha256 globally_optimal'
details='status solves pivots passes start_pass state_rows state_work startup_work branch_work interrupted_round last_pack_n last_pack_d guard_added'
line case arm step mode seconds cap work verify replay cumulative_work cumulative_verify cumulative_replay total_metered elapsed_ns replay_ns peak_bytes replay_peak_bytes starter_lower starter_blocks lower upper version $details refit_work source_sha256 proof_sha256 state_sha256 actual_ua observations_sha256 reference_sha256
trials=(d6-long d6-restart d7-long d7-restart)
if (( $# == 1 ));then trials+=(d7-next);fi
for trial in "${trials[@]}";do
    cd "$root/$trial"
    sha256sum --quiet -c trial.sha256 inputs.sha256
    sample=${trial%-*}
    arm=${trial#*-}
    pin=$(awk -v d="$sample" '$1==d{print $6,$9,$10}' "$here/benchmark-r16-release.tsv")
    read -r top obs ref <<<"$pin"
    read -r fingerprint binary <inputs.sha256
    if [[ -z ${build-} ]];then build=$fingerprint;fi
    [[ $build == "$fingerprint" && $top && $obs && $ref ]]
    n=$(wc -l <stages.tsv)
    if [[ $arm != next ]];then
        case $sample in
            d6) left=64000000000; middle=26000000000; literal=ef1bf1550cc004033bce4a72ba95790f54b68d70e0017328817c777a71eed9b5 ;;
            d7) left=128000000000; middle=58000000000; literal=4e77fbec019e801306ee8898da8e7259ba3a6c9ab77b7cef52c7a8ce950b347f ;;
        esac
        first=()
        if [[ $arm == restart ]];then first=(12000000000 "$middle");fi
        if (( n < 1 || n > 1 + ${#first[@]} ));then exit 1;fi
        [[ $(digest literal.pb) == "$literal" ]]
        floor=0
        total=0
        verify=0
        replay=0
        prior=
        hash=
    else
        (( n > 0 ))
    fi
    flat=0
    for ((i=0;i<n;++i));do
        cd "$root/$trial/$i"
        sha256sum --quiet -c files.sha256
        cmp run/RESULT.json producer.json
        cmp run/proof.txt replay/proof.txt
        cmp run/source.pb replay/source.pb
        [[ $(find replay -mindepth 1 | wc -l) == 2 && $(digest run/source.pb) == "$literal" ]]
        info=$(field producer.json "$identity")
        [[ $info == "$(field checked.json "$identity")" && $(<checked.exit) == 0 ]]
        read -r ok version lb ub ua o r source proof solved <<<"$info"
        [[ $ok == true && $o == "$obs" && $r == "$ref" && $ua == 0 && $source == "$literal" &&
           $ub == "$top" && $proof == "$(digest run/proof.txt)" ]]
        (( lb >= floor && lb <= ub ))
        if (( lb == ub ));then
            [[ $solved == true && $(<producer.exit) == 0 ]]
            (( i+1 == n ))
        else
            [[ $solved == false && $(<producer.exit) == 3 ]]
            if [[ $arm != next ]];then (( n == 1 + ${#first[@]} ));fi
        fi
        row=$(field producer.json 'work verify_work elapsed_ns peak_bytes starter_lower starter_blocks')
        read -r w v ns peak start blocks <<<"$row"
        row=$(field checked.json 'verify_work elapsed_ns peak_bytes')
        read -r c rt rp <<<"$row"
        discovery=$(awk -v name=discovery -f "$here/benchmark-banks.object.awk" producer.json | awk -v keys="$details" -f "$here/bench-json.awk")
        [[ $(cut -f9 <<<"$discovery") == 0 ]]
        state=none
        if [[ -f run/discovery.bin ]];then state=$(digest run/discovery.bin);fi
        p=$(seconds producer.cmd)
        cpu=$(awk '{print $3}' producer.cmd)
        run=(taskset -c "$cpu" env PATH=/nonexistent "$binary")
        if [[ -z $prior ]];then
            intake=(--source "$root/$trial/literal.pb" --starter-work 2400000000 --starter-seconds 300)
        else
            intake=(--resume "$prior")
            [[ $(field producer.json prior_proof_sha256) == "$hash" ]]
        fi
        mode=grow
        args=("${run[@]}" certify "${intake[@]}" --out "$PWD/run")
        tail=()
        if [[ $arm == next ]];then
            cap=120000000000
            wait=60
            args+=(--branch-percent 0)
            if ((top-floor <= 2 || flat >= 2));then mode=refit; args+=(--probe refit);fi
        else
            cap=${first[i]:-$left}
            wait=600
            tail=(--branch-percent 0)
            (( cap <= left ))
            left=$((left-w))
        fi
        [[ $(<producer.cmd) == "$(cmd "${args[@]}" --work "$cap" --verify-work "$((120000000000-verify))" --seconds "$p" --memory-mib 8192 "${tail[@]}")" ]]
        [[ $(<checked.cmd) == "$(cmd "${run[@]}" verify --certificate "$PWD/replay" --verify-work "$((120000000000-replay))" --seconds "$wait" --memory-mib 8192)" ]]
        refit=0
        if [[ $mode == refit ]];then
            refit=$(awk -v name=discovery -f "$here/benchmark-banks.object.awk" producer.json |
                awk -v name=temporal -f "$here/benchmark-banks.object.awk" |
                awk -v keys=refit_work -f "$here/bench-json.awk")
        fi
        total=$((total+w))
        verify=$((verify+v))
        replay=$((replay+c))
        (( w <= cap && verify <= 120000000000 && replay <= 120000000000 ))
        if [[ $arm == next ]];then
            record=$(line "$i" "$mode" "$floor" "$lb" "$ub" "$w" "$v" "$c" "$total" "$verify" "$replay")
        else
            record=$(line "$i" "$cap" "$lb" "$ub" "$w" "$v" "$c")
        fi
        [[ $record == "$(sed -n "$((i+1))p" ../stages.tsv)" ]]
        line "$sample" "$arm" "$i" "$mode" "$p" "$cap" "$w" "$v" "$c" "$total" "$verify" "$replay" "$((total+verify+replay))" \
            "$ns" "$rt" "$peak" "$rp" "$start" "$blocks" "$lb" "$ub" "$version" "$discovery" "$refit" "$source" "$proof" "$state" "$ua" "$o" "$r"
        if ((lb>floor));then flat=0;else flat=$((flat+1));fi
        floor=$lb
        hash=$proof
        prior="$PWD/run"
    done
done
