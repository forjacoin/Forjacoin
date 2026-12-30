// Copyright (c) 2026 The Forjacoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_SOLOMINER_H
#define BITCOIN_SOLOMINER_H

#include <amount.h>
#include <script/script.h>

#include <cstdint>

struct NodeContext;

/** Solo CPU mining inside the node. It never starts by itself: only when the user asks for it. */
struct SoloMinerInfo {
    int threads{0};       //!< 0 when stopped
    uint64_t hashes{0};   //!< attempts since it was started
    int blocks{0};        //!< blocks found since it was started
    CAmount earned{0};    //!< what those blocks pay
    bool waiting{false};  //!< running, but without connections or still catching up with the network
};

void StartSoloMiner(NodeContext& node, const CScript& script, int threads);
/** Stop and wait for the threads. Safe to call when it is not running. */
void StopSoloMiner();
SoloMinerInfo GetSoloMinerInfo();
/** Average number of attempts that the next block takes, and whether it uses yespower. */
double GetSoloMinerWork(bool& yespower);

#endif // BITCOIN_SOLOMINER_H
