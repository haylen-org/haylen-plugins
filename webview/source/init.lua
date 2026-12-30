-- Lua API of the Web View plugin, which an app loads with `require('webview')`. A web view shows a web page inside the app, from an address of the web or from HTML files of the package, in a node of a GUI that follows the layout, the safe area and the rotation, or in a rectangle of the screen or the whole screen. It reports the loading of the page, refuses the addresses outside a list that the app gives, runs scripts of the app in the page and carries JSON values between the JavaScript of the page and the Lua of the app both ways.
local assets = require('haylen.assets')
local async = require('async')
local bridge = require('haylen.bridge')
local events = require('haylen.events')
local haylen = require('haylen')
local input = require('haylen.input')
local json = require('json')
local signal = require('haylen.signal')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local Addresses = require('webview.addresses')
local pageScript = require('webview.page-script')

local handle = bridge.plugin('webview')
local webview = {}

local Module = {}

Module.kNewOptions = {url = true, file = true, html = true, base = true, root = true, allow = true, external = true, transparent = true, backButton = true, owner = true}
Module.kCallOptions = {owner = true, cancel = true, timeout = true}
Module.kListenOptions = {owner = true}
Module.kShowOptions = {layer = true}
Module.kClearOptions = {cookies = true, cache = true, storage = true, owner = true, cancel = true, timeout = true}
Module.kExternal = {browser = true, block = true}
Module.kEvents = {loadStarted = true, loaded = true, loadFailed = true, urlChanged = true, titleChanged = true, urlBlocked = true, message = true, failed = true}
Module.kNodeId = 'webview'
Module.kLayer = 100
Module.kUnsupported = 'This platform has no web view, so the plugin "webview" shows no page here.'

-- Checks the options of a function, which take only the keys that `known` names.
function Module.options(options, name, known)
    if options == nil then
        return {}
    end
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), 3)
    end
    for key in pairs(options) do
        if not known[key] then
            error('Unknown option "' .. tostring(key) .. '".', 3)
        end
    end
    return options
end

-- Runs a check of `Addresses` and raises the sentence of its first mistake at the call of the app, two levels above.
function Module.checked(check, ...)
    local results = table.pack(pcall(check, ...))
    if not results[1] then
        error(results[2], 3)
    end
    return table.unpack(results, 2, results.n)
end

-- A promise that rejects with `{code, message}`, which reaches the error screen only when the app does not await it.
function Module.reject(code, message)
    return async.promise(function()
        error({code = code, message = message}, 0)
    end)
end

-- Reads the page of a view, one of `url`, `file` and `html`, as the table that the native parts load.
function Module.page(options)
    local given = (options.url and 1 or 0) + (options.file and 1 or 0) + (options.html and 1 or 0)
    if given > 1 then
        Addresses.fail('A web view opens one page, so its options hold one of "url", "file" and "html".')
    end
    if options.url then
        return {url = Addresses.checkUrl(options.url, 'The option "url"')}
    end
    if options.file then
        return {file = Addresses.checkPath(options.file, 'The option "file"')}
    end
    if options.html then
        if type(options.html) ~= 'string' then
            Addresses.fail(string.format('The option "html" is the text of a page, not a %s.', type(options.html)))
        end
        return {html = options.html, base = options.base and Addresses.checkPath(options.base, 'The option "base"') or ''}
    end
    return {url = 'about:blank'}
end

-- A web view, which shows its page in the one node that `node` or `show` gives it.
local WebView = {}
WebView.__index = function(view, key)
    local state = rawget(view, 'state')
    if state[key] ~= nil then
        return state[key]
    end
    return WebView[key]
end

function WebView.new(options)
    local page = Module.page(options)
    local root = ''
    if options.root ~= nil then
        root = options.root == '' and '' or Addresses.checkPath(options.root, 'The option "root"')
    elseif page.file then
        root = Addresses.folder(page.file)
    elseif page.base then
        root = page.base
    end
    if options.external ~= nil and not Module.kExternal[options.external] then
        Addresses.fail(string.format('The option "external" is browser or block, not %s.', tostring(options.external)))
    end
    if options.transparent ~= nil and type(options.transparent) ~= 'boolean' then
        Addresses.fail('The option "transparent" is a boolean.')
    end
    if options.backButton ~= nil and type(options.backButton) ~= 'boolean' then
        Addresses.fail('The option "backButton" is a boolean.')
    end

    local view = setmetatable({}, WebView)
    view.owner = options.owner
    view.page = page
    view.root = root
    view.settings = {
        allow = Addresses.checkAllow(options.allow),
        external = options.external or 'browser',
        transparent = options.transparent == true,
        dataFolder = storage.root() .. '/webview',
        script = pageScript,
    }
    view.backButton = options.backButton ~= false
    view.signals = {}
    for name in pairs(Module.kEvents) do
        view.signals[name] = signal.newSignal('webview.' .. name)
    end
    view.state = {url = page.url, title = '', loading = false, canGoBack = false, canGoForward = false, attached = false}
    view.number = nil
    view.gui = nil
    view.placement = nil
    view.layer = nil
    view.place = nil
    view.back = nil
    view.focusBefore = nil
    return view
end

-- The parameters of the node of the view, which start the page that the view shows last.
function WebView:params()
    local params = {page = self.page}
    for key, value in pairs(self.settings) do
        params[key] = value
    end
    return params
end

-- The `nativeView` node of the view, which a GUI of the app holds where the page shows, with the properties of a node and the placeholder of the page as its one child.
function WebView:node(properties)
    properties = properties or {}
    if type(properties) ~= 'table' then
        error(string.format('The properties of a web view node are a table, not a %s.', type(properties)), 2)
    end
    local node = {}
    for key, value in pairs(properties) do
        node[key] = value
    end
    node.plugin = 'webview'
    node.view = 'page'
    node.params = self:params()
    if node.focusable == nil then
        node.focusable = true
    end
    node.onFail = function(event)
        self:detach()
        self.signals.failed:emit({code = event.code, message = event.message})
    end
    -- A node that the app builds again takes the page of the node it replaces, so only the end of the last node of the view ends the page.
    local place = {}
    self.place = place
    node.onUnmount = function(event)
        if self.place == place then
            self:detach()
        end
        if properties.onUnmount then
            properties.onUnmount(event)
        end
    end
    node.onNativeEvent = function(event)
        self:receive(event.kind, event.data or {})
    end
    return ui.nativeView(node)
end

-- Gives the page the focus once it shows, and keeps what had the focus, so a gamepad or a remote never presses what the page hides.
function WebView:takeFocus()
    self.focusBefore = self.focusBefore or ui.focused() or {}
    self.gui:command(Module.kNodeId, 'focus')
end

-- Gives the focus back to what had it before the page took it, unless the person or the app moved it off the page meanwhile.
function WebView:giveFocusBack()
    local before = self.focusBefore
    self.focusBefore = nil
    local focus = ui.focused()
    if not before or not focus or focus.gui ~= self.gui then
        return
    end
    if before.gui and before.gui.mounted and before.id and before.gui:bounds(before.id) then
        before.gui:command(before.id, 'focus')
    else
        ui.clearFocus()
    end
end

-- Shows the view over the GUIs of the app in a GUI of its own: over the whole screen for `screen`, inside the safe area for `safeArea`, or in the rectangle `{left, top, width, height}` in units of the UI over the screen. A view that moves between the safe area and the screen or to another layer opens its page again. A page over the screen or the safe area takes the focus until it hides, closes or moves into a rectangle.
function WebView:show(placement, options)
    options = Module.options(options, 'show', Module.kShowOptions)
    local properties = {id = Module.kNodeId, position = 'absolute'}
    local shown = self.gui ~= nil and self.gui.mounted
    local mount = {layer = options.layer or (shown and self.layer) or Module.kLayer, owner = self.owner}
    if placement == 'screen' or placement == 'safeArea' then
        properties.inset = {left = 0, top = 0, right = 0, bottom = 0}
        properties.width = 'auto'
        properties.height = 'auto'
        mount.placement = placement == 'screen' and 'screen' or 'safe'
    elseif type(placement) == 'table' then
        for _, key in ipairs({'left', 'top', 'width', 'height'}) do
            if type(placement[key]) ~= 'number' then
                error(string.format('The rectangle of a web view holds the number "%s".', key), 2)
            end
        end
        properties.inset = {left = placement.left, top = placement.top}
        properties.width = placement.width
        properties.height = placement.height
        mount.placement = 'screen'
    else
        error(string.format('A web view shows over the "screen", inside the "safeArea" or in a rectangle, not %s.', tostring(placement)), 2)
    end

    local covers = type(placement) == 'string'
    if not shown then
        self.focusBefore = nil
    elseif not covers then
        self:giveFocusBack()
        -- A node that hides lets go of the focus that it still waits for, so a page that had no time to take it leaves it to the app.
        self.gui:set(Module.kNodeId, {visible = false})
    end
    if shown and self.placement == mount.placement and self.layer == mount.layer then
        properties.id = nil
        properties.position = nil
        properties.visible = true
        self.gui:set(Module.kNodeId, properties)
        -- A page that covers the app already leaves the focus where the person moved it.
        if covers and not self.focusBefore then
            self:takeFocus()
        end
        return
    end
    if self.gui then
        self.gui:close()
    end
    self.placement = mount.placement
    self.layer = mount.layer
    self.gui = ui.mount(ui.stack{self:node(properties)}, mount)
    if covers then
        self:takeFocus()
    end
end

-- Hides the view that `show` placed, which keeps its page until `show` places it again.
function WebView:hide()
    if self.gui and self.gui.mounted then
        self:giveFocusBack()
        self.gui:set(Module.kNodeId, {visible = false})
    end
end

-- Closes the GUI that `show` mounted with the page of the view. A view in a node of the app ends with its node.
function WebView:close()
    if self.gui then
        self:giveFocusBack()
        self.gui:close()
        self.gui = nil
    end
end

-- Opens an address of the web, a file of the package or the text of a page in the view, as `webview.new` takes them.
function WebView:load(options)
    options = Module.options(options, 'load', {url = true, file = true, html = true, base = true})
    self.page = Module.checked(Module.page, options)
    if self.number then
        handle:send('load', {view = self.number, page = self.page})
    end
end

function WebView:goBack()
    self:send('back')
end

function WebView:goForward()
    self:send('forward')
end

function WebView:reload()
    self:send('reload')
end

function WebView:stopLoading()
    self:send('stopLoading')
end

-- Sends a JSON value to the page, which hears it as the `message` event of `window.haylen`.
function WebView:postMessage(value)
    local text = json.encode(value)
    if not self.number then
        error('The web view shows no page yet. Send messages once its event "loaded" arrives.', 2)
    end
    handle:send('post', {view = self.number, text = text})
end

-- Runs a script in the page, the body of a function whose `return` value comes back as JSON, and resolves with that value, or rejects with the code `scriptFailed` and the error that the script threw.
function WebView:evaluateAsync(script, options)
    options = Module.options(options, 'evaluateAsync', Module.kCallOptions)
    if type(script) ~= 'string' then
        error(string.format('The script of "evaluateAsync" is a text, not a %s.', type(script)), 2)
    end
    if not self.number then
        return Module.reject('unavailable', 'The web view shows no page yet. Run scripts once its event "loaded" arrives.')
    end
    local wrapped = '(function () { try { const value = (function () {\n' .. script .. '\n})(); return JSON.stringify({ value: value === undefined ? null : value }); } catch (error) { return JSON.stringify({ error: String(error) }); } })()'
    local call = handle:callAsync('evaluate', {view = self.number, script = wrapped}, options)
    return async.promise(function()
        local answer, _, failure = call:await()
        if failure then
            error(failure, 0)
        end
        local outcome = json.decode(answer.result)
        if outcome.error then
            error({code = 'scriptFailed', message = 'The script failed in the page: ' .. outcome.error}, 0)
        end
        return outcome.value
    end)
end

-- Calls `listener(event)` for every event of the name until `options.owner` ends, and returns the `Connection`.
function WebView:on(name, listener, options)
    options = Module.options(options, 'on', Module.kListenOptions)
    if not Module.kEvents[name] then
        error(string.format('A web view has no event "%s".', tostring(name)), 2)
    end
    return self.signals[name]:connect(listener, {owner = options.owner})
end

function WebView:send(method)
    if self.number then
        handle:send(method, {view = self.number})
    end
end

-- Hears the native view that shows the page, which names its number once it starts.
function WebView:attach(number)
    self.number = number
    self.state.attached = true
    if self.backButton and not self.back then
        self.back = self:takeBack()
    end
end

-- Takes the back button of the system while the page can go back, and returns the connections that do. The platform asks in every frame whether somebody takes the next press, so the answer only tells, and the press itself, which arrives as an escape, goes back. The platform asks the page only while the UI does not take back itself, such as for an open popup, so an escape goes back only right after the page answered that it takes the press, and the escape of a keyboard on a platform without a back button stays with the app.
function WebView:takeBack()
    local taken
    local asked = events.on('backRequested', function()
        taken = self.state.canGoBack and haylen.frameIndex() or nil
        return self.state.canGoBack
    end, {owner = self.owner})
    local pressed = input.addFilter(function(event)
        if event.type ~= 'keyDown' or event.key ~= 'escape' or event['repeat'] or not taken or haylen.frameIndex() - taken > 1 then
            return false
        end
        taken = nil
        self:goBack()
        return true
    end, {owner = {processMode = 'always'}})
    return {asked, pressed}
end

-- Forgets the page of a node that left its GUI or failed, so nothing calls a page that is gone.
function WebView:detach()
    self.number = nil
    self.state.attached = false
    self.state.loading = false
    self.state.canGoBack = false
    self.state.canGoForward = false
    if self.back then
        for _, connection in ipairs(self.back) do
            connection:disconnect()
        end
        self.back = nil
    end
end

-- Hears an event of the native view, keeps the state that it tells and emits it.
function WebView:receive(kind, data)
    if kind == 'attached' then
        self:attach(data.view)
        return
    end
    if kind == 'fileRequested' then
        self:serve(data.request, data.path)
        return
    end
    if kind == 'navigation' then
        self.state.canGoBack = data.canGoBack
        self.state.canGoForward = data.canGoForward
        return
    end

    if data.url then
        self.state.url = data.url
    end
    if kind == 'loadStarted' then
        self.state.loading = true
    elseif kind == 'loaded' or kind == 'loadFailed' then
        self.state.loading = false
    elseif kind == 'titleChanged' then
        self.state.title = data.title
    elseif kind == 'message' then
        data = {data = json.decode(data.text), url = data.url}
    end
    if Module.kEvents[kind] then
        self.signals[kind]:emit(data)
    end
end

-- Answers a request of the page for a file of the package, which it reads only inside the folder `root` of the view.
function WebView:serve(request, path)
    local number = self.number
    local ok, checked = pcall(Addresses.checkPath, path, 'The file')
    if not ok or not Addresses.isInside(checked, self.root) or not assets.exists(checked) then
        handle:send('respond', {view = number, request = request, status = 404})
        return
    end
    local read = assets.bytesAsync(checked, {owner = self.owner})
    async.spawn(function()
        local bytes, message = read:await()
        if bytes == nil then
            handle:send('respond', {view = number, request = request, status = 500, message = message})
            return
        end
        handle:send('respond', {view = number, request = request, status = 200, type = Addresses.type(checked), bytes = bridge.bytes(bytes)})
    end)
end

-- Whether a native part of the plugin shows web views on this platform, which every platform but tvOS has.
function webview.supported()
    return handle.native
end

-- Makes a web view with the page of `url`, `file` or `html` and the options of the README, which shows once `node` or `show` gives it a place.
function webview.new(options)
    options = Module.options(options, 'new', Module.kNewOptions)
    return Module.checked(WebView.new, options)
end

-- Clears the cookies, the cache and the storage of the pages of every web view of the app, each unless its option is `false`, and resolves with `true` once the system cleared them.
function webview.clearDataAsync(options)
    options = Module.options(options, 'clearDataAsync', Module.kClearOptions)
    if not handle.native then
        return Module.reject('unsupported', Module.kUnsupported)
    end
    local kinds = {cookies = options.cookies ~= false, cache = options.cache ~= false, storage = options.storage ~= false, dataFolder = storage.root() .. '/webview'}
    return handle:callAsync('clearData', kinds, {owner = options.owner, cancel = options.cancel, timeout = options.timeout})
end

return webview
