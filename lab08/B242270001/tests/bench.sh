#!/usr/bin/env bash
# Даалгавар 3.2: n = m = 100..5000 үед revoke-all (мөн check, list)
# үйлдлийн дундаж хугацааг ACL ба cap горимд хэмжиж data/bench.tsv-д бичнэ.
set -euo pipefail
cd "$(dirname "$0")/.."
ID=${ID:-B242270001}
GENDIR=${GENDIR:-../gen}
REPS=${REPS:-2000}
SIZES=${SIZES:-"100 500 1000 2000 5000"}
mkdir -p data logs
out=data/bench.tsv
log=logs/task3_bench.log
echo -e "n\tm\tmode\top\treps\tavg_ns" > "$out"
: > "$log"
for n in $SIZES; do
  make -s gen SEED="$ID" N="$n" GENDIR="$GENDIR" >/dev/null
  echo "== make gen SEED=$ID N=$n -> $(($(wc -l < policy.tsv) - 1)) мөр" | tee -a "$log"
  for mode in acl cap; do
    for op in revoke-all check list; do
      line=$(echo "bench $op $REPS" | ./accessctl -m "$mode" -f policy.tsv)
      echo "$line" | tee -a "$log"
      avg=${line##*avg_ns=}
      echo -e "$n\t$n\t$mode\t$op\t$REPS\t$avg" >> "$out"
    done
  done
done
make -s gen SEED="$ID" GENDIR="$GENDIR" >/dev/null   # жижиг policy-г сэргээх
echo "-> $out"
