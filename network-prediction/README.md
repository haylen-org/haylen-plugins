# 🎯 Network Prediction

The Network Prediction plugin for [Haylen](https://github.com/haylen-org/haylen) apps lets every player of a match see its own moves at once, whatever the latency to the player that decides. One player, the authority, runs the commands of everybody and decides the state. Every other player runs its own commands too, some steps ahead, compares what it predicted with the state that arrives, and corrects itself without a jump when the two differ. The authority also looks back in time, so a shot hits what the shooter saw. The plugin is written in Lua alone on the [Network Replication](../network-replication/README.md) plugin, which carries the match.

| Platform | Native part | What runs |
| --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, tvOS, visionOS | None | The Lua API alone. |
| macOS, Windows, Linux | None | The Lua API alone. |
| Android | None | The Lua API alone. |
| Web | None | The Lua API alone, which joins matches through the peers that a page opens, such as a WebSocket or WebRTC. |

A C++ app without Lua does not use the plugin, since it runs only in Lua. A C++ app builds its own model on `net::StateReplicator`, `net::MatchClock` and `core::Snapshots`, as the [network architecture guide](https://github.com/haylen-org/haylen/blob/main/docs/network/architecture.md#replicated-state) of Haylen shows.

## Which model fits a game

| Model | Plugin | Fits |
| --- | --- | --- |
| Replicated state | Network Replication | Games that forgive the time of a round trip, such as strategy, cards, building or a party game. |
| Prediction | Network Prediction | Games in which a player moves and shoots all the time, such as a shooter, a race or a brawl with many players. |
| Rollback | Network Rollback | Games of two to a few players where everybody runs the same whole simulation, such as a fighting game. |

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path network-replication --reference --app my-app
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path network-prediction --reference --app my-app
```

The commands list both plugins in the `plugins` section of the `haylen.json` of the app as references to their folders in the repository of the Haylen plugins. Without `--reference`, a command copies the plugin into the `plugins/` folder of the app instead. To stay on one version of a plugin, the app names a commit in `ref` instead of the branch `main`. The plugin takes no parameters.

## How it works

- **Commands.** The app hands `session:update` the command of this player in every frame, a short string that holds its input, such as two bytes for a stick and one for the buttons. A command says what the player wants and never where it is, so a player that cheats cannot place itself.
- **The step.** The function `step` moves the match by one step with the commands that it receives. The authority receives the command of every player, and a player receives its own alone, so the same function runs on every machine and moves only what it has a command for.
- **Running ahead.** A player runs its steps ahead of the authority by the time that a packet needs, so each command arrives just before the authority runs its step. The [clock of the match](https://github.com/haylen-org/haylen/blob/main/docs/network/architecture.md#the-clock-of-a-match) follows the network and the margins that the authority reports. So a player on a slow machine, whose commands wait for its long frames, runs further ahead by the steps that a command came too late, and closer again after five seconds without a late one. A frame that runs more steps than its time fades them in like a correction.
- **Corrections.** A player keeps what it predicted in every step. When the state of the authority for a step differs, it takes the [snapshot](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/snapshots.md) of that step back, writes what the authority says and runs its commands since then again, all within one frame. The object on the screen then moves to its new place over a short time, and it jumps only when that place is as far away as the `snapDistance` of the field.
- **What a player predicts.** A player predicts the objects that it owns and every object of the types in the option `predicted`, such as a ball that everybody pushes. It sees every other object a few steps in the past, as the Network Replication plugin shows it.
- **Looking back.** A shooter sees the other players in the past, so by the time its command runs, the target stands somewhere else on the authority. The function `session:rewind` puts the objects back to where the shooter saw them while the authority checks the shot.

## Usage

The game makes the session with its peer and hands it its command in every frame. The authority adds the objects, and every other player binds the ones that appear.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')
local snapshots = require('haylen.snapshots')
local networkPrediction = require('network-prediction')

local match = {}

function match:enter()
    -- Every ship that this machine knows, and the ones among them that it moves itself, which the snapshots keep.
    self.ships = {}
    self.moved = {}
    snapshots.addTable('ships', self.moved, {owner = self})

    self.session = networkPrediction.newSession({
        -- The peer of the match, such as a peer of a WebSocket server or of one of its clients.
        peer = self.peer,
        types = {
            {name = 'ship', fields = {
                {name = 'position', kind = 'vec2', min = 0, max = 2000, precision = 0.01, interpolate = true, snapDistance = 300},
                {name = 'velocity', kind = 'vec2', min = -50, max = 50, precision = 0.001},
            }},
        },
        commandSize = 2,
        step = function(_, commands) self:step(commands) end,
    })

    -- The authority adds a ship for each player that joins.
    self.session:on('joined', function(event)
        local object = self.session.match.replicator:addObject('ship', {owner = event.player})
        self:addShip(object, event.player)
    end, {owner = self})

    -- Every other player shows the ships that the authority shares.
    self.session:on('created', function(event)
        self:addShip(event.object, self.session.match.replicator:owner(event.object))
    end, {owner = self})
    self.session:on('removed', function(event)
        self.ships[event.object] = nil
        self.moved[event.object] = nil
    end, {owner = self})
end

function match:addShip(object, player)
    local ship = {player = player, position = m.vec2(1000, 1000), velocity = m.vec2(0, 0)}
    self.ships[object] = ship
    if self.session.isAuthority or player == self.peer.localPlayer then
        self.moved[object] = ship
    end
    self.session:bind(object, ship, {'position', 'velocity'})
end

-- Runs on every machine, and moves the ships whose player gave a command.
function match:step(commands)
    for _, ship in pairs(self.ships) do
        local command = commands[ship.player]
        if command and #command == 2 then
            local x, y = string.byte(command, 1, 2)
            ship.velocity = ship.velocity * 0.95 + m.vec2(x - 128, y - 128) * 0.004
            ship.position = ship.position + ship.velocity
        end
    end
end

function match:update(dt)
    if self.session.match.state ~= 'ended' then
        local x, y = input.vector('steer')
        self.session:update(dt, string.char(math.floor(x * 100) + 128, math.floor(y * 100) + 128))
    end
end

function match:render()
    graphics2d.beginScreen()
    for object in pairs(self.ships) do
        local place = self.session:view(object, 'position')
        graphics2d.drawCircle(place.x, place.y, 20, '#FF58B4E8')
    end
end

function match:exit()
    self.session:close()
    self.peer:close()
end

scene.push(match)
```

## The rules of a step

A prediction is right when the step computes the same on the player and on the authority. These rules keep it so, and a step that breaks one still ends where the authority says, only with corrections that the player may notice.

- **Read only the state and the commands.** A step reads no input, no clock and no frame time, and it draws nothing.
- **Share what the step reads.** Everything that a step reads and changes, such as a velocity, a fuel tank or the time until the next shot, is a field of the object, so a player that corrects itself starts from the same values. A field with `audience = 'owner'` costs the other players nothing.
- **Keep the state in the snapshots.** Add what the step changes to `haylen.snapshots`, a plain table with `snapshots.addTable` or a physics world with `snapshots.add`. On a player that is not the authority, put in only what it predicts, since the other objects come from the authority alone.
- **Decide on the authority what others must believe.** Points, damage and the end of a round belong to `if session.isAuthority then`.
- **Give effects once.** A step runs again after a correction. The property `snapshots.resimulating()` tells it, and sounds of the engine that start in a repeated step stay silent by themselves.

## Shots

The command of a shooter carries its aim and its trigger. The authority runs the shot inside `session:rewind`, where the objects that the shooter does not own stand where it saw them. Only the bound fields with `interpolate` move back, and they return as the function ends.

```lua
function match:step(commands)
    for _, soldier in pairs(self.soldiers) do
        local command = Command.read(commands[soldier.player])
        if command and command.fires and self.session.isAuthority then
            local target = self.session:rewind(soldier.player, function()
                return self:findTarget(soldier, command.aim)
            end)
            if target then
                target.health = target.health - 20
            end
        end
    end
end
```

The option `maxRewind` bounds how far back a shot reaches. With a small bound a player with a slow connection must aim ahead of its target, and with a large one a target may be hit just after it went behind a wall.

## When a player loses the connection

The match keeps the place and the objects of a player that lost its connection, and the player goes on with them once it is back, as the [Network Replication](../network-replication/README.md#when-a-player-loses-the-connection) plugin describes. The session hands over the same events `away`, `returned` and `left`, and `session.match:awayPlayers()` lists who is away.

- **On the authority**, the commands of the player stop, so its character goes on with the last one for half a second and then stands still.
- **The player** stands still too, with `stalled` set to `true`, since nobody hears its commands. Once it is back, it takes the state of that moment and runs ahead of the authority again.

```lua
self.session:on('away', function(event) self.notice = 'Waiting for the player ' .. event.player .. '.' end, {owner = self})
self.session:on('returned', function() self.notice = nil end, {owner = self})
```

A match of two that should stand still for both meanwhile tells it in a field of an object, such as `paused` of its score, which the authority sets from `awayPlayers` and which the function `step` reads on every machine.

## The choices of each game

| Choice | Option | Guidance |
| --- | --- | --- |
| What everybody predicts | `predicted` | List the types that players push or hit, such as a ball. Each player corrects them more often, since it does not know the commands of the others. |
| How a correction shows | `smoothing` and `snapDistance` of a field | A tenth of a second hides most corrections. A teleport farther than `snapDistance` shows at once. |
| How exact a prediction must be | `tolerances` | The precision of a field by default. A higher value spares corrections that nobody sees, at the cost of a small lasting error. |
| How long a player goes on alone | `maxPrediction` | At 60 steps a player keeps moving through one second of silence and then waits. |
| How long the match keeps the place of a player | `returnTime` | The option of the Network Replication plugin, `60` seconds by default, and `0` lets the player go at once. |
| How fair a hit is | `maxRewind` | The steps of a round trip that the game still wants to be fair to, plus the view delay. |

## Lua API

```lua
local networkPrediction = require('network-prediction')
```

### networkPrediction.newSession(options)

Makes a [`Session`](#session) for the peer of a match and returns it. The table `options` takes every option of [`networkReplication.newSession`](../network-replication/README.md#networkreplicationnewsessionoptions) but `migration`, such as `peer`, `types`, `calls`, `authority`, `stepRate`, `accept` and `data`, and these keys. The options `types`, `commandSize` and `predicted` are the same on every machine, and a player with other ones does not join.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `step` | function | Required | The function `step(step, commands)` that moves the match by one step. The table `commands` holds the command of each player by its ID: of every player on the authority, and of the own player alone everywhere else. |
| `commandSize` | integer | `16` | The most bytes of one command, from `1` to `255`. |
| `predicted` | list of strings | `{}` | The names of the types whose objects every player predicts, whoever owns them. |
| `tolerances` | table | The precision of each field | The largest difference of a field that needs no correction, by the name of the type and of the field, such as `{ship = {position = 0.5}}`. |
| `smoothing` | number | `0.1` | The seconds in which a correction fades in on the screen, from `0` to `10`, where `0` shows it at once. |
| `maxPrediction` | integer | `60` | The steps that a player runs without news of the authority before it waits, from `1` to `240`. |
| `maxRewind` | integer | `24` | The most steps that `session:rewind` goes back, from `0` to `1024`, and never further than the option `history` keeps. |
| `snapshots` | [`Snapshots`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/snapshots.md#snapshots) | The snapshots of the app | The snapshots of the simulation, an object of `snapshots.newSnapshots` that holds the parts of this match alone. An app that runs several sessions at once, such as a test that plays every player, gives each session an object of its own. |

```lua
local session = networkPrediction.newSession({
    peer = peer,
    types = types,
    predicted = {'ball'},
    commandSize = 4,
    step = function(step, commands) field:step(commands) end,
})
```

### Session

A `Session` runs one match for one player on a session of the Network Replication plugin, its property `match`.

#### session:update(dt, command)

Moves the session by the seconds `dt` of a frame with the command `command` of this player, a string of at most `commandSize` bytes, or nothing for no input. Every step that this frame runs takes this command. Call it once in every frame. The function `step`, the function `accept` and the listeners run inside it. Calling it after the match ended raises an error.

```lua
session:update(dt, string.pack('<bbB', stickX, stickY, buttons))
```

#### session:bind(object, target, fields)

Lets `target`, a plain table or an object of the engine with the fields as properties, such as a node, hold the fields of the object `object`. On the authority, the session reads the target after every step. On another player, the prediction writes the fields that this player predicts, and the state of the authority writes the others. The list `fields` names the fields, and without it a table holds every field and an object the ones that it has as properties. Binding more fields to another target adds to the earlier ones. Bind every object through this function and not through the replicator, so the prediction knows it.

```lua
session:bind(object, ship, {'position', 'velocity'})
```

#### session:unbind(object)

Lets go of every target of the object. An object that is removed unbinds by itself.

```lua
session:unbind(object)
```

#### session:view(object, field)

Returns the value of a field to draw. It moves evenly between two steps and carries what is left of the last correction, while the target of the field holds the exact value of the last step. A field that this player does not predict shows as the match shows it.

```lua
local place = session:view(object, 'position')
```

#### session:isPredicted(object)

Returns whether this player predicts the object. It is `false` on the authority, which decides instead.

```lua
print(session:isPredicted(ball))
```

#### session:rewind(player, fn)

Runs the function `fn` while the objects that the player `player` does not own stand where that player saw them as it gave the command of this step, and returns what `fn` returns. Call it inside the function `step`. On a player that is not the authority it runs `fn` without moving anything, since that player already sees the objects there.

```lua
local target = session:rewind(shooter, function() return world:findTarget(origin, direction) end)
```

#### session:viewStep(player)

Returns the time in steps that the player saw as it gave the command of this step, a number for `session.match.replicator:valueAt`. On a player that is not the authority it returns the time that this player sees now.

```lua
local seen = session.match.replicator:valueAt(target, 'position', session:viewStep(shooter))
```

#### session:on(event, fn, options)

Listens to the event `event` with the function `fn` and returns a [`Connection`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/signal.md#connection). The table `options` takes `owner`, whose end disconnects the listener. The session has the [events](../network-replication/README.md#events) of the match and one of its own.

| Event | Table | When |
| --- | --- | --- |
| `corrected` | `{step, steps}` | This player corrected itself from the step `step` and ran `steps` steps again. |

```lua
session:on('corrected', function(event) print('Ran ' .. event.steps .. ' steps again.') end, {owner = self})
```

#### session:close()

Ends the match for this player and disconnects every listener. The peer stays open, and the other players hear the player leave once the app closes it.

```lua
session:close()
peer:close()
```

#### Properties

The session refreshes its properties in every update. The game reads them and never writes them.

| Property | Type | Meaning |
| --- | --- | --- |
| `match` | `Session` | The [session](../network-replication/README.md#session) of the Network Replication plugin that carries the match, with its `state`, its `replicator`, its players and its calls. |
| `isAuthority` | boolean | Whether this player decides the state. |
| `step` | integer | The last step that this player ran, ahead of `match.step` on a player that predicts. |
| `lead` | integer | The steps by which this player runs ahead of the authority, `0` on the authority itself. |
| `alpha` | number | How far the frame is between the last step and the next one, from `0` to below `1`. |
| `corrections` | integer | How many times this player corrected itself. |
| `lastCorrection` | integer | The steps that the last correction ran again. |
| `stalled` | boolean | Whether this player waits, since it heard nothing of the authority for `maxPrediction` steps or lost the connection to it. |

```lua
print(string.format('%d steps ahead, %d corrections.', session.lead, session.corrections))
```

## When an owner changes

An object that gets another owner goes from the prediction of one player to that of the other. The view of both fades from where the object showed to where it is, like a correction. The game moves the object in or out of the snapshots of the player with the event `ownerChanged`.

```lua
session:on('ownerChanged', function(event)
    local ship = self.ships[event.object]
    ship.player = session.match.replicator:owner(event.object)
    self.moved[event.object] = (session.isAuthority or ship.player == self.peer.localPlayer) and ship or nil
end, {owner = self})
```

An object that a player starts or stops to predict begins a new history, so no correction goes back past that moment.

## Errors

The errors of the options that belong to the match are the ones of the [Network Replication](../network-replication/README.md#errors) plugin.

| Message | Cause |
| --- | --- |
| `The options of "networkPrediction.newSession" are a table, not a <type>.` | The options are missing or not a table. |
| `The option "step" of "networkPrediction.newSession" is the function that runs one step of the simulation, not a <type>.` | The option `step` is missing. |
| `The option "accept" of "networkPrediction.newSession" is the function that takes a player into the match, not a <type>.` | The option `accept` is not a function. |
| `The option "types" of "networkPrediction.newSession" is the list of the types of the objects of the match, not a <type>.` | The option `types` is missing. |
| `The option "<option>" of "networkPrediction.newSession" is an integer from <low> to <high>.` | An integer option is out of its range. |
| `The option "<option>" of "networkPrediction.newSession" is a number from <low> to <high>.` | The option `smoothing` is out of its range. |
| `The option "predicted" of "networkPrediction.newSession" is a list of names of the option "types", not a <type>.` | The option `predicted` is not a list. |
| `The option "predicted" of "networkPrediction.newSession" names "<name>", which is no type of the option "types".` | A name that no type has. |
| `The option "tolerances" of "networkPrediction.newSession" is a table of tables, the largest error of each field by the names of its type and of the field, not a <type>.` | The option `tolerances` is not a table. |
| `The option "tolerances" of "networkPrediction.newSession" gives "<type>.<field>" a value that is no error of a field, a number of 0 or more under the names of a type and of one of its fields.` | A tolerance names no field or is negative. |
| `The option "snapshots" of "networkPrediction.newSession" is an object of "snapshots.newSnapshots", not a <type>.` | The option holds something else, such as the module `haylen.snapshots`, whose snapshots a session without the option takes. |
| `The option "migration" belongs to "networkReplication.newSession" alone, since a session of "networkPrediction.newSession" ends when its authority leaves.` | The match asks for another player that goes on. |
| `A command of the session takes up to <size> bytes, which with its packet is more than the <size> bytes that the peer carries in one unreliable message. Lower the option "commandSize".` | A command does not fit a packet of the peer. |
| `The command of "session:update" is a string of at most <size> bytes, the option "commandSize" of the session.` | A command is too long or not a string. |
| `The match has no object <object> to bind.` | The object does not exist or did not arrive yet. |
| `The target of "session:bind" is a table or an object with the fields as properties, not a <type>.` | The target cannot hold fields. |
| `The type "<type>" has no field "<field>".` | A name of the list `fields` that the type does not have. |
| `The function of "session:rewind" is a function, not a <type>.` | The argument `fn` is missing. |
| `The player <player> has no command in this step. Rewind for a player of the match inside the function "step".` | The player is not in the match or no step ran yet. |
| `The listener of "session:on" is a function, not a <type>.` | The argument `fn` is missing. |

The match of a player that the authority refuses for its prediction ends with the reason `'refused'` and one of these sentences.

| Sentence | Cause |
| --- | --- |
| `The player <player> plays without the Network Prediction plugin. Every player of a match needs it.` | The player joined with a session of the Network Replication plugin alone. |
| `The player <player> plays with another version of the Network Prediction plugin. Every player of a match needs the same version.` | Another version of the protocol. |
| `The player <player> has another "commandSize" or "predicted". Every player of a match needs the same ones.` | Other options. |

## Tests

The app in `tests/` plays matches in one app over the local network of the engine, with latency, jitter and the loss of packets, and checks that a player moves at once, ends where the authority says, never sees a correction as a jump and hits what it saw, also through a silent connection, a connection that is lost and comes back, a new owner and a player that breaks the protocol. Build it for this machine and run the package that the build stages on the headless player of the desktop SDK, which exits with the status `1` when a test fails:

```sh
haylen --json app build tests --target player > build/network-prediction-tests.json
"$sdk/bin/haylen-headless" "$package" --frames 600
```

The variable `sdk` names the folder of the desktop SDK, and `package` the staged package that the result of the build names.

## Sample

The app in `sample/` is a match in which up to six hovercraft push one ball into two goals. One app hosts a WebSocket server on the port 7402, and the others join it at any moment with the address of that machine, from any platform, since the page of a browser joins too. The arrows, WASD, a gamepad stick or the touch stick steer the craft, and the readout shows the latency, the steps that the player runs ahead and its corrections.

```sh
haylen app run sample
```

## Limits

- A player predicts only what its own commands and the shared state decide. What another player is about to do is unknown to it, so an object that several players push corrects itself more often.
- Two sessions at once need snapshots of their own each, since two that share the snapshots of the app would take back each other's steps.
- The replay of a correction runs within one frame. A step that takes long, with a round trip of many steps, needs a cheaper simulation or fewer objects in the prediction.
- When the authority leaves, the match ends. A game that goes on makes a new session with another player as the authority.
