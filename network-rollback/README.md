# 🔁 Network Rollback

The Network Rollback plugin for [Haylen](https://github.com/haylen-org/haylen) apps runs the network model of rollback for the matches of `haylen.net`. Every player runs the simulation at once with the commands it has and predicts the commands of the other players that have not arrived yet. When a command arrives late and differs from its prediction, the plugin takes back the snapshot of that step and plays the steps from there again, so the match stays as responsive as a game on one machine and every player ends up with the same state. The plugin is written in Lua alone on the pieces of the engine: the snapshots of `haylen.snapshots`, the command history and the clock of a match of `haylen.net`, and any peer of `haylen.net`.

| Platform | Native part | What runs |
| --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, tvOS, visionOS | None | The Lua API alone. |
| macOS, Windows, Linux | None | The Lua API alone. |
| Android | None | The Lua API alone. |
| Web | None | The Lua API alone, which joins matches through the peers that a page opens, such as a WebSocket or WebRTC. |

A C++ app without Lua does not use the plugin, since it runs only in Lua. A C++ app builds its own model on `core::Snapshots`, `net::CommandHistory` and `net::MatchClock`, as the [network architecture guide](https://github.com/haylen-org/haylen/blob/main/docs/network/architecture.md#the-pieces-of-a-network-model) of Haylen shows.

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path network-rollback --reference --app my-app
```

The command lists the plugin in the `plugins` section of the `haylen.json` of the app as a reference to its folder in the repository of the Haylen plugins. Without `--reference`, the command copies the plugin into `plugins/network-rollback/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`. The plugin takes no parameters.

## How a match runs

- **Steps and commands.** The simulation runs in fixed steps, 60 in a second by default. In each step every player gives one command, a string of a few bytes that the game encodes, such as the buttons that are down. The function `step` of the game takes the step and the command of every player and moves the state of the game, and nothing else moves it.
- **Input delay.** The command that a player gives now belongs to a step a little ahead, so it reaches the other players before they need it. A short delay hides most of the latency without any rollback, and the plugin picks it from the round trip within the bounds that the game sets.
- **Prediction and rollback.** A step whose command from another player has not arrived runs with the newest command of that player. When the real command arrives and differs, the plugin restores the snapshot of that step and plays every step since then again in the same update, which the player sees as a small correction. The steps that play again hold the sounds and the bursts of emitters that already played, so nothing sounds twice.
- **Commands over the network.** The players send each other their commands in every update over the unreliable channel, and each packet repeats the commands that the other player has not acknowledged yet, so a lost packet costs no round trip.
- **The time of the match.** The first player of the list keeps the time of the match, and the clock of every other player follows it through pings, so every player runs about the same step at the same moment.
- **Waiting.** A player that ran as many steps past the last confirmed step as the game allows waits for the commands of the slowest player, and the event `stalled` tells it once a wait lasts longer than a moment.
- **A lost connection.** A match waits for a player that lost its connection and goes on from the same step once the player is back, as [below](#when-a-player-loses-the-connection).
- **Desyncs.** Every few steps the players send each other the hashes of the parts of the state of a step that every player confirmed. A hash that differs is a desync, which the event `desync` reports with the parts that differ, so a bug that makes the simulation differ between machines shows at once instead of drifting.

The simulation must give the same state on every machine for the same commands. The [deterministic Lua guide](https://github.com/haylen-org/haylen/blob/main/docs/network/architecture.md#deterministic-lua) of Haylen lists what that takes: whole numbers or the deterministic math of `haylen.math`, a random generator that joins the snapshots, no clock of the machine and a fixed order of `pairs`.

## Usage

The game adds the parts of its state to `haylen.snapshots` first, then makes the session once its peer reaches every player, and calls `session:update` in every frame with the command of the local player.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local snapshots = require('haylen.snapshots')
local networkRollback = require('network-rollback')

local match = {}

function match:enter()
    self.state = {players = {{x = 100}, {x = 500}}}
    snapshots.addTable('game', self.state, {owner = self})

    -- The peer of the match reaches both players, such as a peer of a WebSocket server or of a store.
    self.session = networkRollback.newSession({
        peer = self.peer,
        players = {1, 2},
        step = function(step, commands)
            for slot, command in ipairs(commands) do
                if command == 'r' then
                    self.state.players[slot].x = self.state.players[slot].x + 4
                end
            end
        end,
    })
    self.session:on('ended', function(ending) print(ending.message) end, {owner = self})
end

function match:update(dt)
    local command = input.down('right') and 'r' or ''
    self.session:update(dt, command)
end

function match:exit()
    self.session:close()
end

scene.push(match)
```

## The choices of each game

Each game sets the options of `networkRollback.newSession` that fit how it plays.

| Choice | Option | Guidance |
| --- | --- | --- |
| How long the command of the player waits | `minInputDelay`, `maxInputDelay` | A fighting game keeps a fixed delay of 1 to 3 steps, the same in every match, so the timing of the player never changes. A game with slower motion lets the delay follow the round trip, with a wide range. Equal bounds fix the delay. |
| How far a player predicts | `maxPrediction` | More steps keep the game running through a longer spike of latency, and make each correction larger and each rollback longer. 8 steps, 133 milliseconds at 60 steps a second, suit most games. A game whose step costs much keeps it lower, since a rollback plays all those steps in one frame. |
| How often the players compare their state | `hashInterval` | A short interval finds a desync sooner, and every comparison sends one small reliable message to each player. |
| What a desync does | `desync` | `'report'` keeps the match running and only reports, which suits a game in development or one that can take the state of a player again. `'end'` ends the match, which suits a ranked match, where a desync means the result is not trustworthy. |
| How soon a silent player counts as away | `timeout` | A short time tells the others quickly that the match waits. A longer one spares them the news of a short drop of the network. |
| How long the match waits for a player | `returnTime` | A minute lets a phone through a lift or a change of network. A ranked match waits for a shorter time, and `0` ends the match at once. |
| How large a command is | `commandSize` | The fewer bytes, the more commands fit in one packet. One byte holds eight buttons. |

## When a player loses the connection

A phone in a lift loses its connection for some seconds. The match then stands still on every machine, since no player can run a step without the commands of the others, and goes on from the same step with the same state once the player is back. The game writes nothing for it. It only tells the players what happens:

```lua
self.session:on('away', function(event)
    self.notice = 'Waiting for the player ' .. event.player .. ', for up to ' .. event.returnTime .. ' seconds.'
end, {owner = self})
self.session:on('returned', function() self.notice = nil end, {owner = self})
self.session:on('ended', function(ending) self.notice = ending.message end, {owner = self})
```

- **`away`** comes when the transport tells that the connection of a player was lost, or when a player of a running match sent nothing for `timeout` seconds, such as a phone whose app went to the background. The player that lost its own connection hears it too, about each player that it no longer reaches.
- **`returned`** comes with the first packet of the player.
- **`ended`** comes with the reason `'timeout'` when the player did not come back within `returnTime` seconds, and with `'playerLeft'` as soon as the transport tells that it is gone for good.

The transport brings the player back, not the plugin. A UDP session does it by itself, and a WebSocket or a WebTransport session with the option `reconnect`, as the [multiplayer guide](https://github.com/haylen-org/haylen/blob/main/docs/network/multiplayer.md#when-a-player-loses-the-connection) of Haylen shows. The server holds the place of a player for its `resumeWindow`, `60` seconds by default, so a `returnTime` above it gains nothing.

## Transports

The session talks through the peer of the match alone, so the same game plays over any transport of `haylen.net`: the local network of the engine, a UDP session, a WebSocket server and its clients, WebRTC in the browser, the network of a store such as `steam.Network` and `epic-online-services.Network` of the Haylen plugins, or the transport of a plugin of another service.

- **Members.** Peers of the role `'member'` reach every other member, and the session sends to each one directly.
- **A server and its clients.** With peers of the roles `'server'` and `'client'`, the server is the first player of the session, which keeps the time of the match, and it relays the packets between its clients, which reach each other only through it.
- **Another connection.** A game that reaches the other players through something else, such as the room of a game server, gives the session a table with the methods of a peer: `send(player, data, options)`, `receive()` and `maxMessageSize(channel)`, and the properties `localPlayer` and `role`. The method `receive` returns the events of the peer, and `options.channel` of `send` names the channel, `'unreliable'` or `'reliableOrdered'`.

The session reads the peer in every update. It hands the app the messages that are not its own and the players that join or leave through its events `message`, `joined` and `left`, so the app reads nothing from the peer itself while the session runs.

## Lua API

```lua
local networkRollback = require('network-rollback')
```

### networkRollback.newSession(options)

Makes a [`Session`](#session) for the peer of a match and returns it. It saves the snapshot of the step `0` right away, so the game adds every part of its state to `haylen.snapshots`, or to the option `snapshots`, before. The session starts once the first player heard every other player and the clock of every other player follows it. The table `options` takes these keys.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `peer` | peer | Required | The peer of the match, a peer of `haylen.net` or a table with its methods, which already knows its `localPlayer`. |
| `players` | list of integers | Required | The IDs of the players of the peer, from 1 to 64 of them, in the same order on every machine. The place of a player in this list is its slot, the index of its command in `step`. The first player keeps the time of the match. |
| `step` | function | Required | The function `step(step, commands)` that runs one step of the simulation, with the number of the step and the list of the command of every player in the order of `players`. The list is the same table in every call, so the function copies what it keeps. |
| `stepRate` | number | `60` | The steps of one second, above `0` and at most `1000`, the same on every machine. |
| `minInputDelay` | integer | `1` | The fewest steps by which the command of the player waits, from `0` to `30`. |
| `maxInputDelay` | integer | `4`, or `minInputDelay` when it is larger | The most steps by which the command of the player waits, from `minInputDelay` to `30`. |
| `maxPrediction` | integer | `8` | The steps that a player runs past the last step that every player confirmed before it waits, from `1` to `60`. |
| `commandSize` | integer | `16` | The largest command in bytes, from `1` to `4096`, which one unreliable message of the peer must carry with its packet. |
| `hashInterval` | integer | `30` | The players compare the state of every step that is a multiple of this count, from `1` to `3600`. |
| `desync` | string | `'report'` | What a desync does: `'report'` reports it, and `'end'` also ends the match. |
| `timeout` | number | `5` | The seconds without a packet of a player after which the match [waits for it](#when-a-player-loses-the-connection), above `0` and at most `3600`. A match that has not started ends instead, and a player that has not been heard yet counts from the moment the session was made. |
| `returnTime` | number | `60` | The seconds that the match waits for a player that lost the connection or went silent, from `0` to `3600`, the same on every machine. With `0` it waits for nobody and ends at once. |
| `snapshots` | [`Snapshots`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/snapshots.md#snapshots) | The snapshots of the app | The snapshots of the simulation, an object of `snapshots.newSnapshots` that holds the parts of this match alone. An app that runs several sessions at once, such as a test that plays every player, gives each session an object of its own. |

```lua
local session = networkRollback.newSession({peer = peer, players = {1, 2}, step = function(step, commands) game:step(commands) end, minInputDelay = 2, maxInputDelay = 2, desync = 'end'})
```

### Session

A `Session` runs the rollback of one match. An app that runs several at once, such as a test that plays both players of a match, gives each one [snapshots](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/snapshots.md#snapshotsnewsnapshotsoptions) of its own:

```lua
local snapshots = require('haylen.snapshots')

local states = snapshots.newSnapshots({owner = self})
states:addTable('game', self.state)
local session = networkRollback.newSession({peer = peer, players = {1, 2}, step = step, snapshots = states})
```

#### session:update(dt, command)

Moves the session by the seconds `dt` of a frame with the command that the local player gives now, a string of at most `commandSize` bytes. It reads the peer, plays the steps again when a late command differs, runs the steps that the clock asks for, compares the hashes of the confirmed steps and sends the commands to the other players. Call it once in every frame, such as from `update`. The function `step` runs inside it, and so do the listeners of the events. Calling it after the session ended raises an error.

```lua
function match:update(dt)
    self.session:update(dt, string.char(buttons))
end
```

#### session:on(event, fn, options)

Listens to the event `event` of the session with the function `fn` and returns a [`Connection`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/signal.md#connection). The table `options` takes `owner`, whose end disconnects the listener.

```lua
session:on('stalled', function(event) print('Waiting for ' .. #event.players .. ' players.') end, {owner = self})
```

#### session:awayPlayers()

Returns a new list with the IDs of the players that the match waits for.

```lua
for _, player in ipairs(session:awayPlayers()) do
    print('The player ' .. player .. ' may come back.')
end
```

#### session:close()

Ends the session and disconnects every listener. The snapshots forget every step of the session, so the next match starts clean. The peer stays open, and the other players hear the player leave once the app closes it.

```lua
session:close()
peer:close()
```

#### Properties

The session refreshes its properties in every update. The game reads them and never writes them.

| Property | Type | Meaning |
| --- | --- | --- |
| `state` | string | `'waiting'` until the match starts, `'running'` while it runs and `'ended'` once it ended or closed. |
| `step` | integer | The steps that the simulation ran, which is the next step it runs. |
| `confirmedStep` | integer | The first step that some player has not confirmed. Every step before it is final. |
| `slot` | integer | The slot of the local player, its index in `players`. |
| `players` | integer | The count of the players of the match. |
| `inputDelay` | integer | The steps by which the command of the local player waits now. |
| `roundTrip` | number | The seconds of the round trip of the pings to the first player, which is `0` on the first player. |
| `rollbacks` | integer | The rollbacks since the match started. |
| `lastRollback` | integer | The steps that the last rollback played again. |
| `stalled` | boolean | Whether the session waits for the commands of another player. |
| `alpha` | number | How far the clock is between the last step and the next one, from `0` up to below `1`, which a view interpolates by, and `0` while the session waits. |

```lua
print(string.format('Delay %d, %d rollbacks.', session.inputDelay, session.rollbacks))
```

#### Events

| Event | Table | When |
| --- | --- | --- |
| `started` | `{step}` | The match starts. |
| `away` | `{player, returnTime}` | The player lost the connection or went silent, and the match waits for it for `returnTime` seconds. |
| `returned` | `{player, step}` | The player is back, and the match goes on from the step `step`. |
| `stalled` | `{players}` | The session waits for the commands of the players with the IDs of the list `players` for longer than a moment. |
| `resumed` | `{step}` | The session runs again after it stalled. |
| `desync` | `{step, player, parts}` | The state of the step differs from the one of the player with the ID `player`. The list `parts` holds a table for each part of the snapshots that differs, with its `name`, the `hash` of this machine and the `remoteHash` of the other, where a side without a part of the name has no field. |
| `ended` | `{reason, message, player}` | The match ended. The `reason` is `'playerLeft'`, `'timeout'`, `'desync'`, `'version'` or `'invalidPacket'`, the `message` says it in a sentence and `player` is the ID of the player it concerns. |
| `message` | `{player, channel, data}` | A message of the peer that is not a packet of the session arrived. |
| `joined` | `{player, returned}` | The peer reaches the player. The field `returned` tells whether it was there before. |
| `left` | `{player, mayReturn}` | The peer no longer reaches the player. The field `mayReturn` tells whether it may come back. |

| Reason | Sentence |
| --- | --- |
| `'playerLeft'` | `The player <player> left the match.` |
| `'timeout'` | `The player <player> did not come back within <seconds> seconds.`, or `The player <player> sent nothing for <seconds> seconds.` in a match that has not started or waits for nobody |
| `'desync'` | `The state of the step <step> differs from the one of the player <player> in the parts "<name>", "<name>".` |
| `'version'` | `The player <player> plays with another version of the Network Rollback plugin. Every player of a match needs the same version.` |
| `'invalidPacket'` | `The player <player> sent a packet of the session that is damaged or breaks the protocol of the plugin.` |

## Errors

| Message | Cause |
| --- | --- |
| `The options of "networkRollback.newSession" are a table, not a <type>.` | The options are missing or not a table. |
| `Unknown option "<key>".` | An option of `networkRollback.newSession` or `session:on` that does not exist. |
| `The option "peer" of "networkRollback.newSession" is the peer of the match, such as one of "net.newPeer", not a <type>.` | The peer is missing. |
| `The option "step" of "networkRollback.newSession" is the function that runs one step of the simulation, not a <type>.` | The function `step` is missing. |
| `The option "players" of "networkRollback.newSession" is a list of 1 to 64 IDs of the players of the peer, in the same order on every machine.` | The list of players is missing, empty or too long. |
| `The item <index> of the option "players" of "networkRollback.newSession" is not the ID of another player. Each item is the ID of one player of the peer, above 0.` | An item is not an integer above `0`, or repeats an ID. |
| `The player <player> of the peer is not one of the players of the session. Make the session once the peer joined, with the IDs of every player.` | The local player of the peer is not in the list, such as a client that has not joined yet. |
| `The server of the peer is the first player of the session, which keeps the time of the match and relays the packets between its clients.` | The peer of a server is not the first player. |
| `A client is not the first player of the session, which is its server.` | The peer of a client is the first player. |
| `The option "<option>" of "networkRollback.newSession" is an integer from <low> to <high>.` | An integer option is out of its range. |
| `The option "<option>" of "networkRollback.newSession" is a number above <low> and at most <high>.` | The option `stepRate` or `timeout` is out of its range. |
| `The option "returnTime" of "networkRollback.newSession" is a number from 0 to 3600.` | The option `returnTime` is out of its range. |
| `The option "desync" of "networkRollback.newSession" is "report" or "end", not "<value>".` | The option `desync` has another value. |
| `The option "snapshots" of "networkRollback.newSession" is an object of "snapshots.newSnapshots", not a <type>.` | The option holds something else, such as the module `haylen.snapshots`, whose snapshots a session without the option takes. |
| `A command of the session takes up to <size> bytes, which with its packet is more than the <size> bytes that the peer carries in one unreliable message. Lower the option "commandSize".` | The option `commandSize` is too large for the peer. |
| `The seconds of "session:update" are a number of 0 or more.` | The seconds of a frame are negative or not a number. |
| `The command of "session:update" is a string of at most <size> bytes, the option "commandSize" of the session.` | The command is not a string or is too long. |
| `The rollback session ended. Make a new session for the next match.` | The function `session:update` ran after the session ended. |
| `The rollback session has no event "<event>". Its events are "started", "away", "returned", "stalled", "resumed", "desync", "ended", "message", "joined" and "left".` | The function `session:on` named another event. |

## Tests

The app in `tests/` plays matches of two and three players in one app over the local network of the engine, with latency, jitter, the loss of a quarter of the packets, a server that relays, a player that freezes, connections that are lost and come back, a desync and a player that leaves, and checks that every player reaches the same state as a simulation that knew every command from the start. Build it for this machine and run the package that the build stages on the headless player of the desktop SDK, which exits with the status `1` when a test fails:

```sh
haylen --json app build tests --target player > build/network-rollback-tests.json
"$sdk/bin/haylen-headless" "$package" --frames 600
```

The variable `sdk` names the folder of the desktop SDK, and `package` the staged package that the result of the build names.

## Sample

The app in `sample/` is a match of two players who push a ball into the goal of the other. One app hosts a WebSocket server on the port 7400, and the other joins it with the address of that machine, from any platform, since the page of a browser joins too. The arrows, WASD, a gamepad stick or the touch stick move the player, and Space, the south button or the touch button kick the ball.

```sh
haylen app run sample
```

## Limits

- Two sessions at once need snapshots of their own each, since two that share the snapshots of the app would take back each other's steps.
- A player that leaves ends the match of every player, since the other players cannot run its steps without its commands. A game that goes on without the player makes a new session with the players that stay, from a state that every player agrees on.
- The match has no spectators. Every player of the session gives commands.
- The page of a browser hosts no match of the sample, since it accepts no connections, and it joins one that an app on another platform hosts.
