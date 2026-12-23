# 🧭 Network Rollback — plugin guide

This folder is the Network Rollback plugin of Haylen: the network model of rollback for the matches of `haylen.net`, written in Lua alone in `source/`, with its tests in `tests/` and its sample in `sample/`. The plugin owns no permission and has no native part. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- The plugin builds only on the pieces of the engine: `haylen.snapshots`, the command history and the clock of a match of `haylen.net`, and the methods of a peer of `haylen.net`. A capability that the model needs and the engine lacks is added to the engine first.
- The protocol of the packets lives in `source/packet.lua`, starts every packet with its mark and its version, and reads every packet as hostile, checking every size before it reads. A change of the form of a packet raises the version, and a session ends with the reason `version` on a packet of another version.
- The session keeps the vocabulary of the API of Haylen: options in one table whose unknown keys raise `Unknown option "<key>".`, events through `session:on` with an owner, and failures that end the match through the event `ended` with a reason and a sentence.
- Every change updates `README.md`, which documents the complete Lua API, the choices of each game and the transports, and the tests and the sample.

## Verify

- Lua: `luac -p source/*.lua tests/source/*.lua sample/source/main.lua`.
- The tests: `haylen app build tests --target player`, then the headless player of the desktop SDK on the staged package, which exits with `0`, as `README.md` shows.
- The sample: `haylen app run sample` on two machines, or twice on one machine with the address `127.0.0.1`, and with `--target web` for the page that joins.
