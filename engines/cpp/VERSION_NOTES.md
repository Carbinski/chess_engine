# Version notes

## eldritch-v1

Added LVV-MVA move ordering.

## freya-v1

About 1.3× faster than eldritch-v2. Search makes and unmakes moves on one board instead of copying it for every move.

## freya-v2

About 1.2× faster than freya-v1. Game over is checked only when a position has no legal moves. Search returns the static evaluation at depth 0 before that check, so a stalemate on that node is scored as a normal position.

## freya-v3

About 7% faster than freya-v2. The clock is checked every 2048 nodes. A stalemate at depth 0 is still scored as a normal position.

## freya-v4

About 3% faster than freya-v3. Release builds use `-march=native` and link-time optimization. A stalemate at depth 0 is still scored as a normal position.

## freya-v5

Fixes stalemate bug with freya-v2.


## freya-v7

About 15% faster than freya-v5. Move ordering tries the previous best move first, then sorts captures, and sorts quiet moves only if search reaches them.

Profiled for 20 seconds from `startpos moves e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4 g8f6`. The engine played d2d3 after 171,663,360 nodes, 8.6 million per second:

| Share | Where the time goes |
|---:|---|
| 33.7% | Search. Mostly the move picker scoring every legal move before the first try. |
| 17.7% | Movegen. |
| 16.7% | Make and unmake. Piece and hash updates. |
| 15.9% | Evaluate. About 12 points are the static evaluation. The rest is `piece_value` while scoring captures. |
| 8.0% | Move ordering sort. Quiet moves are sorted only when search reaches them. |
| 6.7% | Transposition. |

## ganymede-v1

About 30 Elo stronger than freya-v7 (+30 ± 18 over 1,001 games). Every piece has separate midgame and endgame square weights, taken from the PeSTO evaluation. The score blends the two by game phase.

## ganymede-v2

Search keeps a running midgame, endgame, and material total and updates it when a move is made or unmade. A leaf score blends that total by game phase, the same blend as ganymede-v1.

## helios-v1

Added quiescence sort. About 300 Elo stronger than ganymede-v3 (+301 ± 59 over 180 games).

## helios-v3

Castling is ordered with the other quiet moves. When the side to move is not in check, quiescence sorts captures by victim value and searches them in that order. Even with helios-v2 (0 ± 42 over 100 games at 10+0.1). The cheaper capture sort was removed in helios-v5. Castling stays a quiet move.

## helios-v4

Quiescence uses the full move picker again. Delta pruning skips a capture whose material gain cannot raise the score, unless the move gives check. Against helios-v2, 43.5/100 (−45 ± 48 over 100 games at 10+0.1; the interval covers 0). About 4–8% slower than helios-v2 on three 2-second searches. Removed in helios-v5.

## icarus-v2

A null-move cutoff is stored in the transposition table at the current depth, so a later probe of that position can cut off without repeating the reduced search. An earlier hash move is kept when one exists. Against icarus-v1, 24/50 (−14 ± 61 over 50 games at 10+0.1; the interval covers 0). Search speed was 13.2 million nodes per second, the same as icarus-v1.

## jinx-v1

Add passed-pawn evaluation. Weaker than icarus-v2, likely due to poor tuning + slower search.

## jinx-v2

Passed pawns keep the jinx-v1 rank bonus, then add the square in front, a defending pawn, a neighboring passer, and which king is closer to the promotion square. A blocked next square keeps half the rank bonus. A defending pawn adds 10 midgame and 15 endgame. A neighboring passer adds 12 and 20. From relative rank 4 up, each king-move of advantage toward the promotion square adds 4 endgame points times that rank. Against icarus-v2, +22 ± 18 over 840 games at 10+0.1 (the interval does not cover 0). A king term twice as large, a bishop-pair bonus, and full piece mobility lost short matches and are not in this version.

## joint passed and isolated fit

Passed pawns and isolated pawns were fit together on the jinx-v1 base and not kept. Only the front pawn on a file counted as passed. Doubled pawns stayed at zero. Against icarus-v2, 45.5/100 (−31 ± 54 over 100 games at 10+0.1). The point estimate is negative, so those weights were set back to zero.

## jinx-v4

Texel fit of the passed, isolated, and doubled weights on quiet-position results. Middlegame passed-pawn bonuses are 0. Endgame passed pawns score from the fourth rank: 7, 21, 32, and 32. Isolated pawns are −4 in both phases. Doubled pawns are −4 in the middlegame and −31 in the endgame. There is no blocked square, defending pawn, neighboring passer, or king race.

Against the previous weights, 46/80 (+53 ± 69 over 80 games at 10+0.1; the interval covers 0). Against icarus-v2, 253.5/500 (+5 ± 24 over 500 games at 10+0.1; the interval covers 0). Against jinx-v2, 242/500 (−11 ± 24 over 500 games at 10+0.1; the interval covers 0). About 12% slower than icarus-v2 on a 2-second search, 7.5 million nodes per second against 8.5 million. Not kept. jinx-v2's result against icarus-v2 does not cover 0, and this one does.

## jinx-v5

jinx-v2's passer terms plus the jinx-v4 isolated and doubled weights, on the pawn hash. Against jinx-v2, 98.5/200 (−5 ± 34 over 200 games at 10+0.1; the interval covers 0). On a 2-second search, 7.2 million nodes per second, the same as jinx-v4 and behind jinx-v2 at 7.8 million. The isolated and doubled terms did not improve on jinx-v2, so they are not in jinx-v6.

## jinx-v6

Jinx-v2 with a pawn hash. The evaluation is otherwise unchanged: no isolated or doubled terms. The hash stores the pawn-only score and the list of passers. A blocked next square and the king race are applied on lookup, because they depend on the other pieces. Checked against jinx-v2 on 9,873 positions from the opening book, including the positions after each non-pawn move. Every score matched.

Against jinx-v2, 212.5/400 (+22 ± 22 over 400 games at 10+0.1; the interval covers 0). Against icarus-v2, 452/840 (+27 ± 19 over 840 games at 10+0.1; the interval does not cover 0). On 2-second searches the cached engine was about 2% faster in a Ruy Lopez and a king-and-pawn ending, and about 3% faster in a book middlegame. It chose the same move and the same score in each of those positions.

## jinx-v8

About 2216 Elo on the Stockfish 19 UCI_Elo scale at 8+0.08 (95% interval 2150–2284 over 144 games), measured at commit 0ef945e. The Stockfish 17 estimate is about 2264 (2136–2390 over 32 games).

## kratos-v1

This version is focused on small optimizations; Improved connected_passer calculation.

## kratos-v2

Replaces unecessary isCaptured() check.

## kratos-v3

Update evaluation stack from using vector to array of size 256 to reduce overhead; Ended up slowing down the engine, likely because of the extra checks stack_top checks

## kratos-v4

Updated material value to use fine tuned PeSTo values.

## kratos-v5

Iteratively calculate the game phase.

## kratos-v6

Precomputes signed piece-square scores with material included, indexed by color, piece, and square. About 2.6% faster than kratos-v5 on 32 two-second searches: 12.04 million nodes per second against 11.74 million. The two versions chose the same move and score on each search.

## kratos-v7

Undoes each move's evaluation change on unmake, instead of restoring a saved evaluation stack. On two sets of 32 two-second searches, speed marginally better than kratos-v6: 12.35 million nodes per second against 12.33 million, then 12.63 million against 12.58 million. At the same depth, the two versions chose the same move and score.

## leviathan-v1

Improved time management to use soft and hard value with fixed 20ms overhead. Improved elo by ~25 points over kratos-v7.

## leviathan-v2

History is halved between moves and cleared on `ucinewgame`. The transposition table replaces a slot when the stored key is a different position, or when the new depth is at least the old depth. Against the same engine without history aging, 46/100 (−28 ± 45 over 100 games at 10+0.1; the interval covers 0). The point estimate is negative, so we may want to undo the history-aging change.

## leviathan-v3

Stops iterative deepening after a completed depth greater than 1 once the soft clock is reached, and still aborts at the hard limit. `go movetime` uses the requested time minus 20 ms. Against leviathan-v2, 52/100 (+14 ± 54 over 100 games at 10+0.1; the interval covers 0).

## leviathan-v4

Plays a Polyglot book move at the root from `books/Performance.bin`, and probes 3–5 piece Syzygy tables: DTZ at the root, WDL in search. Missing files fall through to search.

## minerva-v1

Probes the transposition table before generating legal moves, so a cutoff does not pay for movegen. Draw, mate, and tablebase checks still run first. Quiescence waits to generate evasions until those checks finish, and still skips capture generation after a stand-pat cutoff. At fixed depth the tree is unchanged. On four 2-second positions, mean node rate was about 2.5% higher than leviathan-v4: 11.27 million nodes per second against 10.99 million.

A root position with one legal move is played at once. Iterative deepening stops on a mate score. After depth 1, the next depth starts only when the time check allows it: twice the elapsed time still under the soft clock when a hard limit exists, the last iteration plus elapsed time within a movetime budget, otherwise elapsed time still under the soft clock. Against leviathan-v4, 55.5/100 (+38 ± 48 over 100 games at 10+0.1; the interval covers 0).

## minerva-v2

From depth 4, search uses a 25-point aspiration window around the previous score and widens it on a fail. A mate score from the previous depth keeps a full window. Against minerva-v1, 55.5/100 (+38 ± 49 over 100 games at 10+0.1; the interval covers 0).

## nike-v1

New major version. Two quiet cutoff moves per ply are tried after captures and before the remaining history-ordered quiets.

At the same movetime against minerva-v2, with OwnBook off, scores matched at a shared completed depth on the start position, the Ruy Lopez profiler position, and Kiwipete. Node counts were mixed. Ruy Lopez fell from 11,094,608 to 9,211,956 at 2 seconds and from 67,319,808 to 67,125,248 at 8 seconds. Kiwipete stayed close at 2 seconds, 15,357,534 against 15,331,421, and rose at 8 seconds, 49,773,253 against 69,996,544. The start position rose at 8 seconds, 47,008,407 against 66,557,952, at the same depth 12 score.

Against minerva-v2, 109/200 (+31 ± 32 over 200 games at 10+0.1; the interval covers 0).

## nike-v2

Late quiet moves are searched one or two plies shallower, then re-searched at full depth if the reduced score beats the current bound. Later moves use a one-point window, and a score strictly inside the window is re-searched with the full window. A parent in check extends the child by one ply. The root is not reduced.

At the same movetime against nike-v1, with OwnBook off, completed depth rose on the start position from 11 to 13 at 2 seconds and from 12 to 15 at 8 seconds, on the Ruy Lopez profiler position from 10 to 12 and from 11 to 13, and on Kiwipete from 11 to 12 at 8 seconds. Kiwipete stayed at depth 10 at 2 seconds. `lmr_searches` and `lmr_researches` were both greater than 0, and researches stayed below searches.

Against nike-v1, 134/200 (+123 ± 41 over 200 games at 10+0.1).

## nike-v3

Iterative deepening stops on a decisive tablebase score, the same way it already stops on a mate score. Root search also stops at depth 128.

A 6-piece ending stopped at depth 1 with score 19999. The shuffle from the nike-v2 match that had reached depth 183293 now stops at depth 128 with score 0 and still plays c8b8, using 868 nodes.

## nike-v4

Quiescence probes a tablebase only when the position can be probed.
