# 🌐 Web View

The Web View plugin for [Haylen](https://github.com/haylen-org/haylen) apps shows a web page inside the app with the web view of each system: a page of the web, or HTML, CSS, JavaScript and images of the package, such as a help page, a store page, terms of use or a small tool written for the web. The page shows in a node of a GUI, which follows the layout, the safe area and the rotation of the app, or over the whole screen. The app limits the sites that the view opens, hears when the page loads, fails and changes its address or title, runs scripts in the page, and sends JSON values between the JavaScript of the page and the Lua of the app both ways. Its Lua API is the same on every platform.

| Platform | Native part | Web view |
| --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, visionOS and macOS | `apple/` | `WKWebView` of WebKit. |
| Android | The library module in `android/` | `android.webkit.WebView` with the AndroidX WebKit library, which needs an Android System WebView from Google Play that offers document start scripts and web message listeners. |
| Web | `web/` | An `iframe` of the page, with the files of the package served by a service worker of the site. |
| Windows | The engine part in `engine/` | WebView2, which runs on the WebView2 Runtime of the computer. |
| Linux | The engine part in `engine/` | WebKitGTK 2.40 or newer for GTK 3 on X11. |
| tvOS | None | None, since tvOS has no web view. The module loads, `webview.supported()` is `false` and `webview.clearDataAsync` rejects with the code `unsupported`, so one app runs everywhere. |

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path webview --reference --app my-app
```

The command lists the plugin in the `plugins` section of the `haylen.json` of the app as a reference to its folder in the repository of the Haylen plugins. Without `--reference`, the command copies the plugin into `plugins/webview/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`. The plugin has no parameters.

## Setup

- **Apple platforms.** The plugin links `WebKit.framework`. The pages of the web need no key of the `Info.plist`, since App Transport Security already allows every `https` address, and a page of `http` needs the exception of App Transport Security that the app adds in `platforms.apple.infoPlist`.
- **Android.** The app already holds the permission `INTERNET` of the template. Devices update the Android System WebView through Google Play, and a device with a web view too old for the plugin makes the node fail with a sentence that says to update it.
- **Web.** The Content Security Policy of the site allows frames of its own origin, so the pages of the package show without setup. A page of another site shows only when the app adds its origin to `frame-src` in `platforms.web.policy` of its `haylen.json`, and only when that site lets other sites frame it.

```json
{
    "platforms": {
        "web": {
            "policy": {
                "contentSecurityPolicy": {
                    "frame-src": ["https://example.com"]
                }
            }
        }
    }
}
```

- **Windows.** Windows 11 ships the WebView2 Runtime, and on Windows 10 the person installs the Evergreen WebView2 Runtime from Microsoft where the computer lacks it. Without it, the node fails with a sentence that says so. The build downloads the WebView2 SDK, pinned with its SHA-256, and links its loader into the app.
- **Linux.** The plugin opens WebKitGTK while the app runs, so the build needs no package of it. The computer of the person needs the interface 4.1 or 4.0 of WebKitGTK, which are for GTK 3, such as the package `libwebkit2gtk-4.1-0` of Debian and Ubuntu or `webkit2gtk4.1` of Fedora, and the `.deb` of the app recommends it. The app starts without it, and the web view then fails with the code `unsupported` and a sentence that names what the system lacks. A system with the interface 6.0 alone, which is for GTK 4, fails the same way, since GTK 4 shows no window inside the window of another program. The web view is an X11 window inside the window of the app, so it shows when the app runs on X11 or XWayland, and on Wayland the node fails with a sentence that says so.

## Lua API

```lua
local webview = require('webview')
local ui = require('haylen.ui')

local view = webview.new({file = 'help/index.html', allow = {'https://example.com', 'https://*.example.com'}, owner = self})

view:on('loaded', function(event)
    print('Loaded ' .. event.url)
end, {owner = self})

view:on('message', function(event)
    if event.data.kind == 'buy' then
        view:postMessage({kind = 'bought', item = event.data.item})
    end
end, {owner = self})

self.gui = ui.mount(ui.safeArea{ui.column{
    ui.label{text = 'Help', font = 'title'},
    view:node({grow = 1}),
}}, {owner = self})
```

| Function | Returns | Meaning |
| --- | --- | --- |
| `webview.supported()` | Boolean | Whether a web view shows on this platform, which is every platform but tvOS. |
| `webview.new(options)` | `WebView` | Makes a web view with its page, which shows once `view:node` or `view:show` gives it a place. |
| `webview.clearDataAsync(options)` | Promise of `true` | Clears the cookies, the cache and the storage of the pages of every web view of the app. The options `cookies`, `cache` and `storage` are `true` by default, and `false` keeps what they name. The options `owner`, `cancel` and `timeout` are those of every call. |

The options of `webview.new` are these:

| Option | Default | Meaning |
| --- | --- | --- |
| `url` | None | An absolute address of the page, such as `https://example.com/help`. |
| `file` | None | The path of an HTML file of the package, such as `help/index.html`, relative to `content/` like every asset. |
| `html` | None | The text of a page, whose relative links and files resolve from the folder that `base` names. |
| `base` | The root of the package | The folder of the package that a page of `html` takes its files from. |
| `root` | The folder of `file`, or `base` | The folder of the package that the pages of the view read files from. A page reads no file outside it, so a page of `help/` never reads the rest of the package. The empty text `''` opens the whole package. |
| `allow` | Every address | The origins that the view opens, each `scheme://host` with an optional `:port`, and `*.` in front of the host for its subdomains. The pages of the package always open. |
| `external` | `browser` | What happens to an address outside `allow`: `browser` opens it in the browser of the system and `block` keeps it closed. Either way the view stays on its page and emits `urlBlocked`. |
| `transparent` | `false` | Whether the view draws no background of its own, so the app shows behind a page whose background is transparent. |
| `backButton` | `true` | Whether the back button of the system goes back in the page while the page can go back, before the app hears it. |
| `owner` | The default owner | The owner whose end ends the listeners, the back button and the GUI of `view:show`. |

A view without `url`, `file` and `html` opens `about:blank`, and a view takes one of the three.

### WebView

| Method | Meaning |
| --- | --- |
| `view:node(properties)` | The `nativeView` node that shows the page where it lies in a GUI, with the properties of a node, such as `grow`, `width`, `height` and `margin`. The node takes the focus by default, so gamepads and TV remotes reach the page, and `focusable = false` keeps the focus out of it. A view shows in one node at a time. |
| `view:show(placement, options)` | Shows the view in a GUI of its own over the GUIs of the app: over the whole screen for `'screen'`, inside the safe area for `'safeArea'`, or in the rectangle `{left, top, width, height}` in units of the UI. The option `layer` is the layer of that GUI, 100 for a view that does not show yet, and a view that shows keeps its layer without the option. A view that shows already moves with its page to the new place, while one that moves between the safe area and the screen or a rectangle, or to another layer, opens its page again. A page over the whole screen or the safe area takes the focus once it shows, so a gamepad or a TV remote reaches the page and never the buttons under it, and gives the focus back to what had it when the view hides, closes or moves into a rectangle. A view in a rectangle leaves the focus where it is. |
| `view:hide()` | Hides the view of `view:show`, which keeps its page until `view:show` shows it again. A view in a node of the app hides with the property `visible` of its node. |
| `view:close()` | Closes the GUI of `view:show` with its page. A view in a node of the app ends with its node. |
| `view:load(options)` | Opens another page, with one of `url`, `file` and `html` and the `base` of `webview.new`. |
| `view:goBack()`, `view:goForward()` | Moves in the history of the view. |
| `view:reload()`, `view:stopLoading()` | Loads the page again, or stops the load. |
| `view:postMessage(value)` | Sends a JSON value to the page, which hears it as the event `message` of `window.haylen`. A view that shows no page yet raises `The web view shows no page yet. Send messages once its event "loaded" arrives.`. |
| `view:evaluateAsync(script, options)` | Runs the script in the page as the body of a function and resolves with the value of its `return`, as JSON turns it into Lua. The options are `owner`, `cancel` and `timeout`. |
| `view:on(event, listener, options)` | Calls `listener(event)` for every event of the name until the `owner` of the options ends, and returns its `Connection`. |

| Property | Type | Meaning |
| --- | --- | --- |
| `url` | string | The address that the view shows. |
| `title` | string | The title of the page. |
| `loading` | boolean | Whether a page loads. |
| `canGoBack`, `canGoForward` | boolean | Whether the history goes back or forward. |
| `attached` | boolean | Whether the view shows a page, from its first event until its node leaves its GUI. |

The properties are read-only.

### Events

| Event | Payload | When |
| --- | --- | --- |
| `loadStarted` | `{url}` | A page of the main frame started to load. |
| `loaded` | `{url}` | The page loaded. |
| `loadFailed` | `{url, code, message}` | The page did not load, with the code `loadFailed`, `invalidAddress`, or `cancelled` once `view:stopLoading` or another page ended its load. |
| `urlChanged` | `{url}` | The address changed, by a load, a link or a script of the page. |
| `titleChanged` | `{title}` | The title of the page changed. |
| `urlBlocked` | `{url, opened}` | The page tried to open an address outside `allow`, in its frame or in a new window. The field `opened` tells whether the browser of the system opened it. |
| `message` | `{data, url}` | The page sent a value with `window.haylen.postMessage`, with the address of the page. |
| `failed` | `{code, message}` | The view could not show, such as with the code `unsupported` on a platform without the web view it needs. |

## The page

Every page of the view that `allow` admits, and every page of the package, holds the object `window.haylen` before its own scripts run, so a page talks with the app without a script of its own:

```js
window.haylen.addEventListener('message', (event) => {
    document.getElementById('status').textContent = event.data.text;
});

window.haylen.postMessage({ kind: 'buy', item: 'coins' });
```

| Member | Meaning |
| --- | --- |
| `window.haylen.postMessage(value)` | Sends a JSON value to the app, which hears it as the event `message` of the view. |
| `message` | The event that the page hears for every value of `view:postMessage`, with the value in `event.data`. |

The app takes the values only from the main frame of a page that `allow` admits, so an `iframe` of another site inside the page never reaches the app, except on Linux, as the table of the platforms says.

## Errors

A wrong option raises a sentence at the call, such as `The option "url" is an absolute address, such as "https://example.com", not help.html.` or `Unknown option "<key>".`. A promise rejects with `{code, message}`:

| Code | When |
| --- | --- |
| `cancelled` | The cancellation of the call came first. |
| `unsupported` | The platform has no web view, the browser does not let the app act on a page of another site, the app has no window of its own, as a dedicated server and an embedded app have none, or a Linux system lacks WebKitGTK, whose names are in `data.missing` of the promises. |
| `unavailable` | The view shows no page, since its node left its GUI or never showed. |
| `scriptFailed` | The script of `view:evaluateAsync` threw an error, which the message holds. |
| `failed` | The system refused the call, with its reason. |
| `timeout` | The call took longer than its `timeout`. |

## What each platform does

| Capability | Apple platforms | Android | Web | Windows | Linux |
| --- | --- | --- | --- | --- | --- |
| Pages of the web and of the package | Yes | Yes | Yes, the web for the sites that let other sites frame them | Yes | Yes |
| `allow` and `urlBlocked` | Yes | Yes | For `view:load` alone, since a browser tells the app no address that a page opens by itself | Yes | Yes |
| History, `urlChanged` and `titleChanged` | Yes | Yes | For the pages of the package and of the origin of the site, while `canGoBack` and `canGoForward` stay `false`, since a browser tells no page where it stands in its history | Yes | Yes |
| `loadStarted` and `loading` | Yes | Yes | For `view:load` and for what a page of the package or of the origin of the site opens by itself, while a load that a page of another site starts sends only `loaded` | Yes | Yes |
| `evaluateAsync`, `reload` and `stopLoading` | Yes | Yes | For the pages of the package and of the origin of the site | Yes | Yes |
| Messages of the page | Main frame | Main frame | Main frame | Main frame | Every frame of an allowed page, since WebKitGTK names no frame of a message |
| `transparent` | Yes, except macOS, whose web view offers no public setting for it | Yes | Yes | Yes | No, since the X server paints the window of the view |
| `clearDataAsync` | Yes | Yes | No, since a page clears no data of other sites | Yes | Yes |

On the web, the files of the package reach the frame through the service worker of the site, which the plugin adds, so the site serves them from its own origin.

An app without a window of its own shows no web view, such as a dedicated server or an embedded app, whose window belongs to the app around it. On Windows and Linux every call of such an app fails with the code `unsupported`.

## Design

A web view inside an app takes one of two shapes in the engines and the app frameworks of the field: the web view of the system, a native view placed over the drawing of the app, or a browser engine that the app ships and that draws the page into a texture. The second shape draws the page under other content of the app and inside 3D, but it adds tens of megabytes to every app, carries a browser engine whose security updates the app has to ship, and loses the accessibility, the text input, the autofill and the passwords of the system. The plugin takes the first shape, which every platform offers with its security updates, and places the view through the native views of Haylen, so it follows the layout, the safe area, the rotation, the focus of gamepads and remotes and the screen readers like any node. The files of the package reach every web view through the custom scheme or the request handler of its system, never through a local server, so no port opens on the device, and the bytes reach the page from the reader of the package, which plays protected releases too.

## Sample

The app in `sample/` references the plugin with `"path": ".."`. Its page of the package tells the app that it is ready, sends the taps of its button and answers every message of the app, and its link opens a page of the web whose own links to other sites open in the browser. Its buttons send messages, run a script, go back and forward, load the page again, stop a load and clear the data, and three more show, hide and close a second page, whose text the app gives, over the first one in a rectangle that follows it. Its UI tests check the messages both ways, the scripts, the keyboard that moves between the page and the app, the history, the reload and the second page, in the folder of each system in `sample/ui-tests/`.

```sh
haylen app run sample --target ios-simulator
haylen app run sample --target android
haylen app run sample --target web
haylen app test sample --target ios-simulator
haylen app test sample --target android
haylen app test sample --target web
haylen app test sample --target windows
haylen app test sample --target linux
```

## Native API

| Method | Params | Answer |
| --- | --- | --- |
| `webview.load` | `{view, page}`, with the page `{url}`, `{file}` or `{html, base}` | None |
| `webview.back`, `webview.forward`, `webview.reload`, `webview.stopLoading` | `{view}` | None |
| `webview.post` | `{view, text}`, with the JSON of the value | None |
| `webview.evaluate` | `{view, script}` | `{result}`, with the text that the script returns |
| `webview.respond` | `{view, request, status, type, bytes, message}` | None |
| `webview.clearData` | `{cookies, cache, storage, dataFolder}` | `true` |

The native view `page` of the plugin takes the parameters `{page, allow, external, transparent, dataFolder, script}` and sends the events of the view, with `attached {view}` first, `navigation {canGoBack, canGoForward}` for the history and `fileRequested {request, path}` for every file of the package that a page asks for, which the module reads and answers with `webview.respond`. The pages of the package load from `haylen-webview://app/` on Apple platforms and Linux, `https://appassets.androidplatform.net/` on Android, `https://haylen-webview.example/` on Windows and `/haylen-webview/` of the site on the web.

## License

MIT, like Haylen.
