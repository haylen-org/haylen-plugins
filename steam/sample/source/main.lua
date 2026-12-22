-- The sample of the Steam plugin, which runs as the Steamworks example app 480. It shows the state of Steam, unlocks the achievement "ACH_WIN_ONE_GAME", counts the stat "NumGames", opens the overlay and hosts a lobby for friends, whose members greet each other through the network of Steam once they enter. Mouse, touch, keyboard and gamepads drive the buttons through the focus of the UI.
local haylen = require('haylen')
local net = require('haylen.net')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local steam = require('steam')

local Sample = {}
Sample.__index = Sample

Sample.kMaxLines = 40
Sample.kAchievement = 'ACH_WIN_ONE_GAME'
Sample.kStat = 'NumGames'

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
    self:run('The status', function() return steam.statusAsync({owner = self}) end, function(status)
        if not status.available then
            return 'Steam is not there: ' .. status.reason
        end
        return string.format('Steam runs app %d for %s, in "%s", on a Steam Deck: %s.', status.appId, status.user.name, status.language, tostring(status.steamDeck))
    end)
end

function Sample:countGame()
    haylen.spawn(function()
        local games = steam.statAsync(Sample.kStat, {owner = self}):await() or 0
        local stored, message = steam.setStatAsync(Sample.kStat, games + 1, {owner = self}):await()
        self:log(stored and string.format('The stat "%s" counts %d games.', Sample.kStat, games + 1) or 'The stat did not change: ' .. tostring(message))
    end, {owner = self})
end

function Sample:hostLobby()
    if self.lobby then
        self:log('The app is already in a lobby.')
        return
    end
    self.lobby = net.hostLobby(steam.matchmaker, {maxMembers = 4, visibility = 'friends', data = {sample = 'steam'}})
end

function Sample:joinLobby(lobbyId)
    if self.lobby then
        self.lobby:close()
        self:closePeer()
    end
    self.lobby = net.joinLobby(steam.matchmaker, lobbyId)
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
            self.peer = net.newPeer(steam.transport, 'member', {lobby = self.lobby.id})
        elseif event.kind == 'joined' then
            self:log(event.name .. ' came in.')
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
        ui.label{text = 'Steam on "' .. haylen.platform .. '"', font = 'title'},
        ui.row{gap = 16, wrap = true,
            ui.button{id = 'status', text = 'Status', onClick = function() self:showStatus() end},
            ui.button{id = 'achievement', text = 'Unlock achievement', onClick = function()
                self:run('The achievement', function() return steam.unlockAchievementAsync(Sample.kAchievement, {owner = self}) end, function() return 'The achievement "' .. Sample.kAchievement .. '" is unlocked.' end)
            end},
            ui.button{id = 'stat', text = 'Count a game', onClick = function() self:countGame() end},
            ui.button{id = 'overlay', text = 'Open overlay', onClick = function()
                self:run('The overlay', function() return steam.openOverlayAsync('achievements', {owner = self}) end, function() return 'The overlay shows the achievements.' end)
            end},
            ui.button{id = 'lobby', text = 'Host lobby', onClick = function() self:hostLobby() end},
            ui.button{id = 'invite', text = 'Invite friends', onClick = function()
                if not self.lobby or self.lobby.state ~= 'entered' then
                    self:log('Host a lobby first.')
                    return
                end
                self:run('The invitation', function() return steam.inviteToLobbyAsync(self.lobby.id, {owner = self}) end, function() return 'The overlay shows the friends to invite.' end)
            end},
        },
        ui.card{grow = 1, ui.scroll{id = 'log', grow = 1, ui.column{id = 'lines'}}},
    }}, {owner = self})

    steam.on('overlayChanged', function(event)
        self:log(event.active and 'The overlay opened.' or 'The overlay closed.')
    end, {owner = self})
    steam.on('lobbyJoinRequested', function(event)
        self:joinLobby(event.lobby)
    end, {owner = self})

    -- Gamepads move the focus, so the first button starts with it.
    self.gui:command('status', 'focus')
    self:showStatus()
end

scene.push(Sample.new())
