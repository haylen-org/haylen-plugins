# 🛰️ Network Replication

The Network Replication plugin for [Haylen](https://github.com/haylen-org/haylen) apps runs the network model of replicated state for the matches of `haylen.net`. One player, the authority, decides the state of the match, such as a dedicated server or the player who hosts it. Every other player receives only what changed for it, shows it smoothly through latency and loss, writes the fields that belong to it, and joins or leaves at any moment. The plugin is written in Lua alone on the pieces of the engine: the state replicator and the clock of a match of `haylen.net`, and any peer of `haylen.net`.

| Platform | Native part | What runs |
| --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, tvOS, visionOS | None | The Lua API alone. |
| macOS, Windows, Linux | None | The Lua API alone. |
| Android | None | The Lua API alone. |
| Web | None | The Lua API alone, which joins matches through the peers that a page opens, such as a WebSocket or WebRTC. |

A C++ app without Lua does not use the plugin, since it runs only in Lua. A C++ app builds its own model on `net::StateReplicator` and `net::MatchClock`, as the [network architecture guide](https://github.com/haylen-org/haylen/blob/main/docs/network/architecture.md#replicated-state) of Haylen shows.

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path network-replication --reference --app my-app
```

The command lists the plugin in the `plugins` section of the `haylen.json` of the app as a reference to its folder in the repository of the Haylen plugins. Without `--reference`, the command copies the plugin into `plugins/network-replication/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`. The plugin takes no parameters.

## How a match runs

- **The authority.** The server of a session with clients is its authority. In a session of members, the option `authority` names one of them. The authority runs the simulation, adds and removes the objects of the match and decides every field that no owner writes.
- **Objects and fields.** The option `types` describes the objects that the players share, with their fields, their bounds and their precision, as [`net.newStateReplicator`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/net.md#netnewstatereplicatoroptions) of the engine takes them. The property `session.replicator` is that replicator, so the game adds objects, gives them owners and groups and binds them to nodes, bodies or tables through its methods.
- **Joining.** A player asks the authority to join, and the two compare their types, their calls and their rates. The function `accept` of the authority takes the player with its groups and its data or refuses it with a sentence. A player that joins late receives the whole state that it may see.
- **Steps.** The authority keeps the time of the match in fixed steps, 60 in a second by default, and every other player follows its clock through pings.
- **The view.** A player shows the state a few steps late, so the next one already arrived and the objects move between the two instead of jumping. The delay follows the round trip and its jitter within the bounds that the game sets, and it changes slowly, so the motion keeps an even pace.
- **What an owner writes.** A field whose `writer` is `'owner'` travels the other way: the player that owns the object writes it, such as where it steers, and the authority reads it.
- **Calls.** What happens in a moment and leaves no state behind, such as the sound of a shot, travels as a call. A call of the authority shows on each player together with the state of its step. A call about an object reaches only the players that receive the object.
- **Leaving.** A player that leaves, stays silent or breaks the protocol leaves the match of the others running. Its objects stay without an owner until the game removes them. When the authority leaves, the match of every player ends, or goes on with another player when the option [`migration`](#when-the-host-leaves) asks for it.

## Usage

The game makes the session with its peer and calls `session:update` in every frame. The authority adds the objects, and every other player binds the ones that appear.

```lua
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')
local networkReplication = require('network-replication')

local match = {}

function match:enter()
    self.ships = {}
    self.session = networkReplication.newSession({
        -- The peer of the match, such as a peer of a WebSocket server or of one of its clients.
        peer = self.peer,
        types = {
            {name = 'ship', fields = {
                {name = 'position', kind = 'vec2', min = 0, max = 2000, precision = 0.05, interpolate = true},
                {name = 'steer', kind = 'vec2', min = -1, max = 1, precision = 0.02, writer = 'owner'},
            }},
        },
        step = function() self:step() end,
    })

    -- The authority adds a ship for each player that joins.
    self.session:on('joined', function(event)
        local ship = {position = m.vec2(1000, 1000), steer = m.vec2(0, 0)}
        local object = self.session.replicator:addObject('ship', {owner = event.player})
        self.session.replicator:bind(object, ship)
        self.ships[object] = ship
    end, {owner = self})

    -- Every other player shows the ships that the authority shares.
    self.session:on('created', function(event)
        self.ships[event.object] = {}
        self.session.replicator:bind(event.object, self.ships[event.object])
    end, {owner = self})
    self.session:on('removed', function(event) self.ships[event.object] = nil end, {owner = self})
    self.session:on('ended', function(ending) print(ending.message) end, {owner = self})
end

function match:step()
    for object, ship in pairs(self.ships) do
        if self.session.replicator:owner(object) == self.peer.localPlayer then
            ship.steer = m.vec2(input.vector('steer'))
        end
        if self.session.isAuthority then
            ship.position = ship.position + ship.steer * 4
        end
    end
end

function match:update(dt)
    if self.session.state ~= 'ended' then
        self.session:update(dt)
    end
end

function match:exit()
    self.session:close()
    self.peer:close()
end

scene.push(match)
```

## The choices of each game

| Choice | Option | Guidance |
| --- | --- | --- |
| How often the state leaves | `sendInterval` | Every second step, 30 times a second at 60 steps, suits an action game. A slower game sends less often and saves bytes, and the view then stays further behind. |
| How far behind a player sees | `minViewDelay`, `maxViewDelay` | The plugin follows the network by itself. A higher minimum rides through more loss at the cost of an older view. |
| How many bytes a player takes | `bytesPerStep` | A bound keeps the match within a slow connection, and the objects that matter most to the player go first. The answer of `accept` sets another bound for one player. |
| Who sees what | The `groups` of `accept` and of each object | A player receives only the objects that it may see, so a hidden enemy never reaches the machine of the other side. |
| How far back the authority looks | `history` | A shooter that checks a hit against what the player saw reads the past with `session.replicator:valueAt` and the `step` of the call, within this many steps. |
| How soon a silent player counts as away | `timeout` | A short time tells the authority quickly that a player is gone from its screen. A longer one spares the news of a short drop of the network. |
| How long the match keeps the place of a player | `returnTime` | A minute lets a phone through a lift or a change of network. A match that gives the place to somebody else waits for a shorter time, and `0` lets the player go at once. |

## When a player loses the connection

A phone in a lift loses its connection for some seconds. The match keeps the place of the player, with its objects, its groups and everything that it wrote, and the player goes on with them once it is back. It does not join again, so nobody hears `joined`, and what came, changed and went meanwhile reaches it at once. The game writes nothing for it. It only tells the players what happens:

```lua
self.session:on('away', function(event)
    self.notice = 'Waiting for the player ' .. event.player .. ', for up to ' .. event.returnTime .. ' seconds.'
end, {owner = self})
self.session:on('returned', function() self.notice = nil end, {owner = self})
```

- **`away`** comes on the authority when the transport tells that the connection of a player was lost, or when a player sent nothing for `timeout` seconds, such as a phone whose app went to the background. The player that lost its connection hears it too, about the authority, and keeps the match on its screen as it was.
- **`returned`** comes on both with the first packet that arrives again.
- **`left`** comes on the authority, with the reason `'timeout'`, when the player did not come back within `returnTime` seconds, and with `'left'` as soon as the transport tells that it is gone for good. Its objects then have no owner. The player hears `ended`.
- **Calls** that are made while the connection is lost do not reach the other side, since their moment is over. What a player must know once it is back belongs to a field of an object.

The steps of the authority go on, so the others play on. A match of two that should stand still meanwhile leaves its objects where they are in those steps:

```lua
step = function()
    if self.session.isAuthority and #self.session:awayPlayers() == 0 then
        self:moveShips()
    end
end,
```

The transport brings the player back, not the plugin. A UDP session does it by itself, and a WebSocket or a WebTransport session with the option `reconnect`, as the [multiplayer guide](https://github.com/haylen-org/haylen/blob/main/docs/network/multiplayer.md#when-a-player-loses-the-connection) of Haylen shows. The server holds the place of a player for its `resumeWindow`, `60` seconds by default, so a `returnTime` above it gains nothing.

## When the host leaves

In a match that a player hosts, the option `migration` lets the match go on when that player leaves, crashes or loses its connection. It needs a peer of the role `'member'`, since every member reaches the others, and it is the same on every machine. The value `true` leaves the choice of the next host to the players, and a function names it.

With `true`, the players go on in the order in which they joined: the first one that is still there becomes the authority, and the others ask it to go on. Every object keeps its identifier, its owner, its bound table or node and the newest state that the next authority received, and the clock keeps its pace. For the others, the objects stand still for the moment that this takes. The match does not start again, so no player hears `started`, `joined` or `created` for what it already has.

```lua
self.session = networkReplication.newSession({
    peer = self.peer,
    authority = hostPlayer,
    migration = true,
    types = types,
    step = function() self:step() end,
})

-- Every player runs this, and the new host finds its ships in the same table as before.
self.session:on('migrated', function(event)
    if self.session.isAuthority then
        self:startWaves()
    end
end, {owner = self})

-- The new host hears who left, the earlier host first.
self.session:on('left', function(event) self:removeShipsOf(event.player) end, {owner = self})
```

With `true`, the players agree on the next host by themselves, from what each one hears. After a crash, a player may hear of it a moment before another one does, so for that moment two players can believe that they decide the match. That suits a local network, where everyone hears of it almost at once. A match that already has one place where everyone agrees, such as a lobby, gives a function instead. The session asks it who decides the match once it lost the host, again in every update while the function still names the player that left or returns `nil`, and ends the match when no other player is named within the time of the option `timeout`. The option is a function on every machine then.

```lua
self.session = networkReplication.newSession({
    peer = self.peer,
    authority = tonumber(self.lobby.owner),
    -- The server of the lobby gives it one owner at a time, and the ID of a player is the number of its member.
    migration = function() return tonumber(self.lobby.owner) end,
    types = types,
    step = function() self:step() end,
})
```

The game keeps these points in mind.

- **The simulation runs anywhere.** The function `step` asks `session.isAuthority` in every step, as the example of [Usage](#usage) does, since the answer changes during the match. What only the host knows, such as the time of the next wave, lives in an object of the match, so the next host has it.
- **The next host decides what it has.** An object that the next host never received leaves the match, and a field with the `audience` `'owner'` starts from its initial value unless the next host owns the object. Its replicator starts with no groups, viewpoints and priorities, which the game sets again on `migrated`.
- **The function `accept` runs again.** The next host calls it for every player that goes on, with the `data` that the player gave its session, for the groups and the bytes of the player. The `data` that it returns reaches the player in its event `migrated`.
- **A player that does not come back** within the time of the option `timeout` leaves the match, and the next host hears `left`.
- **A host that lost its connection** is not waited for while a player still reaches another one, so the match goes on at once with the next host. A player that reaches nobody else, as in a match of two, [waits](#when-a-player-loses-the-connection) for `returnTime` seconds and then goes on as the host.
- **A player that alone lost the host** ends its match with the event `ended`, and the others stay with the host.
- **A player that joins later** names any player of the match in the option `authority`, which sends it on to the one that decides the match.
- **A host that was only suspended**, such as a phone whose app was in the background for longer than `timeout` while the others went on, comes back to a match without the others. It makes a new session to join them again.

## Transports

The session talks through the peer of the match alone, so the same game plays over any transport of `haylen.net`: the local network of the engine, a UDP session, a WebSocket or WebTransport server and its clients, WebRTC in the browser, or the network of a store such as `steam.Network` and `epic-online-services.Network` of the Haylen plugins.

- **A server and its clients.** With peers of the roles `'server'` and `'client'`, the server is the authority, and a client follows the first player that it reaches.
- **Members.** With peers of the role `'member'`, the option `authority` names the member that decides the state, the same on every machine.
- **A peer that is already connected.** The session learns who the peer reaches from the events that the peer hands over. A game that read those events before it made the session names the players in the option `players`.
- **Another connection.** A game that reaches the other players through something else gives the session a table with the methods of a peer: `send(player, data, options)`, `receive()`, `maxMessageSize(channel)` and `disconnect(player)`, and the properties `localPlayer` and `role`. The option `channel` of `send` is `'unreliable'` or `'reliableOrdered'`.

The session reads the peer in every update. It hands the app the messages that are not its own through its event `message`, so the app reads nothing from the peer itself while the session runs.

## Lua API

```lua
local networkReplication = require('network-replication')
```

### networkReplication.newSession(options)

Makes a [`Session`](#session) for the peer of a match and returns it. The options `types`, `calls`, `stepRate`, `sendInterval`, `maxObjects` and `migration` are the same on every machine, and a player with other ones does not join. The table `options` takes these keys.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `peer` | peer | Required | The peer of the match, a peer of `haylen.net` or a table with its methods. |
| `types` | list of tables | Required | The types of the objects of the match with their fields, as `net.newStateReplicator` takes them. |
| `authority` | integer | The server | The ID of the player that decides the state. A member needs it, a client may name its server, and a server takes none but its own ID. |
| `players` | list of integers | `{}` | The IDs of the players that the peer reached before the session was made. |
| `calls` | list of tables | `{}` | The [calls](#calls) of the match, at most 255. |
| `step` | function | None | The function `step(step)` that runs one step of this player, before the session captures the state of the step. |
| `accept` | function | Takes everyone | The function `accept(player, data)` of the authority that takes a player into the match, with the `data` that the player gave its session. It returns nothing or `true` to take the player, a table to take it with its own settings, or `false` and a sentence to refuse it. |
| `data` | value | None | What this player tells the authority as it joins, such as its name, in any value that MessagePack holds. |
| `stepRate` | number | `60` | The steps of one second, above `0` and at most `1000`. |
| `sendInterval` | integer | `2` | The steps between two packets of the state, from `1` to `10`. |
| `bytesPerStep` | number | `0` | The bytes of state that the authority sends each player for one step on average, from `0` to `65535`, where `0` is no bound. |
| `packetSize` | integer | `1100`, or what the peer carries when that is less | The largest packet of the state in bytes. |
| `history` | integer | `64` | The steps of the past that the session keeps, from `64` to `1024`. |
| `extrapolation` | number | `6`, or three times `sendInterval` when that is more | The steps that an object goes on moving when its next state is late, from `0` to `1000`. |
| `maxObjects` | integer | `16384` | The most objects at once, from `1` to `65536`. |
| `timeout` | number | `5` | The seconds of silence after which the match [waits for a player](#when-a-player-loses-the-connection), above `0` and at most `3600`. A player that has not been taken into the match yet ends its session instead. |
| `returnTime` | number | `60` | The seconds that the match keeps the place of a player that lost the connection or went silent, from `0` to `3600`. With `0` the player leaves at once. The authority and each player count with their own option, so give every machine the same one. |
| `migration` | boolean or function | `false` | Whether the match [goes on with another player](#when-the-host-leaves) once its authority leaves, for a peer of the role `'member'`: `true` for the next player in the order of the match, or a function that returns the ID of the player that decides the match, and `nil` while it does not know. |
| `minViewDelay` | number | `0` | The fewest steps by which a player sees the state late, from `0` to `1000`. |
| `maxViewDelay` | number | `30`, or `minViewDelay` when it is larger | The most steps by which a player sees the state late, from `minViewDelay` to `1000` and below `history`. |

The table that `accept` returns takes these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `groups` | integer | `0` | The groups that the player is in, as [`state:addPlayer`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/net.md#stateaddplayerplayer-options) of the engine takes them. |
| `bytesPerStep` | number | The option of the session | The bytes of state for one step of this player. |
| `data` | value | None | What the authority tells the player, which its event `started` hands over. |

```lua
local session = networkReplication.newSession({
    peer = peer,
    types = types,
    accept = function(player, data)
        if banned[data.name] then
            return false, 'This account cannot join the match.'
        end
        return {data = {map = 'harbor'}}
    end,
})
```

### Calls

Each item of the option `calls` is a table with these keys. The order of the list is the same on every machine.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | Required | The name of the call, from 1 to 64 bytes. |
| `caller` | string | `'authority'` | Who makes the call: `'authority'`, whose call the players hear, `'owner'`, the player that owns the object of the call, or `'anyone'`. The authority hears the calls of the last two. |
| `reliable` | boolean | `true` | Whether the call always arrives, in order. A call that means nothing when it is late, such as a sound, takes `false`. |

```lua
calls = {
    {name = 'exploded'},
    {name = 'fire', caller = 'owner'},
    {name = 'footstep', reliable = false},
}
```

### Session

A `Session` runs one match for one player. An app may run several, each with a peer of its own.

#### session:update(dt)

Moves the session by the seconds `dt` of a frame. It reads the peer, runs the steps that the clock asks for, shows the state and sends what changed. Call it once in every frame. The function `step`, the function `accept` and the listeners run inside it. Calling it after the session ended raises an error.

```lua
function match:update(dt)
    self.session:update(dt)
end
```

#### session:on(event, fn, options)

Listens to the event `event` of the session with the function `fn` and returns a [`Connection`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/signal.md#connection). The table `options` takes `owner`, whose end disconnects the listener.

```lua
session:on('joined', function(event) print('The player ' .. event.player .. ' joined.') end, {owner = self})
```

#### session:call(name, options)

Makes the call `name`, which leaves with the next packets. The match must run. A call of the authority reaches the players, and the authority hears it too, at once. A call of a player reaches the authority alone, and the authority that makes one hears it alone.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `object` | integer | None | The object that the call is about, which a call of an owner needs. Only the players that receive the object, or that received it as the call was made, hear the call. |
| `arguments` | value | None | What the call carries, in any value that MessagePack holds. |
| `player` | integer | Every player | The one player that hears a call of the authority. |

```lua
session:call('fire', {object = ship, arguments = {angle = 1.2}})
```

#### session:onCall(name, fn, options)

Listens to the call `name` with the function `fn` and returns a `Connection`. The table `options` takes `owner`. The listener receives a table with `player`, the ID of the player that made the call, `object`, `arguments` and `step`. On the authority, the `step` of a call of another player is the step that the player saw as it made the call, so the authority finds what the player aimed at.

```lua
session:onCall('fire', function(call)
    local seen = session.replicator:valueAt(target, 'position', call.step)
end, {owner = self})
```

A player hears a call of the authority once its view reaches the step of the call. A reliable call whose object has not arrived waits for it up to one second and is then dropped, and an unreliable one is dropped at once. The authority drops a call about an object that the player does not receive or no longer owns, since the player could not know yet.

#### session:disconnect(player)

Takes the player out of the match and ends its connection at the end of the next update. Only the authority disconnects a player.

```lua
session:disconnect(player)
```

#### session:players()

Returns a new list with the IDs of the other players of the match in the order that they joined, those that are away among them. On a player that is not the authority, the list holds the authority alone once it joined.

```lua
print(#session:players() + 1 .. ' players in the match.')
```

#### session:awayPlayers()

Returns a new list with the IDs of the players that the match waits for. On a player that is not the authority, the list holds the authority alone while it is out of reach.

```lua
for _, player in ipairs(session:awayPlayers()) do
    print('The player ' .. player .. ' may come back.')
end
```

#### session:close()

Ends the session and disconnects every listener. The peer stays open, and the other players hear the player leave once the app closes it.

```lua
session:close()
peer:close()
```

#### Properties

The session refreshes its properties in every update. The game reads them and never writes them.

| Property | Type | Meaning |
| --- | --- | --- |
| `state` | string | `'waiting'` until the match starts, `'running'` while it runs and `'ended'` once it ended or closed. |
| `replicator` | `StateReplicator` | The state replicator of the match. The authority has it at once, and another player from its event `started`. |
| `authority` | integer | The ID of the player that decides the state, `nil` on a client that has not reached its server. |
| `isAuthority` | boolean | Whether this player decides the state. |
| `isMigrating` | boolean | Whether the authority left and the next one has not answered this player yet, such as for a sign on the screen. |
| `peer` | peer | The peer of the match. |
| `step` | integer | The last step that this player ran. |
| `viewStep` | number | The step that this player shows, which is `step` on the authority. |
| `viewDelay` | number | The steps by which the view stays behind the clock, `0` on the authority. |
| `roundTrip` | number | The seconds of the round trip to the authority, `0` on the authority. |

```lua
print(string.format('Ping %.0f ms, %.1f steps behind.', session.roundTrip * 1000, session.viewDelay))
```

#### Events

| Event | Table | When |
| --- | --- | --- |
| `started` | `{step, data}` | The match runs. The `data` is what `accept` gave this player. On the authority it comes with the first update. |
| `joined` | `{player, data}` | The authority took the player into the match. The `data` is what the player gave its session. |
| `away` | `{player, returnTime}` | The player lost the connection or went silent, and the match keeps its place for `returnTime` seconds. The authority hears it about each player, and a player about the authority. |
| `returned` | `{player}` | The player that was away is back. |
| `left` | `{player, reason, message}` | The player left the match of the authority. The `reason` is `'left'`, `'timeout'`, `'invalidPacket'` or `'disconnected'`. |
| `refused` | `{player, reason, message}` | The authority did not take a player. The `reason` is `'version'`, `'types'`, `'options'`, `'calls'`, `'refused'` or `'invalidPacket'`. |
| `created` | `{kind, object, type}` | An object appears on a player that is not the authority, or was on its way to it as it became the authority. |
| `removed` | `{kind, object, type, destroyed}` | An object leaves the view of a player that is not the authority. |
| `ownerChanged` | `{kind, object, type}` | An object has another owner. |
| `changed` | `{kind, object, type, field}` | A field with `notify` shows another value. |
| `migrated` | `{authority, earlier, data}` | The match goes on with the player `authority` after the player `earlier` left it. The `data` is what `accept` of the next authority gave this player. |
| `ended` | `{reason, message}` | The match ended for a player that is not the authority, or for one that became it and that nobody followed. |
| `message` | `{kind, player, channel, data}` | A message of the peer that is not a packet of the session arrived. |

The events `created`, `removed`, `ownerChanged` and `changed` are the ones that [`state:update`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/net.md#stateupdatestep) of the engine returns, with the same tables.

| Reason of `ended` | Sentence |
| --- | --- |
| `'left'` | `The player <player>, which decides the state of the match, left it or disconnected this player.` |
| `'timeout'` | `The player <player> did not come back within <seconds> seconds.`, or `The player <player>, which decides the state of the match, sent nothing for <seconds> seconds.` in a match that has not started or waits for nobody |
| `'refused'` | The sentence of the function `accept`, or `The authority refused the player.` |
| `'version'` | `The player <player> plays with another version of the Network Replication plugin. Every player of a match needs the same version.` |
| `'types'` | `The player <player> describes other types of objects in the option "types". Every player of a match needs the same version of the app.` |
| `'options'` | `The player <player> runs the match with another "stepRate", "sendInterval", "maxObjects" or "migration". Every player of a match needs the same ones.` |
| `'calls'` | `The player <player> describes other calls in the option "calls". Every player of a match needs the same ones in the same order.` |
| `'authority'` | `The player <player> is not the authority of its session. Name the player that decides the state in the option "authority".` |
| `'invalidPacket'` | `The player <player> sent a packet of the session that is damaged or breaks the protocol of the plugin.` |

## Errors

| Message | Cause |
| --- | --- |
| `The options of "<function>" are a table, not a <type>.` | The options are missing or not a table. |
| `Unknown option "<key>".` | An option that does not exist. |
| `The option "peer" of "networkReplication.newSession" is the peer of the match, such as one of "net.newPeer", not a <type>.` | The peer is missing. |
| `The option "<option>" of "networkReplication.newSession" is an integer from <low> to <high>.` | An integer option is out of its range. |
| `The option "<option>" of "networkReplication.newSession" is a number from <low> to <high>.` | A number option is out of its range. |
| `The option "<option>" of "networkReplication.newSession" is a number above 0 and at most <high>.` | The option `stepRate` or `timeout` is out of its range. |
| `The option "step" of "networkReplication.newSession" is the function that runs one step of this player, not a <type>.` | The option `step` is not a function. |
| `The option "accept" of "networkReplication.newSession" is the function that takes a player into the match, not a <type>.` | The option `accept` is not a function. |
| `The option "authority" of "networkReplication.newSession" is the ID of a player of the peer, above 0.` | The option `authority` is not an ID. |
| `The server of a peer is the authority of its session, so it takes no option "authority".` | A server names another player. |
| `A session of members needs the option "authority", the ID of the member that decides the state, the same on every machine.` | A member names no authority. |
| `A client is not the authority of a session, which is its server.` | A client names itself. |
| `The option "migration" of "networkReplication.newSession" is a boolean or a function, not a <type>.` | The option `migration` has another type. |
| `The function "migration" of "networkReplication.newSession" returns the ID of a player or "nil", not "<value>".` | The function of the option `migration` returned something else. |
| `The option "migration" of "networkReplication.newSession" needs a peer of the role "member", since a client does not reach the other clients that could go on.` | A server or a client asks for `migration`. |
| `The option "players" of "networkReplication.newSession" is the list of the IDs of the players that the peer reached already, not a <type>.` | The option `players` is not a list. |
| `The item <index> of the option "players" of "networkReplication.newSession" is not the ID of a player, an integer above 0.` | An item is not an ID. |
| `The option "calls" of "networkReplication.newSession" is a list of at most 255 calls, in the same order on every machine.` | The option `calls` is not a list or is too long. |
| `The call <index> of "networkReplication.newSession" needs a "name" of 1 to 64 bytes that no other call has.` | A call has no name, a long one or the one of another call. |
| `The "caller" of the call "<name>" is "authority", "owner" or "anyone", not "<value>".` | A call names another caller. |
| `The option "reliable" of the call "<name>" is a boolean, not a <type>.` | The key `reliable` of a call has another type. |
| `The players show the state up to <steps> steps late, and the session keeps <steps> steps of it. Raise the option "history" or lower "maxViewDelay".` | The option `maxViewDelay` is not below `history`. |
| `The seconds of "session:update" are a finite number of 0 or more.` | The seconds of a frame are negative or not a number. |
| `The replication session ended. Make a new session for the next match.` | The function `session:update` ran after the session ended. |
| `The replication session has no event "<event>". Its events are "started", "joined", "away", "returned", "left", "refused", "created", "removed", "ownerChanged", "changed", "migrated", "ended", "message".` | The function `session:on` named another event. |
| `The listener of "<method>" is a function, not a <type>.` | The function `session:on` or `session:onCall` received no function. |
| `The replication session has no call "<name>". Name it in the option "calls" of "networkReplication.newSession" on every machine.` | A call that the options do not name. |
| `The match of the replication session does not run, so nobody hears a call. Call after the event "started".` | A call before the match started or after it ended. |
| `The call "<name>" belongs to the owner of an object, so it needs the option "object".` | A call of an owner without its object. |
| `The match has no object <object> for the call "<name>".` | A call about an object that this player does not have. |
| `The call "<name>" takes <size> bytes with its arguments, and the peer carries <size> in one message. Send less.` | The arguments of a call are too large for the peer. |
| `The call "<name>" belongs to the authority of the match, so this player only hears it.` | A player makes a call of the authority. |
| `The call "<name>" belongs to the owner of the object <object>, which this player is not.` | A player makes a call about an object of another player. |
| `The call "<name>" belongs to the owner of the object <object>, which is the player <player>.` | The authority makes a call about an object of another player. |
| `Only a call of the authority takes the option "player", and "<name>" is not one.` | A call of the players names a player. |
| `The player <player> is not in the match.` | The authority names a player that is not in the match. |
| `Only the authority of a replication session disconnects a player.` | Another player called `session:disconnect`. |
| `The function "accept" of a replication session returns a table, nothing, or false with the reason, not a <type>.` | The function `accept` returned another value. |

An error in the description of `types` carries the sentence of the engine.

## Tests

The app in `tests/` plays matches in one app over the local network of the engine, with latency, jitter and the loss of packets, and checks that every player shows the state of the authority, that calls arrive once and with their state, that players join, leave, freeze, lose the connection, come back to their place and break the protocol without harm to the others, and that the match goes on after its host left. Build it for this machine and run the package that the build stages on the headless player of the desktop SDK, which exits with the status `1` when a test fails:

```sh
haylen --json app build tests --target player > build/network-replication-tests.json
"$sdk/bin/haylen-headless" "$package" --frames 600
```

The variable `sdk` names the folder of the desktop SDK, and `package` the staged package that the result of the build names.

## Sample

The app in `sample/` is a harbor where up to eight boats collect crates. One app hosts a WebSocket server on the port 7401, and the others join it at any moment with the address of that machine, from any platform, since the page of a browser joins too. The arrows, WASD, a gamepad stick or the touch stick steer the boat, and Space, the south button or the touch button sound its horn.

```sh
haylen app run sample
```

## Limits

- A player sees the state of the others a few steps late, and what it does shows once the authority answered. A game that needs its own character to answer at once takes the [Network Prediction](../network-prediction/README.md) plugin on top of this one.
- A match of a server and its clients ends when the server leaves, since the clients do not reach each other. Only a match between members goes on, with the option `migration`.
- The page of a browser hosts no match of the sample, since it accepts no connections, and it joins one that an app on another platform hosts.
