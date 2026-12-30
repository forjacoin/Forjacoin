# Forjacoin (FRJ)

Forjacoin is a small proof-of-work coin with its own blockchain, launched on 26 December 2026. It is based on [Litecoin Core 0.21.5.8](https://github.com/litecoin-project/litecoin/tree/v0.21.5.8). No premine, no ICO, no token sale.

- Website and downloads: https://forjacoin.com/moneda.php
- Block explorer: https://forjacoin.com/explorador.php

## Specifications

| | |
|---|---|
| Ticker | FRJ |
| Algorithm | Scrypt (proof of work) |
| Block time | 2 minutes |
| Block reward | 50 FRJ, halved every 210,000 blocks |
| Maximum supply | 20,999,949.9769 FRJ |
| Premine | None |
| Difficulty adjustment | Every 30 blocks |
| Coinbase maturity | 20 blocks |
| Addresses | Start with `F` or `frj1` |
| P2P / RPC port | 28331 / 28332 (testnet 28333 / 28334) |
| Public node | nodo.forjacoin.com |
| Genesis block | `2712eb6391201c449c80d1b72a78e6f84dff6195e801f4d3e0d631f37267537a` |

## What changed from Litecoin Core

The first commit of this repository is the untouched Litecoin Core 0.21.5.8 source code. The second one holds every Forjacoin change, so you can review them all in a single diff: chain parameters, genesis block, ports, address prefixes, name and artwork. MWEB is not enabled on this chain.

## Download

Get the Windows and Linux wallets from [Releases](../../releases) or from the [website](https://forjacoin.com/moneda.php), and compare the SHA-256 of the file with the published one. The Windows files are not digitally signed, so Windows may show a warning.

## Build on Ubuntu 24.04

```bash
sudo apt install build-essential libtool autotools-dev automake pkg-config bsdextrautils python3 \
  libssl-dev libevent-dev libboost-dev libboost-system-dev libboost-filesystem-dev libboost-thread-dev \
  libfmt-dev libdb5.3++-dev \
  qtbase5-dev qttools5-dev qttools5-dev-tools
./autogen.sh
./configure --with-incompatible-bdb --disable-tests --disable-bench
make -j"$(nproc)"
```

The programs are left in `src/` (`forjacoind`, `forjacoin-cli`) and `src/qt/` (`forjacoin-qt`). Add `--without-gui` to `./configure` and skip the last line of packages if you only need the node.

## Run a node

```bash
./src/forjacoind -daemon
./src/forjacoin-cli getblockchaininfo
```

Open TCP port 28331 to accept incoming connections. More nodes make the network stronger.

## Things to know

The network is young and its hashrate is low, so it is not yet protected against a 51% attack. FRJ is not listed on any exchange and has no market price. Back up your wallet: nobody can recover it for you.

## License

MIT, see [COPYING](COPYING). Copyright of the original code belongs to the Bitcoin Core and Litecoin Core developers. Forjacoin is not affiliated with either project.
