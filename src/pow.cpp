// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2018 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <pow.h>

#include <arith_uint256.h>
#include <chain.h>
#include <primitives/block.h>
#include <uint256.h>

#include <algorithm>

/**
 * New difficulty for every block (aserti3, in its step by step form): the target doubles for each hour
 * that blocks run late and halves for each hour that they run early. A sudden loss of hashrate is
 * corrected by the first slow block instead of having to wait for 30 of them.
 */
static unsigned int GetNextYespowerWork(const CBlockIndex* pindexLast, const Consensus::Params& params)
{
    static constexpr int64_t HALF_LIFE = 60 * 60;
    if (!params.IsYespower(pindexLast->GetBlockTime()))
        return params.nYespowerStartBits;
    if (params.fPowNoRetargeting || !pindexLast->pprev || !params.IsYespower(pindexLast->pprev->GetBlockTime()))
        return pindexLast->nBits;

    const arith_uint256 limit = UintToArith256(params.powLimitYespower);
    const int64_t late = pindexLast->GetBlockTime() - pindexLast->pprev->GetBlockTime() - params.nPowTargetSpacing;
    if (late > 64 * HALF_LIFE) return limit.GetCompact();
    const int64_t exponent = std::max<int64_t>(late, -64 * HALF_LIFE) * 65536 / HALF_LIFE;
    const int64_t shifts = exponent >> 16;
    const uint64_t frac = uint16_t(exponent);
    const uint32_t factor = 65536 + ((195766423245049ull * frac + 971821376ull * frac * frac + 5127ull * frac * frac * frac + (1ull << 47)) >> 48);

    arith_uint256 target;
    target.SetCompact(pindexLast->nBits);
    target >>= 16; // the target is never small enough for these bits to matter, and it cannot overflow
    target *= factor;
    if (shifts > 0) {
        if (target.bits() + shifts > 255) return limit.GetCompact();
        target <<= shifts;
    } else {
        target >>= -shifts;
    }
    if (target > limit) target = limit;
    if (target == 0) target = 1;
    return target.GetCompact();
}

unsigned int GetNextWorkRequired(const CBlockIndex* pindexLast, const CBlockHeader *pblock, const Consensus::Params& params)
{
    assert(pindexLast != nullptr);
    if (params.IsYespower(pblock->GetBlockTime()) || params.IsYespower(pindexLast->GetBlockTime()))
        return GetNextYespowerWork(pindexLast, params);
    unsigned int nProofOfWorkLimit = UintToArith256(params.powLimit).GetCompact();

    // Only change once per difficulty adjustment interval
    if ((pindexLast->nHeight+1) % params.DifficultyAdjustmentInterval() != 0)
    {
        if (params.fPowAllowMinDifficultyBlocks)
        {
            // Special difficulty rule for testnet:
            // If the new block's timestamp is more than 2* 10 minutes
            // then allow mining of a min-difficulty block.
            if (pblock->GetBlockTime() > pindexLast->GetBlockTime() + params.nPowTargetSpacing*2)
                return nProofOfWorkLimit;
            else
            {
                // Return the last non-special-min-difficulty-rules-block
                const CBlockIndex* pindex = pindexLast;
                while (pindex->pprev && pindex->nHeight % params.DifficultyAdjustmentInterval() != 0 && pindex->nBits == nProofOfWorkLimit)
                    pindex = pindex->pprev;
                return pindex->nBits;
            }
        }
        return pindexLast->nBits;
    }

    // Go back by what we want to be 14 days worth of blocks
    // Litecoin: This fixes an issue where a 51% attack can change difficulty at will.
    // Go back the full period unless it's the first retarget after genesis. Code courtesy of Art Forz
    int blockstogoback = params.DifficultyAdjustmentInterval()-1;
    if ((pindexLast->nHeight+1) != params.DifficultyAdjustmentInterval())
        blockstogoback = params.DifficultyAdjustmentInterval();

    // Go back by what we want to be 14 days worth of blocks
    const CBlockIndex* pindexFirst = pindexLast;
    for (int i = 0; pindexFirst && i < blockstogoback; i++)
        pindexFirst = pindexFirst->pprev;

    assert(pindexFirst);

    return CalculateNextWorkRequired(pindexLast, pindexFirst->GetBlockTime(), params);
}

unsigned int CalculateNextWorkRequired(const CBlockIndex* pindexLast, int64_t nFirstBlockTime, const Consensus::Params& params)
{
    if (params.fPowNoRetargeting)
        return pindexLast->nBits;

    // Limit adjustment step
    int64_t nActualTimespan = pindexLast->GetBlockTime() - nFirstBlockTime;
    if (nActualTimespan < params.nPowTargetTimespan/4)
        nActualTimespan = params.nPowTargetTimespan/4;
    if (nActualTimespan > params.nPowTargetTimespan*4)
        nActualTimespan = params.nPowTargetTimespan*4;

    // Retarget
    arith_uint256 bnNew;
    arith_uint256 bnOld;
    bnNew.SetCompact(pindexLast->nBits);
    bnOld = bnNew;
    // Litecoin: intermediate uint256 can overflow by 1 bit
    const arith_uint256 bnPowLimit = UintToArith256(params.powLimit);
    bool fShift = bnNew.bits() > bnPowLimit.bits() - 1;
    if (fShift)
        bnNew >>= 1;
    bnNew *= nActualTimespan;
    bnNew /= params.nPowTargetTimespan;
    if (fShift)
        bnNew <<= 1;

    if (bnNew > bnPowLimit)
        bnNew = bnPowLimit;

    return bnNew.GetCompact();
}

bool CheckHeaderProofOfWork(const CBlockHeader& block, const Consensus::Params& params)
{
    if (!params.IsYespower(block.GetBlockTime()))
        return CheckProofOfWork(block.GetPoWHash(), block.nBits, params);
    bool negative, overflow;
    arith_uint256 target;
    target.SetCompact(block.nBits, &negative, &overflow);
    if (negative || overflow || target == 0 || target > UintToArith256(params.powLimitYespower)) return false;
    return UintToArith256(block.GetYespowerHash()) <= target;
}

bool CheckProofOfWork(uint256 hash, unsigned int nBits, const Consensus::Params& params)
{
    bool fNegative;
    bool fOverflow;
    arith_uint256 bnTarget;

    bnTarget.SetCompact(nBits, &fNegative, &fOverflow);

    // Check range
    if (fNegative || bnTarget == 0 || fOverflow || bnTarget > UintToArith256(params.powLimit))
        return false;

    // Check proof of work matches claimed amount
    if (UintToArith256(hash) > bnTarget)
        return false;

    return true;
}
