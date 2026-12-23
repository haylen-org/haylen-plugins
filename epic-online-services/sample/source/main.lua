-- The sample of the plugin of Epic Online Services, which runs with the product that the parameters of the plugin in "haylen.json" name. It signs the user in with an Epic account or an account of the device, unlocks the achievement "first-match", counts the stat "matches", opens the friends in the overlay and hosts a lobby for friends, whose members greet each other through the peer-to-peer network of Epic once they enter. Mouse, touch, keyboard and gamepads drive the buttons through the focus of the UI.
local haylen = require('haylen')
local net = require('haylen.net')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local epicOnlineServices = require('epic-online-services')

local Sample = {}
Sample.__index = Sample

Sample.kMaxLines = 40
Sample.kAchievement = 'first-match'
Sample.kStat = 'matches'

function Sample.new()
    return setmetatable({lines = {}}, Sample)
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

-- Runs a call of the plugin and logs its answer or its failure.
function Sample:run(text, call, describe)
    haylen.spawn(function()
        local value, message, failure = call():await()
        if failure then
            self:log(string.format('%s failed with the code "%s": %s', text, failure.code, message))
            return
        end
        self:log(describe(value))
    end, {owner = self})
end

function Sample:showStatus()
    self:run('The status', function() return epicOnlineServices.statusAsync({owner = self}) end, function(status)
        if not status.running then
            return 'Epic Online Services is not there: ' .. status.reason
        end
        if not status.signedIn then
            return 'Epic Online Services runs. Sign in to play.'
        end
        return string.format('%s plays as the product user %s.', status.name, status.account)
    end)
end

function Sample:signIn(options)
    options.owner = self
    self:run('The sign-in', function() return epicOnlineServices.signInAsync(options) end, function(account)
        return string.format('%s signed in.', account.name ~= '' and account.name or account.account)
    end)
end

function Sample:hostLobby()
    if self.lobby then
        self:log('The app is already in a lobby.')
        return
    end
    self.lobby = net.hostLobby(epicOnlineServices.matchmaker, {maxMembers = 4, visibility = 'friends', data = {sample = 'epic-online-services'}})
end

function Sample:joinLobby(lobbyId)
    if self.lobby then
        self.lobby:close()
        self:closePeer()
    end
    self.lobby = net.joinLobby(epicOnlineServices.matchmaker, lobbyId)
end

function Sample:closePeer()
    if self.peer then
        self.peer:close()
        self.peer = nil
    end
end

-- The peer of the match opens once the player is in the lobby, and every member greets each player that the peer reaches.
function Sample:readLobby()
    for _, event in ipairs(self.lobby:receive()) do
        if event.kind == 'entered' then
            self:log('The app is in the lobby ' .. self.lobby.id .. '. Invite friends from the overlay.')
            self.peer = net.newPeer(epicOnlineServices.transport, 'member', {lobby = self.lobby.id})
        elseif event.kind == 'joined' then
            self:log((event.name ~= '' and event.name or event.member) .. ' came in.')
        elseif event.kind == 'left' then
            self:log('The member ' .. event.member .. ' left.')
        elseif event.kind == 'failed' or event.kind == 'closed' then
            self:log('The lobby ended: ' .. event.message)
            self:closePeer()
            self.lobby = nil
            return
        end
    end
end

function Sample:readPeer()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self.peer:send(event.player, 'Hello from player ' .. self.peer.localPlayer .. '.')
        elseif event.kind == 'received' then
            self:log(string.format('The player %d says: %s', event.player, event.data))
        end
    end
end

function Sample:update()
    if self.lobby then
        self:readLobby()
    end
    if self.peer then
        self:readPeer()
    end
end

function Sample:exit()
    self:closePeer()
    if self.lobby then
        self.lobby:close()
        self.lobby = nil
    end
end

function Sample:enter()
    self.gui = ui.mount(ui.safeArea{ui.column{
        gap = 24,
        padding = 32,
        ui.label{text = 'Epic Online Services on "' .. haylen.platform .. '"', font = 'title'},
        ui.row{gap = 16, wrap = true,
            ui.button{id = 'status', text = 'Status', onClick = function() self:showStatus() end},
            ui.button{id = 'epic', text = 'Sign in with Epic', onClick = function() self:signIn({method = 'accountPortal'}) end},
            ui.button{id = 'device', text = 'Play on this device', onClick = function() self:signIn({method = 'deviceId', displayName = 'Haylen Player'}) end},
            ui.button{id = 'achievement', text = 'Unlock achievement', onClick = function()
                self:run('The achievement', function() return epicOnlineServices.unlockAchievementAsync(Sample.kAchievement, {owner = self}) end, function() return 'The achievement "' .. Sample.kAchievement .. '" is unlocked.' end)
            end},
            ui.button{id = 'stat', text = 'Count a match', onClick = function()
                self:run('The stat', function() return epicOnlineServices.ingestStatAsync(Sample.kStat, 1, {owner = self}) end, function() return 'The stat "' .. Sample.kStat .. '" counts one more match.' end)
            end},
            ui.button{id = 'friends', text = 'Friends', onClick = function()
                self:run('The overlay', function() return epicOnlineServices.showFriendsAsync({owner = self}) end, function() return 'The overlay shows the friends.' end)
            end},
            ui.button{id = 'lobby', text = 'Host lobby', onClick = function() self:hostLobby() end},
        },
        ui.card{grow = 1, ui.scroll{id = 'log', grow = 1, ui.column{id = 'lines'}}},
    }}, {owner = self})

    epicOnlineServices.on('overlayChanged', function(event)
        self:log(event.visible and 'The overlay opened.' or 'The overlay closed.')
    end, {owner = self})
    epicOnlineServices.on('lobbyJoinRequested', function(event)
        self:joinLobby(event.lobby)
    end, {owner = self})
    epicOnlineServices.on('signedOut', function()
        self:log('The user signed out.')
    end, {owner = self})

    -- Gamepads move the focus, so the first button starts with it.
    self.gui:command('status', 'focus')
    self:showStatus()
end

scene.push(Sample.new())
