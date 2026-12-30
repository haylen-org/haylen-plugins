# 🌐 Epic Online Services

The plugin of Epic Online Services for [Haylen](https://github.com/haylen-org/haylen) apps brings the free services of Epic for games to the Windows, macOS, Linux, iOS and Android builds of an app, on any store. The user signs in with an Epic account, with an account of the device that needs no login, or with the account of another platform, such as Steam or Apple. The app unlocks achievements, keeps stats and reads leaderboards, the overlay of Epic shows the friends of the user, and the matches of `haylen.net` run through the lobbies and the peer-to-peer network of Epic, whose relays reach every player without an open port.

| Platform | Native part | SDK of Epic Online Services |
| --- | --- | --- |
| Windows | The engine part in `engine/` | `EOSSDK-Win64-Shipping.dll`, which the build step of the plugin places next to the executable. |
| Linux | The engine part in `engine/` | `libEOSSDK-Linux-Shipping.so`, which the build step of the plugin places next to the executable. |
| macOS | The engine part in `engine/` | `libEOSSDK-Mac-Shipping.dylib`, which a build phase of the Xcode project places in the folder `Frameworks` of the app and signs. |
| iOS | The engine part in `engine/` | `EOSSDK.framework`, which a build phase of the Xcode project places in the folder `Frameworks` of the app and signs. |
| Android | The engine part in `engine/` and the Android module in `android/` | The Android library of the SDK with the static C++ runtime, which the module takes from the SDK. |

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path epic-online-services --reference --app my-app
```

The command lists the plugin in the `plugins` section of the `haylen.json` of the app as a reference to its folder in the repository of the Haylen plugins. Without `--reference`, the command copies the plugin into `plugins/epic-online-services/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`.

```json
{
    "plugins": {
        "epic-online-services": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "epic-online-services",
            "parameters": {
                "productName": "My Game",
                "productId": "8e0a1b...",
                "sandboxId": "p-4fd2...",
                "deploymentId": "a6b0c3...",
                "clientId": "xyza7891..."
            }
        }
    }
}
```

The parameters apply to Windows, macOS, Linux, iOS and Android, where the engine part runs, so a build for the web, tvOS or visionOS needs none of them.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `productName` | string | Required | The name of the product, which the SDK reports to Epic. |
| `productVersion` | string | `"1.0.0"` | The version of the app, which the SDK reports to Epic with the name. Give it the `version` of `haylen.json`, with up to 64 plain characters. |
| `productId` | string | Required | The id of the product in the Developer Portal of Epic. |
| `sandboxId` | string | Required | The id of the sandbox that the build runs in, such as the sandbox of development or the live one. |
| `deploymentId` | string | Required | The id of the deployment of that sandbox. |
| `clientId` | string | Required | The id of the client of the product that the app signs in as. |
| `clientSecret` | secret string | `"$ENV{EOS_CLIENT_SECRET}"` | The secret of that client, from the environment variable of the build that the app names, or `EOS_CLIENT_SECRET`. |

The secret of the client is a secret parameter, so it comes only from an environment variable, never stands in `haylen.json` and never reaches the repository of the app. Set the variable `EOS_CLIENT_SECRET` on the machine that builds the app, the machine of each developer and the machines of continuous integration alike, and a build without it stops with a sentence that names the variable. Two games on one machine have two secrets, so each one names a variable of its own:

```json
"clientSecret": "$ENV{MY_GAME_EOS_CLIENT_SECRET}"
```

The ids are no secrets and stay in `haylen.json` as they are.

```sh
export EOS_CLIENT_SECRET=Fr0mTh3P0rtal...
haylen app run my-app --target macos
```

The client of a game ships inside the game, so the build compiles its id and secret into the program of the app, and they never reach the package of the app, its Lua or `haylen project inspect`. They are no secret from the players: whoever holds the app can read them, and the policy of the client in the Developer Portal decides what they allow. Give the app a client with the policy `Peer2Peer`, which lets a player host a lobby and the matches of `haylen.net`, or with the policy `GameClient` for an app that hosts neither, and never one of a trusted server.

## Setup

- **What is checked.** The engine part builds without warnings with the SDK 1.20.1.3 on Windows, Linux, macOS, iOS and Android. A built app on Linux and Android, and the player on Windows and macOS, start the SDK. With made-up values of the product, the apps on Linux and Android and the player on Windows log the answer of Epic that it does not know the client. On macOS the sample ran with a product of the Developer Portal whose client has the policy `Peer2Peer`: an Epic account and an account of the device signed in, the achievements answered, and a lobby opened, took a peer and closed. The apps of Windows, macOS and iPhones build, and nobody has started them yet. Two players on one Mac, one with an Epic account and one with an account of the device, played a match: one found the lobby of the other by its data, each received 200 messages of the other in order, and the one who stayed heard the other leave. Nobody has seen the overlay, a stat, a leaderboard or a match between two networks yet. Play one between two networks before you ship.
- **The SDK of Epic Online Services.** Epic hands the SDK only to the developers that sign in to its Developer Portal, so no repository holds it. Epic ships three archives, one for the desktops, one for Android and one for iOS, each with a folder `SDK` that holds `Bin` and, besides the one of iOS, `Include`. Download the ones that the app ships on from [the Developer Portal of Epic](https://dev.epicgames.com/portal) in one version, unpack them and set the environment variable `EOS_SDK_DIR` to the folder `SDK` of the platform that the build is for. Every build of the app reads the SDK from that variable, the machine of each developer and the machines of continuous integration alike, and a build without it stops with a sentence that names the variable and the Developer Portal. The path never goes into `haylen.json`, since it belongs to the machine.
- **The library of the SDK.** The engine part compiles against the headers of the SDK and loads the library of the SDK when the app starts. The build step `epicOnlineServicesFiles` of the plugin copies the library next to the executable of a Windows or Linux app and next to the engine part that the desktop player loads, on macOS and iOS a build phase of the Xcode project copies it into the folder `Frameworks` of the app and signs it with the identity of the app, and on Android the module of the plugin brings the Android library of the SDK. An app whose folder lacks the library still runs, and `epicOnlineServices.statusAsync` answers why the service is not there.
- **The settings of the product.** The engine part reads the parameters through the service `haylen.core.PluginParameters` of the engine as the process starts, before any package opens, on every platform, and hands them to `EOS_Initialize` and `EOS_Platform_Create` of the SDK, as the SDK takes them. It starts the SDK then on the desktops and iOS, and with the first engine after the Android module handed the SDK the first activity of the app on Android. A parameter without a value, such as an empty text in `haylen.json`, leaves the app without the service, and the log and `epicOnlineServices.statusAsync` name the parameter and where its value comes from.
- **The sign-in on Android.** The Android library of the SDK declares the activity that receives the end of the sign-in through the account portal, whose link scheme is `eos.` followed by the client ID in lowercase letters. The preparation step `epicOnlineServicesLoginScheme` of the plugin writes that scheme into the Android project from the parameter `clientId` in every preparation, so each app with its own client opens its own sign-in. The SDK of Epic for Android calls Java APIs that older Android versions lack, so the plugin turns on the desugaring of the core library of Java in the app module through the contribution `android.coreLibraryDesugaring`.
- **The overlay.** The engine part starts the SDK before the window of the app opens, so the overlay hooks the graphics of the app. The overlay of Epic draws into the frames that the app presents, so while it shows, the plugin asks for every frame, also in an app whose `window.redraw` is `onChange`.
- **Phones and tablets.** The plugin tells the SDK when the app goes to the background and comes back, and when the network comes and goes, as the SDK asks of the apps of phones and tablets.

## Lua API

```lua
local net = require('haylen.net')
local epicOnlineServices = require('epic-online-services')

local account, message = epicOnlineServices.signInAsync({method = 'persistent'}):await()
if not account then
    account = epicOnlineServices.signInAsync({method = 'accountPortal'}):await()
end
print('Hello, ' .. account.name .. '.')
epicOnlineServices.unlockAchievementAsync('first-win')
epicOnlineServices.ingestStatAsync('wins', 1)

epicOnlineServices.on('lobbyJoinRequested', function(event)
    scene.lobby = net.joinLobby(epicOnlineServices.matchmaker, event.lobby)
end, {owner = scene})
```

Every function that ends in `Async` returns a promise and takes a last table of options with `owner`, `cancel` and `timeout`, besides the options that it names. An unknown key raises `Unknown option "<key>".`. A promise rejects with the code `unsupported` and the reason while the SDK did not start, except the one of `epicOnlineServices.statusAsync`, which tells the reason, and with the code `denied` before a sign-in. On a platform without the engine part, the web, tvOS and visionOS, `epicOnlineServices.supported()` is `false` and every call rejects with the code `noHandler`.

### State

| Function | Answer |
| --- | --- |
| `epicOnlineServices.supported()` | Whether the platform runs the engine part of the plugin. |
| `epicOnlineServices.statusAsync(options)` | `{running, reason, signedIn, account, name, epicAccount}`: whether the SDK started and why it did not, and the product user that signed in, with its id, its name and whether an Epic account signed it in. |
| `epicOnlineServices.transport`, `epicOnlineServices.matchmaker`, `epicOnlineServices.authenticator` | The names of the services of the plugin that `haylen.net` takes, `epic-online-services.Network`, `epic-online-services.Lobbies` and `epic-online-services.Account`. |

### Sign-in

The function `epicOnlineServices.signInAsync(options)` signs the user in through `net.signInAsync` with the authenticator `epic-online-services.Account` and answers the account of `haylen.net`, `{id, name, ticket}`: the id of the product user, the name that the services show and the ID token of the product user, a signed JSON Web Token that the server of the app checks with the public keys of Epic. The option `method` names how the user signs in:

| Method | Options | What it does |
| --- | --- | --- |
| `accountPortal` | None | The default. Shows the page of Epic where the person signs in with an Epic account, in a browser on the desktops, in a web session over the app on iOS and in a custom tab of the browser over the app on Android. |
| `persistent` | None | Signs in again with the login that the SDK kept from an earlier sign-in through the account portal, without showing anything, and fails when there is none. |
| `exchangeCode` | `token` | Signs in with the exchange code that the Epic Games launcher hands the app in the argument `-AUTH_PASSWORD`, which `haylen.launchArguments` holds. |
| `developer` | `host`, `credential` | Signs in through the Developer Authentication Tool of the SDK, such as `host = 'localhost:6547'`, with the name of a credential of the tool. |
| `deviceId` | `displayName` | Signs in with an account of the device that needs no login and that the device keeps, with the name that the services show. |
| `external` | `type`, `token`, `displayName` | Signs in with the token of another platform, whose `type` is `steamSessionTicket`, `appleIdToken`, `googleIdToken`, `openIdAccessToken`, `discordAccessToken` or `itchioJwt`. |

The sign-in of the product user renews itself before it runs out after an Epic account or an account of the device signed it in. After any other method, the plugin sends the event `signInExpiring`, and the app signs in again with a fresh token. A person that signs in to the product for the first time gets a product user at once.

| Function | Answer |
| --- | --- |
| `epicOnlineServices.signInAsync(options)` | The account, as above. It also takes `owner` and `cancel`. |
| `epicOnlineServices.signOut()` | Ends the login of the product user and of the Epic account. |
| `epicOnlineServices.forgetSignInAsync(options)` | `true`, once the SDK forgot the login that `persistent` signs in with, so the next sign-in shows the account portal. |

### Achievements, stats and leaderboards

The Developer Portal of Epic defines the achievements, the stats and the leaderboards of the product, and the ids of the calls are the ids that it gives them.

| Function | Answer |
| --- | --- |
| `epicOnlineServices.achievementsAsync(options)` | A list of `{id, title, description, lockedTitle, lockedDescription, hidden, progress, unlocked, unlockTime}`, every achievement of the product with the progress of the user, whose `unlockTime` is the time in seconds since 1970, or `nil` while it is locked. |
| `epicOnlineServices.unlockAchievementAsync(id, options)` | `true`, once the service unlocked the achievement. |
| `epicOnlineServices.ingestStatAsync(name, amount, options)` | `true`, once the service took the integer `amount`, which it aggregates as the Developer Portal of Epic defines the stat, such as a sum or the largest value. |
| `epicOnlineServices.statsAsync(names, options)` | A table of each name of the list `names` and its value. |
| `epicOnlineServices.leaderboardAsync(id, options)` | A list of `{rank, score, user, name}`, the entries of the leaderboard. |

### Overlay and friends

| Function | Answer |
| --- | --- |
| `epicOnlineServices.showFriendsAsync(options)` | `true`, once the overlay shows the friends of the Epic account. It rejects with the code `denied` after a sign-in without an Epic account. |

### Events

The function `epicOnlineServices.on(event, listener, {owner})` listens to an event of the plugin and returns the `Connection`, which ends with its owner.

| Event | Table |
| --- | --- |
| `overlayChanged` | `{visible, exclusiveInput}`, when the overlay shows or hides, and whether it takes the input. |
| `lobbyJoinRequested` | `{lobby}`, when the person accepts an invitation into a lobby or joins a friend in the overlay. An event that started the app waits for it. |
| `achievementUnlocked` | `{id, time}`, when the service unlocked an achievement of the user. |
| `signInExpiring` | `{}`, when the sign-in with the token of another platform runs out soon, so the app signs in again. |
| `signedOut` | `{}`, when the service ended the login of the user. |

### Matches

The plugin adds three services of `haylen.net` to every engine, which the match layer of Haylen takes by their names once the user signed in:

| Name | Service | What it does |
| --- | --- | --- |
| `epic-online-services.Lobbies` | Matchmaker | Hosts, joins and finds the lobbies of Epic in a bucket of their own. `maxMembers`, up to 64, and `visibility` of a hosted lobby become its size and who finds it: `'public'` lobbies are found by searches, `'friends'` lobbies are joined through the presence of their members and `'private'` lobbies only through invitations. Its data is a table of texts, numbers and booleans, which searches filter by. A lobby has no code, so a player joins one by its id, from a search, an invitation or the event `lobbyJoinRequested`. The members are named by the ids of their product users, with the names that they signed in with, which reach the other members a moment after they join. The call `net.joinOrHostLobby` tries the lobbies that a search finds one after the other and hosts one when none has room. Players of another `appVersion` never meet. A search shows no `'private'` lobby, so a player whom its owner locked out is seen inside for a moment before it leaves. |
| `epic-online-services.Network` | Transport | Opens a peer among the members of a lobby that the user entered, with the option `lobby`. A `'member'` reaches every member, a `'server'` every member and a `'client'` the owner of the lobby. Each player is a number that every peer derives from the id of its member. Packets travel through the peer-to-peer network of Epic and its relays, so no player opens a port or shows an address. The reliable channels carry up to 256 KiB a message, in order, and the unreliable channel up to 1170 bytes, one packet each. One match runs at a time. |
| `epic-online-services.Account` | Authenticator | Signs the user in, as `epicOnlineServices.signInAsync` does with its options in `parameters`. Signing out ends the logins. A sign-in that fails has the code `cancelled` when the person closed the page of Epic, `offline` when the services cannot be reached, `refused` for an account that may not sign in, `sessionExpired` when the kept login ran out, so the app shows the account portal, and `failed` for anything else. |

```lua
local net = require('haylen.net')
local epicOnlineServices = require('epic-online-services')

local scene = {}

function scene:enter()
    self.lobby = net.hostLobby(epicOnlineServices.matchmaker, {maxMembers = 4, visibility = 'friends', data = {mode = 'race'}})
end

function scene:update()
    for _, event in ipairs(self.lobby:receive()) do
        if event.kind == 'entered' then
            self.peer = net.newPeer(epicOnlineServices.transport, 'member', {lobby = self.lobby.id})
        end
    end
end

return scene
```

## Errors

| Code | When |
| --- | --- |
| `unsupported` | The SDK did not start, with the reason in the message: the library of the SDK is not with the app, a parameter of the plugin has no value or names no product of Epic, or on Android no activity of the app was created yet. |
| `denied` | The call needs a user that signed in, an Epic account or the owner of the lobby. |
| `invalid` | A value of the call is of the wrong kind, a method or a token type of the sign-in is unknown, or an option that the sign-in needs is missing. |
| `failed` | The service did not do what the call asked, with the result of the SDK in the message, such as an achievement that the Developer Portal does not define or a service that is offline. |

## What each platform does

| Platform | What it does |
| --- | --- |
| Windows, Linux and macOS | Everything above. A Linux app builds on a machine of its own processor, and one for ARM computers takes the library of the SDK for them, `libEOSSDK-LinuxArm64-Shipping.so`. |
| iOS | Everything above. The account portal shows its page in a web session of the system over the app. Epic ships no SDK for the iOS simulator, so an app runs there without the service and `epicOnlineServices.statusAsync` says so. |
| Android | Everything above. The account portal shows its page in a custom tab of the browser over the app, whose link `eos.<client id>` opens the app again. The SDK starts with the first app of the process that an activity shows, since it takes that activity first, so an app that a car or a background task starts without an activity answers `unsupported` until an activity of it was created. |
| Web, tvOS and visionOS | Nothing, since Epic ships no SDK for them. `epicOnlineServices.supported()` is `false`. |

## Limits

- Epic publishes no SDK for automated tests, so the plugin is checked against a product of the Developer Portal with its sandbox of development, through the Developer Authentication Tool and the account of the device on each platform.
- The overlay draws into the swapchain of the graphics API of the app. A graphics API that the overlay of Epic does not hook on a system shows no overlay there.
- The packets of the peer-to-peer network reach the user without naming the match that they belong to, so one peer of `epic-online-services.Network` runs at a time.

## Native API

| Method | Params | Answer |
| --- | --- | --- |
| `epic-online-services.status`, `epic-online-services.forgetSignIn`, `epic-online-services.achievements`, `epic-online-services.showFriends` | `{}` | As the Lua functions of the same names. |
| `epic-online-services.unlockAchievement` | `{id}` | `true`. |
| `epic-online-services.ingestStat` | `{name, amount}` | `true`. |
| `epic-online-services.stats` | `{names}` | As the Lua function. |
| `epic-online-services.leaderboard` | `{id}` | As the Lua function. |

The engine part sends the events of the table above as `epic-online-services.<event>`.

## Tests

The CMake project of `tests/` holds the tests of the engine part, which run it through its process entry `haylen_plugin_epic_online_services_process` with the fakes of the services of the plugin contract from the test kit `haylen::test` of the SDK, so they need no product of Epic. They check that an app whose parameters lack a setting runs without the service and that the log names the parameter, and the environment variable for the secret of the client. The command `plugin test` builds them against the desktop SDK of this machine and the SDK of Epic Online Services of `EOS_SDK_DIR` and runs them:

```sh
haylen plugin test path/to/epic-online-services
```

## License

MIT, like Haylen. The SDK of Epic Online Services comes under the license agreement of the services of Epic, which the developer of the app accepts in the Developer Portal of Epic.
