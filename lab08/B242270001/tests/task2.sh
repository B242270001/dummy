#!/usr/bin/env bash
# Даалгавар 2-ын туршилтын тэмдэглэл:
#   1) даалгаврын жишээ матриц (alice/bob) дээрх командууд
#   2) make gen SEED=$ID policy дээрх командууд
# Команд бүрийг -m acl ба -m cap горимоор ажиллуулж logs/task2_*.log-д хадгална.
set -euo pipefail
cd "$(dirname "$0")/.."
ID=${ID:-B242270001}
GENDIR=${GENDIR:-../gen}
mkdir -p logs
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# --- 1. Даалгаврын жишээ ---------------------------------------------
printf 'subject\tobject\trights\nalice\tfile1\trw\nbob\tfile1\tr\nbob\tfile2\tr\nbob\tfile3\trw\n' > "$TMP/ex.tsv"
cat > "$TMP/ex.cmd" <<'EOF'
check alice file1 write
check bob file1 write
grant alice file2 read
revoke bob file3 write
list bob
revoke-all bob
list alice
list bob
check bob file2 read
check nobody file1 read
revoke-all nobody
grant carol file10 rw
grant carol file2 write
list carol
revoke carol file10 read
list carol
EOF
for m in acl cap; do
  ./accessctl -m $m -f "$TMP/ex.tsv" < "$TMP/ex.cmd" > "logs/task2_example_$m.log"
done

# --- 2. Өөрийн policy (make gen SEED=$ID) ----------------------------
make -s gen SEED="$ID" GENDIR="$GENDIR" >/dev/null
cp policy.tsv "logs/policy_$ID.tsv"
cat > "$TMP/demo.cmd" <<'EOF'
list alice
check alice file12 write
check alice file12 read
check dave file11 read
check bob file1 write
grant alice file2 read
list alice
list dave
revoke dave file11 write
check dave file11 write
check dave file11 read
revoke-all dave
list dave
list judy
revoke-all judy
check judy file14 read
EOF
for m in acl cap; do
  ./accessctl -m $m -f policy.tsv < "$TMP/demo.cmd" > "logs/task2_demo_$m.log"
done

for t in example demo; do
  if cmp -s "logs/task2_${t}_acl.log" "logs/task2_${t}_cap.log"; then
    echo "$t: acl ба cap ижил хариу өгсөн ($(wc -l < "logs/task2_${t}_acl.log") команд)"
  else
    echo "$t: ЯЛГААТАЙ"; diff "logs/task2_${t}_acl.log" "logs/task2_${t}_cap.log"
  fi
done
cat "logs/task2_example_acl.log"
