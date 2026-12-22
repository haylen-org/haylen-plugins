-- Checks the addresses, the list of allowed origins and the package files of a web view, and names the media type of each file that a page of the package reads, so the native parts only compare what the module checked.
local Addresses = {}

Addresses.kTypes = {
    html = 'text/html', htm = 'text/html', js = 'text/javascript', mjs = 'text/javascript', css = 'text/css', json = 'application/json',
    txt = 'text/plain', xml = 'application/xml', svg = 'image/svg+xml', png = 'image/png', jpg = 'image/jpeg', jpeg = 'image/jpeg',
    gif = 'image/gif', webp = 'image/webp', avif = 'image/avif', ico = 'image/x-icon', wasm = 'application/wasm', mp3 = 'audio/mpeg',
    ogg = 'audio/ogg', wav = 'audio/wav', m4a = 'audio/mp4', mp4 = 'video/mp4', webm = 'video/webm', woff = 'font/woff', woff2 = 'font/woff2',
    ttf = 'font/ttf', otf = 'font/otf',
}
Addresses.kDefaultPorts = {http = 80, https = 443}

-- Raises the sentence of a mistake without a place, which the module raises again at the call of the app.
function Addresses.fail(message)
    error(message, 0)
end

-- Checks an address that the view opens, which is an absolute address of the web, such as `https://example.com/help`.
function Addresses.checkUrl(url, what)
    if type(url) ~= 'string' or not url:match('^[%a][%w+.-]*:') then
        Addresses.fail(string.format('%s is an absolute address, such as "https://example.com", not %s.', what, tostring(url)))
    end
    return url
end

-- Checks a path of the package, relative to its folder `content/`, and returns it without a leading or a trailing slash.
function Addresses.checkPath(path, what)
    if type(path) ~= 'string' or path == '' then
        Addresses.fail(string.format('%s is a path of the package, such as "web/index.html", not %s.', what, tostring(path)))
    end
    local trimmed = path:gsub('^/+', ''):gsub('/+$', '')
    for part in trimmed:gmatch('[^/]+') do
        if part == '..' or part == '.' then
            Addresses.fail(string.format('%s "%s" leaves no folder of the package, so it holds no "." or "..".', what, path))
        end
    end
    return trimmed
end

-- The folder of a path of the package, or the empty text for a file at the root of the package.
function Addresses.folder(path)
    return path:match('^(.*)/[^/]*$') or ''
end

-- Whether a page of the package may read the file `path`, which lies inside the folder `root`, or anywhere for the empty root.
function Addresses.isInside(path, root)
    return root == '' or path == root or path:sub(1, #root + 1) == root .. '/'
end

-- The media type of a file of the package by its extension.
function Addresses.type(path)
    local extension = path:match('%.([%w]+)$')
    return Addresses.kTypes[extension and extension:lower() or ''] or 'application/octet-stream'
end

-- Reads one origin of the list `allow`, such as `https://example.com`, `https://*.example.com` or `http://localhost:8080`, as `{scheme, host, port, subdomains}`.
function Addresses.checkOrigin(origin, what)
    if type(origin) ~= 'string' then
        Addresses.fail(string.format('%s is an origin, such as "https://example.com", not a %s.', what, type(origin)))
    end
    local scheme, host, port = origin:lower():match('^([%a][%w+.-]*)://([^/:]+):?(%d*)/?$')
    if not scheme then
        Addresses.fail(string.format('%s "%s" is an origin, a scheme and a host with an optional port, such as "https://example.com" or "https://*.example.com".', what, origin))
    end
    local subdomains = host:sub(1, 2) == '*.'
    if subdomains then
        host = host:sub(3)
    end
    if host == '' or host:find('*', 1, true) then
        Addresses.fail(string.format('%s "%s" names a host, whose only wildcard is a leading "*." for its subdomains.', what, origin))
    end
    return {scheme = scheme, host = host, port = port ~= '' and tonumber(port) or Addresses.kDefaultPorts[scheme], subdomains = subdomains}
end

-- Reads the list `allow` of a view, or returns nil when the view allows every address of the web.
function Addresses.checkAllow(allow)
    if allow == nil then
        return nil
    end
    if type(allow) ~= 'table' then
        Addresses.fail(string.format('The option "allow" is a list of origins, not a %s.', type(allow)))
    end
    local origins = {}
    for index, origin in ipairs(allow) do
        origins[index] = Addresses.checkOrigin(origin, string.format('Item %d of "allow"', index))
    end
    return origins
end

return Addresses
