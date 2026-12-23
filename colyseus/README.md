# 🛰️ Colyseus

The Colyseus plugin for [Haylen](https://github.com/haylen-org/haylen) apps is the client of [Colyseus](https://colyseus.io), the multiplayer framework of Node.js, written in Lua alone. It asks the matchmaker of the server for a seat, joins the room over a WebSocket or a WebTransport session, decodes the state of the room from the binary form of its schemas into plain Lua tables, with no copy of the schemas of the server, calls the listeners of its changes, smooths and predicts the fields of the state between the patches of the server, sends and receives messages and requests, and reconnects on its own when the connection drops.

The API has the names, the arguments and the defaults of the official JavaScript SDK of Colyseus, `@colyseus/sdk`, so its documentation and its examples read the same in Lua, with the few changes of form that Lua needs, which [From the SDK to Lua](#from-the-sdk-to-lua) lists.

## Compatibility

The plugin always follows the latest release of Colyseus, which is 0.18 with version 5 of its schemas, and only that release. A new release of Colyseus reaches the plugin as soon as it ships, with the names and the defaults of its SDK, and the plugin keeps no path for an earlier release, so the server of an app runs the latest Colyseus too. The property `colyseus.Client.VERSION` holds the version of the protocol that the plugin speaks.

| Platform | Native part | What runs |
| --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, tvOS, visionOS | None | The Lua API alone. |
| macOS, Windows, Linux | None | The Lua API alone. |
| Android | None | The Lua API alone. |
| Web | None | The Lua API alone. |

A C++ app without Lua does not use the plugin, since it runs only in Lua.

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path colyseus --reference --app my-app
```

The command lists the plugin in the `plugins` section of the `haylen.json` of the app as a reference to its folder in the repository of the Haylen plugins. Without `--reference`, the command copies the plugin into `plugins/colyseus/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`. The plugin takes no parameters.

## Setup on each platform

The plugin has no native part and owns no permission, so it needs only what the network of each platform asks of every app. A server in production listens on `https://` and `wss://`, which every platform reaches without any setting.

| Platform | Setup |
| --- | --- |
| macOS, Windows, Linux | None. A server on the same machine answers at `ws://127.0.0.1:2567`. |
| iOS, iPadOS, Mac Catalyst, tvOS, visionOS | The matchmaking runs over HTTP through `NSURLSession`, so App Transport Security decides which plain `http://` servers the app reaches. A server on the local network needs `NSAllowsLocalNetworking` under `NSAppTransportSecurity` in the `infoPlist` of the Apple sections of `haylen.json`, and iOS asks the person before the app reaches the local network, with the `NSLocalNetworkUsageDescription` that the same `infoPlist` gives. The simulator reaches the Mac at `127.0.0.1`. |
| Android | The template of the app declares `INTERNET`. The matchmaking runs over `HttpURLConnection`, which refuses a plain `http://` server unless the network security configuration of the app allows cleartext traffic to its host, which the app sets with the `files` or the `manifest` of the `android` section of `platforms` in `haylen.json`. From Android 17, a server on the local network needs the permission `ACCESS_LOCAL_NETWORK`, which a plugin of the app declares and asks for. The emulator reaches the machine that runs it at `10.0.2.2`. |
| Web | A page served over HTTPS reaches only `https://` and `wss://` servers, and the server answers the requests of the matchmaker to the origin of the page through CORS, which Colyseus does by default. |

The [networking guide of Haylen](https://github.com/haylen-org/haylen/blob/main/docs/network/networking.md) explains the rules of each platform.

## How a room connects

- **Matchmaking.** A join asks the matchmaker of the server over HTTP for a seat in a room, through the route `/matchmake/<method>/<room>` with the join options as JSON, and the server answers with a seat reservation. The client then opens the connection of that seat, and the join resolves once the server welcomes the client with the description of the state.
- **Messages.** A message has a type, a string or a whole number, and a payload that travels as MessagePack through a [codec](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/net.md#netnewmessagepackoptions) of `haylen.net`, which `room:send` writes and `room:onMessage` reads. The head of every message is written with the byte writer of `haylen.collections` and every message leaves as one binary frame of the WebSocket, or with its length in front of it on the stream of a WebTransport session. A request, `room:request`, is a message whose handler on the server answers the client, so the app awaits its result.
- **Dates and `undefined`.** The server writes a JavaScript `Date` as the timestamp of MessagePack, which reads as a [`MessagePackTimestamp`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/net.md#messagepacktimestamp) of `haylen.net` with its `seconds` and `nanoseconds`, and a timestamp that the app makes with `net.messagePackTimestamp` reaches the server as a `Date`. The server writes an `undefined` as the MessagePack extension of type `0`, which reads as `nil`. The codec of the plugin is its own, so the app and other plugins give the same types to extensions of theirs.
- **Reconnection.** A connection that drops with one of the codes of a drop, `1001`, `1005`, `1006` or `4010`, calls the listeners of `room:onDrop` and reconnects with the reconnection token of the room after a delay that grows with each attempt, while the messages that `room:send` sends meanwhile wait, up to `maxEnqueuedMessages`, and leave once the connection is back. A room that joined less than `minUptime` milliseconds before the drop leaves instead, since its server most likely refused it. Every other close, also one that ends an attempt to reconnect, such as the `4003` of a server that no longer keeps the seat, leaves the room and calls the listeners of `room:onLeave`. The settings and the state of the reconnection live in `room.reconnection`, as in the SDK.
- **Inputs and the clock.** A room whose server declares an input schema with `defineInput` describes it in the welcome, and `room:input()` returns its handle. The app writes the fields of `input.data` and calls `input:send()` once a step, which sends only the fields that changed, numbered from 1. The server stamps its messages with its time and the number of the last input that it processed, which the plugin reads to measure the round trip of each input and to estimate the time of the server in `room.clock`.
- **Owners and time.** Every time of the plugin is in milliseconds, as in the SDK. Every call that waits returns a promise and takes, after the arguments of the SDK, a table with an `owner`, a `cancel` and a `timeout`, and fails with the code `cancelled` when its owner ends or its cancellation cancels first, and with the code `timeout` when its time runs out. Every listener takes an `owner` and ends with it. The client and each room are born with an owner: a room belongs to the `owner` of its join, or to the [default owner](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/events.md#owners) without one, and leaves with consent once that owner ends, and a client ends with the `owner` of `colyseus.Client.new`, or with the default owner without one. Every listener of a room ends once the room leaves, however it leaves. The waits of the plugin count real time, so the pause of the app and its time scale never stop a reconnection or a request.
- **Transports.** The option `protocol` of a client names the transport of its rooms. The transport `ws`, the default, is a WebSocket, which carries every message on its one reliable channel, so `room:sendUnreliable`, the unreliable requests and the unreliable inputs arrive reliably and the plugin writes a warning once. The transport `h3` is a [WebTransport session](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/net.md) over HTTP/3, for a server that runs the `H3Transport` of Colyseus: the reliable messages travel in order on one stream, and the messages that may be lost travel as datagrams, so a lost one never holds the others back. A message that may be lost and is larger than a datagram travels on the stream, with a warning once.

The transport `h3` needs a secure endpoint, whose matchmaking runs over HTTPS on the same host and port:

```lua
local colyseus = require('colyseus')

local client = colyseus.Client.new('https://play.example.com', {protocol = 'h3'})
```

## How the state decodes

- **The description of the types.** The server describes the types of the state of a room once, in a message that Colyseus calls the reflection, and the plugin makes the decoder of the state from it. So the client keeps no copy of the schemas of the server, and a new field on the server reaches the client without a change to the app.
- **Instances.** An instance of a schema is a plain Lua table whose keys are the names of its fields, so `player.x` reads the field `x`. A field that the server has not set yet reads `nil`.
- **Collections.** An `ArraySchema` reads like a Lua sequence whose positions count from 1, a `MapSchema` maps strings to items in the order they were added, and a `SetSchema`, a `CollectionSchema` and a `StreamSchema` hold items under keys that count from 1. Each collection is the same Lua table for as long as the server keeps it, so an app may hold on to it.
- **Numbers.** A `number`, a `float32` and a `float64` read as Lua numbers, and every integer type reads as a Lua integer. A `uint64` or a `biguint64` above `math.maxinteger` reads as the nearest float, since no Lua integer holds it. A quantized number, which travels as an integer of 8, 16 or 32 bits over a range, reads as the float that every language computes from it.
- **Patches and listeners.** After the full state, the server sends patches with what changed. The plugin applies a whole patch first and then calls the listeners of its changes in order, so each listener sees the state that the patch made.
- **Reconnection.** A full state that the server sends to a client that already holds one, such as after a reconnection, replaces it through `decoder:decodeResync`, which removes every item that the new state lacks and calls the listeners of each removal, while the items that stay keep their tables and their listeners.
- **Damaged bytes.** The bytes come from a server, so the decoder checks every size and index before it uses them. A message that ends early or names a value that it cannot hold stops with a sentence that says what is wrong, and the state keeps what the message changed before the damage. A message that names a field or a structure that the client does not know skips to the next structure that it knows and writes a warning to the log once, since the schemas of the client and the server then differ.

## How the prediction smooths

- **Why.** The server sends its state some 20 to 60 times a second, while the app draws at the rate of the display, so a field drawn as it arrives moves in steps. A prediction, `colyseus.Predict.get`, follows the numbers that the app picks and returns for every frame a value that moves smoothly between the patches.
- **Modes.** `lerp` draws the past: it keeps the last 16 values with the times they arrived and interpolates the value at `delay` milliseconds behind the present, so remote players move smoothly and exactly through the positions of the server. `extrapolate` carries the newest value forward along its recent slope for up to `maxExtrapolate` milliseconds, `damped` eases toward the newest value over `smoothMs`, `raw` reads the value as it arrived, and `reckon` runs a `step` function of the app on a copy of the instance from the last state of the server to the present, so a fast object shows where it is now.
- **The time of the server.** While `room.clock` hears the time of the server, which needs an input that the room on the server declares with `defineInput`, every value is stamped with the time of the server of its patch and the interpolation follows `clock:serverNow()`, so the jitter of the network never reaches the motion. Without it, the values are stamped with the local time when they arrive.
- **Frames.** The app calls `predict:tick()` once a frame, before it reads the values with `predict:value`, so every value of a frame reads the same time.
- **Profiles.** The defaults of the prediction are one profile that every field without settings of its own follows, so `predict:setDefaults` retunes them all at once. The fields of `attach` and `attachAll` with settings of their own share a profile for each group of settings.
- **Rollback.** What this client controls, such as its own player, cannot wait for the server. A rollback, `predict:reconciler` for one instance or `predict:sim` for a whole simulation, runs the `step` function of the app at once for every input that the app sends, with the same fixed step as the server. When the server acknowledges an input, the rollback compares the state of the server with what it predicted for that input. A match costs nothing. A difference takes the state of the server, replays every input that the server has not processed yet and fades the difference over `smoothMs`, so the player never sees a jump, while a difference past `snap` is a teleport and jumps at once.
- **Fixed steps.** `predict:tick()` returns how many fixed steps of the rollbacks are due in the frame, at most 5, and the app sends that many inputs right after it, before it reads any value. A rollback renders between its last two steps by the time of the frame, so it moves smoothly at any rate of the display. The step comes from the server, which sets it with `setFixedTimestep`, or from the options `stepMs` or `stepSeconds`.
- **One delay.** The input of a rollback stamps the delay of the prediction, the option `delay`, so the server rewinds a shot to exactly what the player saw, unless `room:input` got its own `renderDelay`.
- **Overlay.** The fields that a rollback drives read through it in `predict:value`, so the app reads every instance the same way. The smoothing that `attach` or `attachAll` gave the field stays aside and takes over again once the rollback is disposed.
- **Determinism.** A replay runs the same `step` again, so the step depends only on its state, its input and `ctx`. A value that only the live step knows, such as a random number, goes through `ctx:memo`, which a replay reads back. The step of the client and of the server share their constants and their step, and the option `warnOnDivergence` warns when the corrections keep exceeding a tolerance, a sign that the two simulations differ.
- **Events and spawns.** The sound of a shot or a bullet that leaves the gun cannot wait for the server either. A channel of events, `predict:defineEvent`, shows an event at once and keeps it under a key until the server confirms it or the event runs out of time, which calls its `onReject` so the app takes back what it showed. The spawns of a collection, `predict:spawns`, show a predicted item at once and match it with the item that the server adds later, so the bullet keeps flying without a second copy.
- **Teleports, angles and quiet gaps.** A field with `snap` starts again from a value that jumps further than it, instead of gliding there. A field with `angle` takes the short way around the circle. A value that arrives after a quiet gap, such as an object that stops and starts again, starts its motion from the value it held, instead of gliding over the whole gap.

## From the SDK to Lua

The API keeps every name of the SDK. These are the changes of form that Lua and Haylen need.

| In the SDK | In Lua |
| --- | --- |
| `new Client(endpoint, options)` | `colyseus.Client.new(endpoint, options)`. |
| `Client.selectByLatency`, `Callbacks.get`, `Predict.get`, `Reflection.decode` | `colyseus.Client.selectByLatency`, `colyseus.Callbacks.get`, `colyseus.Predict.get`, `colyseus.Reflection.decode`. |
| `await client.joinOrCreate(...)` | `client:joinOrCreate(...):await()` inside a task, since every call that waits returns a promise of Haylen. A failure answers `nil`, its message and the failure `{code, message, data}`. |
| `room.onStateChange(callback)`, `room.onStateChange.once(callback)` | `room:onStateChange(listener, {once = true})`, and the same for `onError`, `onLeave`, `onDrop` and `onReconnect`. |
| The function that removes a listener | The `Listener` that every registration returns, which removes it when called, as `listener()`, or through `listener:disconnect()`. |
| `room.onStateChange.clear()` | `room:removeAllListeners()`. |
| `room.connection.isOpen` | `room.connected`. |
| A time in milliseconds | A time in milliseconds, everywhere. |
| A `Date` in a message | A `MessagePackTimestamp` of `haylen.net`, which `net.messagePackTimestamp(seconds, nanoseconds)` makes. |
| `rootSchema` of a join | None, since the state always decodes from the description that the server sends. |
| `fetchFn` of the client options | None, since the requests go through the `http` module of Varn. |
| `onDisposed` of a rollback, `dispose()`, `dead` | The same, with `controller:onDisposed(hook)`. |
| `local` of a spawn | `predicted`, since `local` is a keyword of Lua. |
| `DEFAULT_GRACE_TICKS` | `colyseus.DEFAULT_GRACE_TICKS`. |
| A position of an `ArraySchema` from 0 | A position from 1, as every Lua sequence. |

Haylen adds an `owner` where the SDK has none, always in a table of options after the arguments of the SDK, so the arguments of the SDK keep their places.

## Usage

The app makes a client of its server, joins a room and listens to the state and the messages of the room.

```lua
local async = require('async')
local colyseus = require('colyseus')

local Battle = {}

function Battle:load()
    self.client = colyseus.Client.new('wss://play.example.com', {owner = self})
    async.spawn(function()
        local room, message = self.client:joinOrCreate('battle', {mode = 'duel'}, {owner = self}):await()
        if room == nil then
            print('The battle could not start. ' .. message)
            return
        end
        self.room = room
        local callbacks = colyseus.Callbacks.get(room)
        callbacks:onAdd('players', function(player, sessionId)
            print('The player ' .. player.name .. ' joined.')
            callbacks:listen(player, 'hp', function(hp)
                print('The player ' .. player.name .. ' has ' .. hp .. ' points of health.')
            end, true, {owner = self})
        end)
        room:onMessage('countdown', function(seconds)
            print('The battle starts in ' .. seconds .. ' seconds.')
        end)
        room:onLeave(function(code)
            print('The room closed with the code ' .. code .. '.')
        end)
        room:send('ready', {deck = 3})
    end)
end

return Battle
```

The room leaves with consent once the scene ends, since the scene owns its join, and its listeners end with it.

A request awaits what the handler of its type on the server returns.

```lua
async.spawn(function()
    local profile, message = room:request('getProfile', {id = 42}, {timeout = 5000}):await()
    if profile == nil then
        print('The profile could not load. ' .. message)
        return
    end
    print('The player is ' .. profile.name .. '.')
end)
```

An app that receives the state some other way, such as from a replay, hands a decoder the bytes of the description and then the bytes of the state and of each patch.

```lua
local colyseus = require('colyseus')

local decoder = colyseus.Reflection.decode(reflectionBytes)
local callbacks = colyseus.Callbacks.get(decoder)
callbacks:listen('currentTurn', function(turn)
    print('The turn is ' .. turn .. '.')
end)
assert(decoder:decode(stateBytes))
assert(decoder:decode(patchBytes))
```

A prediction smooths the players of a room between the patches of the server.

```lua
local colyseus = require('colyseus')

local Arena = {}

function Arena:enter()
    self.predict = colyseus.Predict.get(self.room, {delay = 100})
    self.stopPlayers = self.predict:attachAll('players', {x = 'lerp', y = 'lerp', heading = {angle = true}})
end

function Arena:update()
    local predict = self.predict
    predict:tick()
    for _, player in self.room.state.players:entries() do
        self.sprites[player.name]:setPosition(predict:value(player, 'x'), predict:value(player, 'y'))
    end
end

function Arena:exit()
    self.predict:dispose()
end

return Arena
```

A rollback predicts the player of this client and sends one input for each due step.

```lua
local colyseus = require('colyseus')

local Arena = {}

function Arena.move(ctx, player, command)
    player.x = player.x + command.dx * 200 * ctx.dt
    player.y = player.y + command.dy * 200 * ctx.dt
end

function Arena:enter()
    self.input = self.room:input()
    self.predict = colyseus.Predict.get(self.room)
    self.predict:attachAll('players', {x = 'lerp', y = 'lerp'})
    local me = self.room.state.players:get(self.room.sessionId)
    self.me = self.predict:reconciler(me, {input = self.input, step = Arena.move, fields = {'x', 'y'}})
end

function Arena:update()
    local steps = self.predict:tick()
    for _ = 1, steps do
        self.input.data.dx = self.joystick.x
        self.input.data.dy = self.joystick.y
        self.input:send()
    end
    for _, player in self.room.state.players:entries() do
        self.sprites[player.name]:setPosition(self.predict:value(player, 'x'), self.predict:value(player, 'y'))
    end
end

return Arena
```

## Lua API

```lua
local colyseus = require('colyseus')
```

### colyseus.Client.new(endpoint, options)

Makes a [`Client`](#client) of the server at `endpoint`, an address with the scheme `ws`, `wss`, `http` or `https`, such as `wss://play.example.com`, or a table of settings, and `ws://127.0.0.1:2567` when it is `nil`. A secure scheme reaches the server over TLS.

| Setting | Type | Default | Description |
| --- | --- | --- | --- |
| `hostname` | string | required | The host of the server. |
| `secure` | boolean | `false` | Whether the client reaches the server over TLS. |
| `port` | integer | the port of the scheme | The port of the server. |
| `pathname` | string | none | The path under which the server listens, such as `/game`. |
| `searchParams` | string | none | The query that every address of the client carries, without `?`. |
| `protocol` | string | `ws` | The transport of the rooms, as the option `protocol`. |

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `headers` | table | none | The headers that every HTTP request of the client sends. |
| `urlBuilder` | function | none | `urlBuilder(url)`, which returns the address that the client reaches instead of `url`, for every HTTP request and every connection of a room, such as an address through a proxy. With the transport `h3`, a room opens its session at the host and port of the address that it returns. |
| `protocol` | string | `ws` | The transport of the rooms, `ws` or `h3`, as [How a room connects](#how-a-room-connects) explains. |
| `owner` | table or userdata | the default owner | An object, such as an autoload, whose end ends the client: every room that it joined leaves with consent, every call that it waits for fails with the code `cancelled`, every listener of `client.auth` ends, and every later call fails with the code `cancelled`. |

### colyseus.Client.selectByLatency(endpoints, clientOptions, latencyOptions)

Makes a client of every endpoint of the list with `clientOptions`, measures each one with `client:getLatency(latencyOptions)` and resolves with the client of the one with the lowest latency. It fails with the code `unreachable` when no server answers.

```lua
local client = colyseus.Client.selectByLatency({'wss://us.example.com', 'wss://eu.example.com'}, nil, {pingCount = 3}):await()
```

### colyseus.Client.VERSION

The version of the protocol of Colyseus that the plugin speaks, `0.18`.

### colyseus.Reflection.decode(reflection)

Makes the decoder of a state from the string of bytes of the description of its types, and returns a [`Decoder`](#decoder). Bytes that do not hold a description raise `The description of the state is damaged.` with the sentence of the problem.

### colyseus.Callbacks.get(source)

Returns the [`Callbacks`](#callbacks) of the state of a [`Room`](#room) that joined or of a [`Decoder`](#decoder), the same object for every call with the same state.

### colyseus.Predict.get(source, options)

Makes a [`Predict`](#predict) of the state of a room or of a decoder of `colyseus.Reflection.decode`, which smooths the fields of its instances between the patches of the server, as [How the prediction smooths](#how-the-prediction-smooths) explains. A prediction of a room follows `room.clock`, and a prediction of a decoder follows the local time unless the option `clock` gives one. A room whose server declares no input writes a warning once, since its clock never hears the time of the server. The options set the defaults of the prediction, which take the keys of its mode.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `mode` | string | `lerp` | The mode of the fields without one: `lerp`, `extrapolate`, `damped`, `reckon` or `raw`. |
| `delay` | number | `100` | The milliseconds by which `lerp` draws behind the present. The modes `lerp`, `extrapolate` and `damped` take it, as the next four options. |
| `smoothMs` | number | `50`, and `0` for `lerp` | The milliseconds over which `extrapolate` and `damped` ease, and over which the output of `lerp` settles a jump, where `0` follows at once. With the mode `reckon`, the milliseconds over which a correction of the server fades. |
| `maxExtrapolate` | number | `200` | The longest that `extrapolate` carries a value forward. |
| `tickInterval` | number | `0` | The milliseconds between the steps of the server, which line the times of the values up on its grid of steps, where `0` keeps the time each value arrived. |
| `snap` | number | `0` | The jump past which a field starts again from the new value, where `0` never snaps. The modes `lerp`, `extrapolate`, `damped` and `reckon` take it. |
| `step` | function | none | With the mode `reckon`, `step(state, dt, elapsedMs)`, which moves a copy of an instance by `dt` seconds, ending at the time `elapsedMs` of the server. |
| `substep` | number | `16` | With the mode `reckon`, the longest step that `step` takes, in milliseconds. |
| `clock` | table | `room.clock` | A clock with the methods of [`RoomClock`](#roomclock), for a decoder or a replay. |
| `name` | string | the name of the room | The name of the prediction in its warnings. |
| `diagnostics` | boolean | `false` | Whether the rollbacks measure their drift on every acknowledgment and warn about a memo that two calls share and a field that a step uses and its `fields` leave out, which costs time and suits development. |
| `renderPresent` | boolean | `true` | Whether `reckon` runs to `clock:renderNow()`, the smooth time of the server, instead of `clock:serverNow()`. |

### colyseus.classifyDrift(drift, tolerance)

Returns `diverging` while the rolling drift of a rollback, `controller.drift`, reaches `tolerance`, `jitter` while only its peak does, and `matched` otherwise. A tolerance below `0.001`, or none, takes `0.001`, the noise of floats.

### colyseus.DEFAULT_GRACE_TICKS

The inputs after the input of its step that a predicted event of a step waits by default, `10`.

### colyseus.CloseCode

The codes with which a room closes, by name: `normalClosure` (1000), `goingAway` (1001), `noStatusReceived` (1005), `abnormalClosure` (1006), `consented` (4000), `serverShutdown` (4001), `withError` (4002), `failedToReconnect` (4003) and `mayTryReconnect` (4010).

### colyseus.ErrorCode

The codes of the errors of the server, by name: `matchmakeNoHandler` (520), `matchmakeInvalidCriteria` (521), `matchmakeInvalidRoomId` (522), `matchmakeUnhandled` (523), `matchmakeExpired` (524), `authFailed` (525), `applicationError` (526) and `invalidPayload` (4217), which the plugin also reports for a message that it cannot read.

### colyseus.Room.defaultRequestTimeout

The milliseconds that `room:request` waits by default, `10000`, which the app may change.

### Client

A client of one server. Every method that joins a room resolves with the [`Room`](#room) once the server welcomed the client, and takes after the arguments of the SDK the options `owner`, `cancel` and `timeout`, 30000 milliseconds by default. The `owner` of a join, such as a scene, gives the join up when it ends first and then owns the room, which leaves with consent once the owner ends. A join fails with the code `server` and the status and the body of the answer in `data` when the matchmaker refuses it, `network` when the server does not answer, `connection` when the connection of the room fails before the welcome, `closed` when it closes before it, `timeout` and `cancelled`. The `data` of a failure with the code `connection` holds in `code` why the connection failed, one of the [codes of `haylen.net`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/net.md#errors), such as `timeout` for a server that does not answer, `badData` for damaged bytes or `failed` for a connection that the server refuses.

| Method | Description |
| --- | --- |
| `client:joinOrCreate(roomName, joinOptions, options)` | Joins a room of the name that has a free seat, or creates one. |
| `client:create(roomName, joinOptions, options)` | Creates a room of the name and joins it. |
| `client:join(roomName, joinOptions, options)` | Joins a room of the name that has a free seat, and fails when there is none. |
| `client:joinById(roomId, joinOptions, options)` | Joins the room with the ID. |
| `client:reconnect(reconnectionToken, options)` | Joins again a room that the client left without consent, with the `room.reconnectionToken` that it had, such as after the app restarted. |
| `client:consumeSeatReservation(reservation, options)` | Joins the room of a seat reservation that the matchmaker made, such as one that a server of the app asked for on behalf of the player. |
| `client:getLatency(options)` | Measures the round trip to the server over a connection of its own and resolves with it in milliseconds. The option `protocol` is `ws`, the default whatever the transport of the client, or `h3`. The transport `ws` answers the average of `pingCount` pings, one by default, within a `timeout` of 1500 milliseconds by default. The transport `h3` answers the round trip that the session measures itself, about a second after it opens, within a `timeout` of 5000 milliseconds by default. It fails with the code `connection` when the connection fails, with the code of `haylen.net` in `data.code`, and `closed` when the server ends it first. |

#### client.http

The [`HttpClient`](#httpclient) of the client, which reaches the other routes of the server.

#### client.auth

The [`Auth`](#auth) of the client, which signs the user in through the routes `/auth` of the server.

#### client.settings

The settings of the endpoint, with `hostname`, `secure`, `port`, `pathname`, `searchParams` and `protocol`.

### Auth

The authentication of a client. The token of the signed-in user travels with every request of `client.http` in the header `Authorization` and with every join, and the plugin keeps it in the file `colyseus-auth-token` of the storage of the app, so the next start signs in with it again. Each call that waits takes after the arguments of the SDK the options `owner`, `cancel`, `timeout` and `headers` of [`HttpClient`](#httpclient) and fails like its requests.

| Member | Description |
| --- | --- |
| `auth.token` | The token of the signed-in user, or `nil`. The app may set it, such as to a token that its own server got from a provider. |
| `auth.settings` | The path of the routes, `/auth`, and the name of the file of the token, `colyseus-auth-token`, in `path` and `key`, which the app may change before it signs in. |
| `auth:onChange(listener, options)` | Calls `listener({user, token})` after every sign-in, registration and sign-out, and returns its [`Listener`](#listener). The first listener also hears the user of the kept token, or an empty table when there is none or the server does not answer. The options hold an `owner` and `once`. |
| `auth:getUserData(options)` | Resolves with `{user}` of the signed-in user, or fails with the code `unauthenticated` without a token. |
| `auth:registerWithEmailAndPassword(email, password, extra, options)` | Registers a user and signs it in, with `extra` as the options that the server reads. Resolves with `{user, token}`. |
| `auth:signInWithEmailAndPassword(email, password, options)` | Signs a user in and resolves with `{user, token}`. |
| `auth:signInAnonymously(extra, options)` | Signs an anonymous user in and resolves with `{user, token}`. |
| `auth:sendPasswordResetEmail(email, options)` | Asks the server to send the email that resets the password, and resolves with its answer. |
| `auth:signInWithProvider(providerName, settings)` | Fails with the code `unsupported`, since a provider signs in through a window of a browser that answers the page that opened it, which an app is not. The app signs in on its own server and sets `auth.token` instead. |
| `auth:signOut()` | Forgets the token, removes its file and calls the listeners of `onChange`. |

### Input

The input of a room, whose fields the app writes in `input.data` and sends with `input:send()`.

| Member | Description |
| --- | --- |
| `input.data` | The plain table of the fields of the input, which the app writes. A key that the input schema lacks writes a warning once, since it never reaches the server. |
| `input:send()` | Sends the fields that changed since the last send and returns the number of the input, or `0` when the connection is down and nothing left. A value that the type of its field cannot hold raises an error that names the field. |
| `input:onSend(listener, options)` | Calls `listener(seq)` after every send and returns its [`Listener`](#listener). The options hold an `owner` and `once`. |
| `input:at(seq)` | Returns the values of an input that the server has not processed yet, which a prediction replays, or `nil`. |
| `input:reckonTimeAt(seq)` | Returns the time of the server that the input stamped, or `0`. |
| `input:bindRenderDelay(provider)` | Makes the input stamp the delay that `provider()` returns, unless `room:input` got a `renderDelay`. A rollback binds the delay of its prediction. |
| `input:reset()` | Starts again from no input, so the next send writes every field, and counts the reset in `input.epoch`. A reconnection resets the input. |
| `input.mode` | The mode of the input. |
| `input.tickRate` | The steps per second of the simulation of the server, or `nil` when it announced none. |
| `input.stepSeconds` | The seconds of one step, or `nil`. |
| `input.stepMs` | The milliseconds of one step, or `nil`. |
| `input.subSteps` | The steps of the physics within one step, `1` by default. |
| `input.subStepSeconds` | The seconds of one step of the physics, or `nil`. |
| `input.subStepMs` | The milliseconds of one step of the physics, or `nil`. |
| `input.patchRate` | The milliseconds between two patches of the server, or `nil`. |
| `input.sentCount` | The number of the last input sent. |
| `input.lastProcessed` | The number of the last input that the server processed. |
| `input.pendingCount` | The inputs that the server has not processed yet. |
| `input.replayBufferSize` | How many inputs the input keeps for a replay. |
| `input.epoch` | How many times the input was reset. |

### RoomClock

The clock of a room. Every time is in milliseconds: the times of the server count from the start of the room, and the local time is the wall clock of the device.

| Method | Description |
| --- | --- |
| `clock:serverNow()` | The estimate of the time of the server now. |
| `clock:renderNow()` | The time of the server that a smooth render follows, which runs at the pace of the local clock and moves toward the estimate over `250` milliseconds by default. |
| `clock:setRenderTau(milliseconds)` | Sets how fast `renderNow` moves toward the estimate, where `0` follows it at once. |
| `clock:rtt()` | The last round trip of an input. |
| `clock:smoothedRtt()` | The smoothed round trip. |
| `clock:jitter()` | How far the arrivals of the patches stray from their interval. |
| `clock:lastServerTime()` | The time of the server of the last timed message, `0` before the first. |
| `clock:patchInterval()` | The milliseconds between two patches, which the server announces. |
| `clock:now()` | The local time. |

### HttpClient

Each method sends a request to a path of the server and resolves with `{raw, data, headers, status}`, where `data` is the decoded JSON of a JSON answer and the text of any other, `headers` has lowercase names and `raw` is the response of the `http` module of Varn. It fails with the code `server` and `{status, code, body}` in `data` when the server answers with an error status, and with the code `network` when no answer arrives.

| Method | Description |
| --- | --- |
| `http:get(path, options)` | Sends a `GET` request. |
| `http:post(path, options)` | Sends a `POST` request. |
| `http:put(path, options)` | Sends a `PUT` request. |
| `http:patch(path, options)` | Sends a `PATCH` request. |
| `http:delete(path, options)` | Sends a `DELETE` request. |

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `body` | table or string | none | The body, a table that travels as JSON or a string that travels as it is. |
| `query` | table | none | The parameters that the query of the address adds, by name. |
| `params` | table | none | The values of the parts of the path that start with `:`, such as `/users/:id`, by name, or as a list in their order. |
| `headers` | table | none | Headers on top of those of the client. |
| `owner` | owner | none | Gives the request up when it ends first. |
| `cancel` | `Cancellation` | none | Gives the request up when it cancels first. |
| `timeout` | number | `60000` | The milliseconds the request may take. |

The property `http.authToken` holds the token that every request sends, which `client.auth` sets.

### Room

A room that the client joined.

#### Room properties

| Property | Description |
| --- | --- |
| `room.name` | The name of the room. |
| `room.roomId` | The ID of the room. |
| `room.sessionId` | The ID of the client in the room. |
| `room.state` | The root instance of the state, or `nil` before the room joined. Its fields read `nil` until the first state arrives, right after the join, which `room:onStateChange` hears. |
| `room.connected` | Whether the room joined and its connection is open. |
| `room.reconnectionToken` | The token with which `client:reconnect` joins the room again. |
| `room.clock` | The [`RoomClock`](#roomclock) of the room. The app may replace it with a table that has the same methods. |
| `room.reconnection` | The settings of the reconnection, which the app may change, in milliseconds: `enabled` (`true`), `maxRetries` (15), `delay` (100), `minDelay` (100), `maxDelay` (5000), `minUptime` (5000), `maxEnqueuedMessages` (10) and `backoff(attempt, delay)`, which returns the delay of an attempt, `math.floor(2 ^ attempt * delay)` by default, with its state in `retryCount`, `isReconnecting` and `enqueuedMessages`. |

#### room:onStateChange(listener, options)

Calls `listener(state)` after every state and every patch that the room receives, and returns its [`Listener`](#listener). The options hold an `owner` and `once`, which ends the listener after its first call, as `.once` of the SDK. The methods `room:onError(listener, options)`, which calls `listener(code, message)` when the server reports an error, the connection fails or a message is damaged with the code `4217`, `room:onDrop(listener, options)`, which calls `listener(code, reason)` when the connection drops and the room starts to reconnect, `room:onReconnect(listener, options)`, which calls `listener()` once the room reconnected, and `room:onLeave(listener, options)`, which calls `listener(code, reason)` once the room closes for good, work the same way.

#### room:onMessage(messageType, listener, options)

Calls `listener(payload)` for every message of the type that the server sends, and returns its [`Listener`](#listener). The type `'*'` calls `listener(messageType, payload)` for every message that no listener of its own type hears. A message that no listener hears writes a warning to the log once for its type, unless its type starts with `__`. The options hold an `owner` and `once`.

```lua
local datetime = require('datetime')

-- The server sends `{ endsAt: new Date(...) }`.
room:onMessage('round', function(round)
    print('The round ends at ' .. datetime.fromUnix(round.endsAt.seconds):iso())
end)
```

#### room:send(messageType, payload, callback)

Sends a message with a payload that travels as MessagePack. While the connection is down, the message waits for the reconnection. With `callback`, the message is a request, as `room:request`, whose answer calls `callback(response, nil)`, or `callback(nil, failure)` with the failure `{code, message, data}`.

#### room:sendUnreliable(messageType, payload)

Sends a message that may be lost, which leaves only while the connection is up and never waits for it. The transport `h3` carries it as a datagram and the transport `ws` on its reliable channel, as [How a room connects](#how-a-room-connects) explains.

#### room:sendBytes(messageType, bytes)

Sends a message whose payload is the string `bytes` as it is.

#### room:request(messageType, payload, options)

Sends a message and resolves with what the handler of its type on the server returns. It fails with the code `rejected` and the reason of the server in `data` when the handler rejects it, `server` when the handler fails, `closed` when the connection is down or ends first, and `timeout` after the option `timeout`, `colyseus.Room.defaultRequestTimeout` milliseconds by default. The option `mode` is `reliable`, the default, or `unreliable`, and the options take an `owner` and a `cancel` too.

#### room:input(options)

Returns the [`Input`](#input) of the room, which the first call makes with its options, while a later call returns the same input and writes a warning when its options differ. A room whose server declares no input raises an error.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `mode` | string | `reliable` | `reliable` sends every input once over the connection, and `unreliable` repeats the last `historySize` inputs in every packet, so the server rebuilds a lost one. |
| `historySize` | integer | `3` | The inputs that every unreliable packet carries. |
| `renderDelay` | number | `0`, or the delay of the prediction of a rollback | The milliseconds by which the app shows the world behind the server, which the input stamps so the server rewinds to what the player saw. |
| `allowRewind` | function | none | `allowRewind(data)` tells whether a reliable input stamps its times, so the server rewinds only for the inputs that need it, such as a shot. |

#### room:ping(callback)

Measures the round trip to the server and calls `callback(milliseconds)` once it answers. A room whose connection is down sends no ping, as in the SDK.

#### room:leave(consented, options)

Leaves the room and resolves with the close code. A consented leave, the default, tells the server and ends the reconnection, while `consented` set to `false` closes the connection as a drop, after which the room reconnects as usual. A room that left already resolves with the code it left with. The options take `owner`, `cancel` and `timeout`, 10000 milliseconds by default.

#### room:removeAllListeners()

Disconnects every listener of the room, of its messages and of its state.

### Predict

The prediction of the state of a room, which `colyseus.Predict.get` makes. It owns every listener it adds to the state, which end with `predict:dispose()` or once nothing refers to the prediction.

| Member | Description |
| --- | --- |
| `predict:attach(instance, settings)` | Smooths the fields of an instance that the decoder delivered, as the [settings of an attachment](#settings-of-an-attachment) say. A field that the instance lacks or that holds no number raises an error. Attaching a field again replaces its smoothing. It returns the function that detaches the instance. |
| `predict:attachAll([parent,] key, settings)` | Attaches every item that the collection `key` of `parent`, or of the root state without it, holds and adds, and detaches every item that it removes, and returns an [`Attachment`](#attachment), which stops it when called. An item whose type lacks a field of the settings leaves that field out, so a collection of several types shares one attachment. |
| `predict:detach(instance)` | Stops smoothing every field of an instance. |
| `predict:tick([now])` | Takes the time of the frame, the local time in milliseconds of `clock:now()` without `now`, which every value of the frame reads, advances every rollback and returns how many fixed steps are due, at most 5, which the app sends as that many inputs. The app calls it once a frame before it sends inputs and reads values. The first rollback sets the step, and a rollback with another step writes a warning. |
| `predict:track(instance, field, options)` | Smooths one number field of an instance with the options of a field of an attachment, and returns the function that stops it, as the low-level `track` of the SDK. |
| `predict:untrack(instance, field)` | Stops smoothing one field. |
| `predict:trackStepped(instance, options)` | Reckons an instance with the options `fields`, `step`, `smoothMs`, `substep`, `snap` and `snapshot` of a reckoned attachment, with `forwardMs()`, how far ahead it reckons, the age of the last state of the server by default, and `elapsedMs()`, the time of the server that `step` reads, and returns the function that stops it, as the low-level `trackStepped` of the SDK. |
| `predict:reconciler(instance, options)` | Makes and returns the [`Reconciler`](#reconciler) of one instance, such as the player of this client. |
| `predict:sim(options)` | Makes and returns the [`SimReconciler`](#simreconciler) of a simulation of the app, such as a physics world. |
| `predict:defineEvent(options)` | Makes and returns a [`PredictedEventChannel`](#predictedeventchannel). |
| `predict:spawns(key, options)` | Makes and returns the [`PredictedSpawns`](#predictedspawns) of the collection `key` of the root state. |
| `predict:value(instance, field)` | Returns the smoothed value of a field, or the value of the server for a field that the prediction does not follow. |
| `predict:valueAt(instance, field, time)` | Returns the value of a reckoned field run to the time `time` of the server, such as the time of a hit, and the value that `predict:value` returns for every other field. |
| `predict:read(instance, fields, [out])` | Writes the values of the list `fields` into the table `out`, or a new table, by their names and returns it. |
| `predict:readAt(instance, fields, time, [out])` | Writes the values of `fields` at the time `time` of the server into `out`, or a new table, and returns it, running the instance once for every reckoned field. |
| `predict:setDefaults(options)` | Changes the defaults, which take the keys `mode`, `delay`, `smoothMs`, `maxExtrapolate`, `tickInterval`, `snap`, `step` and `substep`. Every field that follows the defaults takes them at once, while a group with settings of its own keeps the defaults it was attached with. |
| `predict:dispose()` | Stops every smoothing, rollback, channel, spawn and listener of the prediction. |
| `predict.mode` | The mode of the defaults. |
| `predict.name` | The name of the prediction. |
| `predict.disposed` | Whether `dispose` ran. |

#### Settings of an attachment

The settings of `attach` and `attachAll` take one of two forms. The first maps each field to its mode, `lerp`, `extrapolate` or `damped`, or to a table with the keys `mode`, `delay`, `smoothMs`, `maxExtrapolate`, `tickInterval`, `snap` and `angle`, whose missing keys take the defaults of the prediction.

```lua
predict:attach(ship, {x = 'lerp', y = 'lerp', heading = {mode = 'damped', smoothMs = 80, angle = true}})
```

The second lists the fields in `fields`, which share the keys `mode`, `step`, `substep`, `smoothMs`, `snap`, `angle` and `snapshot`. With the mode `reckon`, the mode of the defaults or the key `mode`, the prediction runs `step(state, dt, elapsedMs)` on a copy of the fields of the instance, whose structures and collections are the tables of the state, so `step` changes only numbers of the copy. The function `snapshot(instance)`, when given, returns the table that `step` changes instead.

```lua
local Rocket = {}

function Rocket.fly(state, dt)
    state.x = state.x + state.vx * dt
    state.y = state.y + state.vy * dt
end

predict:attach(rocket, {mode = 'reckon', fields = {'x', 'y'}, step = Rocket.fly})
```

### Reconciler

The rollback of one instance of the state, which `predict:reconciler(instance, options)` makes. It keeps a copy of the fields of the instance in `reconciler.state`, which `step` moves.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `input` | `Input` | required | The input of the room, from `room:input()`, whose sends the reconciler steps. |
| `step` | function | required | `step(ctx, state, command)`, which moves `state` by one input `command`, the values of the input by the names of its fields, with the [`StepContext`](#stepcontext) `ctx`. |
| `fields` | list | every field of numbers, strings and booleans | The fields that the reconciler copies, predicts and takes from the server. |
| `smoothMs` | number | the patch interval, or `50` | The milliseconds over which a correction fades, where `0` jumps at once. |
| `snap` | number | `0` | The correction past which every field jumps, such as a respawn, where `0` never jumps. |
| `stepMs` | number | the step of the server | The milliseconds of one fixed step. |
| `stepSeconds` | number | the step of the server | The seconds of one fixed step, which `ctx.dt` takes exactly. |
| `subSteps` | integer | the substeps of the server, or `1` | The steps of the physics within one step. |
| `warnOnDivergence` | number | none | Writes a warning, at most once a second, while the rolling drift reaches this size. |
| `onReconcile` | function | none | `onReconcile(acked)`, which runs for every input that the server acknowledged. |

| Member | Description |
| --- | --- |
| `reconciler.state` | The predicted copy of the fields. The logic of the game, such as a hit test, reads it. |
| `reconciler:value(field)` | The number of a field rendered between the last two steps with its correction, or the value of a field that holds no number. |

The members that every rollback shares follow.

| Member | Description |
| --- | --- |
| `controller:reset()` | Starts again from the state of the server and forgets the inputs sent before, as after a respawn. A reset of the input, such as a reconnection, resets the controller on its own. |
| `controller:onDisposed(hook)` | Calls `hook()` once the rollback is disposed, at once for a rollback that was disposed already. |
| `controller:dispose()` | Stops the rollback, whose fields read through the smoothing of the prediction again. |
| `controller.dead` | Whether the rollback was disposed. |
| `controller.pendingCount` | The inputs that the server has not processed yet. |
| `controller.stepMs` | The milliseconds of one fixed step. |
| `controller.drift` | The drift, `{ema, peak}`, which [`colyseus.classifyDrift`](#colyseusclassifydriftdrift-tolerance) reads. It is measured with `diagnostics` or `warnOnDivergence`. |
| `controller.lastCorrection` | The correction of each field at the last acknowledgment, with `diagnostics` or `warnOnDivergence`. |
| `controller.lastCorrectionMag` | The largest correction of the last acknowledgment, with `diagnostics` or `warnOnDivergence`. |
| `controller.reconcileSeq` | How many acknowledgments the rollback took. |

### SimReconciler

The rollback of a simulation of the app, which `predict:sim(options)` makes. It takes the options `input`, `step`, `smoothMs`, `snap`, `stepMs`, `stepSeconds`, `subSteps`, `warnOnDivergence` and `onReconcile` of a reconciler, with these.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `world` | table | required | What the step moves. Each instance of the state in it is replaced by a copy of its fields, which takes the state of the server on a correction, while any other value stays as it is. A collection raises an error, so each item of a collection goes in a part of its own. |
| `step` | function | required | `step(ctx, world, command)`, which moves the world by one input. |
| `adopt` | function | none | `adopt(world)`, which restores what the copies of the instances do not hold, such as the bodies of a physics world, from the state of the server. A world without instances of the state needs it. |
| `pose` | function | none | `pose(world)`, which returns a table of more numbers to render by their names. |
| `interpolate` | function | none | `interpolate(from, to, alpha)`, which returns the rendered pose between two poses, such as for angles. |

| Member | Description |
| --- | --- |
| `sim.world` | The world, with the copies of the instances in place of the instances. |
| `sim:value(key)` | One number of the pose rendered between the last two steps with its correction, named `<part>.<field>` for a field of an instance of the world, such as `ship.x`, or by its name in `pose`. |
| `sim:pose()` | The whole pose rendered between the last two steps. The table is the same every frame. |

### StepContext

What every step of a rollback receives as `ctx`.

| Member | Description |
| --- | --- |
| `ctx.dt` and `ctx.dtMs` | The fixed step in seconds and in milliseconds. |
| `ctx.tick` | The number of the input that the step runs. |
| `ctx.subSteps`, `ctx.subDt` and `ctx.subDtMs` | The steps of the physics within one step, and the length of each in seconds and in milliseconds, which match the server to the bit. |
| `ctx.isReplay` | Whether the step is a replay after a correction. |
| `ctx.reckonTime` | The time of the server that the input stamped for the rewind of the server, or the estimate of the time of the server now. |
| `ctx.lagCompActive` | Whether the server rewinds for this input. |
| `ctx:memo([key,] compute)` | Returns what `compute()` returns in the live step and the same value in every replay of the step, with one value for each key. |
| `ctx:predict(channel, payload)` | Predicts an event of a channel in the live step, which a replay never predicts again. The event waits until the server processed the input of the step and the `graceTicks` of the channel after it. |

### PredictedEventChannel

A channel of events that the client shows before the server confirms them, which `predict:defineEvent(options)` makes. Each event waits under its key: what `uniqueBy(payload)` returns, the payload itself when it is a string or a number, or one key for every other payload, so one event of a key waits at a time and a second one is ignored.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `uniqueBy` | function | none | `uniqueBy(payload)`, which returns the key of an event. |
| `ttlMs` | number or function | twice the round trip, at least `600` | The milliseconds that an event predicted outside a step waits before it is rejected, or `ttlMs(rtt)`, which returns them from the smoothed round trip. |
| `cooldownMs` | number | none | The milliseconds after an event during which the channel ignores new events. |
| `graceTicks` | integer | `10` | The inputs after the input of its step that an event of a step waits for once the server processed that input. |
| `label` | string | none | The name of the channel in its warnings. |
| `confirmOn` | table | none | Confirms events from the changes of a collection of the root state, as the next table describes. |
| `onPredict` | function | none | `onPredict(payload)`, which runs when an event shows. |
| `onConfirm` | function | none | `onConfirm(payload)`, which runs when the server confirms an event. |
| `onReject` | function | none | `onReject(payload)`, which runs when an event is rejected or runs out of time, so the app takes back what it showed. |
| `onUnpredicted` | function | none | `onUnpredicted(key)`, which runs for a confirmation of an event that this client did not predict, such as the event of another player. |

| `confirmOn` | Confirms |
| --- | --- |
| `{collection = 'players', field = 'hp', equals = 0}` | The event whose key is the key of an item in the collection when its field takes the value `equals`. |
| `{collection = 'bullets', event = 'remove'}` | The event whose key is the key of an item that the collection removes. |
| `{collection = 'bullets', event = 'add', mine = 'ownerId'}` | Every waiting event when the collection adds an item, only one whose field `mine` holds `room.sessionId` with the key `mine`, which needs a prediction of a room. |

The keys of the items are the keys that `callbacks:onAdd` gives, so an item of an array has its position from 1.

| Member | Description |
| --- | --- |
| `channel:predict(payload)` | Shows an event at once and calls `onPredict`, unless an event of its key waits or the cooldown runs. A rollback that replays ignores it and writes a warning once, so a step predicts with `ctx:predict`. |
| `channel:has([key])` | Whether an event of the key waits, or any event without a key. |
| `channel:confirm([key])` | Confirms the event of the key, or every waiting event without one, calls `onConfirm` and returns how many it confirmed. A confirmation of nothing calls `onUnpredicted`, such as for the event of another player. |
| `channel:reject([key])` | Rejects the event of the key, or every waiting event, calls `onReject` and returns how many it rejected. |
| `channel:clear()` | Forgets every waiting event without telling anyone. |
| `channel:dispose()` | Stops the channel and its `confirmOn`. |
| `channel.pendingCount` | How many events wait. |
| `channel.dead` | Whether the channel was disposed. |

```lua
local shots = predict:defineEvent({
    cooldownMs = 150,
    confirmOn = {collection = 'bullets', event = 'add', mine = 'ownerId'},
    onPredict = function() self.gun:playShot() end,
    onReject = function() self.gun:showMisfire() end,
})
```

### PredictedSpawns

The spawns of a collection of the root state, which `predict:spawns(key, options)` makes. Every item of the collection is an entry, `{id, server, predicted, state, leadMs, data}`, whose `state` is `pending` while its spawn waits for the server and `confirmed` once the server added its item.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `owned` | function | every item | `owned(item)`, which tells whether an added item may match a spawn of this client. |
| `correlate` | string or function | `fifo` | `fifo` matches the oldest waiting spawn, and `correlate(predicted, item)` matches the first spawn for which it returns `true`. |
| `spawnTime` | function | none | `spawnTime(item)`, which returns the time of the server when the item was born, so `entry.leadMs` tells how far the spawn led the server. |
| `step` | function | none | `step(predicted, dt)`, which moves a waiting spawn by `dt` seconds every frame. With `fields`, it also reckons the added items as `step(state, dt, elapsedMs)`. |
| `ttl` | function | twice the round trip, at least `600` | `ttl(rtt)`, which returns the milliseconds that a spawn waits for its item. |
| `data` | function | none | `data()`, which returns the `data` of each entry, such as a sprite. |
| `fields` | list | none | The fields of the added items that the prediction reckons with `step` from their birth, so a bullet of the server continues where its spawn showed it. |
| `smoothMs` | number | `0` | The milliseconds over which a correction of a reckoned item fades. |
| `substep` | number | `16` | The longest step of the reckoning. |
| `onReject` | function | none | `onReject(predicted, id)`, which runs for a spawn whose time ran out. |

| Member | Description |
| --- | --- |
| `spawns:spawn(predicted)` | Shows a spawn with the table `predicted` at once and returns its [`SpawnHandle`](#spawnhandle). |
| `spawns:entries()` | An iterator of the entries in the order of their ids, as `for _, entry in spawns:entries() do`. |
| `spawns:entryFor(item)` | The entry of an item of the collection, or `nil`. |
| `spawns:value(entry, field)` | A number of an entry: the field of its item, reckoned with `fields`, or the field of its predicted table while it waits. |
| `spawns:alive(id)` | Whether the entry of the id still exists. |
| `spawns:clear()` | Forgets every entry without telling anyone. |
| `spawns:dispose()` | Stops following the collection and forgets every entry. |
| `spawns.size` | How many entries exist. |
| `spawns.dead` | Whether the spawns were disposed. |

### SpawnHandle

What `spawns:spawn` returns: the `id` of the spawn, its `predicted` table, which the SDK names `local`, a keyword of Lua, and its `data`. Its method `cancel()` forgets a spawn that still waits, and `accept()` keeps it past its time, for a spawn that the server accepted but adds later.

### Attachment

What `predict:attachAll` returns. A call of it, or of its method `disconnect()`, stops following the collection and detaches every item that it attached, as the function that the SDK returns, and its property `connected` is `true` until then or until the prediction is disposed.

### Decoder

#### decoder.state

The root instance of the state, a plain Lua table that every decoded message changes in place.

#### decoder:decode(bytes)

Decodes a full state or a patch and calls the listeners of its changes. It returns `true`, or `false` and the sentence of what is damaged, in which case the state keeps what the message changed before the damage. An error that a listener raises reaches the caller once the whole message is applied.

#### decoder:decodeResync(bytes)

Decodes a full state over the state that the decoder holds, removes every item of a collection that the new state lacks and calls the listeners of each removal. It returns like `decoder:decode`. A full state that is damaged removes nothing, writes a warning to the log, and the next full state removes what stayed.

### Callbacks

The listeners of the changes of a state, which `colyseus.Callbacks.get` returns, with the methods and the arguments of `Callbacks` of the SDK. Every method names a field of the root state as its first argument, or takes an instance of the state first and the name of its field next. Each one takes a table of options last, after the arguments of the SDK, whose `owner`, a table or a userdata such as a scene, disconnects the listener when it ends, as the [owners](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/events.md#owners) of Haylen describe, and returns a [`Listener`](#listener). Where the SDK takes `immediate`, a table in its place is the options.

#### callbacks:listen([instance,] field, listener, immediate, options)

Calls `listener(value, previousValue)` whenever the field changes. Unless `immediate` is `false`, it also calls `listener(value, nil)` at once when the field holds a value. A registration inside a listener never calls at once.

#### callbacks:onChange(instance, listener, options)

Calls `listener()` once for every message that changes any field of the instance.

#### callbacks:onChange([instance,] field, listener, options)

Calls `listener(key, value)` whenever an item of the collection in the field is added, replaced or removed, with `value` `nil` for a removal.

#### callbacks:onAdd([instance,] field, listener, immediate, options)

Calls `listener(value, key)` for every item that the collection in the field adds. Unless `immediate` is `false`, it also calls the listener at once for every item that the collection holds. When the field holds no collection yet, the listener waits for it.

#### callbacks:onRemove([instance,] field, listener, options)

Calls `listener(value, key)` for every item that the collection in the field removes, with the item as it was. When the field holds no collection yet, the listener waits for it.

#### callbacks:bindTo(instance, target, fields, immediate, options)

Copies the fields that the list `fields` names, or every field of the instance when it is `nil`, into the table `target`, at once unless `immediate` is `false`, and again for every message that changes the instance.

### Listener

What every registration of the plugin returns, as the function that the SDK returns to remove a listener: a call of it, `listener()`, or its method `disconnect()` stops the listener, and its property `connected` is `true` until then or until its owner ends. A listener of the items of a collection that waits for the collection is the same listener once it arrives.

### ArraySchema

An array of the state, whose positions count from 1.

| Member | Meaning |
| --- | --- |
| `array.length` and `#array` | The count of its items. |
| `array[position]` and `array:get(position)` | The item at a position, or `nil`, so `ipairs(array)` walks the items too. |
| `array:entries()` | An iterator of the positions and items in order, as `for position, item in array:entries() do`. |
| `array:indexOf(item)` | The position of the first item equal to `item`, or `nil`. |

### MapSchema

A map of the state, from strings to items in the order they were added.

| Member | Meaning |
| --- | --- |
| `map.size` | The count of its items. |
| `map:get(key)` | The item of a key, or `nil`. |
| `map:has(key)` | Whether the map holds the key. |
| `map:entries()` | An iterator of the keys and items in the order they were added, as `for key, item in map:entries() do`. |

### CollectionSchema

A `SetSchema`, a `CollectionSchema` or a `StreamSchema` of the state, whose items keep a key that counts from 1.

| Member | Meaning |
| --- | --- |
| `collection.size` | The count of its items. |
| `collection:has(item)` | Whether the collection holds the item. |
| `collection:entries()` | An iterator of the keys and items in the order they were added. |

## Errors

| Message | Cause |
| --- | --- |
| `The description of a state is a string of bytes, not a <type>.` | The argument of `colyseus.Reflection.decode` is another type. |
| `The description of the state is damaged. <problem>` | The bytes of `colyseus.Reflection.decode` hold no description of types, or a description that names a type it lacks, a field type that this version of the plugin does not read or a type that extends itself. |
| `The function "<function>" takes a room or a decoder of "colyseus.Reflection.decode", not a <type>.` | The source of `colyseus.Callbacks.get` or `colyseus.Predict.get` is something else. |
| `The room has no state yet. Call "<function>" once the join resolved.` | The room of `colyseus.Callbacks.get` or `colyseus.Predict.get` has not joined yet. |
| `The endpoint of "colyseus.Client.new" is an address or a table of settings, not a <type>.` | The endpoint of `colyseus.Client.new` is another type. |
| `The Colyseus endpoint "<endpoint>" starts with "ws://", "wss://", "http://" or "https://".` | The address of an endpoint has another scheme. |
| `The transport "h3" of "<function>" needs a secure endpoint, an address that starts with "https://" or "wss://".` | The option `protocol` of `colyseus.Client.new` or `client:getLatency`, or the setting `protocol` of an endpoint, is `h3`, and the endpoint is not secure. |
| `The transport "h3" of a Colyseus client opens addresses that start with "https://", not "<url>".` | The `urlBuilder` of a client with the transport `h3` returned another address for a room, which fails the join with the code `connection`. |
| `The fingerprint of the certificate in the seat reservation of the Colyseus server is no list of 32 bytes.` | The server answered the matchmaking with a damaged fingerprint, which fails the join with the code `connection`. |
| `The Colyseus server sent bytes that hold no message.`, `The Colyseus server sent a message larger than the 16777216 bytes that the plugin takes.` or `The Colyseus server sent a datagram that ends inside a message.` | The connection of the transport `h3` carried damaged bytes, which closes it with the code `4002`. |
| `The option "urlBuilder" of "colyseus.Client.new" is a function, not a <type>.` | The `urlBuilder` of a client is another value. |
| `The transport of "<function>" is "ws" or "h3", not "<protocol>".` | The option or the setting `protocol` names another transport. |
| `The "urlBuilder" of the Colyseus client returned a <type> for the address "<url>", not an address.` | The `urlBuilder` of a client returned no address. |
| `The reconnection token of "client:reconnect" is the "room.reconnectionToken" of a room, an ID and a token joined by ":".` | The token of `client:reconnect` is another text. |
| `The option "<option>" of "<method>" is a table, not a <type>.` | The `query` or the `params` of a request of `client.http` is another value. |
| `The option "timeout" of "<method>" is a number of milliseconds above 0.` | The timeout of an asynchronous call is another value. |
| `The option "mode" of "room:request" is "reliable" or "unreliable", not "<mode>".` | The mode of a request is another value. |
| `The argument "consented" of "room:leave" is a boolean, not a <type>.` | The first argument of `room:leave` is another value. |
| `The function "colyseus.Client.selectByLatency" takes a list of one endpoint or more.` | The endpoints of `colyseus.Client.selectByLatency` are no list or an empty one. |
| `The Colyseus room "<room>" declares no input. Its room on the server declares one with "defineInput".` | The room of `room:input` has no input. |
| `The input of the Colyseus room "<room>" has the field "<field>", which is no number, string or boolean, and an input holds only those.` | The input schema of the server holds a structure or a collection. |
| `The field "<field>" of the input is <what it takes>.` | A field of `input.data` holds a value that its type cannot hold when `input:send` runs. |
| `The method "<method>" takes an instance of the state that the decoder delivered, not a <type>. Attach an item of a collection inside "onAdd".` | The instance of `predict:attach` is no instance of the state. |
| `The settings of "<method>" are a table, not a <type>.` | The settings of `attach` or `attachAll` are another type. |
| `The field "<field>" of the state holds no number, so a prediction cannot follow it.` | The settings of an attachment name a string, a boolean or a structure. |
| `The mode of the field "<field>" is "lerp", "extrapolate" or "damped", not "<mode>".` | A field of the settings of an attachment names another mode. |
| `The mode "reckon" of "<method>" needs a "step" function, in its settings or in the options of "colyseus.Predict.get".` | An attachment reckons without a step. |
| `The option "<option>" of "<function>" is <what it takes>.` | An option of the prediction holds another value. |
| `The option "input" of "<method>" is the input of the room, from "room:input()".` | A rollback got another value as its input. |
| `The fixed step of the simulation is unknown. The room on the server sets it with "setFixedTimestep" or "setTimestep", or the options give "stepMs" or "stepSeconds", since a wrong step makes every replay diverge.` | A rollback has no step. |
| `A reconciler needs "fields", since its instance has no field of numbers, strings or booleans of the state to follow. Pass an instance of the state, or list "fields".` | The instance of `predict:reconciler` is no instance of the state, and its options list no fields. |
| `The part "<part>" of the world is an instance of the state that the decoder has not delivered. Pass the instance of the state, such as inside "onAdd".` | The world of `predict:sim` holds an instance that the state does not hold. |
| `The part "<part>" of the world holds no numbers, strings or booleans, such as a collection. Put each item of a collection in a part of its own.` | The world of `predict:sim` holds a collection of the state. |
| `A simulation needs a point to restore: put instances of the state in "world", which it follows on its own, or give the function "adopt".` | The world of `predict:sim` holds no instance of the state and its options have no `adopt`. |
| `The hook of "controller:onDisposed" is a function, not a <type>.` | The hook of `controller:onDisposed` is another value. |
| `The method "ctx:memo" takes an optional key and a function that computes the value.` | The arguments of `ctx:memo` are other values. |
| `The function "colyseus.classifyDrift" takes the "drift" of a rollback.` | The argument of `colyseus.classifyDrift` is another value. |
| `The method "ctx:predict" takes a channel of "predict:defineEvent".` | The channel of `ctx:predict` is another value. |
| `The function "uniqueBy" of a channel of events returned no key for an event.` | The `uniqueBy` of a channel returned `nil`. |
| `The "confirmOn" of "predict:defineEvent" names the "collection" of the root state that confirms its events.` | The `confirmOn` of a channel has no collection. |
| `A "confirmOn" with a "field" confirms when the field takes the value "equals", and takes no "event" or "mine".` | The `confirmOn` of a channel mixes its forms. |
| `A "confirmOn" confirms on a "field" that takes a value, or on the "event" "add" or "remove" of the collection.` | The `confirmOn` of a channel has neither a field nor an event. |
| `The key "mine" of a "confirmOn" names the field of an added item that holds the session of its client, and takes the "event" "add".` | The key `mine` of a `confirmOn` goes with another event. |
| `The key "mine" of a "confirmOn" compares with the session of a room, so it needs a prediction of a room. Confirm the events of a decoder with "channel:confirm".` | A prediction of a decoder has a `confirmOn` with `mine`. |
| `The "fields" of "predict:spawns" reckon the added items with "step", which the options lack.` | The spawns have `fields` and no `step`. |
| `The method "spawns:spawn" takes the predicted table of the spawn, not a <type>.` | The argument of `spawns:spawn` is another value. |
| `The spawns were disposed, so "spawns:spawn" cannot run.` | A disposed `PredictedSpawns` spawned. |
| `The prediction was disposed, so "<method>" cannot run.` | A method of a disposed prediction ran. |
| `The method "<method>" takes an instance of the state of the room, not a <type>.` | A method of the callbacks got another value where it takes an instance. |
| `The instance of the state has no field "<field>".` | A method of the callbacks names a field that the type of the instance lacks. |
| `The listener of "<method>" is a function, not a <type>.` | A method that registers a listener got another value as it. |
| `The callback of "<method>" is a function, not a <type>.` | The callback of `room:send` or `room:ping` is another value. |
| `The argument "immediate" of "<method>" is a boolean, not a <type>.` | The `immediate` of a method of the callbacks is another value. |
| `The option "mode" of "predict:track" is "lerp", "extrapolate" or "damped", not "<mode>".` | The mode of `predict:track` is another value. |
| `The options of "<method>" are a table, not a <type>.` | The options of a function or a method are another type. |
| `Unknown option "<key>".` | The options of a function or a method hold a key that it does not take. |
| `The method "bindTo" copies into a table, not a <type>.` | The target of `callbacks:bindTo` is another type. |

The sentences that `decoder:decode` returns for a damaged message say what is wrong, such as `The bytes end in the middle of a value.`, `An index or a reference of the state is not a whole number from 0.` or `An item of an array of the state lands more than 65536 places past its end.`.

## Tests

The app in `tests/` checks the plugin against the real Colyseus server of the folder `tests/server`, whose versions its `package-lock.json` pins to the latest release. It reads and writes the MessagePack of the server, matches clients, and plays rooms over the transports `ws` and `h3`: the state with a field of every type and a collection of every kind, the messages, the requests, the inputs, the faults, the reconnection and the ends of a room.

Start the server with Node.js 22 or newer. It listens on the ports `2567`, `2568` and `2569` of this machine, or of the address of the variable `HOST`.

```sh
cd tests/server
npm ci
npm start
```

Then build the app for this machine and run the package that the build stages on the headless player of the desktop SDK, which exits with the status `1` when a test fails:

```sh
haylen --json app build tests --target player > build/colyseus-tests.json
"$sdk/bin/haylen-headless" "$package" -- --only codec,ws,h3
```

The variable `sdk` names the folder of the desktop SDK, and `package` the staged package that the result of the build names. The argument `--only` picks the parts, and `codec` alone needs no server. The argument `--server` names the address of a server on another machine, which `haylen app run tests --target <target>` uses for a device. The app asks for no permission of the local network, which Android 17 and later require for every address but the loopback one, so there the command `adb reverse tcp:2567 tcp:2567` brings the server to the default address of the app, for `--only codec,ws`.

## Sample

The app in `sample/` is a game with its server beside it in `sample/server`: up to four players gather fireflies in a meadow, a dash into another runner scatters some of the ones it holds, and robots take the seats that are free. The server alone moves the runners and counts, and the client shows how the parts of the plugin work together:

- **The runner of the player** moves at once through `predict:reconciler`, whose `step` in `source/runner-motion.lua` repeats the one of `server/runner-motion.mjs` line by line, and its inputs travel through `room:input`.
- **The other runners** move smoothly between the patches through `predict:attachAll` with the mode `lerp`.
- **A caught firefly** leaves the meadow at once through `predict:defineEvent`, which the removal of the firefly on the server confirms.
- **The clock and the notices** come from `callbacks:listen`, `room:onMessage`, `room:onDrop` and `room:onReconnect`. A connection that drops keeps its seat for 20 seconds.

Start the server with Node.js 22 or newer. It listens on the port `2567` of this machine alone, and the variables `HOST` and `PORT` name another address, such as `HOST=0.0.0.0` for the devices of the local network:

```sh
cd sample/server
npm ci
npm start
```

Then run the app, as many times and on as many platforms as there are players:

```sh
haylen app run sample
haylen app run sample --target web
haylen app run sample --target ios-simulator
haylen app run sample --target android -- --server 10.0.2.2:2567
```

The menu asks for the name of the player and the address of the server, which the argument `--server` fills in. The Android emulator reaches this machine at `10.0.2.2`, and a device takes the address of this machine on the local network. The app reaches a plain `ws://` server, so its `haylen.json` allows the local network on Apple platforms and cleartext traffic on Android, which a game with a server on `wss://` leaves out.

## Limits

- The messages that may be lost travel reliably over the transport `ws`, since a WebSocket has no other channel.
- The transport `h3` needs UDP between the device and the server, which some networks block. A join over such a network fails with the code `connection`, and the app may then join with a client of the transport `ws`.
- A server for development of the transport `h3` signs its own certificate and sends its fingerprint in the seat reservation, which the session of the room trusts. The matchmaking runs over HTTPS before it, so the device or the browser has to trust that certificate too, and `client:getLatency` with `h3` measures only a server whose certificate the device trusts.
- The token of `client.auth` reaches the server with the matchmaking alone over the transport `h3`, since a session of Colyseus carries no headers and no query.
- A server of the transport `h3` gives the seat of a connection that it closed itself back only once its session ended, so a reconnection after a drop of the server lasts some seconds, with every client of Colyseus.
- A browser that does not measure the round trip of its WebTransport sessions ends `client:getLatency` of `h3` with the code `timeout`.
- The matchmaking cannot sign in with a provider, since an app has no window of a browser that answers the page that opened it, as `auth:signInWithProvider` explains.
- An item of an array lands at most 65536 places past the end of the array in one message, which bounds the memory that the holes of a hostile message take. The arrays that a view of the server filters never come near it.
