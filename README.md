# Forjacoin (FRJ)

Forjacoin is a small proof-of-work coin with its own blockchain, launched on 26 December 2026. It is based on [Litecoin Core 0.21.5.8](https://github.com/litecoin-project/litecoin/tree/v0.21.5.8). No premine, no ICO, no token sale.

- Website and downloads: https://forjacoin.com/moneda.php
- Block explorer: https://forjacoin.com/explorador.php

> **Version 1.1 or later is a mandatory update before 3 January 2027, 18:00 UTC.** From that moment blocks use yespower instead of Scrypt, and the difficulty is set for every block. Coins and wallet files stay the same.

## Specifications

| | |
|---|---|
| Ticker | FRJ |
| Algorithm | yespower 1.0 (N=2048, r=8, key `Forjacoin`) from 3 January 2027, 18:00 UTC. Scrypt before that |
| Block time | 2 minutes |
| Block reward | 50 FRJ, halved every 210,000 blocks |
| Maximum supply | 20,999,949.9769 FRJ |
| Premine | None |
| Difficulty adjustment | Every block with yespower (half-life of one hour). Every 30 blocks with Scrypt |
| Coinbase maturity | 20 blocks |
| Addresses | Start with `F` or `frj1` |
| P2P / RPC port | 28331 / 28332 (testnet 28333 / 28334) |
| Public node | nodo.forjacoin.com |
| Genesis block | `2712eb6391201c449c80d1b72a78e6f84dff6195e801f4d3e0d631f37267537a` |

## What changed from Litecoin Core

The first commit of this repository is the untouched Litecoin Core 0.21.5.8 source code. The second one holds the changes of version 1.0: chain parameters, genesis block, ports, address prefixes, name and artwork. The next ones are versions 1.1 and 1.2. You can review each of them as a single diff. MWEB is not enabled on this chain.

### Version 1.1

- Blocks with a timestamp at or after 1798999200 (3 January 2027, 18:00 UTC) use [yespower](https://www.openwall.com/yespower/), a CPU-friendly proof of work.
- Their difficulty is recalculated for every block, so a sudden gain or loss of hashrate no longer stalls the chain.
- They cannot be more than 10 minutes in the future, and the chain cannot go back to Scrypt after the first of them.
- Yespower work weighs 2^48 times more than Scrypt work, so Scrypt ASICs cannot replace the chain after the change.
- A checkpoint protects the blocks up to 2,399.
- A node that updates late leaves the old chain by itself. There is no need to download everything again.

### Version 1.2

- Mine tab in the wallet, to mine alone with the processor. It does not change the network rules, so it is optional for users of 1.1.

## Mine

From the change on, use [cpuminer-opt](https://github.com/JayDDee/cpuminer-opt/releases) with these parameters:

```
cpuminer-avx2 -a yespower -N 2048 -R 8 -K Forjacoin -o stratum+tcp://POOL:PORT -u YOUR_ADDRESS -p x
```

From version 1.2, the wallet can mine on its own: open the **Mine** tab, choose the cores and press the button. It never starts by itself.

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
