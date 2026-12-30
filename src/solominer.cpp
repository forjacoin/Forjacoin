// Copyright (c) 2026 The Forjacoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <solominer.h>

#include <chain.h>
#include <chainparams.h>
#include <consensus/merkle.h>
#include <miner.h>
#include <net.h>
#include <node/context.h>
#include <pow.h>
#include <random.h>
#include <shutdown.h>
#include <timedata.h>
#include <util/system.h>
#include <util/threadnames.h>
#include <util/time.h>
#include <validation.h>

#include <atomic>
#include <memory>
#include <thread>
#include <vector>

#ifdef WIN32
#include <windows.h>
#endif

namespace {
std::vector<std::thread> g_threads; // only touched by StartSoloMiner and StopSoloMiner, under g_control
Mutex g_control;
std::atomic<bool> g_stop{false};
std::atomic<int> g_running{0};
std::atomic<uint64_t> g_hashes{0};
std::atomic<int> g_blocks{0};
std::atomic<CAmount> g_earned{0};
std::atomic<bool> g_waiting{false};

bool Stopping() { return g_stop || ShutdownRequested(); }

void Pause(int seconds)
{
    for (int i = 0; i < seconds * 10 && !Stopping(); ++i) UninterruptibleSleep(std::chrono::milliseconds{100});
}

/** Mining alone or behind the rest of the network only produces blocks that will be thrown away. */
bool Ready(NodeContext& node)
{
    if (!node.connman || node.connman->GetNodeCount(CConnman::CONNECTIONS_ALL) == 0) return false;
    LOCK(cs_main);
    const CBlockIndex* tip = ::ChainActive().Tip();
    return tip && !::fReindex && !::fImporting && (!pindexBestHeader || pindexBestHeader->nChainWork <= tip->nChainWork);
}

void Mine(NodeContext& node, const CScript script)
{
#ifdef WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
#else
    ScheduleBatchPriority();
#endif
    const CChainParams& chainparams = Params();
    const Consensus::Params& consensus = chainparams.GetConsensus();

    while (!Stopping()) {
        if (!Ready(node)) {
            g_waiting = true;
            Pause(2);
            continue;
        }
        g_waiting = false;

        std::unique_ptr<CBlockTemplate> tmpl = BlockAssembler(*node.mempool, chainparams).CreateNewBlock(script);
        if (!tmpl) {
            Pause(2);
            continue;
        }
        CBlock& block = tmpl->block;
        {
            // Every thread searches its own space, thanks to a random number in the coinbase
            LOCK(cs_main);
            const CBlockIndex* prev = LookupBlockIndex(block.hashPrevBlock);
            CMutableTransaction coinbase(*block.vtx[0]);
            coinbase.vin[0].scriptSig = CScript() << (prev->nHeight + 1) << CScriptNum(GetRand(std::numeric_limits<uint32_t>::max()) + 1);
            block.vtx[0] = MakeTransactionRef(std::move(coinbase));
            block.hashMerkleRoot = BlockMerkleRoot(block);
        }

        const int64_t start = GetTimeMillis();
        int64_t checked = start;
        bool found = false;
        for (uint32_t tries = 1; !Stopping(); ++tries) {
            found = CheckHeaderProofOfWork(block, consensus);
            ++g_hashes;
            if (found) break;
            ++block.nNonce;
            if (tries % 16 != 0) continue;
            const int64_t now = GetTimeMillis();
            if (now - checked < 500 && now >= checked) continue;
            checked = now;
            if (now - start > 30000 || now < start) break; // new transactions and a new time
            LOCK(cs_main);
            if (::ChainActive().Tip()->GetBlockHash() != block.hashPrevBlock) break;
        }
        if (!found) continue;

        const uint256 hash = block.GetHash();
        const std::shared_ptr<const CBlock> shared = std::make_shared<const CBlock>(block);
        node.chainman->ProcessNewBlock(chainparams, shared, true, nullptr);
        LOCK(cs_main);
        const CBlockIndex* pindex = LookupBlockIndex(hash);
        if (pindex && ::ChainActive().Contains(pindex)) {
            ++g_blocks;
            g_earned = g_earned + block.vtx[0]->GetValueOut();
            LogPrintf("Solo miner: found block %d %s\n", pindex->nHeight, hash.ToString());
        } else {
            LogPrintf("Solo miner: block %s came too late\n", hash.ToString());
        }
    }
}

void Join()
{
    g_stop = true;
    for (std::thread& thread : g_threads) thread.join();
    g_threads.clear();
    g_running = 0;
    g_waiting = false;
}
} // namespace

void StartSoloMiner(NodeContext& node, const CScript& script, int threads)
{
    LOCK(g_control);
    Join();
    if (ShutdownRequested() || !node.mempool || !node.chainman || threads < 1) return;
    g_stop = false;
    g_hashes = 0;
    g_blocks = 0;
    g_earned = 0;
    for (int i = 0; i < threads; ++i) {
        g_threads.emplace_back([&node, script, i] {
            util::ThreadRename(strprintf("solomine.%i", i));
            try {
                Mine(node, script);
            } catch (const std::exception& e) {
                LogPrintf("Solo miner: thread stopped: %s\n", e.what());
            }
            --g_running;
        });
        ++g_running;
    }
    LogPrintf("Solo miner: started with %d threads\n", threads);
}

void StopSoloMiner()
{
    LOCK(g_control);
    if (g_threads.empty()) return;
    Join();
    LogPrintf("Solo miner: stopped\n");
}

SoloMinerInfo GetSoloMinerInfo()
{
    SoloMinerInfo info;
    info.threads = std::max(0, g_running.load());
    info.hashes = g_hashes;
    info.blocks = g_blocks;
    info.earned = g_earned;
    info.waiting = g_waiting;
    return info;
}

double GetSoloMinerWork(bool& yespower)
{
    yespower = false;
    LOCK(cs_main);
    const CBlockIndex* tip = ::ChainActive().Tip();
    if (!tip) return 0;
    const Consensus::Params& consensus = Params().GetConsensus();
    CBlockHeader next;
    next.nTime = std::max(tip->GetMedianTimePast() + 1, GetAdjustedTime());
    yespower = consensus.IsYespower(next.nTime) || consensus.IsYespower(tip->GetBlockTime());
    if (yespower && !consensus.IsYespower(next.nTime)) next.nTime = consensus.nYespowerTime;
    arith_uint256 target;
    target.SetCompact(GetNextWorkRequired(tip, &next, consensus));
    if (target == 0) return 0;
    return ((~target / (target + 1)) + 1).getdouble();
}
