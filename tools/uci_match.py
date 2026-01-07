import argparse
import time
from dataclasses import dataclass
from pathlib import Path

import chess
import chess.pgn
import chess.engine


@dataclass
class Result:
    w1: int = 0
    w2: int = 0
    draws: int = 0

    def total(self) -> int:
        return self.w1 + self.w2 + self.draws


def play_one_game(
    engine_a,
    engine_b,
    base_fen: str,
    limit: chess.engine.Limit,
    game_index: int,
    pgn_out: str | None,
    engine_a_name: str,
    engine_b_name: str,
):
    # Alternate colors by game index: even -> A as White, odd -> A as Black
    a_is_white = (game_index % 2 == 0)
    white = engine_a if a_is_white else engine_b
    black = engine_b if a_is_white else engine_a
    white_name = engine_a_name if a_is_white else engine_b_name
    black_name = engine_b_name if a_is_white else engine_a_name

    board = chess.Board(base_fen)

    game = chess.pgn.Game()
    game.headers["Event"] = "A/B UCI match"
    game.headers["Site"] = "local"
    game.headers["Date"] = time.strftime("%Y.%m.%d")
    game.headers["Round"] = str(game_index + 1)
    game.headers["White"] = white_name
    game.headers["Black"] = black_name
    game.headers["FEN"] = base_fen

    node = game

    while not board.is_game_over(claim_draw=True):
        eng = white if board.turn == chess.WHITE else black
        result = eng.play(board, limit)
        if result.move is None:
            break
        board.push(result.move)
        node = node.add_variation(result.move)

    outcome = board.outcome(claim_draw=True)
    if outcome is None:
        score = "1/2-1/2"
    else:
        score = outcome.result()

    game.headers["Result"] = score

    if pgn_out:
        with open(pgn_out, "a", encoding="utf-8") as f:
            print(game, file=f, end="\n\n")

    return score, a_is_white


def main():
    ap = argparse.ArgumentParser(description="Play two UCI engines against each other and report W/D/L.")
    ap.add_argument("--engineA", required=True, help="Path to engine A executable")
    ap.add_argument("--engineB", required=True, help="Path to engine B executable")
    ap.add_argument("--games", type=int, default=20, help="Number of games (colors alternate)")
    ap.add_argument("--movetime", type=int, default=200, help="Move time in ms")
    ap.add_argument("--fen", default=chess.STARTING_FEN, help="Start position FEN")
    ap.add_argument("--threads", type=int, default=1, help="Set UCI option Threads for both engines")
    ap.add_argument("--hash", type=int, default=64, help="Set UCI option Hash (MB) for both engines")
    ap.add_argument("--pgn", default=None, help="Optional PGN output path")
    ap.add_argument("--engineAName", default=None, help="Override name shown for engine A")
    ap.add_argument("--engineBName", default=None, help="Override name shown for engine B")
    args = ap.parse_args()

    limit = chess.engine.Limit(time=args.movetime / 1000.0)

    res = Result()

    if args.pgn:
        open(args.pgn, "w", encoding="utf-8").close()

    eng_a_name = Path(args.engineA).stem
    eng_b_name = Path(args.engineB).stem

    with chess.engine.SimpleEngine.popen_uci(args.engineA) as eng_a, chess.engine.SimpleEngine.popen_uci(args.engineB) as eng_b:
        def resolved_name(explicit: str | None, engine: chess.engine.SimpleEngine, path: str) -> str:
            if explicit:
                return explicit
            try:
                ident = engine.id.get("name")
                if ident:
                    return ident
            except AttributeError:
                pass
            return Path(path).stem

        eng_a_name = resolved_name(args.engineAName, eng_a, args.engineA)
        eng_b_name = resolved_name(args.engineBName, eng_b, args.engineB)

        # Keep match fair and stable
        for eng in (eng_a, eng_b):
            try:
                eng.configure({"Threads": args.threads, "Hash": args.hash})
            except chess.engine.EngineError:
                pass

        for i in range(args.games):
            score, a_is_white = play_one_game(
                eng_a,
                eng_b,
                args.fen,
                limit,
                i,
                args.pgn,
                eng_a_name,
                eng_b_name,
            )

            # Map result to EngineA/EngineB
            if score == "1-0":
                if a_is_white:
                    res.w1 += 1
                else:
                    res.w2 += 1
            elif score == "0-1":
                if a_is_white:
                    res.w2 += 1
                else:
                    res.w1 += 1
            else:
                res.draws += 1

            print(
                f"game {i+1}/{args.games}: {score} "
                f"({eng_a_name if a_is_white else eng_b_name} as White)"
            )

    print("\nSummary")
    print(f"{eng_a_name} wins:  {res.w1}")
    print(f"{eng_b_name} wins:  {res.w2}")
    print(f"Draws:   {res.draws}")
    print(f"Total:   {res.total()}")
    a_score = res.w1 + 0.5 * res.draws
    print(
        f"{eng_a_name} score: {a_score}/{res.total()} "
        f"({(100.0*a_score/res.total() if res.total() else 0):.1f}%)"
    )


if __name__ == "__main__":
    main()
