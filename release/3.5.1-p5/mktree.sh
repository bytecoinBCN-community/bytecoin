#!/bin/sh
# Source tree for bytecoin 3.5.1-p5: pristine bcndev v3.5.1 + patches/NN-*.patch in name order.
# Usage (on the build host): sh mktree.sh <bytecoin-3.5.1 tarball> <lmdb dir>
set -e
P=$(cd "$(dirname "$0")" && pwd)
TGZ=${1:?bytecoin 3.5.1 tarball}
LMDB=${2:?lmdb source dir}
rm -rf "$P/BUILD"; mkdir -p "$P/BUILD"
tar xzf "$TGZ" -C "$P/BUILD"
mv "$P/BUILD/bytecoin-3.5.1" "$P/BUILD/bytecoin"
cp -a "$LMDB" "$P/BUILD/lmdb"
cd "$P/BUILD/bytecoin"
for p in "$P"/patches/[0-9][0-9]-*.patch; do
  echo "== $(basename "$p")"
  patch -p1 --no-backup-if-mismatch --forward < "$p"
done
echo tree-done
