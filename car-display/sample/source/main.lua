-- The sample of the Car Display plugin, a navigation app: the car display shows a map with a button that lists three places, an information card for each place and an alert, the app draws its map on every car display it gets, the Dashboard offers the places as shortcuts, and every event of the car shows in the log of the phone. Mouse, touch, keyboard, gamepads and TV remotes drive the buttons of the phone through the focus of the UI.
local assets = require('haylen.assets')
local carDisplay = require('car-display')
local display = require('haylen.display')
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Sample = {}
Sample.__index = Sample

Sample.kMaxLines = 40
Sample.kEvents = {'connectionChanged', 'drivingStateChanged', 'limitsChanged', 'selected', 'action', 'tabSelected', 'searchChanged', 'searchSubmitted', 'regionChanged', 'popped', 'zoom'}
Sample.kPlaces = {
    {id = 'harbor', text = 'Harbor', detail = '2.4 km', hours = 'Open all day', x = 0.3, y = 0.35},
    {id = 'market', text = 'Market', detail = '3.1 km', hours = 'Open until 20:00', x = 0.65, y = 0.55},
    {id = 'lighthouse', text = 'Lighthouse', detail = '5.8 km', hours = 'Open until 18:00', x = 0.5, y = 0.2},
}
Sample.kGridStep = 80

function Sample.new()
    return setmetatable({lines = {}, outputs = {}, camera = graphics2d.newCamera()}, Sample)
end

-- Writes a line at the end of the log, which keeps its last lines.
function Sample:log(text)
    print(text)
    table.insert(self.lines, text)
    if #self.lines > Sample.kMaxLines then
        table.remove(self.lines, 1)
    end
    local labels = {}
    for index, line in ipairs(self.lines) do
        labels[index] = ui.label{text = line, font = 'caption', wrap = true}
    end
    self.gui:replaceChildren('lines', {ui.column{gap = 6, children = labels}})
    self.gui:command('log', 'scrollTo', {offset = 1e9, animated = false})
end

-- Runs a call of the plugin and logs its failure, which the UI tests read.
function Sample:run(name, call)
    haylen.spawn(function()
        local done, message, failure = call():await()
        if not done then
            self:log(string.format('The call "%s" failed with the code "%s": %s', name, tostring(failure and failure.code), message))
        end
    end, {owner = self})
end

function Sample:map()
    return {id = 'map', type = 'map', actions = {{id = 'places', title = 'Places'}, {id = 'alert', title = 'Alert'}}}
end

function Sample:places()
    local items = {}
    for index, place in ipairs(Sample.kPlaces) do
        items[index] = {id = place.id, text = place.text, detail = place.detail, accessory = 'disclosure'}
    end
    return {id = 'places', type = 'list', title = 'Places', sections = {{items = items}}}
end

function Sample:place(id)
    for _, place in ipairs(Sample.kPlaces) do
        if place.id == id then
            return {id = 'place', type = 'information', title = place.text, rows = {{title = 'Distance', detail = place.detail}, {title = 'Hours', detail = place.hours}}, actions = {{id = 'go', title = 'Go', style = 'confirm'}}}
        end
    end
    return nil
end

function Sample:alert()
    return {id = 'arrival', type = 'alert', titles = {'You arrive in 5 minutes', 'Arriving'}, actions = {{id = 'ok', title = 'OK', style = 'cancel'}}}
end

-- Answers each event of the car that moves through the templates, and logs every event as one line, which the UI tests read.
function Sample:handle(event, payload)
    local fields = {}
    for key, value in pairs(payload) do
        if type(value) ~= 'table' then
            table.insert(fields, string.format('%s=%s', key, tostring(value)))
        end
    end
    table.sort(fields)
    self:log(string.format('Event %s: %s.', event, table.concat(fields, ', ')))
    if event == 'action' and payload.action == 'places' then
        self:run('push', function() return carDisplay.pushAsync(self:places(), {owner = self}) end)
    elseif event == 'action' and payload.action == 'alert' then
        self:run('present', function() return carDisplay.presentAsync(self:alert(), {owner = self}) end)
    elseif event == 'selected' and payload.template == 'places' then
        self:run('push', function() return carDisplay.pushAsync(self:place(payload.item), {owner = self}) end)
    end
end

-- A wrong template raises its sentence at the call, which the log shows.
function Sample:checkWrongTemplate()
    local checked, message = pcall(carDisplay.pushAsync, {id = 'wrong', type = 'list', sections = {{items = {{id = 'empty'}}}}})
    self:log(checked and 'The wrong template passed.' or message)
end

function Sample:openOutput(id)
    for _, name in pairs(carDisplay.displays) do
        if name == id then
            self.outputs[id] = display.open(id)
            self:log(string.format('The app draws its map on "%s".', id))
        end
    end
end

-- Draws a map of streets with the places in the part of each car display that the car leaves free.
function Sample:render()
    for _, output in pairs(self.outputs) do
        if output.shown then
            local dark = output.appearance == 'dark'
            self.camera.x, self.camera.y = output.width / 2, output.height / 2
            graphics2d.beginTarget(output.target, self.camera, {clear = dark and '#FF141B3A' or '#FFE9DFC7'})
            local step = Sample.kGridStep * output.scale
            local street = dark and '#FF2A3566' or '#FFFFFFFF'
            for x = 0, output.width, step do
                graphics2d.drawRect({x, 0, 4 * output.scale, output.height}, street)
            end
            for y = 0, output.height, step do
                graphics2d.drawRect({0, y, output.width, 4 * output.scale}, street)
            end
            local area = output.workArea
            for _, place in ipairs(Sample.kPlaces) do
                local x = (area.x + area.width * place.x) * output.scale
                local y = (area.y + area.height * place.y) * output.scale
                graphics2d.drawCircle(x, y, 10 * output.scale, '#FFE4572E')
            end
        end
    end
end

function Sample:enter()
    self.gui = ui.mount(ui.safeArea{ui.column{
        gap = 24,
        padding = 32,
        ui.label{text = 'Car App on "' .. haylen.platform .. '"', font = 'title'},
        ui.label{id = 'connection', text = 'Connection: ' .. carDisplay.connection() .. '.'},
        ui.label{text = 'Connect a car display, open the app there and use its map, places and alert. Each event shows here.', color = 'textMuted', wrap = true},
        ui.row{gap = 16, wrap = true, ui.button{id = 'check', text = 'Check a wrong template', onClick = function() self:checkWrongTemplate() end}},
        ui.card{grow = 1, ui.scroll{id = 'log', grow = 1, ui.column{id = 'lines'}}},
    }}, {owner = self})

    -- Gamepads and TV remotes move the focus, so the first button starts with it.
    self.gui:command('check', 'focus')

    for _, event in ipairs(Sample.kEvents) do
        carDisplay.on(event, function(payload)
            self:handle(event, payload)
        end, {owner = self})
    end
    carDisplay.on('connectionChanged', function()
        self.gui:set('connection', {text = 'Connection: ' .. carDisplay.connection() .. '.'})
    end, {owner = self})
    events.on('displayConnected', function(info)
        self:openOutput(info.display)
    end, {owner = self})
    for _, info in ipairs(display.list()) do
        self:openOutput(info.id)
    end

    self:log(string.format('The category of the app here is "%s".', tostring(carDisplay.category)))
    if carDisplay.category then
        self:run('setRoot', function() return carDisplay.setRootAsync(self:map(), {owner = self}) end)
    end
    if haylen.platform == 'ios' then
        local buttons = {{id = 'harbor', titles = {'Harbor'}, subtitles = {'2.4 km'}, image = assets.bytes('logo.png')}}
        self:run('setDashboard', function() return carDisplay.setDashboardAsync({buttons = buttons, clusterText = {'Pick a place on the car display', 'Pick a place'}}, {owner = self}) end)
    end
end

function Sample:exit()
    for _, output in pairs(self.outputs) do
        output:close()
    end
end

scene.push(Sample.new())
