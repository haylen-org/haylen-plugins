-- The sample of the Car Display plugin, whose build profiles give it each category of car apps: the car display shows a map with the places of the sample where the category has one, a list that opens an example of every template that the category allows and an alert, the app draws its map on every car display it gets, the Dashboard offers the places as shortcuts, and every event of the car shows in the log of the phone. A pick in the grid goes back to the list and the action of a place goes back to the start. The buttons of the phone go back in the car, read whether it drives and what it limits, and try a wrong template and one that the category forbids. Mouse, touch, keyboard, gamepads and TV remotes drive the buttons of the phone through the focus of the UI.
local assets = require('haylen.assets')
local carDisplay = require('car-display')
local display = require('haylen.display')
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Sample = {}
Sample.__index = Sample

Sample.kMaxLines = 40
Sample.kEvents = {'connectionChanged', 'drivingStateChanged', 'limitsChanged', 'selected', 'action', 'tabSelected', 'searchChanged', 'searchSubmitted', 'regionChanged', 'popped', 'zoom'}
Sample.kPlaces = {
    {id = 'harbor', text = 'Harbor', detail = '2.4 km', hours = 'Open all day', x = 0.3, y = 0.35, latitude = -23.96, longitude = -46.31},
    {id = 'market', text = 'Market', detail = '3.1 km', hours = 'Open until 20:00', x = 0.65, y = 0.55, latitude = -23.94, longitude = -46.33},
    {id = 'lighthouse', text = 'Lighthouse', detail = '5.8 km', hours = 'Open until 18:00', x = 0.5, y = 0.2, latitude = -23.99, longitude = -46.35},
}
Sample.kGridStep = 80

-- The categories whose root is the map that the app draws. The others start with the list of the templates.
Sample.kMaps = {navigation = true, pointsOfInterest = true, weather = true}

-- The names of the templates that the list opens, besides the list itself, the map and the alert, which the root shows.
Sample.kTitles = {
    information = 'Information',
    pointsOfInterest = 'Points of interest',
    search = 'Search',
    tabs = 'Tabs',
    grid = 'Grid',
    voiceControl = 'Voice control',
    actionSheet = 'Action sheet',
    nowPlaying = 'Now playing',
}
Sample.kModal = {actionSheet = true, voiceControl = true}

-- The templates that the sample tries until it finds one that its category forbids.
Sample.kForbidden = {'nowPlaying', 'map'}

-- The seconds that the voice control shows before the app dismisses it.
Sample.kListenSeconds = 5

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

-- Runs a call of the plugin and logs its failure, or the sentence of its success where it has one, which the UI tests read.
function Sample:run(name, call, sentence)
    haylen.spawn(function()
        local done, message, failure = call():await()
        if not done then
            self:log(string.format('The call "%s" failed with the code "%s": %s', name, tostring(failure and failure.code), message))
        elseif sentence then
            self:log(sentence)
        end
    end, {owner = self})
end

-- The values of a table that are no tables, in the order of their keys, such as `gridItems=8, listItems=12`.
function Sample.describe(values)
    local fields = {}
    for key, value in pairs(values) do
        if type(value) ~= 'table' then
            table.insert(fields, string.format('%s=%s', key, tostring(value)))
        end
    end
    table.sort(fields)
    return table.concat(fields, ', ')
end

-- What the car shows first: the map of the app where the category has one, alone for navigation and beside the list of the templates on Android for the others, or that list.
function Sample:root()
    local alert = {id = 'alert', title = 'Alert'}
    if not Sample.kMaps[carDisplay.category()] then
        local list = self:templates()
        list.actions = {alert}
        return list
    end
    if carDisplay.category() == 'navigation' then
        return {id = 'map', type = 'map', actions = {{id = 'places', title = 'Places'}, {id = 'templates', title = 'Templates'}, alert}}
    end
    return {id = 'map', type = 'map', actions = {alert}, content = self:templates()}
end

-- The list of the templates that the category allows, each of which opens its example.
function Sample:templates()
    local items = {}
    for _, kind in ipairs(carDisplay.templates()) do
        if Sample.kTitles[kind] then
            table.insert(items, {id = kind, text = Sample.kTitles[kind], accessory = 'disclosure'})
        end
    end
    return {id = 'templates', type = 'list', title = 'Templates', sections = {{items = items}}}
end

-- The places as the items of a list, a grid or a search, those whose name holds the text.
function Sample:items(text)
    local items = {}
    for _, place in ipairs(Sample.kPlaces) do
        if string.find(string.lower(place.text), string.lower(text or ''), 1, true) then
            table.insert(items, {id = place.id, text = place.text, detail = place.detail, accessory = 'disclosure'})
        end
    end
    return items
end

function Sample:places()
    return {id = 'places', type = 'list', title = 'Places', sections = {{items = self:items()}}}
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

function Sample:search(text)
    return {id = 'search', type = 'search', hint = 'Search the places', items = self:items(text)}
end

function Sample:grid()
    local items = {}
    for index, place in ipairs(Sample.kPlaces) do
        items[index] = {id = place.id, text = place.text, image = self.logo}
    end
    return {id = 'grid', type = 'grid', title = 'Places in a grid', items = items}
end

-- The tabs take the place of the root, so the first one holds the way back to it.
function Sample:tabs()
    local home = {id = 'home', type = 'list', tabTitle = 'Home', tabImage = self.logo, title = 'Home', sections = {{items = {{id = 'back', text = 'Back to the start'}}}}}
    local places = self:places()
    places.id, places.tabTitle, places.tabImage = 'saved', 'Saved', self.logo
    return {id = 'tabs', type = 'tabs', tabs = {home, places}}
end

function Sample:pointsOfInterest()
    local places = {}
    for index, place in ipairs(Sample.kPlaces) do
        places[index] = {id = place.id, title = place.text, subtitle = place.detail, summary = place.hours, latitude = place.latitude, longitude = place.longitude}
    end
    return {id = 'points', type = 'pointsOfInterest', title = 'Places near you', places = places}
end

-- An example of the template of a type.
function Sample:example(kind)
    if kind == 'information' then
        return self:place('harbor')
    end
    if kind == 'voiceControl' then
        return {id = 'voice', type = 'voiceControl', states = {{id = 'listening', titles = {'Say the name of a place'}, image = self.logo}}, state = 'listening'}
    end
    if kind == 'actionSheet' then
        return {id = 'share', type = 'actionSheet', title = 'Share the harbor', actions = {{id = 'send', title = 'Send the place'}, {id = 'cancel', title = 'Cancel', style = 'cancel'}}}
    end
    if kind == 'nowPlaying' then
        return {id = 'playing', type = 'nowPlaying'}
    end
    if kind == 'map' then
        return {id = 'other', type = 'map', actions = {{id = 'places', title = 'Places'}}}
    end
    return self[kind](self)
end

-- Opens the example of a template as its type asks: tabs as the root, the modal ones over everything and the others over the list.
function Sample:open(kind)
    if kind == 'tabs' then
        self:run('setRoot', function() return carDisplay.setRootAsync(self:tabs(), {owner = self}) end)
        return
    end
    if not Sample.kModal[kind] then
        self:run('push', function() return carDisplay.pushAsync(self:example(kind), {owner = self}) end)
        return
    end
    self:run('present', function() return carDisplay.presentAsync(self:example(kind), {owner = self}) end)
    if kind == 'voiceControl' then
        timer.after(Sample.kListenSeconds, function()
            self:run('dismiss', function() return carDisplay.dismissAsync({owner = self}) end)
        end, {owner = self})
    end
end

-- Answers each event of the car that moves through the templates, and logs every event as one line, which the UI tests read.
function Sample:handle(event, payload)
    self:log(string.format('Event %s: %s.', event, Sample.describe(payload.limits or payload)))
    if event == 'action' then
        self:act(payload.action)
    elseif event == 'selected' then
        self:pick(payload.template, payload.item)
    elseif event == 'searchChanged' then
        self:run('update', function() return carDisplay.updateAsync(self:search(payload.text), {owner = self}) end)
    end
end

function Sample:act(action)
    if action == 'places' then
        self:run('push', function() return carDisplay.pushAsync(self:places(), {owner = self}) end)
    elseif action == 'templates' then
        self:run('push', function() return carDisplay.pushAsync(self:templates(), {owner = self}) end)
    elseif action == 'alert' then
        self:run('present', function() return carDisplay.presentAsync(self:alert(), {owner = self}) end)
    elseif action == 'go' then
        self:goToStart()
    end
end

function Sample:pick(template, item)
    if template == 'templates' then
        self:open(item)
    elseif template == 'home' then
        self:showRoot()
    elseif template == 'places' then
        self:run('push', function() return carDisplay.pushAsync(self:place(item), {owner = self}) end)
    elseif template == 'grid' then
        self:goBack()
    end
end

function Sample:goBack()
    self:run('pop', function() return carDisplay.popAsync({owner = self}) end, 'The car went back by one template.')
end

function Sample:goToStart()
    self:run('popToRoot', function() return carDisplay.popToRootAsync({owner = self}) end, 'The car went back to its first template.')
end

function Sample:readCar()
    self:log(string.format('The driving state is "%s".', carDisplay.drivingState()))
    self:log(string.format('The limits are %s.', Sample.describe(carDisplay.limits())))
end

function Sample:showRoot()
    self:run('setRoot', function() return carDisplay.setRootAsync(self:root(), {owner = self}) end)
end

-- A wrong template raises its sentence at the call, which the log shows.
function Sample:checkWrongTemplate()
    local checked, message = pcall(carDisplay.pushAsync, {id = 'wrong', type = 'list', sections = {{items = {{id = 'empty'}}}}})
    self:log(checked and 'The wrong template passed.' or message)
end

-- A template that the category of the app does not allow raises the sentence that names what it allows, which the log shows.
function Sample:tryForbiddenTemplate()
    if not carDisplay.templates() then
        self:log('No car shows the app on this platform.')
        return
    end
    local allowed = {}
    for _, kind in ipairs(carDisplay.templates()) do
        allowed[kind] = true
    end
    for _, kind in ipairs(Sample.kForbidden) do
        if not allowed[kind] then
            local taken, message = pcall(carDisplay.pushAsync, self:example(kind), {owner = self})
            self:log(taken and 'The forbidden template passed.' or message)
            return
        end
    end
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
            local step = Sample.kGridStep * output.pixelDensity
            local street = dark and '#FF2A3566' or '#FFFFFFFF'
            for x = 0, output.width, step do
                graphics2d.drawRect({x, 0, 4 * output.pixelDensity, output.height}, street)
            end
            for y = 0, output.height, step do
                graphics2d.drawRect({0, y, output.width, 4 * output.pixelDensity}, street)
            end
            local area = output.workArea
            for _, place in ipairs(Sample.kPlaces) do
                local x = (area.x + area.width * place.x) * output.pixelDensity
                local y = (area.y + area.height * place.y) * output.pixelDensity
                graphics2d.drawCircle(x, y, 10 * output.pixelDensity, '#FFE4572E')
            end
        end
    end
end

function Sample:enter()
    self.logo = assets.bytes('logo.png')
    self.gui = ui.mount(ui.safeArea{ui.column{
        gap = 24,
        padding = 32,
        ui.label{text = 'Car Display on "' .. haylen.platform .. '"', font = 'title'},
        ui.label{id = 'connection', text = 'Connection: ' .. carDisplay.connection() .. '.'},
        ui.label{text = 'Connect a car display, open the app there and use its templates and its alert. Each event shows here.', color = 'textMuted', wrap = true},
        ui.row{gap = 16, wrap = true,
            ui.button{id = 'back', text = 'Go back in the car', onClick = function() self:goBack() end},
            ui.button{id = 'start', text = 'Go to the start in the car', onClick = function() self:goToStart() end},
            ui.button{id = 'read', text = 'Read the car', onClick = function() self:readCar() end},
            ui.button{id = 'check', text = 'Check a wrong template', onClick = function() self:checkWrongTemplate() end},
            ui.button{id = 'forbidden', text = 'Try a forbidden template', onClick = function() self:tryForbiddenTemplate() end},
        },
        ui.card{grow = 1, ui.scroll{id = 'log', grow = 1, ui.column{id = 'lines'}}},
    }}, {owner = self})

    -- Gamepads and TV remotes move the focus, so the first button starts with it.
    self.gui:command('back', 'focus')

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

    self:log(string.format('The category of the app here is "%s".', tostring(carDisplay.category())))
    if carDisplay.category() then
        self:showRoot()
    end
    if haylen.platform == 'ios' and carDisplay.category() == 'navigation' then
        local buttons = {{id = 'harbor', titles = {'Harbor'}, subtitles = {'2.4 km'}, image = self.logo}}
        self:run('setDashboard', function() return carDisplay.setDashboardAsync({buttons = buttons, clusterText = {'Pick a place on the car display', 'Pick a place'}}, {owner = self}) end)
    end
end

function Sample:exit()
    for _, output in pairs(self.outputs) do
        output:close()
    end
end

scene.push(Sample.new())
