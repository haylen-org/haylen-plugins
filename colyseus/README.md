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
- **Owners and time.** Every asynchronous call takes an `owner`, a `cancel` and a `timeout` in seconds, and fails with the code `cancelled` when its owner ends or its cancellation cancels first, and with the code `timeout` when its time runs out. Every listener takes an `owner` and ends with it. The waits of the plugin count real seconds, so the pause of the app and its time scale never stop a reconnection or a request.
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
| `renderPresent` | boolean | `true` | Whether `reckon` runs to `clock:renderNow()`, the smooth time of the server, instead of `clock:serverNow()`. |

### colyseus.CloseCode

The codes with which a room closes, by name: `normalClosure` (1000), `goingAway` (1001), `noStatusReceived` (1005), `abnormalClosure` (1006), `consented` (4000), `serverShutdown` (4001), `withError` (4002), `failedToReconnect` (4003) and `mayTryReconnect` (4010).

### colyseus.ErrorCode

The codes of the errors of the server, by name: `matchmakeNoHandler` (520), `matchmakeInvalidCriteria` (521), `matchmakeInvalidRoomId` (522), `matchmakeUnhandled` (523), `matchmakeExpired` (524), `authFailed` (525), `applicationError` (526) and `invalidPayload` (4217), which the plugin also reports for a message that it cannot read.

### Client

A client of one server. Every method that joins a room resolves with the [`Room`](#room) once the server welcomed the client, and takes the options `owner`, `cancel` and `timeout`, 30 seconds by default. A join fails with the code `server` and the status and the body of the answer in `data` when the matchmaker refuses it, `network` when the server does not answer, `connection` or `closed` when the WebSocket of the room fails or closes before the welcome, `timeout` and `cancelled`.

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
| `input:reset()` | Starts again from no input, so the next send writes every field, and counts the reset in `input.epoch`. A reconnection resets the input. |
| `input.mode` | The mode of the input. |
| `input.tickRate` | The steps per second of the simulation of the server, or `nil` when it announced none. |
| `input.stepSeconds` | The seconds of one step, or `nil`. |
| `input.subSteps` | The steps of the physics within one step, `1` by default. |
| `input.subStepSeconds` | The seconds of one step of the physics, or `nil`. |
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
| `renderDelay` | number | `0` | The milliseconds by which the app shows the world behind the server, which the input stamps so the server rewinds to what the player saw. |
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
| `predict:tick([now])` | Takes the time of the frame, the local time in milliseconds of `clock:now()` without `now`, which every value of the frame reads. The app calls it once a frame before it reads values. |
| `predict:value(instance, field)` | Returns the smoothed value of a field, or the value of the server for a field that the prediction does not follow. |
| `predict:valueAt(instance, field, time)` | Returns the value of a reckoned field run to the time `time` of the server, such as the time of a hit, and the value that `predict:value` returns for every other field. |
| `predict:read(instance, fields, [out])` | Writes the values of the list `fields` into the table `out`, or a new table, by their names and returns it. |
| `predict:readAt(instance, fields, time, [out])` | Writes the values of `fields` at the time `time` of the server into `out`, or a new table, and returns it, running the instance once for every reckoned field. |
| `predict:setDefaults(options)` | Changes the defaults, which take the keys `mode`, `delay`, `smoothMs`, `maxExtrapolate`, `tickInterval`, `snap`, `step` and `substep`. Every field that follows the defaults takes them at once, while a group with settings of its own keeps the defaults it was attached with. |
| `predict:destroy()` | Stops every smoothing and every listener of the prediction. |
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
