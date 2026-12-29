-- The sample of the Web View plugin. A page of the package tells the app that it is ready, sends the taps of its button and answers the messages of the app, which the log shows, and its link opens a page of the web. Only that site is allowed, so its own links to other sites open in the browser. The back button of the system goes back in the page while it can. A second page, whose text the app gives, shows over the first one in a rectangle that follows it, hides and closes. Mouse, touch, keyboard, gamepads and TV remotes drive the buttons through the focus of the UI.
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local webview = require('webview')

local Sample = {}
Sample.__index = Sample

Sample.kMaxLines = 40
Sample.kPage = 'web/index.html'
Sample.kSite = 'https://example.com/'
Sample.kSecondPage = '<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>Second Page</title><link rel="stylesheet" href="page.css"></head><body><h1>A second page</h1><p>The app gave the text of this page, which shows over the first one.</p></body></html>'

function Sample.new()
    return setmetatable({lines = {}, messages = 0, secondOpen = false}, Sample)
end

-- Writes a line at the end of the log, which keeps its last lines.
function Sample:log(text)
    print(text)
    table.insert(self.lines, text)
    if #self.lines > Sample.kMaxLines then
        table.remove(self.lines, 1)
    end
    if not self.gui then
        return
    end
    local labels = {}
    for index, line in ipairs(self.lines) do
        labels[index] = ui.label{text = line, font = 'caption', wrap = true}
    end
    self.gui:replaceChildren('lines', {ui.column{gap = 6, children = labels}})
    self.gui:command('log', 'scrollTo', {offset = 1e9, animated = false})
end

-- Logs what the page sends: that it is ready, a tap of its button or its answer to a message of the app.
function Sample:receive(event)
    local data = event.data
    if data.kind == 'ready' then
        self:log('The page is ready.')
    elseif data.kind == 'tap' then
        self:log(string.format('Taps of the page: %d.', data.count))
    elseif data.kind == 'answer' then
        self:log('The page answered: ' .. data.text)
    end
end

function Sample:sendMessage()
    if not self.view.attached then
        self:log('The page shows no content yet.')
        return
    end
    self.messages = self.messages + 1
    self.view:postMessage({text = string.format('Hello number %d from Lua', self.messages)})
end

function Sample:runScript()
    haylen.spawn(function()
        local title, message, failure = self.view:evaluateAsync('return document.title', {owner = self}):await()
        if failure then
            self:log(string.format('The script failed with the code "%s": %s', failure.code, message))
            return
        end
        self:log(string.format('The script returned "%s".', title))
    end, {owner = self})
end

function Sample:stopLoading()
    if not self.view.loading then
        self:log('No page loads now.')
        return
    end
    self.view:stopLoading()
end

-- The right half of the lower half of the first page, in units of the UI from the corner of the screen, as `view:show` takes a rectangle.
function Sample:secondPlace(area)
    local visible = viewport.visibleRect()
    local unit = ui.scaling().units
    return {
        left = (area.x + area.width / 2 - visible.x) / unit,
        top = (area.y + area.height / 2 - visible.y) / unit,
        width = area.width / 2 / unit,
        height = area.height / 2 / unit,
    }
end

function Sample:showSecond()
    self.area = self.gui:bounds('page')
    self.secondOpen = true
    self.second:show(self:secondPlace(self.area))
end

function Sample:hideSecond()
    if not self.area then
        self:log('The second page does not show.')
        return
    end
    self.second:hide()
    self.area = nil
    self:log('The second page is hidden and stays open.')
end

function Sample:closeSecond()
    if not self.secondOpen then
        self:log('The second page is not open.')
        return
    end
    self.second:close()
    self.secondOpen = false
    self.area = nil
    self:log('The second page is closed.')
end

-- The second page follows the first one when the window changes its size or the device turns.
function Sample:update()
    if self.area and self.gui:bounds('page') ~= self.area then
        self:showSecond()
    end
end

function Sample:clearData()
    haylen.spawn(function()
        local _, message, failure = webview.clearDataAsync({owner = self}):await()
        if failure then
            self:log(string.format('Clearing the data failed with the code "%s": %s', failure.code, message))
            return
        end
        self:log('The cookies, the cache and the storage of the pages are cleared.')
    end, {owner = self})
end

function Sample:listen()
    self.view:on('loaded', function(event)
        self:log('Loaded ' .. event.url)
    end, {owner = self})
    self.view:on('loadFailed', function(event)
        self:log(string.format('Loading %s failed with the code "%s": %s', event.url, event.code, event.message))
    end, {owner = self})
    self.view:on('titleChanged', function(event)
        self:log('The title is "' .. event.title .. '".')
    end, {owner = self})
    self.view:on('urlBlocked', function(event)
        self:log(string.format('The address %s is outside the allowed sites, so it %s.', event.url, event.opened and 'opened in the browser' or 'stayed closed'))
    end, {owner = self})
    self.view:on('message', function(event)
        self:receive(event)
    end, {owner = self})
    self.view:on('failed', function(event)
        self:log('The web view failed: ' .. event.message)
    end, {owner = self})
    self.second:on('loaded', function()
        self:log('The second page opened.')
    end, {owner = self})
    self.second:on('failed', function(event)
        self.area = nil
        self:log('The second page failed: ' .. event.message)
    end, {owner = self})
end

function Sample:enter()
    local available = webview.supported()
    local page
    if available then
        self.view = webview.new({file = Sample.kPage, allow = {Sample.kSite}, owner = self})
        self.second = webview.new({html = Sample.kSecondPage, base = 'web', owner = self})
        self:listen()
        page = self.view:node({id = 'page', grow = 1})
    else
        page = ui.label{text = 'This platform has no web view, so the page shows nowhere here.', grow = 1, wrap = true}
    end

    self.gui = ui.mount(ui.safeArea{ui.column{
        gap = 24,
        padding = 32,
        ui.label{text = 'Web View on "' .. haylen.platform .. '"', font = 'title'},
        ui.row{gap = 16, wrap = true,
            ui.button{id = 'local', text = 'Local page', onClick = function() self.view:load({file = Sample.kPage}) end, enabled = available},
            ui.button{id = 'site', text = 'Page of the web', onClick = function() self.view:load({url = Sample.kSite}) end, enabled = available},
            ui.button{id = 'message', text = 'Send message', onClick = function() self:sendMessage() end, enabled = available},
            ui.button{id = 'script', text = 'Run script', onClick = function() self:runScript() end, enabled = available},
            ui.button{id = 'back', text = 'Back', onClick = function() self.view:goBack() end, enabled = available},
            ui.button{id = 'forward', text = 'Forward', onClick = function() self.view:goForward() end, enabled = available},
            ui.button{id = 'reload', text = 'Reload', onClick = function() self.view:reload() end, enabled = available},
            ui.button{id = 'stop', text = 'Stop loading', onClick = function() self:stopLoading() end, enabled = available},
            ui.button{id = 'clear', text = 'Clear data', onClick = function() self:clearData() end, enabled = available},
        },
        ui.row{gap = 16, wrap = true,
            ui.button{id = 'show', text = 'Show second page', onClick = function() self:showSecond() end, enabled = available},
            ui.button{id = 'hide', text = 'Hide second page', onClick = function() self:hideSecond() end, enabled = available},
            ui.button{id = 'close', text = 'Close second page', onClick = function() self:closeSecond() end, enabled = available},
        },
        ui.row{gap = 24, grow = 1,
            ui.card{grow = 2, align = 'stretch', page},
            ui.card{grow = 1, align = 'stretch', ui.scroll{id = 'log', grow = 1, ui.column{id = 'lines'}}},
        },
    }}, {owner = self})

    -- Gamepads and TV remotes move the focus, so the first button starts with it.
    self.gui:command('local', 'focus')
    self:log(string.format('The web view runs here: %s.', tostring(available)))
end

scene.push(Sample.new())
