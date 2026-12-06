#!/bin/bash
# run.sh OUTDIR [JOBS]: the full-pack A/B over jobs.tsv (FILE<TAB>PROGRAM), 8 in parallel -> OUTDIR/results.tsv
# (differing renders are kept in OUTDIR). OAT_RAND defaults to 1: both sides use the same seeded rand() stream.
D=$(cd "$(dirname "$0")" && pwd); out=$1; mkdir -p "$out"; export OAT_RAND=${OAT_RAND-1}
tr '\t' '\n' < "${2:-$D/jobs.tsv}" | tr '\n' '\0' |
  xargs -0 -n2 -P8 sh -c '"$0" "$2" "$3" "$1"' "$D/one.sh" "$out" > "$out/results.tsv"
