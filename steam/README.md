# 🎮 Steam

The Steam plugin for [Haylen](https://github.com/haylen-org/haylen) apps brings Steamworks to the Windows, macOS and Linux builds of an app that ships on Steam. Steam starts the app, or the plugin asks Steam to start it again through itself, and the overlay of Steam shows over the app. The app unlocks achievements, keeps stats, posts scores to leaderboards, saves files in Steam Cloud, shows its state to friends with rich presence, checks its downloadable content and mounts the items of the Workshop over its package. Steam Input serves the actions of the app, the floating keyboard of Steam opens for the text fields of the UI in Big Picture, and the matches of `haylen.net` run through the network and the lobbies of Steam.

| Platform | Native part | Steamworks |
| --- | --- | --- |
| Windows | The engine part in `engine/` | `steam_api64.dll`, which the build step of the plugin places next to the executable. |
| Linux | The engine part in `engine/` | `libsteam_api.so`, which the build step of the plugin places next to the executable. |
| macOS | The engine part in `engine/` | `libsteam_api.dylib`, which a build phase of the Xcode project places in the folder `Frameworks` of the app and signs. |

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path steam --reference --app my-app
```

The command lists the plugin in the `plugins` section of the `haylen.json` of the app as a reference to its folder in the repository of the Haylen plugins. Without `--reference`, the command copies the plugin into `plugins/steam/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`.

An app that ships on Steam and on other stores lists the plugin in a build profile of its own, so only the Steam builds carry it, and the builds for the other stores and for the phones never take it. Every command that builds, runs or packages the app then takes `--profile steam`:

```json
{
    "profiles": {
        "steam": {
            "plugins": {
                "steam": {"git": "https://github.com/haylen-org/haylen-plugins", "ref": "main", "path": "steam", "parameters": {"appId": 480}}
            },
            "formats": ["steam"]
        }
    }
}
```

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `appId` | integer | Required | The Steam app id of the app, a whole number such as `480`, which Steamworks shows on the page of the app. |

## Setup

- **What is checked.** The engine part builds without warnings with Steamworks SDK 1.65 on Windows, Linux and macOS. On Linux a built app, and on Windows and macOS the player, load the library of the SDK without the Steam client and answer why Steam is not there. The apps of Windows and macOS build with the library in its place, and nobody has started them yet. On macOS the sample ran with the Steam client and a user who signed in, as the app 480: it found the user, read the achievements and a stat, wrote, read and deleted a file of Steam Cloud, and hosted a lobby, joined it with a peer and closed it. A match between two accounts ran as the app 480 between a Mac and a Windows computer of one local network, with the host on either side: one found the public lobby of the other by its data, each received the 200 messages of the other in order, and the one that stayed heard the other leave and went on. Nobody has seen a match across two networks, the overlay, the unlock of an achievement, a purchase or a Workshop item yet. Play a match across two networks before you ship.
- **The Steamworks SDK.** Valve hands the SDK only to the partners that sign in to Steamworks, so no repository holds it. Download it from [the downloads of Steamworks](https://partner.steamgames.com/downloads/list), unpack it and set the environment variable `STEAMWORKS_SDK_DIR` to its folder `sdk`, which holds `public` and `redistributable_bin`. Every build of the app reads the SDK from that variable, the machine of each developer and the machines of continuous integration alike, and a build without it stops with a sentence that names the variable and the page of the downloads. The path never goes into `haylen.json`, since it belongs to the machine.
- **The library of Steam.** The engine part compiles against the headers of the SDK and loads the Steam API library when the app starts. The build step `steamFiles` of the plugin copies the library of the SDK next to the executable of a Windows or Linux app and next to the engine part that the desktop player loads, and on macOS a build phase of the Xcode project copies it into the folder `Frameworks` of the app and signs it with the identity of the app. An app whose folder lacks the library still runs, and `steam.statusAsync` answers why Steam is not there.
- **The app id.** The engine part reads `appId` through the service `haylen.core.PluginParameters` of the engine as the process starts, before any package opens, and hands it to the Steamworks SDK: to `SteamAPI_RestartAppIfNecessary` in every run but a Debug run, which answers whether Steam started the app, and to the variables `SteamAppId` and `SteamGameId` in a Debug run, as the SDK reads them. An `appId` that is not a whole number above 0 that fits 32 bits leaves the app without Steam, and `steam.statusAsync` answers the parameter and what it needs.
- **Debug runs.** The command `haylen app run` hands the Debug runs the variable `HAYLEN_STEAM_DEBUG_RUN`, and the engine part then names the app to Steam through `SteamAppId` and `SteamGameId` before the API starts, so Steam serves the app while the Steam client runs and the user owns the app, without the file `steam_appid.txt`. No Release build carries the variable. Steam loads the achievements and stats of a user before it starts an app, and a Debug run does not start through Steam, so the first Debug run of an app on a machine may find no achievement and answer `notFound` for a stat. Run the app again once Steam loaded them.
- **The start through Steam.** A run that Steam did not start and that is no Debug run asks Steam to start the app again, and the process ends at once without opening its window, as Steamworks requires. So the desktop player run by hand outside `haylen app run` goes through Steam too.
- **The overlay.** The engine part starts the Steam API before the window of the app opens, so the overlay hooks the graphics of the app. The overlay of Steam draws into the frames that the app presents, so while it shows, the plugin asks for every frame, also in an app whose `window.redraw` is `onChange`. Steam puts the overlay only over an app that starts from the Steam client, which a Debug run on a Mac does not, and it takes a few seconds to come. Without it, `overlayEnabled` of `steam.statusAsync` is `false`, and `steam.openOverlayAsync`, `steam.openOverlayPageAsync`, `steam.openStoreAsync` and `steam.inviteToLobbyAsync` reject with the code `unsupported` and that reason.
- **Steam Input.** The app describes its actions in the action manifest of Steam Input that it uploads in Steamworks, and binds each action of its action map to an action of the manifest with `steam.bindActionAsync`. The plugin starts Steam Input as the API starts and reads the controllers at the start of every frame.
- **Packages.** The command `haylen app package --format steam` lays the Windows or Linux build out as the depots of Steam, with the library of Steam in them, as the distribution guide of Haylen describes. A macOS build ships its app bundle, which holds the library.

## Lua API

```lua
local net = require('haylen.net')
local steam = require('steam')

local status = steam.statusAsync():await()
if status.available then
    print('Hello, ' .. status.user.name .. '.')
    steam.unlockAchievementAsync('FIRST_WIN')
    steam.setStatAsync('wins', 12)
    local board = steam.findLeaderboardAsync('Fastest Lap', {create = true, sort = 'ascending', display = 'milliseconds'}):await()
    steam.uploadScoreAsync(board, 61250)
end

steam.on('lobbyJoinRequested', function(event)
    scene.lobby = net.joinLobby(steam.matchmaker, event.lobby)
end, {owner = scene})
```

Every function that ends in `Async` returns a promise and takes a last table of options with `owner`, `cancel` and `timeout`, besides the options that it names. An unknown key raises `Unknown option "<key>".`. A promise rejects with the code `unsupported` and the reason while Steam did not start, except the one of `steam.statusAsync`, which tells the reason. The ids of Steam, such as those of users, lobbies, leaderboards and items of the Workshop, are texts of digits, since they hold 64 bits.

### State and the app

| Function | Answer |
| --- | --- |
| `steam.statusAsync()` | `{available, reason}` while Steam did not start, and otherwise `{available = true, appId, user = {id, name, loggedOn}, language, country, buildId, hardware, defaultSettings, proton, bigPicture, overlayEnabled, cloudEnabled}`. |
| `steam.ownsAppAsync(appId)` | Whether the user owns the app or the downloadable content of the whole number `appId`. |
| `steam.dlcAsync()` | The list of the downloadable content of the app, each `{appId, name, available, owned, installed}`. |
| `steam.installDlcAsync(appId)`, `steam.uninstallDlcAsync(appId)` | `true` once Steam started to install or remove the content. |
| `steam.setNotificationPositionAsync(position)` | `true`, with the corner of the notifications of Steam: `'topLeft'`, `'topRight'`, `'bottomLeft'` or `'bottomRight'`, the default. |
| `steam.setFloatingKeyboardAsync(enabled)` | `true`. The floating keyboard of Steam opens for the text fields of the UI in Big Picture, which is also how a Steam Deck plays games, unless the app turns it off with `false`. |

The fields of `steam.statusAsync` about the machine:

| Field | Value |
| --- | --- |
| `hardware` | The hardware of Steam that runs the app: `'steamDeck'`, `'steamMachine'` or `'steamFrame'`, `'none'` on any other machine and `'other'` on hardware that is newer than the SDK of the build. Steam asks apps to read it for statistics and support alone. |
| `defaultSettings` | The settings that the app starts with on this machine: `'low'`, `'medium'`, `'high'` or `'max'` for one of its presets, `'steamDeck'`, `'steamMachine'` or `'steamFrame'` for settings made for that hardware, `'none'` where Steam knows none and `'other'` for a value that is newer than the SDK of the build. The page of the app in Steamworks changes it for each kind of hardware. |
| `proton` | Whether the Windows build runs on Linux through Proton. |
| `bigPicture` | Whether Steam runs in Big Picture, as it does while a Steam Deck plays games. |

### Achievements and stats

| Function | Answer |
| --- | --- |
| `steam.achievementsAsync()` | The list of the achievements of the app, each `{name, title, description, hidden, unlocked, unlockTime}`, the time in seconds since 1970. |
| `steam.unlockAchievementAsync(name)`, `steam.clearAchievementAsync(name)` | Whether Steam stored the change. A name that Steamworks does not hold rejects with the code `notFound`. |
| `steam.achievementProgressAsync(name, current, max)` | Whether Steam showed the progress of the achievement to the user, with two whole numbers, `current` below `max`. |
| `steam.statAsync(name, {kind})` | The value of a stat, with `kind` `'integer'`, the default, or `'float'`, as Steamworks defines the stat. |
| `steam.setStatAsync(name, value, {kind, store})` | Whether Steam took the value, which it stores at once unless `store` is `false`. |
| `steam.storeStatsAsync()` | Whether Steam stored the stats and achievements that changed. |
| `steam.resetStatsAsync({achievements})` | Whether Steam reset every stat, and the achievements too when `achievements` is `true`, for tests of the app. |

### Leaderboards

| Function | Answer |
| --- | --- |
| `steam.findLeaderboardAsync(name, {create, sort, display})` | The id of the leaderboard. With `create`, Steam makes a missing one with `sort` `'descending'`, the default, or `'ascending'`, and `display` `'numeric'`, the default, `'seconds'` or `'milliseconds'`. |
| `steam.uploadScoreAsync(board, score, {force, details})` | `{changed, rank, previousRank}`. Steam keeps the best score of the user unless `force` is `true`, and `details` is a list of whole numbers that the entry keeps, such as the parts of a lap. |
| `steam.leaderboardEntriesAsync(board, {range, from, to})` | The list of the entries, each `{user, name, rank, score, details}`. The `range` is `'global'`, the default, from the rank `from` to the rank `to`, `'aroundUser'`, from `from` places above the user to `to` places below, with negative numbers above, or `'friends'`. |

### Steam Cloud

| Function | Answer |
| --- | --- |
| `steam.cloudWriteAsync(name, data)` | `true` once Steam wrote the string of bytes `data` as the file `name` of the user. |
| `steam.cloudReadAsync(name)` | The bytes of the file as a string. A missing file rejects with the code `notFound`. |
| `steam.cloudDeleteAsync(name)` | Whether Steam deleted the file. |
| `steam.cloudFilesAsync()` | The list of the files of the user, each `{name, size, time}`. |

### Overlay and friends

| Function | Answer |
| --- | --- |
| `steam.openOverlayAsync(dialog)` | `true`, with the overlay open on `'friends'`, the default, `'community'`, `'players'`, `'settings'`, `'officialgamegroup'`, `'stats'` or `'achievements'`. |
| `steam.openOverlayPageAsync(url, {modal})` | `true`, with the page in the browser of the overlay, which closes with the page when `modal` is `true`. |
| `steam.openStoreAsync({appId, cart})` | `true`, with the page of the app, or of the content `appId`, in the store of the overlay, and `cart` `'add'` or `'addAndShow'` to put it in the cart. |
| `steam.inviteToLobbyAsync(lobby)` | `true`, with the dialog that invites friends into the lobby. |
| `steam.setRichPresenceAsync(key, value)`, `steam.clearRichPresenceAsync()` | Whether Steam took the rich presence, which friends see, such as the key `steam_display` with a token of the localization of rich presence of the app, or the key `connect`, which their invitations carry. |

### Workshop

| Function | Answer |
| --- | --- |
| `steam.workshopItemsAsync()` | The list of the items that the user subscribed to, each `{id, installed, needsUpdate, downloading, size, time, mounted}`. |
| `steam.queryWorkshopAsync({sort, page, text})` | `{items, total}`, a page of the items of the app, each `{id, title, description, owner, votesUp, votesDown, score, tags}`, sorted by `'votes'`, the default, `'recent'`, `'trend'` or `'subscriptions'`, and with `text` in them. |
| `steam.subscribeAsync(id)`, `steam.unsubscribeAsync(id)` | `true` once Steam changed the subscription. Steam downloads an item that the user subscribes to and tells the event `workshopItemInstalled`. |
| `steam.downloadItemAsync(id, {highPriority})` | Whether Steam started to download or update the item. |
| `steam.mountWorkshopItemAsync(id)` | `true` once the files of the installed item lie over the package of the app, so the app loads them by their paths like its own, such as a level that the item brings. The item keeps its files at the paths of an app package, such as `content/levels/cave.json`, and a link of the item that leads out of its folder names no file. The mount lasts until the app unmounts it or restarts. |
| `steam.unmountWorkshopItemAsync(id)` | `true`, with the item no longer over the package. |
| `steam.createItemAsync()` | `{id, needsAgreement}`, a new item of the user, who accepts the agreement of the Workshop first when `needsAgreement` is `true`. |
| `steam.submitItemAsync(id, {title, description, folder, preview, visibility, note})` | `{needsAgreement}` once Steam published the item, with the files of the absolute path `folder`, the image of `preview`, the `visibility` `'public'`, `'friends'`, `'private'` or `'unlisted'` and the `note` of the change. |

### Steam Input

| Function | Answer |
| --- | --- |
| `steam.bindActionAsync(action, {steamAction, analog})` | `true` once the action `action` of the action map reads the action `steamAction` of the manifest, its own name by default, from every controller of Steam Input: a button, or a stick or trigger with `analog`, whose vector and length the action reads. Its keys and mouse bindings still read. |
| `steam.unbindActionAsync(action)` | `true`, with the action reading its own gamepad bindings again. |
| `steam.activateActionSetAsync(set)` | `true`, with the action set of the manifest active on every controller. |
| `steam.showBindingPanelAsync()` | Whether Steam showed the configurator of the first controller over the app. |
| `steam.actionOriginsAsync(steamAction, {set, analog})` | The names of the buttons that the user bound to the action, in the language of Steam, which the app shows in its prompts. |

### Events

The function `steam.on(event, listener, {owner})` listens to an event of Steam and returns the `Connection`, which ends with its owner.

| Event | Table |
| --- | --- |
| `overlayChanged` | `{active, userInitiated}`, when the overlay opens or closes. |
| `lobbyJoinRequested` | `{lobby, friend}`, when the user accepts an invitation into a lobby or joins a friend in the overlay. |
| `richPresenceJoinRequested` | `{friend, connect}`, when the user joins a friend through the `connect` of the rich presence of the friend. |
| `workshopItemInstalled` | `{id}`, when Steam installed or updated an item of the Workshop of the app. |
| `keyboardDismissed` | `{}`, when the floating keyboard closed. |
| `shutdown` | `{}`, when Steam is about to close, so the app saves and quits. |

### Matches

The plugin adds three services of `haylen.net` to every engine, which the match layer of Haylen takes by their names:

| Name | Service | What it does |
| --- | --- | --- |
| `steam.Lobbies` | Matchmaker | Hosts, joins and finds the lobbies of Steam. `maxMembers` and `visibility` of a hosted lobby become its size and its type, `'public'`, `'friends'` or `'private'`, and its data a table of texts, numbers and booleans, which searches filter by. A lobby of Steam has no code, so a player joins one by its id, from a search, an invitation or the event `lobbyJoinRequested`. The members are named by their Steam ids, with their names in Steam. The call `net.joinOrHostLobby` tries the lobbies that a search finds one after the other and hosts one when none has room. Players of another `appVersion` never meet. Steam takes no member out of a lobby, so `lobby:removeMember` fails with the code `unsupported`. |
| `steam.Network` | Transport | Opens a peer among the members of a lobby that the user entered, with the option `lobby`. A `'member'` reaches every member, a `'server'` every member and a `'client'` the owner of the lobby. Each player is the account number of its Steam id. Messages travel through the relays of Steam, so no player opens a port or shows an address. The reliable channels carry up to 512 KiB a message, in order, and Steam joins small messages into packets of its own, and the unreliable channel carries up to 1200 bytes, one packet each. The first messages wait up to a minute until Steam connects the two players, and a player that Steam cannot reach by then leaves the match. |
| `steam.Account` | Authenticator | Signs in the user of Steam with a ticket for the Web API of Steam, which the server of the app checks with Steam. The option `identity` names the service that the ticket is for. Signing out cancels the tickets. A sign-in that fails has the code `offline` while Steam reaches no server, `refused` for a user that Steam turns away, `sessionExpired`, `cancelled` after a sign-out and `failed` for anything else. |

```lua
local net = require('haylen.net')
local steam = require('steam')

local scene = {}

function scene:enter()
    self.lobby = net.hostLobby(steam.matchmaker, {maxMembers = 4, visibility = 'friends', data = {mode = 'race'}})
end

function scene:update()
    for _, event in ipairs(self.lobby:receive()) do
        if event.kind == 'entered' then
            steam.inviteToLobbyAsync(self.lobby.id)
            self.peer = net.newPeer(steam.transport, 'member', {lobby = self.lobby.id})
        end
    end
end

return scene
```

## Errors

| Code | When |
| --- | --- |
| `unsupported` | Steam did not start, with the reason in the message: the library of Steam is not with the app, the Steam client does not run, the user does not own the app, or the engine of the app lacks a service that the call needs. |
| `notFound` | Steamworks holds no achievement, stat, leaderboard or action of that name, Steam Cloud no file of that name, or the item of the Workshop is not installed. |
| `invalid` | A value of the call is of the wrong kind, an id is not a text of digits, or Steam refused the rich presence. |
| `failed` | Steam did not do what the call asked, such as while it is offline, with a sentence that says what to check. |

## What each platform does

| Platform | What it does |
| --- | --- |
| Windows and Linux | Everything above. A Linux app builds on a machine of its own processor, and one for ARM computers takes the library of the SDK for them, which the newest SDKs hold. |
| macOS | Everything above. |

## Limits

- Valve publishes no SDK for automated tests, so the plugin is checked with the Steam client running and a user who owns the app, such as with the app id `480` of the Steamworks example, on each desktop.
- The overlay draws into the swapchain of the graphics API of the app. A graphics API that the overlay of Steam does not hook on a system shows no overlay there, and `overlayEnabled` of `steam.statusAsync` tells it.

## Native API

| Method | Params | Answer |
| --- | --- | --- |
| `steam.status`, `steam.dlc`, `steam.achievements`, `steam.storeStats`, `steam.cloudFiles`, `steam.workshopItems`, `steam.createItem`, `steam.showBindingPanel`, `steam.clearRichPresence` | `{}` | As the Lua functions of the same names. |
| `steam.ownsApp`, `steam.installDlc`, `steam.uninstallDlc` | `{appId}` | As the Lua functions. |
| `steam.unlockAchievement`, `steam.clearAchievement` | `{name}` | Whether Steam stored the change. |
| `steam.achievementProgress` | `{name, current, max}` | As the Lua function. |
| `steam.stat`, `steam.setStat`, `steam.resetStats` | `{name, kind}`, `{name, value, kind, store}`, `{achievements}` | As the Lua functions. |
| `steam.findLeaderboard`, `steam.uploadScore`, `steam.leaderboardEntries` | `{name, create, sort, display}`, `{board, score, force, details}`, `{board, range, from, to}` | As the Lua functions. |
| `steam.cloudWrite`, `steam.cloudRead`, `steam.cloudDelete` | `{name, bytes}` with the bytes as a buffer, `{name}`, `{name}` | `true`, the bytes as a buffer, a boolean. |
| `steam.openOverlay`, `steam.openOverlayPage`, `steam.openStore`, `steam.inviteToLobby`, `steam.setRichPresence` | `{dialog}`, `{url, modal}`, `{appId, cart}`, `{lobby}`, `{key, value}` | `true`. |
| `steam.setNotificationPosition`, `steam.setFloatingKeyboard` | `{position}`, `{enabled}` | `true`. |
| `steam.queryWorkshop`, `steam.subscribe`, `steam.unsubscribe`, `steam.downloadItem`, `steam.mountWorkshopItem`, `steam.unmountWorkshopItem`, `steam.submitItem` | `{sort, page, text}` and `{id, ...}` | As the Lua functions. |
| `steam.bindAction`, `steam.unbindAction`, `steam.activateActionSet`, `steam.actionOrigins` | `{action, steamAction, analog}`, `{action}`, `{set}`, `{steamAction, set, analog}` | As the Lua functions. |

The engine part sends the events of the table above as `steam.<event>`.

## Tests

The CMake project of `tests/` holds the tests of the engine part, which run it through its process entry `haylen_plugin_steam_process` with the fakes of the services of the plugin contract from the test kit `haylen::test` of the SDK, so they need no Steam client. They check that an app whose `appId` names no Steam app id runs without Steam and that the log names the parameter. The command `plugin test` builds them against the desktop SDK of this machine and the Steamworks SDK of `STEAMWORKS_SDK_DIR` and runs them:

```sh
haylen plugin test path/to/steam
```

## License

MIT, like Haylen. The Steamworks SDK and the Steam API library come under the Steamworks SDK Access Agreement of Valve, which the developer of the app accepts in Steamworks.
