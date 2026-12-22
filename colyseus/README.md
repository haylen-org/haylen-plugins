# 🛰️ Colyseus

The Colyseus plugin for [Haylen](https://github.com/haylen-org/haylen) apps is the client of [Colyseus](https://colyseus.io), the multiplayer framework of Node.js, written in Lua alone. It decodes the state of a room from the binary form of its schemas into plain Lua tables, with no copy of the schemas of the server, and calls the listeners of its changes. The plugin always follows the latest release of Colyseus, which is 0.18 with version 5 of its schemas, and a new release of Colyseus reaches the plugin as soon as it ships.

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

## How the state decodes

- **The description of the types.** The server describes the types of the state of a room once, in a message that Colyseus calls the reflection, and the plugin makes the decoder of the state from it. So the client keeps no copy of the schemas of the server, and a new field on the server reaches the client without a change to the app.
- **Instances.** An instance of a schema is a plain Lua table whose keys are the names of its fields, so `player.x` reads the field `x`. A field that the server has not set yet reads `nil`.
- **Collections.** An `ArraySchema` reads like a Lua sequence whose positions count from 1, a `MapSchema` maps strings to items in the order they were added, and a `SetSchema`, a `CollectionSchema` and a `StreamSchema` hold items under keys that count from 1. Each collection is the same Lua table for as long as the server keeps it, so an app may hold on to it.
- **Numbers.** A `number`, a `float32` and a `float64` read as Lua numbers, and every integer type reads as a Lua integer. A `uint64` or a `biguint64` above `math.maxinteger` reads as the nearest float, since no Lua integer holds it. A quantized number, which travels as an integer of 8, 16 or 32 bits over a range, reads as the float that every language computes from it.
- **Patches and listeners.** After the full state, the server sends patches with what changed. The plugin applies a whole patch first and then calls the listeners of its changes in order, so each listener sees the state that the patch made.
- **Reconnection.** A full state that the server sends to a client that already holds one, such as after a reconnection, replaces it through `decoder:decodeResync`, which removes every item that the new state lacks and calls the listeners of each removal, while the items that stay keep their tables and their listeners.
- **Damaged bytes.** The bytes come from a server, so the decoder checks every size and index before it uses them. A message that ends early or names a value that it cannot hold stops with a sentence that says what is wrong, and the state keeps what the message changed before the damage. A message that names a field or a structure that the client does not know skips to the next structure that it knows and writes a warning to the log once, since the schemas of the client and the server then differ.

## Usage

The app hands the decoder the bytes of the description and then the bytes of the state and of each patch.

```lua
local colyseus = require('colyseus')

local decoder = colyseus.newDecoder(reflectionBytes)
local callbacks = colyseus.callbacks(decoder)

callbacks:onAdd('players', function(player, sessionId)
    print('The player ' .. player.name .. ' joined.')
    callbacks:listen(player, 'hp', function(hp, previousHp)
        print('The player ' .. player.name .. ' has ' .. hp .. ' points of health.')
    end)
end)
callbacks:onRemove('players', function(player, sessionId)
    print('The player ' .. player.name .. ' left.')
end)

assert(decoder:decode(stateBytes))
assert(decoder:decode(patchBytes))
print('The turn is ' .. decoder.state.currentTurn .. '.')
```

## Lua API

```lua
local colyseus = require('colyseus')
```

### colyseus.newDecoder(reflection)

Makes the decoder of a state from the string of bytes of the description of its types, and returns a [`Decoder`](#decoder). Bytes that do not hold a description raise `The description of the state is damaged.` with the sentence of the problem.

### colyseus.callbacks(decoder)

Returns the [`Callbacks`](#callbacks) of the state of a decoder, the same object for every call with the same decoder.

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
| `The function "colyseus.callbacks" takes a decoder of "colyseus.newDecoder", not a <type>.` | The argument of `colyseus.callbacks` is something else. |
| `The method "<method>" takes an instance of the state of the room, not a <type>.` | A method of the callbacks got another value where it takes an instance. |
| `The instance of the state has no field "<field>".` | A method of the callbacks names a field that the type of the instance lacks. |
| `The listener of "<method>" is a function, not a <type>.` | A method of the callbacks got another value as its listener. |
| `The options of "<method>" are a table, not a <type>.` | The options of a method of the callbacks are another type. |
| `Unknown option "<key>".` | The options of a method of the callbacks hold a key that it does not take. |
| `The method "bindTo" copies into a table, not a <type>.` | The target of `callbacks:bindTo` is another type. |

The sentences that `decoder:decode` returns for a damaged message say what is wrong, such as `The bytes end in the middle of a value.`, `An index or a reference of the state is not a whole number from 0.` or `An item of an array of the state lands more than 65536 places past its end.`.

## Limits

- An item of an array lands at most 65536 places past the end of the array in one message, which bounds the memory that the holes of a hostile message take. The arrays that a view of the server filters never come near it.
