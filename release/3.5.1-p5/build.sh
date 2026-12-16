#!/bin/sh
# Build bytecoin 3.5.1-p5 RUNS times (default twice) per platform from scratch (--no-cache) and compare the bytes.
# Usage: sh build.sh <bytecoin-3.5.1 tarball> <lmdb dir> [targets: linux win64]
set -e
P=$(cd "$(dirname "$0")" && pwd)
TGZ=${1:?tarball}; LMDB=${2:?lmdb}; shift 2
TARGETS=${*:-linux win64}
cd "$P"
sh mktree.sh "$TGZ" "$LMDB" > tree.log 2>&1
for t in $TARGETS; do
  for run in ${RUNS:-1 2}; do
    echo "== $t run $run $(date -u +%H:%M:%S)"
    sudo -n docker build --no-cache --build-arg JOBS=3 -f Dockerfile.$t -t bytecoin:p5-$t-$run BUILD > build-$t-$run.log 2>&1 \
      || { echo "BUILD FAILED $t $run"; tail -30 build-$t-$run.log; exit 1; }
    rm -rf out-$t-$run; mkdir out-$t-$run
    id=$(sudo -n docker create bytecoin:p5-$t-$run /none)
    sudo -n docker cp "$id:/out/." out-$t-$run/
    sudo -n docker rm "$id" > /dev/null
    sudo -n chown -R "$(id -u):$(id -g)" out-$t-$run
    cat out-$t-$run/SHA256SUMS
  done
  if cmp -s out-$t-1/SHA256SUMS out-$t-2/SHA256SUMS; then echo "REPRODUCIBLE $t"; else echo "DIFFERENT $t"; fi
done
echo all-done
