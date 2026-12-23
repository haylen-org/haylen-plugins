# 🧭 Network Prediction — plugin guide

This folder is the Network Prediction plugin of Haylen: the prediction of the own moves of every player for the matches of `haylen.net`, written in Lua alone in `source/`, with its tests in `tests/` and its sample in `sample/`. The plugin builds on the Network Replication plugin, which it depends on, owns no permission and has no native part. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- The session of the Network Replication plugin carries the match: who joins, the clock, the state, its owners and its calls. This plugin adds only the commands of the players, the prediction, its corrections and the look into the past, and reaches the match through its public API.
- The file `source/session.lua` holds what every player shares, `source/authority.lua` the side that decides the state, `source/client.lua` the side that predicts, `source/values.lua` what the kinds of the fields need and `source/options.lua` the checks of the options.
- The protocol of the packets lives in `source/packet.lua`, starts every packet with its mark and its version, and reads every packet as hostile, checking every size before it reads. A change of the form of a packet raises the version, and a player of another version does not join.
- The authority alone decides. It never takes a state from a player, it keeps a bound on the commands that a player sends ahead and on how far it looks back for one, and a player that sends a damaged packet leaves the match without harm to the others.
- A correction never shows as a jump, unless the state is as far away as the `snapDistance` of its field.
- Every change updates `README.md`, which documents the complete Lua API and the rules of a step, and the tests and the sample.

## Verify

- Lua: `luac -p source/*.lua tests/source/*.lua sample/source/*.lua`.
- The tests: `haylen app build tests --target player`, then the headless player of the desktop SDK on the staged package, which exits with `0`, as `README.md` shows.
- The sample: `haylen app run sample` on two machines, or twice on one machine with the address `127.0.0.1`, and with `--target web` for the page that joins.
