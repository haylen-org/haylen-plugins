# 🚗 Car Display

The Car Display plugin for [Haylen](https://github.com/haylen-org/haylen) apps shows the app on the display of a car: CarPlay on iPhones, Android Auto on Android phones and Android Automotive OS in cars that run Android themselves. The app describes its screens once as Lua tables, such as a list, a grid, tabs, an information card, a map with its buttons, a search, places on a map, an alert or the now playing screen, and each platform shows them with the templates of its system, which every car draws in its own style and which the rules of each system keep safe to use while driving. The map of a navigation app is a display of the engine, which the app draws its own map into. The module also tells whether a car shows the app, whether the car drives and what the car limits. Its Lua API is the same on every platform.

| Platform | Native part | Car display |
| --- | --- | --- |
| iOS and iPadOS | `apple/` | CarPlay, through the templates of the CarPlay framework, with the map, the Dashboard and the instrument cluster of a navigation app as displays of the engine. |
| Android | The library module in `android/` | Android Auto on the phone and Android Automotive OS in the car, through the Car App Library of AndroidX, with the surfaces of the map templates and of the instrument cluster as displays of the engine. |
| Mac Catalyst, tvOS, visionOS, macOS, Web, Windows, Linux | None | None. The module loads, `carDisplay.supported()` is `false`, the connection stays `none` and the calls that change the car fail at once with the code `unsupported`, so one app runs everywhere. |

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path car-display --reference --app my-app
```

The command lists the plugin in the `plugins` section of the `haylen.json` of the app as a reference to its folder in the repository of the Haylen plugins. Without `--reference`, the command copies the plugin into `plugins/car-display/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`.

## Parameters

Each system knows a car app by its category, such as a navigation app or a parking app, which decides the templates that it shows. The app names its category on each platform with the identifier of that platform, and a platform whose category the app does not name shows nothing in the car.

| Parameter | Platforms | Default | Meaning |
| --- | --- | --- | --- |
| `carPlayEntitlement` | iOS | None | The CarPlay entitlement that Apple granted the app, which names its category, such as `com.apple.developer.carplay-maps`. |
| `navigationScenes` | iOS | `false` | Whether a navigation app shows its map in the Dashboard and in the instrument cluster of CarPlay too. |
| `androidCategory` | Android | None | The category of the car app service, such as `androidx.car.app.category.NAVIGATION`. |
| `androidCluster` | Android | `false` | Whether a navigation app shows its map in the instrument cluster of the cars that show maps there too. |
| `androidAutomotive` | Android | `false` | Whether the launcher of a car with Android Automotive OS opens the templates of the app, which a build profile of the format `automotive` sets. |
| `minCarApiLevel` | Android | `7` | The oldest car API level that the app takes, 7 or later, since the map with content needs it. |

| Category | CarPlay entitlement | Android category |
| --- | --- | --- |
| `audio` | `com.apple.developer.carplay-audio` | None, since Android Auto shows the media apps of Media3, such as the one of the Audio Player plugin. |
| `video` | `com.apple.developer.carplay-video` | None. |
| `communication` | `com.apple.developer.carplay-communication` | None, since Android Auto reads and answers messages through the notifications of the app. |
| `navigation` | `com.apple.developer.carplay-maps` | `androidx.car.app.category.NAVIGATION` |
| `pointsOfInterest` | None | `androidx.car.app.category.POI` |
| `iot` | None | `androidx.car.app.category.IOT` |
| `weather` | None | `androidx.car.app.category.WEATHER` |
| `charging`, `fueling`, `parking` | `com.apple.developer.carplay-charging`, `-fueling`, `-parking` | None, since Android serves them through `androidx.car.app.category.POI`. |
| `quickOrdering`, `drivingTask` | `com.apple.developer.carplay-quick-ordering`, `-driving-task` | None. |
| `publicSafety`, `voiceConversation` | `com.apple.developer.carplay-public-safety`, `-voice-based-conversation` | None. |

```json
{
    "platforms": {
        "android": {"minimumSystemVersion": "29"}
    },
    "plugins": {
        "car-display": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "car-display",
            "parameters": {
                "carPlayEntitlement": "com.apple.developer.carplay-maps",
                "navigationScenes": true,
                "androidCategory": "androidx.car.app.category.NAVIGATION"
            }
        }
    }
}
```

## Setup

- **CarPlay.** Apple grants the CarPlay entitlement of a category on request, for one app and one team, and a build signed without it shows nothing in the car. The plugin links `CarPlay.framework` and `MapKit.framework`, adds the entitlement that `carPlayEntitlement` names, declares the scene of the car display, `CarDisplaySceneDelegate`, and with `navigationScenes` the scenes of the Dashboard and the instrument cluster with the keys `CPSupportsDashboardNavigationScene` and `CPSupportsInstrumentClusterNavigationScene` of the scene manifest. The Simulator app shows CarPlay through its menu `I/O`, `External Displays`, `CarPlay`.
- **Android.** The plugin runs from Android 10, so the app sets `minimumSystemVersion` of `platforms.android` to `29` or later. Only an app that gives `androidCategory` declares a car app: the plugin then adds to the manifest of the app the car app service `com.haylen.plugins.cardisplay.CarDisplayService` with that category, the meta-data `androidx.car.app.minCarApiLevel` and the `CarAppActivity` of the Car App Library that shows the car display on Android Automotive OS, and declares the use `template` of Android Auto through the contribution `android.automotiveUses`, all under the condition `{"parameter": "androidCategory"}`. A build for the cars themselves is a build profile of the format `automotive` that sets `androidAutomotive`, which puts the `CarAppActivity` into the launcher of the car, while the package for phones leaves it out, since the launcher of a phone would list the app twice. An `automotive` build without `androidAutomotive` stops with a sentence that says so. The service is exported, since the car host binds to it, and checks the host in code. With `androidCluster` the intent filter of the service holds the category `androidx.car.app.category.FEATURE_CLUSTER` too, under the condition `{"all": [{"parameter": "androidCategory"}, {"parameter": "androidCluster", "equals": true}]}`, so the cars that show maps in their instrument cluster open a session of the map there. Through the contribution `android.permissions` the plugin gives the permission `androidx.car.app.ACCESS_SURFACE` to the categories that draw a map, `NAVIGATION_TEMPLATES` to a navigation app and `MAP_TEMPLATES` to the apps of points of interest and of weather, which Android grants at install, so an app declares only what its category uses. The manifest of the module declares the optional library `android.car` of Android Automotive OS. The Desktop Head Unit of the Android SDK shows Android Auto, and the emulator images of Android Automotive OS show the app in a car. Google Play reviews car apps by their category before it publishes them to cars.

```json
{
    "profiles": {
        "automotive": {"formats": ["automotive"], "parameters": {"car-display": {"androidAutomotive": true}}}
    }
}
```

- **One car description on Android.** Android Auto reads one car description for each app, which the Android backend writes from the uses that every plugin of the app declares, so a media app that shows its library through the Audio Player plugin also shows templates of this plugin, such as a navigation category beside its media.
- **Games.** Android Auto from Android 15 and Android Automotive OS take games as apps that run while parked, which the system stops when the car drives. A game reads `carDisplay.drivingState()` and the event `drivingStateChanged`, which Android Automotive OS reports.

## Templates

A template is a table with its `id`, a text that names it in every event and update, its `type` and the fields of that type. The module checks every template and the category of the app before it reaches the car, and raises the sentence of the first mistake at the call. Images are the bytes of PNG files, such as `assets.bytes('icons/pin.png')`, drawn at the scale of the car display, which `carDisplay.limits().scale` tells on CarPlay.

| Type | Fields | CarPlay | Android |
| --- | --- | --- | --- |
| `list` | `title`, `sections` (each `{header, items}`), `emptyText`, `actions` | `CPListTemplate` | `ListTemplate` |
| `grid` | `title`, `items` (each with an `image`), `actions` | `CPGridTemplate` | `GridTemplate` |
| `tabs` | `tabs` (lists, grids or information, each with `tabTitle` and `tabImage`), `selected` | `CPTabBarTemplate` | `TabTemplate` |
| `information` | `title`, `rows` (each `{title, detail}`), `layout` (`leading` or `twoColumns`), `actions` | `CPInformationTemplate` | `PaneTemplate` |
| `pointsOfInterest` | `title`, `places` (each `{id, title, subtitle, summary, detail, latitude, longitude, image, actions}`) | `CPPointOfInterestTemplate` on the map of the system | `MapWithContentTemplate` on the map of the app |
| `map` | `actions`, `mapButtons` (each with an `image`), `panning`, `content` (a list, grid or information) | `CPMapTemplate` over the map of the app, without content | `MapWithContentTemplate` with content, `NavigationTemplate` without |
| `search` | `hint`, `items` | `CPSearchTemplate` | `SearchTemplate` |
| `voiceControl` | `states` (each `{id, titles, image, background, repeats, actions}`), `state`, `actions` | `CPVoiceControlTemplate` | None |
| `alert` | `titles` (from the longest to the shortest), `actions` | `CPAlertTemplate` | `MessageTemplate` |
| `actionSheet` | `title`, `message`, `actions` | `CPActionSheetTemplate` | `ListTemplate` of the actions |
| `nowPlaying` | `upNext`, `albumArtist` | `CPNowPlayingTemplate`, with what plays from the info center of MediaPlayer, such as the Audio Player plugin fills | None |

An item is `{id, text, detail, image, accessory, progress, playing}`, where `accessory` is `none` or `disclosure` and `progress` a number from 0 to 1. An action is `{id, title, image, style}`, where `style` is `default`, `confirm`, `cancel` or `destructive`.

The voice control template shows the state that `state` names, at most 5 states, which `updateAsync` switches. From iOS 26.4 each state shows the buttons of its `actions`, each `{id, image, title, enabled}` with an image, as many as `CPVoiceControlState.maximumActionButtonCount` allows, and the bar of the template shows its own `actions`, at most 4, the first two at its leading edge. From iOS 27 a state shows its `background` image behind it. On older systems a template with these fields answers `unsupported`. A tap on a button sends the event `action`. The function `updateAsync` changes the actions and the state in place, and a template whose states differ shows again.

| Category | CarPlay | Android |
| --- | --- | --- |
| `audio`, `video` | `nowPlaying`, `search`, `tabs`, `list`, `grid`, `voiceControl`, `actionSheet`, `alert` | None |
| `communication` | `information`, `nowPlaying`, `tabs`, `list`, `grid`, `voiceControl`, `actionSheet`, `alert` | None |
| `navigation` | `map`, `information`, `search`, `tabs`, `list`, `grid`, `voiceControl`, `actionSheet`, `alert` | `map`, `information`, `search`, `tabs`, `list`, `grid`, `actionSheet`, `alert` |
| `pointsOfInterest` | None | `map`, `pointsOfInterest`, `information`, `search`, `tabs`, `list`, `grid`, `actionSheet`, `alert` |
| `iot` | None | `information`, `search`, `tabs`, `list`, `grid`, `actionSheet`, `alert` |
| `weather` | None | `map`, `information`, `search`, `tabs`, `list`, `grid`, `actionSheet`, `alert` |
| `charging`, `fueling`, `parking`, `quickOrdering`, `drivingTask`, `voiceConversation` | `information`, `pointsOfInterest`, `tabs`, `list`, `grid`, `voiceControl`, `actionSheet`, `alert` | None |
| `publicSafety` | `information`, `nowPlaying`, `pointsOfInterest`, `search`, `tabs`, `list`, `grid`, `voiceControl`, `actionSheet`, `alert` | None |

The car shows at most 5 templates at once, the root included, or 3 for `fueling`, `voiceConversation`, `quickOrdering` and `drivingTask`, the last two of which show 2 before iOS 26.4. Tabs show only as the root, since CarPlay adds them to no other templates, and they hold 2 to 4 tabs on Android. The map of CarPlay shows only buttons over the map, so its list or information is a template pushed over it. On Android a map without `content` is the navigation template of a navigation app, which needs at least one action.

## The map

The map of a navigation app is a display of the engine, which the app opens an output on and draws its map into, as [displays from plugins](https://github.com/haylen-org/haylen/blob/main/docs/platform/displays.md#displays-from-plugins) describes. The displays are `carDisplay.displays.carplay`, the map template of CarPlay, `carDisplay.displays.dashboard`, the Dashboard of CarPlay with `navigationScenes`, `carDisplay.displays.cluster`, the instrument cluster of CarPlay with `navigationScenes` and of Android with `androidCluster`, and `carDisplay.displays.android`, the surface of the map templates of Android. The instrument cluster of Android shows the map alone and takes no input, as the quality guidelines of Android for Cars ask, and the car may show it while no session of the car display runs. The work area of the output is the part of the map that the panels and buttons of the car leave free, its appearance follows the day and night of the car, and the pans of the map reach the input of the engine as the scroll of that display. The zoom of the instrument cluster and of the Android map reaches the app as the event `zoom`. The system draws every control over the map, so the app hands their images in the templates.

```lua
local carDisplay = require('car-display')
local display = require('haylen.display')
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')

local Map = {camera = graphics2d.newCamera()}

events.on('displayConnected', function(info)
    if info.display == carDisplay.displays.carplay or info.display == carDisplay.displays.android then
        Map.output = display.open(info.display)
    end
end)

function Map.render()
    local output = Map.output
    if not (output and output.shown) then
        return
    end
    Map.camera.x, Map.camera.y = output.width / 2, output.height / 2
    graphics2d.beginTarget(output.target, Map.camera, {clear = output.appearance == 'dark' and '#FF141B3A' or '#FFE9DFC7'})
    local area = output.workArea
    graphics2d.drawCircle((area.x + area.width / 2) * output.pixelDensity, (area.y + area.height / 2) * output.pixelDensity, 12 * output.pixelDensity, '#FFFFC93C')
end
```

## Lua API

```lua
local carDisplay = require('car-display')
local haylen = require('haylen')
local scene = require('haylen.scene')

local Parking = {}

function Parking:enter()
    haylen.spawn(function()
        carDisplay.setRootAsync({
            id = 'home',
            type = 'list',
            title = 'Parking',
            sections = {{items = {
                {id = 'near', text = 'Near me', accessory = 'disclosure'},
                {id = 'saved', text = 'Saved places', accessory = 'disclosure'},
            }}},
        }, {owner = self}):await()
    end, {owner = self})

    carDisplay.on('selected', function(event)
        if event.item == 'near' then
            carDisplay.pushAsync({id = 'garage', type = 'information', title = 'Central garage', rows = {{title = 'Open', detail = 'Until 22:00'}}, actions = {{id = 'reserve', title = 'Reserve', style = 'confirm'}}}, {owner = self})
        end
    end, {owner = self})
end

scene.push(Parking)
```

| Function | Returns | Meaning |
| --- | --- | --- |
| `carDisplay.supported()` | Boolean | Whether the native part runs on this platform, which is iOS and Android. |
| `carDisplay.category()` | Text or `nil` | The category of the app on this platform, such as `navigation`. |
| `carDisplay.templates()` | List or `nil` | The types of the templates that the category allows on this platform, such as `list` and `map`, for the app to read. |
| `carDisplay.displays` | Table | The ids of the displays of the map, `carplay`, `dashboard`, `cluster` and `android`. |
| `carDisplay.connection()` | Text | `none`, `projection` while a phone shows the app on the car display, or `native` while the car runs it, as Android Automotive OS does. |
| `carDisplay.drivingState()` | Text | `parked`, `moving`, or `unknown` where the system does not tell, which is CarPlay, Android Auto and every place without a car. |
| `carDisplay.limits()` | Table | `listItems` and `gridItems`, the items that a list and a grid show at most, which Android tells once a car connected, `depth`, the templates that show at once, and on CarPlay `scale`, the scale of its images, with `keyboard` and `lists`, true while a connected car limits the keyboard and the length of lists. |
| `carDisplay.setRootAsync(template, {owner, cancel})` | Promise of `{connection}` | Replaces every template with `template`, which shows at once and every time a car connects again. |
| `carDisplay.pushAsync(template, {owner, cancel})` | Promise of `{connection}` | Shows `template` over the others, within the depth of the category. Tabs show with `setRootAsync` alone. |
| `carDisplay.updateAsync(template, {owner, cancel})` | Promise of `{connection}` | Changes the template of the same id wherever it shows, a tab or the results of a search included. |
| `carDisplay.popAsync({owner, cancel})` | Promise of `{connection}` | Takes the template on top away. |
| `carDisplay.popToRootAsync({owner, cancel})` | Promise of `{connection}` | Takes every template but the root away. |
| `carDisplay.presentAsync(template, {owner, cancel})` | Promise of `{connection}` | Shows an alert, an action sheet or the voice control template over every template. |
| `carDisplay.dismissAsync({owner, cancel})` | Promise of `{connection}` | Takes the template that `presentAsync` shows away. |
| `carDisplay.setDashboardAsync({buttons, clusterText}, {owner, cancel})` | Promise of `{connection}` | Sets the shortcuts of the Dashboard of CarPlay, at most two, each `{id, titles, subtitles, image, link}`, whose `link`, a link that the app declares, opens the app on the car display, and the texts that the instrument cluster shows while no guidance drives. CarPlay shows the map in the Dashboard only while the app offers shortcuts there. |
| `carDisplay.on(event, listener, {owner})` | `Connection` | Calls `listener` with the payload of each event. |

### Events

| Event | Payload |
| --- | --- |
| `connectionChanged` | `{connection}` |
| `drivingStateChanged` | `{drivingState}` |
| `limitsChanged` | `{limits}` |
| `selected` | `{template, item}`, an item of a list, a grid, a search or a place |
| `action` | `{template, action}`, an action, a map button, a shortcut of the Dashboard, or `upNext` and `albumArtist` of the now playing screen |
| `tabSelected` | `{template, tab}` |
| `searchChanged` | `{template, text}`, which the app answers with `updateAsync` and the `items` of the search |
| `searchSubmitted` | `{template, text}` |
| `regionChanged` | `{template, latitude, longitude, latitudeSpan, longitudeSpan}`, the region of the map of the places of CarPlay, which the app answers with the places there |
| `popped` | `{template}`, a template that the person took away with the back button of the car |
| `zoom` | `{display, direction}`, `in` or `out`, from the knob of the instrument cluster or the pinch on the Android map, which adds `scale`, `x` and `y` |

## Errors

A wrong template raises a sentence at the call, such as `The field "text" of the template "home" is a text that is not empty.`, `The CarPlay category "parking" does not allow the template "map". It allows information, pointsOfInterest, tabs, list, grid, voiceControl, actionSheet, alert.` or `Unknown option "<key>".`. On Android, `require('car-display')` raises a sentence when `androidCluster` is true while `androidCategory` names no navigation app, since the instrument cluster shows the map of a navigation app alone. A promise rejects with `{code, message}`:

| Code | When |
| --- | --- |
| `cancelled` | The cancellation of the call came first. |
| `unsupported` | The platform has no car display, or the app names no category for it, the platform has no Dashboard, or the system of the phone is older than a field of the voice control template needs. |
| `invalidParams` | The native part refused a value of the call. |
| `failed` | CarPlay did not take the change, with its reason. The templates of the plugin then stay the ones that the car shows, unless another call changed them meanwhile. |
| `depth` | The car shows the most templates that the category allows. |
| `unknownTemplate` | `updateAsync` names a template that the car does not show. |
| `nothingToShow` | `popAsync`, `popToRootAsync`, `pushAsync` or `dismissAsync` has nothing to act on. |

## Sample

The app in `sample/` references the plugin with `"path": ".."`. It draws its map on every car display it gets, shows a list that opens an example of every template that its category allows and an alert, and logs every event. A pick in the grid goes back to the list with `popAsync`, and the action of a place goes back to the first template with `popToRootAsync`. Its phone screen has buttons that make both calls, read the driving state and the limits of the car, and try a wrong template and one that the category forbids, whose sentences the log shows. The app is a navigation app, and its build profiles give it the other categories:

| Profile | CarPlay | Android |
| --- | --- | --- |
| None | `navigation` | `navigation` |
| `pointsOfInterest` | `parking` | `pointsOfInterest` |
| `iot` | `drivingTask` | `iot` |
| `weather` | `publicSafety` | `weather` |
| `audio` | `audio` | `navigation`, as without a profile |
| `communication` | `communication` | `navigation`, as without a profile |
| `automotive` | `navigation`, as without a profile | `navigation`, in a package for the cars themselves |

```sh
haylen app run sample --target ios-simulator
haylen app run sample --target android
haylen app run sample --target android --profile weather
haylen app run sample --target android --profile automotive
```

The UI tests in `sample/ui-tests/` check the phone side in `CarDisplayTests`, which expects the app without a profile. `CarTemplatesTests` opens the car display on the emulator of Android Automotive OS and checks the map that the app draws and every template of the category, and `CarPlayTests` checks the same on the CarPlay display of an iOS simulator, which the Simulator app attaches with its menu `I/O`, `External Displays`, `CarPlay`. Both follow the category of the profile, and skip without a car.

```sh
haylen app test sample --target ios-simulator --ui-test CarDisplayTests
haylen app test sample --target android --ui-test CarDisplayTests
haylen app test sample --target android --profile weather --ui-test CarTemplatesTests
haylen app test sample --target ios-simulator --profile audio --ui-test CarPlayTests
```

## Native API

| Method | Params | Answer |
| --- | --- | --- |
| `car-display.attach` | `{}` | `{connection, drivingState, limits}` |
| `car-display.setRoot`, `push` | `{template, depth}` | `{connection}` |
| `car-display.update`, `present` | `{template}` | `{connection}` |
| `car-display.pop`, `popToRoot`, `dismiss` | `{}` | `{connection}` |
| `car-display.setDashboard` | `{buttons, clusterText}`, on iOS | `{connection}` |

The images of a template cross the bridge as byte buffers. The events of the native part are the events of the module under the prefix `car-display.`.

## License

MIT, like Haylen.
