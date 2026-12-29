-- Lua API of the External Links plugin, which an app loads with `require('external-links')`. It opens a url with the app that the system picks for it, on every platform.
local bridge = require('haylen.bridge')
local log = require('haylen.log')

local handle = bridge.plugin('external-links')
local externalLinks = {}

-- The sentences of the refusals that the plugin logged, once each.
local logged = {}

local function logRefusal(message)
    if logged[message] then
        return
    end
    logged[message] = true
    log.warning(message)
end

-- Whether the native part runs on this platform. Without it every call fails with the code `noHandler`.
function externalLinks.supported()
    return handle.native
end

-- Opens `url` with the app that the system picks for it, such as the browser for a web page or the mail app for a `mailto:` link. Returns a promise, whose `await` gives `true` once an app took the url, or `nil`, the message and a failure with the code `unsupported` when no app opens it or `denied` when the browser blocked the new tab. A refusal that nothing awaits is logged once and never stops the app.
function externalLinks.openAsync(url)
    if type(url) ~= 'string' then
        error(string.format('A url is a string, not a %s.', type(url)), 2)
    end
    if url == '' then
        error('Opening a url needs a url.', 2)
    end

    local promise = handle:callAsync('open', {url = url})
    promise:catch(logRefusal)
    return promise
end

return externalLinks
