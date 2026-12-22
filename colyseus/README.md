# 🛰️ Colyseus

The Colyseus plugin for [Haylen](https://github.com/haylen-org/haylen) apps is the client of [Colyseus](https://colyseus.io), the multiplayer framework of Node.js, written in Lua alone. It asks the matchmaker of the server for a seat, joins the room over a WebSocket, decodes the state of the room from the binary form of its schemas into plain Lua tables, with no copy of the schemas of the server, calls the listeners of its changes, smooths the fields of the state between the patches of the server, sends and receives messages and requests, and reconnects on its own when the connection drops. The plugin always follows the latest release of Colyseus, which is 0.18 with version 5 of its schemas, and a new release of Colyseus reaches the plugin as soon as it ships.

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

## How a room connects

- **Matchmaking.** A join asks the matchmaker of the server over HTTP for a seat in a room, through the route `/matchmake/<method>/<room>` with the join options as JSON, and the server answers with a seat reservation. The client then opens the WebSocket of that seat, and the join resolves once the server welcomes the client with the description of the state.
- **Messages.** A message has a type, a string or a whole number, and a payload that travels as MessagePack, which `room:send` writes and `room:onMessage` reads. A request, `room:requestAsync`, is a message whose handler on the server answers the client, so the app awaits its result.
- **Reconnection.** A connection that drops with one of the codes of a drop, `1001`, `1005`, `1006` or `4010`, tells the listeners of `drop` and reconnects with the reconnection token of the room after a delay that grows with each attempt, while the messages that `room:send` sends meanwhile wait, up to `maxEnqueuedMessages`, and leave once the connection is back. A room that joined less than `minUptime` seconds before the drop leaves instead, since its server most likely refused it. Every other close leaves the room and tells the listeners of `leave`. The settings live in `room.reconnection`.
- **Inputs and the clock.** A room whose server declares an input schema with `defineInput` describes it in the welcome, and `room:input()` returns its handle. The app writes the fields of `input.data` and calls `input:send()` once a step, which sends only the fields that changed, numbered from 1. The server stamps its messages with its time and the number of the last input that it processed, which the plugin reads to measure the round trip of each input and to estimate the time of the server in `room.clock`.
- **Owners and time.** Every asynchronous call takes an `owner`, a `cancel` and a `timeout` in seconds, and fails with the code `cancelled` when its owner ends or its cancellation cancels first, and with the code `timeout` when its time runs out. Every listener takes an `owner` and ends with it. A room belongs to the `owner` of its join, or to the [default owner](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/events.md#owners) without one, and leaves with consent once that owner ends, and a client made with an `owner` ends with it, as [`colyseus.newClient`](#colyseusnewclientendpoint-options) describes. Every listener of a room ends once the room leaves, however it leaves. The waits of the plugin count real seconds, so the pause of the app and its time scale never stop a reconnection or a request.
- **Transports.** The plugin joins rooms over a WebSocket, the transport `ws` of Colyseus. The transport `h3` of Colyseus runs over raw streams of WebTransport, which the WebTransport sessions of `haylen.net` do not carry, since they speak the protocol of `haylen.net` peers, so a client with the transport `h3` raises an error that says so.

## How the state decodes

- **The description of the types.** The server describes the types of the state of a room once, in a message that Colyseus calls the reflection, and the plugin makes the decoder of the state from it. So the client keeps no copy of the schemas of the server, and a new field on the server reaches the client without a change to the app.
- **Instances.** An instance of a schema is a plain Lua table whose keys are the names of its fields, so `player.x` reads the field `x`. A field that the server has not set yet reads `nil`.
- **Collections.** An `ArraySchema` reads like a Lua sequence whose positions count from 1, a `MapSchema` maps strings to items in the order they were added, and a `SetSchema`, a `CollectionSchema` and a `StreamSchema` hold items under keys that count from 1. Each collection is the same Lua table for as long as the server keeps it, so an app may hold on to it.
- **Numbers.** A `number`, a `float32` and a `float64` read as Lua numbers, and every integer type reads as a Lua integer. A `uint64` or a `biguint64` above `math.maxinteger` reads as the nearest float, since no Lua integer holds it. A quantized number, which travels as an integer of 8, 16 or 32 bits over a range, reads as the float that every language computes from it.
- **Patches and listeners.** After the full state, the server sends patches with what changed. The plugin applies a whole patch first and then calls the listeners of its changes in order, so each listener sees the state that the patch made.
- **Reconnection.** A full state that the server sends to a client that already holds one, such as after a reconnection, replaces it through `decoder:decodeResync`, which removes every item that the new state lacks and calls the listeners of each removal, while the items that stay keep their tables and their listeners.
- **Damaged bytes.** The bytes come from a server, so the decoder checks every size and index before it uses them. A message that ends early or names a value that it cannot hold stops with a sentence that says what is wrong, and the state keeps what the message changed before the damage. A message that names a field or a structure that the client does not know skips to the next structure that it knows and writes a warning to the log once, since the schemas of the client and the server then differ.

## How the prediction smooths

- **Why.** The server sends its state some 20 to 60 times a second, while the app draws at the rate of the display, so a field drawn as it arrives moves in steps. A prediction, `colyseus.newPredict`, follows the numbers that the app picks and returns for every frame a value that moves smoothly between the patches.
- **Modes.** `lerp` draws the past: it keeps the last 16 values with the times they arrived and interpolates the value at `delay` milliseconds behind the present, so remote players move smoothly and exactly through the positions of the server. `extrapolate` carries the newest value forward along its recent slope for up to `maxExtrapolate` milliseconds, `damped` eases toward the newest value over `smoothMs`, `raw` reads the value as it arrived, and `reckon` runs a `step` function of the app on a copy of the instance from the last state of the server to the present, so a fast object shows where it is now.
- **The time of the server.** While `room.clock` hears the time of the server, which needs an input that the room on the server declares with `defineInput`, every value is stamped with the time of the server of its patch and the interpolation follows `clock:serverNow()`, so the jitter of the network never reaches the motion. Without it, the values are stamped with the local time when they arrive.
- **Frames.** The app calls `predict:tick()` once a frame, before it reads the values with `predict:value`, so every value of a frame reads the same time.
- **Profiles.** The defaults of the prediction are one profile that every field without settings of its own follows, so `predict:setDefaults` retunes them all at once. The fields of `attach` and `attachAll` with settings of their own share a profile for each group of settings.
- **Rollback.** What this client controls, such as its own player, cannot wait for the server. A rollback, `predict:addReconciler` for one instance or `predict:addSim` for a whole simulation, runs the `step` function of the app at once for every input that the app sends, with the same fixed step as the server. When the server acknowledges an input, the rollback compares the state of the server with what it predicted for that input. A match costs nothing. A difference takes the state of the server, replays every input that the server has not processed yet and fades the difference over `smoothMs`, so the player never sees a jump, while a difference past `snap` is a teleport and jumps at once.
- **Fixed steps.** `predict:tick()` returns how many fixed steps of the rollbacks are due in the frame, at most 5, and the app sends that many inputs right after it, before it reads any value. A rollback renders between its last two steps by the time of the frame, so it moves smoothly at any rate of the display. The step comes from the server, which sets it with `setFixedTimestep`, or from the options `stepMs` or `stepSeconds`.
- **One delay.** The input of a rollback stamps the delay of the prediction, the option `delay`, so the server rewinds a shot to exactly what the player saw, unless `room:input` got its own `renderDelay`.
- **Overlay.** The fields that a rollback drives read through it in `predict:value`, so the app reads every instance the same way. The smoothing that `attach` or `attachAll` gave the field stays aside and takes over again once the rollback is destroyed.
- **Determinism.** A replay runs the same `step` again, so the step depends only on its state, its input and `ctx`. A value that only the live step knows, such as a random number, goes through `ctx:memo`, which a replay reads back. The step of the client and of the server share their constants and their step, and the option `warnOnDivergence` warns when the corrections keep exceeding a tolerance, a sign that the two simulations differ.
- **Events and spawns.** The sound of a shot or a bullet that leaves the gun cannot wait for the server either. A channel of events, `predict:addEvent`, shows an event at once and keeps it under a key until the server confirms it or the event runs out of time, which tells the app to take back what it showed. The spawns of a collection, `predict:addSpawns`, show a predicted item at once and match it with the item that the server adds later, so the bullet keeps flying without a second copy.
- **Teleports, angles and quiet gaps.** A field with `snap` starts again from a value that jumps further than it, instead of gliding there. A field with `angle` takes the short way around the circle. A value that arrives after a quiet gap, such as an object that stops and starts again, starts its motion from the value it held, instead of gliding over the whole gap.

## Usage

The app makes a client of its server, joins a room and listens to the state and the messages of the room.

```lua
local async = require('async')
local colyseus = require('colyseus')

local Battle = {}

function Battle:load()
    self.client = colyseus.newClient('wss://play.example.com')
    async.spawn(function()
        local room, message = self.client:joinOrCreateAsync('battle', {mode = 'duel'}, {owner = self}):await()
        if room == nil then
            print('The battle could not start. ' .. message)
            return
        end
        self.room = room
        local callbacks = colyseus.callbacks(room)
        callbacks:onAdd('players', function(player, sessionId)
            print('The player ' .. player.name .. ' joined.')
            callbacks:listen(player, 'hp', function(hp)
                print('The player ' .. player.name .. ' has ' .. hp .. ' points of health.')
            end, {owner = self})
        end, {owner = self})
        room:onMessage('countdown', function(seconds)
            print('The battle starts in ' .. seconds .. ' seconds.')
        end, {owner = self})
        room:on('leave', function(code)
            print('The room closed with the code ' .. code .. '.')
        end, {owner = self})
        room:send('ready', {deck = 3})
    end, {owner = self})
end

function Battle:exit()
    if self.room ~= nil then
        self.room:leave()
    end
end

return Battle
```

An app that receives the state some other way, such as from a replay, hands a decoder the bytes of the description and then the bytes of the state and of each patch.

```lua
local colyseus = require('colyseus')

local decoder = colyseus.newDecoder(reflectionBytes)
local callbacks = colyseus.callbacks(decoder)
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
    self.predict = colyseus.newPredict(self.room, {delay = 100})
    self.players = self.predict:attachAll('players', {x = 'lerp', y = 'lerp', heading = {angle = true}})
end

function Arena:update()
    local predict = self.predict
    predict:tick()
    for _, player in self.room.state.players:entries() do
        self.sprites[player.name]:setPosition(predict:value(player, 'x'), predict:value(player, 'y'))
    end
end

function Arena:exit()
    self.predict:destroy()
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
    self.predict = colyseus.newPredict(self.room)
    self.predict:attachAll('players', {x = 'lerp', y = 'lerp'})
    local me = self.room.state.players:get(self.room.sessionId)
    self.me = self.predict:addReconciler(me, {input = self.input, step = Arena.move, fields = {'x', 'y'}})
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

### colyseus.newClient(endpoint, options)

Makes a [`Client`](#client) of the server at `endpoint`, an address with the scheme `ws`, `wss`, `http` or `https`, such as `wss://play.example.com`, or a table of settings, and `ws://127.0.0.1:2567` when it is `nil`. A secure scheme reaches the server over TLS.

| Setting | Type | Default | Description |
| --- | --- | --- | --- |
| `hostname` | string | `127.0.0.1` | The host of the server. |
| `secure` | boolean | `false` | Whether the client reaches the server over TLS. |
| `port` | integer | none | The port of the server, or the port of the scheme without it. |
| `pathname` | string | none | The path under which the server listens, such as `/game`. |
| `searchParams` | string | none | The query that every address of the client carries, without `?`. |

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `headers` | table | none | The headers that every HTTP request of the client sends. |
| `protocol` | string | `ws` | The transport of the rooms. Only `ws` runs, as [How a room connects](#how-a-room-connects) explains. |
| `owner` | table or userdata | none | An object, such as an autoload, whose end ends the client: every room that it joined leaves with consent, every call that it waits for fails with the code `cancelled`, every listener of `client.auth` ends, and every later call fails with the code `cancelled`. A client without an owner lives as long as the app holds it. |

### colyseus.selectByLatencyAsync(endpoints, clientOptions, latencyOptions)

Makes a client of every endpoint of the list, measures each one with `client:latencyAsync(latencyOptions)` and resolves with the client of the one with the lowest latency. It fails with the code `unreachable` when no server answers.

```lua
local client = colyseus.selectByLatencyAsync({'wss://us.example.com', 'wss://eu.example.com'}, nil, {pingCount = 3}):await()
```

### colyseus.newDecoder(reflection)

Makes the decoder of a state from the string of bytes of the description of its types, and returns a [`Decoder`](#decoder). Bytes that do not hold a description raise `The description of the state is damaged.` with the sentence of the problem.

### colyseus.callbacks(source)

Returns the [`Callbacks`](#callbacks) of the state of a [`Room`](#room) that joined or of a [`Decoder`](#decoder), the same object for every call with the same state.

### colyseus.newPredict(source, options)

Makes a [`Predict`](#predict) of the state of a room or of a decoder of `colyseus.newDecoder`, which smooths the fields of its instances between the patches of the server, as [How the prediction smooths](#how-the-prediction-smooths) explains. A prediction of a room follows `room.clock`, and a prediction of a decoder follows the local time unless the option `clock` gives one. A room whose server declares no input writes a warning once, since its clock never hears the time of the server. The options set the defaults of the prediction, which take the keys of its mode.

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
| `diagnostics` | boolean | `false` | Whether the rollbacks measure their drift on every acknowledgment and warn about a memo that two calls share and a field that a step uses and its `fields` leave out, which costs time and suits development. |
| `renderPresent` | boolean | `true` | Whether `reckon` runs to `clock:renderNow()`, the smooth time of the server, instead of `clock:serverNow()`. |

### colyseus.classifyDrift(drift, tolerance)

Returns `diverging` while the rolling drift of a rollback, `controller.drift`, reaches `tolerance`, `jitter` while only its peak does, and `matched` otherwise. A tolerance below `0.001`, or none, takes `0.001`, the noise of floats.

### colyseus.defaultGraceTicks

The inputs after the input of its step that a predicted event of a step waits by default, `10`.

### colyseus.CloseCode

The codes with which a room closes, by name: `normalClosure` (1000), `goingAway` (1001), `noStatusReceived` (1005), `abnormalClosure` (1006), `consented` (4000), `serverShutdown` (4001), `withError` (4002), `failedToReconnect` (4003) and `mayTryReconnect` (4010).

### colyseus.ErrorCode

The codes of the errors of the server, by name: `matchmakeNoHandler` (520), `matchmakeInvalidCriteria` (521), `matchmakeInvalidRoomId` (522), `matchmakeUnhandled` (523), `matchmakeExpired` (524), `authFailed` (525), `applicationError` (526) and `invalidPayload` (4217), which the plugin also reports for a message that it cannot read.

### Client

A client of one server. Every method that joins a room resolves with the [`Room`](#room) once the server welcomed the client, and takes the options `owner`, `cancel` and `timeout`, 30 seconds by default. The `owner` of a join, such as a scene, gives the join up when it ends first and then owns the room, which leaves with consent once the owner ends. A join fails with the code `server` and the status and the body of the answer in `data` when the matchmaker refuses it, `network` when the server does not answer, `connection` or `closed` when the WebSocket of the room fails or closes before the welcome, `timeout` and `cancelled`.

| Method | Description |
| --- | --- |
| `client:joinOrCreateAsync(roomName, joinOptions, options)` | Joins a room of the name that has a free seat, or creates one. |
| `client:createAsync(roomName, joinOptions, options)` | Creates a room of the name and joins it. |
| `client:joinAsync(roomName, joinOptions, options)` | Joins a room of the name that has a free seat, and fails when there is none. |
| `client:joinByIdAsync(roomId, joinOptions, options)` | Joins the room with the ID. |
| `client:reconnectAsync(reconnectionToken, options)` | Joins again a room that the client left without consent, with the `room.reconnectionToken` that it had, such as after the app restarted. |
| `client:consumeSeatReservationAsync(reservation, options)` | Joins the room of a seat reservation that the matchmaker made, such as one that a server of the app asked for on behalf of the player. |
| `client:latencyAsync(options)` | Measures the round trip to the server over a WebSocket of its own and resolves with it in milliseconds, the average of `pingCount` pings, one by default, within the `timeout` of 1.5 seconds by default. |

#### client.http

The [`HttpClient`](#httpclient) of the client, which reaches the other routes of the server.

#### client.auth

The [`Auth`](#auth) of the client, which signs the user in through the routes `/auth` of the server.

### Auth

The authentication of a client. The token of the signed-in user travels with every request of `client.http` in the header `Authorization` and with every join, and the plugin keeps it in the file `colyseus-auth-token` of the storage of the app, so the next start signs in with it again. Each call takes the options `owner`, `cancel`, `timeout` and `headers` of [`HttpClient`](#httpclient) and fails like its requests.

| Member | Description |
| --- | --- |
| `auth.token` | The token of the signed-in user, or `nil`. The app may set it, such as to a token that its own server got from a provider. |
| `auth.settings` | The path of the routes, `/auth`, and the name of the file of the token, `colyseus-auth-token`, which the app may change before it signs in. |
| `auth:on('change', listener, options)` | Calls `listener({user, token})` after every sign-in, registration and sign-out, and returns its `Connection`. The first listener also hears the user of the kept token, or a table without a user. The options hold an `owner`. |
| `auth:userDataAsync(options)` | Resolves with `{user}` of the signed-in user, or fails with the code `unauthenticated` without a token. |
| `auth:registerWithEmailAndPasswordAsync(email, password, extra, options)` | Registers a user and signs it in, with `extra` as the options that the server reads. Resolves with `{user, token}`. |
| `auth:signInWithEmailAndPasswordAsync(email, password, options)` | Signs a user in and resolves with `{user, token}`. |
| `auth:signInAnonymouslyAsync(extra, options)` | Signs an anonymous user in and resolves with `{user, token}`. |
| `auth:sendPasswordResetEmailAsync(email, options)` | Asks the server to send the email that resets the password, and resolves with its answer. |
| `auth:signInWithProviderAsync(providerName)` | Fails with the code `unsupported`, since a provider signs in through a window of a browser that answers the page that opened it, which an app is not. The app signs in on its own server and sets `auth.token` instead. |
| `auth:signOutAsync()` | Forgets the token, removes its file and tells the listeners of `change`. |

### Input

The input of a room, whose fields the app writes in `input.data` and sends with `input:send()`.

| Member | Description |
| --- | --- |
| `input.data` | The plain table of the fields of the input, which the app writes. A key that the input schema lacks writes a warning once, since it never reaches the server. |
| `input:send()` | Sends the fields that changed since the last send and returns the number of the input, or `0` when the connection is down and nothing left. A value that the type of its field cannot hold raises an error that names the field. |
| `input:onSend(listener, options)` | Calls `listener(seq)` after every send and returns its `Connection`. The options hold an `owner`. |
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

Each method sends a request to a path of the server and resolves with `{status, headers, data}`, where `data` is the decoded JSON of a JSON answer and the text of any other, and `headers` has lowercase names. It fails with the code `server` and `{status, code, body}` in `data` when the server answers with an error status, and with the code `network` when no answer arrives.

| Method | Description |
| --- | --- |
| `http:getAsync(path, options)` | Sends a `GET` request. |
| `http:postAsync(path, options)` | Sends a `POST` request. |
| `http:putAsync(path, options)` | Sends a `PUT` request. |
| `http:patchAsync(path, options)` | Sends a `PATCH` request. |
| `http:deleteAsync(path, options)` | Sends a `DELETE` request. |

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `body` | table or string | none | The body, a table that travels as JSON or a string that travels as it is. |
| `headers` | table | none | Headers on top of those of the client. |
| `owner` | owner | none | Gives the request up when it ends first. |
| `cancel` | `Cancellation` | none | Gives the request up when it cancels first. |
| `timeout` | number | `60` | The seconds the request may take. |

### Room

A room that the client joined.

#### Room properties

| Property | Description |
| --- | --- |
| `room.name` | The name of the room. |
| `room.roomId` | The ID of the room. |
| `room.sessionId` | The ID of the client in the room. |
| `room.state` | The root instance of the state, or `nil` before the first state. |
| `room.connected` | Whether the WebSocket of the room is open. |
| `room.reconnectionToken` | The token with which `client:reconnectAsync` joins the room again. |
| `room.clock` | The [`RoomClock`](#roomclock) of the room. The app may replace it with a table that has the same methods. |
| `room.reconnection` | The settings of the reconnection, which the app may change: `enabled` (`true`), `maxRetries` (15), `delay` (0.1), `minDelay` (0.1), `maxDelay` (5) and `minUptime` (5) in seconds, `maxEnqueuedMessages` (10) and `backoff(attempt, delay)`, which returns the delay of an attempt, `2 ^ attempt * delay` by default. |

#### room:on(event, listener, options)

Listens to an [event](#room-events) of the room and returns its `Connection`. The options hold an `owner`.

#### room:onMessage(messageType, listener, options)

Calls `listener(payload)` for every message of the type that the server sends, and returns its `Connection`. The type `'*'` calls `listener(messageType, payload)` for every message that no listener of its own type hears. A message that no listener hears writes a warning to the log once for its type.

#### room:send(messageType, payload)

Sends a message with a payload that travels as MessagePack. While the connection is down, the message waits for the reconnection.

#### room:sendUnreliable(messageType, payload)

Sends a message that leaves only while the connection is up, and never waits for it.

#### room:sendBytes(messageType, bytes)

Sends a message whose payload is the string `bytes` as it is.

#### room:requestAsync(messageType, payload, options)

Sends a message and resolves with what the handler of its type on the server returns. It fails with the code `rejected` when the handler rejects it, `server` when the handler fails, `closed` when the connection is down or ends first, and `timeout` after 10 seconds by default.

#### room:input(options)

Returns the [`Input`](#input) of the room, which the first call makes with its options, while a later call returns the same input and writes a warning when its options differ. A room whose server declares no input raises an error.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `mode` | string | `reliable` | `reliable` sends every input once over the connection, and `unreliable` repeats the last `historySize` inputs in every packet, so the server rebuilds a lost one. |
| `historySize` | integer | `3` | The inputs that every unreliable packet carries. |
| `renderDelay` | number | `0`, or the delay of the prediction of a rollback | The milliseconds by which the app shows the world behind the server, which the input stamps so the server rewinds to what the player saw. |
| `allowRewind` | function | none | `allowRewind(data)` tells whether a reliable input stamps its times, so the server rewinds only for the inputs that need it, such as a shot. |

#### room:pingAsync(options)

Measures the round trip to the server and resolves with it in milliseconds, or fails with the code `closed` while the connection is down.

#### room:leaveAsync(options)

Leaves the room and resolves with the close code. A consented leave, the default, tells the server and ends the reconnection, while the option `consented` set to `false` closes the connection as a drop, after which the room reconnects as usual. It takes `owner`, `cancel` and `timeout`, 10 seconds by default.

#### room:leave()

Leaves the room with consent without waiting for the server.

#### room:removeAllListeners()

Disconnects every listener of the room, of its messages and of its state.

#### Room events

| Event | Arguments | When |
| --- | --- | --- |
| `stateChange` | `state` | The room received a state or a patch. |
| `error` | `code`, `message` | The server reported an error, the connection failed, or a message or a state was damaged, with the code `4217`. |
| `drop` | `code`, `reason` | The connection dropped and the room starts to reconnect. |
| `reconnect` | none | The room reconnected. |
| `leave` | `code`, `reason` | The room closed for good. |

### Predict

The prediction of the state of a room, which `colyseus.newPredict` makes. It owns every listener it adds to the state, which end with `predict:destroy()` or once nothing refers to the prediction.

| Member | Description |
| --- | --- |
| `predict:attach(instance, settings)` | Smooths the fields of an instance that the decoder delivered, as the [settings of an attachment](#settings-of-an-attachment) say. A field that the instance lacks or that holds no number raises an error. Attaching a field again replaces its smoothing. |
| `predict:attachAll([parent,] key, settings)` | Attaches every item that the collection `key` of `parent`, or of the root state without it, holds and adds, and detaches every item that it removes, and returns an [`Attachment`](#attachment). An item whose type lacks a field of the settings leaves that field out, so a collection of several types shares one attachment. |
| `predict:detach(instance)` | Stops smoothing every field of an instance. |
| `predict:tick([now])` | Takes the time of the frame, the local time in milliseconds of `clock:now()` without `now`, which every value of the frame reads, advances every rollback and returns how many fixed steps are due, at most 5, which the app sends as that many inputs. The app calls it once a frame before it sends inputs and reads values. The first rollback sets the step, and a rollback with another step writes a warning. |
| `predict:addReconciler(instance, options)` | Makes and returns the [`Reconciler`](#reconciler) of one instance, such as the player of this client. |
| `predict:addSim(options)` | Makes and returns the [`SimReconciler`](#simreconciler) of a simulation of the app, such as a physics world. |
| `predict:addEvent(options)` | Makes and returns a [`PredictedEventChannel`](#predictedeventchannel). |
| `predict:addSpawns(key, options)` | Makes and returns the [`PredictedSpawns`](#predictedspawns) of the collection `key` of the root state. |
| `predict:value(instance, field)` | Returns the smoothed value of a field, or the value of the server for a field that the prediction does not follow. |
| `predict:valueAt(instance, field, time)` | Returns the value of a reckoned field run to the time `time` of the server, such as the time of a hit, and the value that `predict:value` returns for every other field. |
| `predict:read(instance, fields, [out])` | Writes the values of the list `fields` into the table `out`, or a new table, by their names and returns it. |
| `predict:readAt(instance, fields, time, [out])` | Writes the values of `fields` at the time `time` of the server into `out`, or a new table, and returns it, running the instance once for every reckoned field. |
| `predict:setDefaults(options)` | Changes the defaults, which take the keys `mode`, `delay`, `smoothMs`, `maxExtrapolate`, `tickInterval`, `snap`, `step` and `substep`. Every field that follows the defaults takes them at once, while a group with settings of its own keeps the defaults it was attached with. |
| `predict:destroy()` | Stops every smoothing, rollback, channel, spawn and listener of the prediction. |
| `predict.mode` | The mode of the defaults. |
| `predict.destroyed` | Whether `destroy` ran. |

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

The rollback of one instance of the state, which `predict:addReconciler(instance, options)` makes. It keeps a copy of the fields of the instance in `reconciler.state`, which `step` moves.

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

| Member | Description |
| --- | --- |
| `reconciler.state` | The predicted copy of the fields. The logic of the game, such as a hit test, reads it. |
| `reconciler:value(field)` | The number of a field rendered between the last two steps with its correction, or the value of a field that holds no number. |

The members that every rollback shares follow.

| Member | Description |
| --- | --- |
| `controller:reset()` | Starts again from the state of the server and forgets the inputs sent before, as after a respawn. A reset of the input, such as a reconnection, resets the controller on its own. |
| `controller:on(event, listener, options)` | Listens to `reconcile`, which calls `listener(acked)` for every input that the server acknowledged, or to `destroy`, and returns its `Connection`. The options hold an `owner`. |
| `controller:destroy()` | Stops the rollback, whose fields read through the smoothing of the prediction again. |
| `controller.destroyed` | Whether the rollback was destroyed. |
| `controller.pendingCount` | The inputs that the server has not processed yet. |
| `controller.stepMs` | The milliseconds of one fixed step. |
| `controller.drift` | The drift, `{ema, peak}`, which [`colyseus.classifyDrift`](#colyseusclassifydriftdrift-tolerance) reads. It is measured with `diagnostics` or `warnOnDivergence`. |
| `controller.lastCorrection` | The correction of each field at the last acknowledgment, with `diagnostics` or `warnOnDivergence`. |
| `controller.lastCorrectionMag` | The largest correction of the last acknowledgment, with `diagnostics` or `warnOnDivergence`. |
| `controller.reconcileSeq` | How many acknowledgments the rollback took. |

### SimReconciler

The rollback of a simulation of the app, which `predict:addSim(options)` makes. It takes the options `input`, `step`, `smoothMs`, `snap`, `stepMs`, `stepSeconds`, `subSteps` and `warnOnDivergence` of a reconciler, with these.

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

A channel of events that the client shows before the server confirms them, which `predict:addEvent(options)` makes. Each event waits under its key: what `uniqueBy(payload)` returns, the payload itself when it is a string or a number, or one key for every other payload, so one event of a key waits at a time and a second one is ignored.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `uniqueBy` | function | none | `uniqueBy(payload)`, which returns the key of an event. |
| `ttlMs` | number or function | twice the round trip, at least `600` | The milliseconds that an event predicted outside a step waits before it is rejected, or `ttlMs(rtt)`, which returns them from the smoothed round trip. |
| `cooldownMs` | number | none | The milliseconds after an event during which the channel ignores new events. |
| `graceTicks` | integer | `10` | The inputs after the input of its step that an event of a step waits for once the server processed that input. |
| `label` | string | none | The name of the channel in its warnings. |
| `confirmOn` | table | none | Confirms events from the changes of a collection of the root state, as the next table describes. |

| `confirmOn` | Confirms |
| --- | --- |
| `{collection = 'players', field = 'hp', equals = 0}` | The event whose key is the key of an item in the collection when its field takes the value `equals`. |
| `{collection = 'bullets', event = 'remove'}` | The event whose key is the key of an item that the collection removes. |
| `{collection = 'bullets', event = 'add', mine = 'ownerId'}` | Every waiting event when the collection adds an item, only one whose field `mine` holds `room.sessionId` with the key `mine`, which needs a prediction of a room. |

The keys of the items are the keys that `callbacks:onAdd` gives, so an item of an array has its position from 1.

| Member | Description |
| --- | --- |
| `channel:predict(payload)` | Shows an event at once and tells the listeners of `predict`, unless an event of its key waits or the cooldown runs. A rollback that replays ignores it and writes a warning once, so a step predicts with `ctx:predict`. |
| `channel:has([key])` | Whether an event of the key waits, or any event without a key. |
| `channel:confirm([key])` | Confirms the event of the key, or every waiting event without one, tells the listeners of `confirm` and returns how many it confirmed. A confirmation of nothing tells the listeners of `unpredicted`, such as for the event of another player. |
| `channel:reject([key])` | Rejects the event of the key, or every waiting event, tells the listeners of `reject` and returns how many it rejected. |
| `channel:clear()` | Forgets every waiting event without telling anyone. |
| `channel:on(event, listener, options)` | Listens to `predict`, `confirm` and `reject`, which call `listener(payload)`, or to `unpredicted`, which calls `listener(key)`, and returns its `Connection`. The options hold an `owner`. |
| `channel:destroy()` | Stops the channel, its `confirmOn` and its listeners. |
| `channel.pendingCount` | How many events wait. |
| `channel.destroyed` | Whether the channel was destroyed. |

```lua
local shots = predict:addEvent({cooldownMs = 150, confirmOn = {collection = 'bullets', event = 'add', mine = 'ownerId'}})
shots:on('predict', function() self.gun:playShot() end, {owner = self})
shots:on('reject', function() self.gun:showMisfire() end, {owner = self})
```

### PredictedSpawns

The spawns of a collection of the root state, which `predict:addSpawns(key, options)` makes. Every item of the collection is an entry, `{id, server, predicted, state, leadMs, data}`, whose `state` is `pending` while its spawn waits for the server and `confirmed` once the server added its item.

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

| Member | Description |
| --- | --- |
| `spawns:spawn(predicted)` | Shows a spawn with the table `predicted` at once and returns its [`SpawnHandle`](#spawnhandle). |
| `spawns:entries()` | An iterator of the entries in the order of their ids, as `for _, entry in spawns:entries() do`. |
| `spawns:entryFor(item)` | The entry of an item of the collection, or `nil`. |
| `spawns:value(entry, field)` | A number of an entry: the field of its item, reckoned with `fields`, or the field of its predicted table while it waits. |
| `spawns:alive(id)` | Whether the entry of the id still exists. |
| `spawns:clear()` | Forgets every entry without telling anyone. |
| `spawns:on(event, listener, options)` | Listens to `reject`, which calls `listener(predicted, id)` for a spawn whose time ran out, and returns its `Connection`. The options hold an `owner`. |
| `spawns:destroy()` | Stops following the collection and forgets every entry. |
| `spawns.size` | How many entries exist. |
| `spawns.destroyed` | Whether the spawns were destroyed. |

### SpawnHandle

What `spawns:spawn` returns: the `id` of the spawn, its `predicted` table and its `data`. Its method `cancel()` forgets a spawn that still waits, and `accept()` keeps it past its time, for a spawn that the server accepted but adds later.

### Attachment

What `predict:attachAll` returns. Its method `disconnect()` stops following the collection and detaches every item that it attached, and its property `connected` is `true` until then or until the prediction is destroyed.

### Decoder

#### decoder.state

The root instance of the state, a plain Lua table that every decoded message changes in place.

#### decoder:decode(bytes)

Decodes a full state or a patch and calls the listeners of its changes. It returns `true`, or `false` and the sentence of what is damaged, in which case the state keeps what the message changed before the damage. An error that a listener raises reaches the caller once the whole message is applied.

#### decoder:decodeResync(bytes)

Decodes a full state over the state that the decoder holds, removes every item of a collection that the new state lacks and calls the listeners of each removal. It returns like `decoder:decode`. A full state that is damaged removes nothing, writes a warning to the log, and the next full state removes what stayed.

### Callbacks

Every method of the callbacks names a field of the root state as its first argument, or takes an instance of the state first and the name of its field next. Each one takes a table of options last, whose `owner`, a table or a userdata such as a scene, disconnects the listener when it ends, as the [owners](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/events.md#owners) of Haylen describe, and returns a [`Listener`](#listener).

#### callbacks:listen([instance,] field, listener, options)

Calls `listener(value, previousValue)` whenever the field changes. Unless the option `immediate` is `false`, it also calls `listener(value, nil)` at once when the field holds a value. A registration inside a listener never calls at once.

#### callbacks:onChange(instance, listener, options)

Calls `listener()` once for every message that changes any field of the instance.

#### callbacks:onChange([instance,] field, listener, options)

Calls `listener(key, value)` whenever an item of the collection in the field is added, replaced or removed, with `value` `nil` for a removal.

#### callbacks:onAdd([instance,] field, listener, options)

Calls `listener(value, key)` for every item that the collection in the field adds. Unless the option `immediate` is `false`, it also calls the listener at once for every item that the collection holds. When the field holds no collection yet, the listener waits for it.

#### callbacks:onRemove([instance,] field, listener, options)

Calls `listener(value, key)` for every item that the collection in the field removes, with the item as it was. When the field holds no collection yet, the listener waits for it.

#### callbacks:bindTo(instance, target, fields, options)

Copies the fields that the list `fields` names, or every field of the instance without it, into the table `target`, at once unless the option `immediate` is `false`, and again for every message that changes the instance.

### Listener

What every method of the callbacks returns. Its method `disconnect()` stops the listener, and its property `connected` is `true` until then or until its owner ends. A listener of the items of a collection that waits for the collection is the same listener once it arrives.

### ArraySchema

An array of the state, whose positions count from 1.

| Member | Meaning |
| --- | --- |
| `array.length` and `#array` | The count of its items. |
| `array:get(position)` | The item at a position, or `nil`. |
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
| `The description of a state is a string of bytes, not a <type>.` | The argument of `colyseus.newDecoder` is another type. |
| `The description of the state is damaged. <problem>` | The bytes of `colyseus.newDecoder` hold no description of types, or a description that names a type it lacks, a field type that this version of the plugin does not read or a type that extends itself. |
| `The function "<function>" takes a room or a decoder of "colyseus.newDecoder", not a <type>.` | The source of `colyseus.callbacks` or `colyseus.newPredict` is something else. |
| `The room has no state yet. Call "<function>" once the join resolved.` | The room of `colyseus.callbacks` or `colyseus.newPredict` has not joined yet. |
| `The endpoint of "colyseus.newClient" is an address or a table of settings, not a <type>.` | The endpoint of `colyseus.newClient` is another type. |
| `The engine has no WebTransport client that carries the streams of Colyseus, so the transport "h3" is unsupported. Use the transport "ws".` | The option `protocol` of `colyseus.newClient` is `h3`. |
| `The Colyseus room has no event "<event>". Its events are "stateChange", "error", "leave", "drop" and "reconnect".` | The event of `room:on` is another name. |
| `The option "timeout" of "<method>" is a number of seconds above 0.` | The timeout of an asynchronous call is another value. |
| `The function "colyseus.selectByLatencyAsync" takes a list of one endpoint or more.` | The endpoints of `colyseus.selectByLatencyAsync` are no list or an empty one. |
| `The Colyseus room "<room>" declares no input. Its room on the server declares one with "defineInput".` | The room of `room:input` has no input. |
| `The input of the Colyseus room "<room>" has the field "<field>", which is no number, string or boolean, and an input holds only those.` | The input schema of the server holds a structure or a collection. |
| `The field "<field>" of the input is <what it takes>.` | A field of `input.data` holds a value that its type cannot hold when `input:send` runs. |
| `The method "<method>" takes an instance of the state that the decoder delivered, not a <type>. Attach an item of a collection inside "onAdd".` | The instance of `predict:attach` is no instance of the state. |
| `The settings of "<method>" are a table, not a <type>.` | The settings of `attach` or `attachAll` are another type. |
| `The field "<field>" of the state holds no number, so a prediction cannot follow it.` | The settings of an attachment name a string, a boolean or a structure. |
| `The mode of the field "<field>" is "lerp", "extrapolate" or "damped", not "<mode>".` | A field of the settings of an attachment names another mode. |
| `The mode "reckon" of "<method>" needs a "step" function, in its settings or in the options of "colyseus.newPredict".` | An attachment reckons without a step. |
| `The option "<option>" of "<function>" is <what it takes>.` | An option of the prediction holds another value. |
| `The option "input" of "<method>" is the input of the room, from "room:input()".` | A rollback got another value as its input. |
| `The fixed step of the simulation is unknown. The room on the server sets it with "setFixedTimestep" or "setTimestep", or the options give "stepMs" or "stepSeconds", since a wrong step makes every replay diverge.` | A rollback has no step. |
| `A reconciler needs "fields", since its instance has no field of numbers, strings or booleans of the state to follow. Pass an instance of the state, or list "fields".` | The instance of `predict:addReconciler` is no instance of the state, and its options list no fields. |
| `The part "<part>" of the world is an instance of the state that the decoder has not delivered. Pass the instance of the state, such as inside "onAdd".` | The world of `predict:addSim` holds an instance that the state does not hold. |
| `The part "<part>" of the world holds no numbers, strings or booleans, such as a collection. Put each item of a collection in a part of its own.` | The world of `predict:addSim` holds a collection of the state. |
| `A simulation needs a point to restore: put instances of the state in "world", which it follows on its own, or give the function "adopt".` | The world of `predict:addSim` holds no instance of the state and its options have no `adopt`. |
| `A rollback has no event "<event>". Its events are "reconcile" and "destroy".` | The event of `controller:on` is another name. |
| `The method "ctx:memo" takes an optional key and a function that computes the value.` | The arguments of `ctx:memo` are other values. |
| `The function "colyseus.classifyDrift" takes the "drift" of a rollback.` | The argument of `colyseus.classifyDrift` is another value. |
| `The method "ctx:predict" takes a channel of "predict:addEvent".` | The channel of `ctx:predict` is another value. |
| `A channel of events has no event "<event>". Its events are "predict", "confirm", "reject" and "unpredicted".` | The event of `channel:on` is another name. |
| `The function "uniqueBy" of a channel of events returned no key for an event.` | The `uniqueBy` of a channel returned `nil`. |
| `The "confirmOn" of "predict:addEvent" names the "collection" of the root state that confirms its events.` | The `confirmOn` of a channel has no collection. |
| `A "confirmOn" with a "field" confirms when the field takes the value "equals", and takes no "event" or "mine".` | The `confirmOn` of a channel mixes its forms. |
| `A "confirmOn" confirms on a "field" that takes a value, or on the "event" "add" or "remove" of the collection.` | The `confirmOn` of a channel has neither a field nor an event. |
| `The key "mine" of a "confirmOn" names the field of an added item that holds the session of its client, and takes the "event" "add".` | The key `mine` of a `confirmOn` goes with another event. |
| `The key "mine" of a "confirmOn" compares with the session of a room, so it needs a prediction of a room. Confirm the events of a decoder with "channel:confirm".` | A prediction of a decoder has a `confirmOn` with `mine`. |
| `The "fields" of "predict:addSpawns" reckon the added items with "step", which the options lack.` | The spawns have `fields` and no `step`. |
| `The spawns have no event "<event>". Their event is "reject".` | The event of `spawns:on` is another name. |
| `The method "spawns:spawn" takes the predicted table of the spawn, not a <type>.` | The argument of `spawns:spawn` is another value. |
| `The spawns were destroyed, so "spawns:spawn" cannot run.` | A destroyed `PredictedSpawns` spawned. |
| `The prediction was destroyed, so "<method>" cannot run.` | A method of a destroyed prediction ran. |
| `The authentication has no event "<event>". Its event is "change".` | The event of `auth:on` is another name. |
| `The method "<method>" takes an instance of the state of the room, not a <type>.` | A method of the callbacks got another value where it takes an instance. |
| `The instance of the state has no field "<field>".` | A method of the callbacks names a field that the type of the instance lacks. |
| `The listener of "<method>" is a function, not a <type>.` | A method of the callbacks got another value as its listener. |
| `The options of "<method>" are a table, not a <type>.` | The options of a function or a method are another type. |
| `Unknown option "<key>".` | The options of a function or a method hold a key that it does not take. |
| `The method "bindTo" copies into a table, not a <type>.` | The target of `callbacks:bindTo` is another type. |

The sentences that `decoder:decode` returns for a damaged message say what is wrong, such as `The bytes end in the middle of a value.`, `An index or a reference of the state is not a whole number from 0.` or `An item of an array of the state lands more than 65536 places past its end.`.

## Limits

- The rooms join over WebSockets alone, as [How a room connects](#how-a-room-connects) explains.
- An item of an array lands at most 65536 places past the end of the array in one message, which bounds the memory that the holes of a hostile message take. The arrays that a view of the server filters never come near it.
