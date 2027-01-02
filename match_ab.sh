#!/data/data/com.termux/files/usr/bin/sh
set -e
cd /data/data/com.termux/files/home/chess-engine

plies="${1:-20}"
depth="${2:-4}"
log="match_ab_d${depth}.log"
: > "$log"

play_game() {
  game_num="$1"
  white_nnue="$2"
  black_nnue="$3"
  moves=""

  echo "=== Game $game_num (White UseNNUE=$white_nnue, Black UseNNUE=$black_nnue) ===" | tee -a "$log"

  i=1
  while [ "$i" -le "$plies" ]; do
    if [ -z "$moves" ]; then
      pos="position startpos"
    else
      pos="position startpos moves $moves"
    fi

    if [ $((i % 2)) -eq 1 ]; then
      use_nnue="$white_nnue"
      side="W"
    else
      use_nnue="$black_nnue"
      side="B"
    fi

    if [ "$use_nnue" = "true" ]; then
      opts="setoption name NNUEFile value tricia.nnue\nsetoption name UseNNUE value true"
    else
      opts="setoption name UseNNUE value false"
    fi

    mv=$(printf "uci\n%b\nisready\n%s\ngo depth %s\nquit\n" "$opts" "$pos" "$depth" \
      | ./tricia | awk '/^bestmove / {print $2; exit}')

    echo "$i ($side, nnue=$use_nnue): $mv" | tee -a "$log"
    [ -z "$mv" ] || [ "$mv" = "0000" ] || [ "$mv" = "a1a1" ] && break
    moves="$moves $mv"
    i=$((i + 1))
  done
}

play_game 1 "true" "false"
play_game 2 "false" "true"
