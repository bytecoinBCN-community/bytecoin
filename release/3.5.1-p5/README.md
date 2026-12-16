# bytecoin 3.5.1-p5: how it is built

Community maintenance build of Bytecoin 3.5.1: the bcndev v3.5.1 code plus the patches in `patches/`. **The consensus rules are unchanged.** Not affiliated with the Bytecoin founders or bcndev. Licence: LGPL-3.0, as upstream.

The source tree of this tag is exactly what `mktree.sh` produces: the bcndev v3.5.1 tree with `patches/01` to `09` applied in order (plus this folder and a notice at the top of the main README).

## Patches

| Patch | Content |
| --- | --- |
| `01-build-ubuntu2404` | builds with GCC 13, Boost 1.83, OpenSSL 3; JH hash fix for modern compilers; live seed nodes |
| `02-escrow-wallet-type` | wallet type `escrow` and the `bcn-escrow` tool (2-of-3, for BCN P2P) |
| `03-legacy-import-timestamp` | importing legacy keys honours the creation time |
| `04-prune-signatures` | optional `--prune-below-checkpoint`, `--prune-blockchain`; without them the node keeps everything |
| `05-encrypted-messages` | sending encrypted messages |
| `06-walletd-custom-extra` | `create_transaction` accepts `transaction.extra` |
| `07-message-policy` | walletd: `--message-min-fee` (default 100 BCN), `--message-max-size` (default 4096 bytes) |
| `08-hidden-record-fee` | walletd: `--hidden-record-fee`, `--hidden-record-bytes`, `--hidden-record-fee-per-kb` |
| `09-spend-loop` | node: the marks of spent outputs are followed with an explicit stack instead of recursion; same order, same database content |

## Build

Needs Docker. Inputs: the bcndev bytecoin v3.5.1 source tarball (top folder `bytecoin-3.5.1`) and the bcndev lmdb source folder (commit `f334f6a`).

```sh
sh build.sh bytecoin-3.5.1.tar.gz lmdb              # Linux and Windows, each twice from scratch, bytes compared
RUNS=1 sh build.sh bytecoin-3.5.1.tar.gz lmdb linux # one Linux build
```

- `mktree.sh`: unpacks the tarball and applies the patches.
- `Dockerfile.linux`, `Dockerfile.win64`: the Ubuntu 24.04 image is pinned by digest, all packages come from the Ubuntu snapshot `20261201T000000Z`, the OpenSSL source for Windows from the snapshot `20261216T000000Z` (version `3.0.13-0ubuntu3.18`); `SOURCE_DATE_EPOCH`, `-ffile-prefix-map`, no link timestamp in the Windows files.
- `mkzip.py`: Windows zip with fixed dates and order.
- The Linux archive: `tar --sort=name --mtime="2026-12-01 00:00:00Z" --owner=0 --group=0 --numeric-owner`, then `gzip -9n`; files `bytecoind walletd minerd bcn-escrow SHA256SUMS` in the folder `bytecoin-3.5.1-p5-linux64`, modes 755 (SHA256SUMS 644).
- `packages-linux.txt`, `packages-win64.txt`: the package versions of the build images.

## SHA-256

Built from scratch on two machines, Linux three times and Windows four times; every build gave these bytes.

```
caa60ea3213ce49c8eb96a9a14c4761dfa1790bd7651ad75fc77897de05dfa0a  bytecoin-3.5.1-p5-linux64.tar.gz
f8e6e61ff1d2a93d6f9e27c4d1837fbd357eb79f167c3f133ae395b096b0e14d  bytecoin-3.5.1-p5-win64.zip
70afab822428f8645e440970e355486f68211a17edeb3dce6ef44adf418bc107  bytecoind
323b6428fb7240fe0cea021a5d54faed73444c3b9ac4d892410c6396419fa344  walletd
7c351cbc892885eaf732ac85a80343396edefc773c4329ba74b8e9b9785060ca  minerd
674212b9a2bcd1e32112b5cf78e214f46f944b63759af7cda50a76697073000f  bcn-escrow
81cd0564542a0614e12823ca8aff4b8ef871529e89c4a05b1b4dd293590eaf4e  bytecoind.exe
0819717e29f8c4e2000bcaf61e4a2864a4a5fb78f29e5b447fd299a492fe06a4  walletd.exe
3180d2cc46cd79695654bfbcc95c4e15b0a93d1a8626d0939a4becccf609d923  minerd.exe
52a781588a49db3234c24befc0ff09532f9e8caf9055779f4251af90588b82b3  bcn-escrow.exe
```

## Tested

- `p5test.py`-style private test network checks: messages, fees, hidden-layer records (34 checks).
- Two nodes of 3.5.1-p4 and p5 on one chain with reorganisations of 18 and 22 blocks: identical databases; p5 continues a database written by p4 and by the official 3.5.1.
- Random reorganisations through the node's own apply and undo code: 76,619 blocks applied and undone, the database equal to its earlier state after every undo.
- Mainnet: a node switched from 3.5.1 without a resync; blocks it mined were accepted by the network.
- Windows: private test network with the release files (14 checks).

Not done: an external code review.
