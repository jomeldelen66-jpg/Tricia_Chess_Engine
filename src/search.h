#pragma once
#include "eval.h"
#include "movegen.h"
#include "tt.h"
#include <algorithm>
#include <chrono>
#include <vector>

constexpr int INF = 1000000;
constexpr int MATE_SCORE = 900000;
constexpr int MAX_PLY = 64;

struct SearchLimits {
    int maxDepth = 6;
    int movetimeMs = 0; // 0 = use maxDepth
    int wtimeMs = 0;
    int btimeMs = 0;
    int wincMs = 0;
    int bincMs = 0;
};

struct SearchResult {
    Move bestMove;
    int score = 0;
    uint64_t nodes = 0;
    int depthReached = 0;
};

struct SearchContext {
    std::chrono::steady_clock::time_point start;
    int softTimeMs = 0;
    int hardTimeMs = 0;
    bool useTimer = false;
    bool aborted = false;
    uint64_t nodes = 0;
};

inline bool timeExpired(SearchContext& ctx) {
    if (!ctx.useTimer || ctx.aborted) return ctx.aborted;
    if ((ctx.nodes & 2047ULL) != 0) return false;
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - ctx.start).count();
    if (elapsed >= ctx.hardTimeMs) {
        ctx.aborted = true;
        return true;
    }
    return false;
}

inline bool sameMove(const Move& a, const Move& b) {
    return a.from == b.from && a.to == b.to && a.promo == b.promo;
}

inline int moveScore(const Board& b, const Move& m, const Move* ttMove, const Move killers[MAX_PLY][2], int ply) {
    if (ttMove && sameMove(m, *ttMove)) return 1000000;
    static const int val[6] = {100, 320, 330, 500, 900, 0};
    int s = 0;
    if (m.flags & 1) {
        int c, p = pieceAt(b, m.to, c);
        int attackerC, attackerP = pieceAt(b, m.from, attackerC);
        int victim = (p != NO_PIECE) ? val[p] : 100;
        int attacker = (attackerP != NO_PIECE) ? val[attackerP] : 100;
        s += 10000 + victim * 10 - attacker;
    } else {
        if (sameMove(m, killers[ply][0])) s += 5000;
        else if (sameMove(m, killers[ply][1])) s += 4000;
    }
    if (m.promo != NO_PIECE) s += 8000 + val[m.promo];
    return s;
}

inline bool hasNonPawnMaterial(const Board& b, int color) {
    return (b.bb[color][KNIGHT] | b.bb[color][BISHOP] | b.bb[color][ROOK] | b.bb[color][QUEEN]) != 0;
}

inline int quiescence(const Board& b, int alpha, int beta, SearchContext& ctx) {
    ctx.nodes++;
    if (timeExpired(ctx)) return alpha;

    int standPat = evaluate(b);
    if (standPat >= beta) return beta;
    if (standPat > alpha) alpha = standPat;

    std::vector<Move> moves;
    generateLegalMoves(b, moves);

    std::vector<Move> caps;
    for (const auto& m : moves) {
        if ((m.flags & 1) || m.promo != NO_PIECE) caps.push_back(m);
    }
    Move dummyKillers[MAX_PLY][2]{};
    std::sort(caps.begin(), caps.end(), [&](const Move& a, const Move& c) {
        return moveScore(b, a, nullptr, dummyKillers, 0) > moveScore(b, c, nullptr, dummyKillers, 0);
    });

    for (const auto& m : caps) {
        int score = -quiescence(makeMove(b, m), -beta, -alpha, ctx);
        if (ctx.aborted) return alpha;
        if (score >= beta) return beta;
        if (score > alpha) alpha = score;
    }
    return alpha;
}

inline int alphaBeta(const Board& b, int depth, int ply, int alpha, int beta,
                     SearchContext& ctx, Move killers[MAX_PLY][2], bool allowNull, Move* bestOut = nullptr) {
    ctx.nodes++;
    if (timeExpired(ctx)) return alpha;
    if (ply >= MAX_PLY - 1) return evaluate(b);

    int origAlpha = alpha;
    uint64_t key = gZobrist.hash(b);
    bool checked = inCheck(b, b.side);

    Move ttMove{};
    bool hasTTMove = false;
    if (TTEntry* e = gTT.probe(key)) {
        ttMove = e->bestMove;
        hasTTMove = true;
        if (e->depth >= depth) {
            if (e->flag == TT_EXACT) return e->score;
            if (e->flag == TT_LOWER) alpha = std::max(alpha, e->score);
            else if (e->flag == TT_UPPER) beta = std::min(beta, e->score);
            if (alpha >= beta) return e->score;
        }
    }

    if (depth <= 0) return quiescence(b, alpha, beta, ctx);

    if (allowNull && !checked && depth >= 3 && hasNonPawnMaterial(b, b.side)) {
        Board nb = b;
        nb.side = 1 - b.side;
        nb.epSquare = -1;
        int R = 2 + (depth / 6);
        int nullScore = -alphaBeta(nb, depth - 1 - R, ply + 1, -beta, -beta + 1, ctx, killers, false, nullptr);
        if (ctx.aborted) return alpha;
        if (nullScore >= beta) return beta;
    }

    std::vector<Move> moves;
    generateLegalMoves(b, moves);
    if (moves.empty()) {
        return checked ? (-MATE_SCORE + ply) : 0;
    }

    std::sort(moves.begin(), moves.end(), [&](const Move& a, const Move& c) {
        return moveScore(b, a, hasTTMove ? &ttMove : nullptr, killers, ply) >
               moveScore(b, c, hasTTMove ? &ttMove : nullptr, killers, ply);
    });

    Move bestMove = moves[0];
    int bestScore = -INF;
    int movesSearched = 0;

    for (const auto& m : moves) {
        Board nb = makeMove(b, m);
        bool isTactical = (m.flags & 1) || (m.promo != NO_PIECE);
        bool givesCheck = inCheck(nb, nb.side);

        int score = 0;
        if (movesSearched == 0) {
            score = -alphaBeta(nb, depth - 1, ply + 1, -beta, -alpha, ctx, killers, true, nullptr);
        } else {
            int reduction = 0;
            if (depth >= 3 && movesSearched >= 3 && !checked && !givesCheck && !isTactical) {
                reduction = 1;
                if (depth >= 6 && movesSearched >= 8) reduction = 2;
            }
            if (reduction > 0) {
                score = -alphaBeta(nb, depth - 1 - reduction, ply + 1, -alpha - 1, -alpha, ctx, killers, true, nullptr);
                if (!ctx.aborted && score > alpha) {
                    score = -alphaBeta(nb, depth - 1, ply + 1, -beta, -alpha, ctx, killers, true, nullptr);
                }
            } else {
                score = -alphaBeta(nb, depth - 1, ply + 1, -beta, -alpha, ctx, killers, true, nullptr);
            }
        }

        if (ctx.aborted) break;

        movesSearched++;
        if (score > bestScore) {
            bestScore = score;
            bestMove = m;
        }
        if (score > alpha) {
            alpha = score;
            if (!isTactical) {
                if (!sameMove(m, killers[ply][0])) {
                    killers[ply][1] = killers[ply][0];
                    killers[ply][0] = m;
                }
            }
            if (alpha >= beta) break;
        }
    }

    if (!ctx.aborted) {
        TTFlag flag = TT_EXACT;
        if (bestScore <= origAlpha) flag = TT_UPPER;
        else if (bestScore >= beta) flag = TT_LOWER;
        gTT.store(key, bestScore, bestMove, depth, flag);
    }

    if (bestOut) *bestOut = bestMove;
    return bestScore;
}

inline SearchResult searchWithLimits(const Board& b, const SearchLimits& limits) {
    SearchContext ctx;
    ctx.start = std::chrono::steady_clock::now();

    if (limits.movetimeMs > 0) {
        ctx.useTimer = true;
        ctx.softTimeMs = (limits.movetimeMs * 7) / 10;
        ctx.hardTimeMs = limits.movetimeMs;
    } else {
        int clockMs = (b.side == WHITE) ? limits.wtimeMs : limits.btimeMs;
        int incMs   = (b.side == WHITE) ? limits.wincMs  : limits.bincMs;
        if (clockMs > 0) {
            ctx.useTimer = true;
            int alloc = std::max(50, clockMs / 25 + (incMs * 3) / 4);
            ctx.softTimeMs = alloc;
            ctx.hardTimeMs = std::min(clockMs / 2, alloc * 3);
        }
    }

    SearchResult res;
    Move killers[MAX_PLY][2]{};
    int targetDepth = ctx.useTimer ? MAX_PLY - 2 : limits.maxDepth;

    for (int d = 1; d <= targetDepth; ++d) {
        Move m{};
        int sc = alphaBeta(b, d, 0, -INF, INF, ctx, killers, true, &m);
        if (ctx.aborted && d > 1) break;
        if (m.from != m.to) {
            res.bestMove = m;
            res.score = sc;
            res.depthReached = d;
        }
        if (ctx.useTimer) {
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - ctx.start).count();
            if (elapsed >= ctx.softTimeMs) break;
        }
    }
    res.nodes = ctx.nodes;
    return res;
}
