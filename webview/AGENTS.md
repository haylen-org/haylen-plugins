# 🧭 Web View — plugin guide

This folder is the Web View plugin of Haylen: a web page inside a native view of the app, with the module of the Lua API in `source/`, Swift with WebKit in `apple/`, a Kotlin library module with the AndroidX WebKit library in `android/`, an ES module with an `iframe` and the script of a service worker in `web/`, and an engine part in `engine/` that shows WebView2 on Windows and WebKitGTK on Linux. The plugin owns no permission. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- It uses the web view of each system and nothing that ships a browser engine with the app, with the AndroidX WebKit library and the WebView2 SDK pinned to their latest stable releases, the WebView2 SDK with its SHA-256.
- The module checks every option, address, origin and path with the sentences that the README lists, so the native parts only apply what the module checked. The list `allow` is checked again by every native part for every navigation of the main frame and every new window, never only in Lua.
- The pages of the package reach every web view through the scheme or the request handler of its system, and the Lua of the app reads each file through `haylen.assets` and answers with `webview.respond`, so no local server opens a port and a protected release plays as a folder does. A page reads no file outside the `root` of its view.
- The page script of `source/page-script.lua` gives every page `window.haylen` before its own scripts run, and the messages of the page cross as JSON text, which only the main frame of an allowed page sends, wherever the system names the frame of a message.
- The script of `view:evaluateAsync` runs inside the wrapper of the module, which returns the JSON of `{value}` or `{error}`, so every native part returns the text of the script as it is.
- The engine part keeps a plugin for each engine, whose answers stop as that engine stops, while each page belongs to its view, which the platform may release later, so the `WebViewContent` of a view owns all that its page uses.
- Every change updates `README.md`, which documents the complete Lua API, the page API, the setup of each platform and what each platform does, and the sample in `sample/`, which shows a page of the package that talks with the app, a page of the web and a second page over the first one with `view:show`.

## Verify

- Lua: `luac -p source/*.lua sample/source/main.lua`.
- Apple: `swiftc -typecheck` of `apple/*.swift` with the Swift helpers and the plugin headers of the engine for the SDKs of the iOS simulator, macOS and the visionOS simulator.
- Android: a compile of the Kotlin and the lint of the module `android/` against the `haylen-plugin-api` library of the engine.
- Web: `node --check` of `web/*.js` and of `sample/content/web/page.js`.
- Engine part: `clang-format --dry-run --Werror` of `engine/`, and a build of the app on Windows with MSVC and on Linux with Clang and the WebKitGTK development packages.
- The sample: `haylen app run sample` with `--target` on the iOS simulator, the Android emulator, the web, Windows and Linux on X11, and its UI tests with `haylen app test sample` and the targets `ios-simulator`, `android`, `web`, `windows` and `linux`, which open `https://example.com`.
