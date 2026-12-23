# 🧭 Network Replication — plugin guide

This folder is the Network Replication plugin of Haylen: the network model of replicated state for the matches of `haylen.net`, written in Lua alone in `source/`, with its tests in `tests/` and its sample in `sample/`. The plugin owns no permission and has no native part. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- The plugin builds only on the pieces of the engine: the state replicator and the clock of a match of `haylen.net`, its MessagePack and the methods of a peer. A capability that the model needs and the engine lacks is added to the engine first.
- The file `source/session.lua` holds what every player shares, `source/authority.lua` the side that decides the state, `source/client.lua` the side that shows it and `source/options.lua` the checks of the options.
- The protocol of the packets lives in `source/packet.lua`, starts every packet with its mark and its version, and reads every packet as hostile, checking every size before it reads. A change of the form of a packet raises the version, and a player of another version does not join.
- The authority trusts no player: it checks who owns the object of a call and whether the player receives it, and a player that breaks the protocol leaves the match without harm to the others.
- The session keeps the vocabulary of the API of Haylen: options in one table whose unknown keys raise `Unknown option "<key>".`, events through `session:on` with an owner, and failures that end the match through the event `ended` with a reason and a sentence.
- Every change updates `README.md`, which documents the complete Lua API, the choices of each game and the transports, and the tests and the sample.

## Verify

- Lua: `luac -p source/*.lua tests/source/*.lua sample/source/main.lua`.
- The tests: `haylen app build tests --target player`, then the headless player of the desktop SDK on the staged package, which exits with `0`, as `README.md` shows.
- The sample: `haylen app run sample` on two machines, or twice on one machine with the address `127.0.0.1`, and with `--target web` for the page that joins.
