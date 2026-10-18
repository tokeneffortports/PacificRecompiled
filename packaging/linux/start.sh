#!/usr/bin/env bash
# Pacific Recompiled on Linux / Steam Deck: the native renderer, no GPU
# emulation. Expects the game data in game/ beside this script (put there by
# pacificrim-setup). Settings live on the in-game page (both stick clicks, or
# F1) and are saved in pr_settings.cfg; extra arguments given here win over
# the saved ones. Logs: logs/pacificrim.log.
cd -- "$(dirname -- "${BASH_SOURCE[0]}")" || exit 1
chmod +x ./pacificrim ./pacificrim-setup 2>/dev/null
export LD_LIBRARY_PATH="$PWD${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
if [ ! -f game/default.xex ]; then
  echo "Game files not installed: run ./pacificrim-setup first." >&2
  exit 1
fi
mkdir -p logs
# The runtime leaves its guest memory image in /dev/shm (RAM) when it exits;
# clear it before and after so runs do not pile up in memory.
rm -f /dev/shm/xenia_memory_* 2>/dev/null
./pacificrim \
  --game_data_root="$PWD/game" \
  --license_mask=1 \
  --log_file=logs/pacificrim.log \
  --log_level=info \
  --fullscreen=true "$@"
status=$?
rm -f /dev/shm/xenia_memory_* 2>/dev/null
exit $status
