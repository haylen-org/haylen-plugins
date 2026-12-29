-- Lua API of the Playgama Bridge plugin, which an app loads with `require('playgama')`. The bridge serves web games only, and on other platforms the calls fail with the code `noHandler`, which `playgama.supported()` tells ahead. Run on any other site, such as a local server, the bridge plays the platform `mock`, which shows no ads and keeps the storage in the page.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('playgama')
local playgama = {}

local kEvents = {audioChanged = true, bannerChanged = true, pauseChanged = true}

-- Whether the native part runs on this platform: the web.
function playgama.supported()
    return handle.native
end

-- Raises `Unknown option "<key>".` for a key of `options` that `known` lacks.
local function checkOptions(options, known)
    for key in pairs(options) do
        if not known[key] then
            error('Unknown option "' .. tostring(key) .. '".', 3)
        end
    end
end

local function checkKey(key)
    if type(key) ~= 'string' or key == '' then
        error('The key of the storage of Playgama is a string with at least one character.', 3)
    end
end

-- Returns a promise whose `await` gives `{id, language, tld, payload, audioEnabled, paused, deviceType, interstitialSupported, rewardedSupported, bannerSupported}`, the platform the game runs on and what it supports.
function playgama.platformAsync()
    return handle:callAsync('platform')
end

-- Returns a promise whose `await` gives `{authorizationSupported, authorized, guest, id, name, photos}`.
function playgama.playerAsync()
    return handle:callAsync('player')
end

-- Asks the platform to sign the player in, and returns a promise whose `await` gives the player as `playgama.playerAsync` does.
function playgama.authorizePlayerAsync()
    return handle:callAsync('authorizePlayer')
end

-- Tells the platform about the game, with one of the names of the README, such as `'gameReady'` once the game can be played.
function playgama.sendMessageAsync(name)
    return handle:callAsync('sendMessage', {name = name})
end

-- Shows an interstitial ad. Returns a promise whose `await` gives `{shown, rewarded}` once it closes. The options take `placement`, a placement of the config of the bridge.
function playgama.showInterstitialAsync(options)
    options = options or {}
    checkOptions(options, {placement = true})
    return handle:openScreenAsync('interstitial', {placement = options.placement})
end

-- Shows a rewarded ad. Returns a promise whose `await` gives `{shown, rewarded}` once it closes, where `rewarded` tells whether the player earned the reward. The options take `placement`.
function playgama.showRewardedAsync(options)
    options = options or {}
    checkOptions(options, {placement = true})
    return handle:openScreenAsync('rewarded', {placement = options.placement})
end

-- Shows the banner of the platform, whose states reach the event `bannerChanged`. The options take `position`, `'bottom'` by default or `'top'`, and `placement`.
function playgama.showBannerAsync(options)
    options = options or {}
    checkOptions(options, {position = true, placement = true})
    return handle:callAsync('showBanner', {position = options.position or 'bottom', placement = options.placement})
end

function playgama.hideBannerAsync()
    return handle:callAsync('hideBanner')
end

-- Reads the text that the storage of the platform keeps under `key`, the cloud storage of the player where the platform has one. Returns a promise whose `await` gives `{value}`, with `value` nil for a key without one.
function playgama.storageGetAsync(key)
    checkKey(key)
    return handle:callAsync('storageGet', {key = key})
end

-- Keeps a text under `key`, where an empty text deletes the key.
function playgama.storageSetAsync(key, value)
    checkKey(key)
    if type(value) ~= 'string' then
        error('The value of the storage of Playgama is a string, such as the text of "json.encode".', 2)
    end
    return handle:callAsync('storageSet', {key = key, value = value})
end

function playgama.storageDeleteAsync(key)
    checkKey(key)
    return handle:callAsync('storageDelete', {key = key})
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function playgama.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "playgama" has no event "%s". Its events are "audioChanged", "bannerChanged" and "pauseChanged".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return playgama
