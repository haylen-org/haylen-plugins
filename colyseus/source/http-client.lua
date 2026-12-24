-- The HTTP client of a Colyseus client, `client.http`, with the methods of the official SDK, which reaches the routes of the server with the token of `client.auth` in the header `Authorization`. Every request resolves with a table `{raw, data, headers, status}`, where `data` is the decoded JSON of a JSON answer and the text of any other and `raw` is the response of the `http` module, and fails with the code `server` and the status, the error code and the body of the answer in `data` when the server answers with an error status, or with the code `network` when no answer arrives.
local async = require('async')
local http = require('http')
local json = require('json')
local Call = require('colyseus.call')

local HttpClient = {}
HttpClient.__index = HttpClient

HttpClient.kRequestOptions = {headers = true, body = true, query = true, params = true, owner = true, cancel = true, timeout = true}
HttpClient.kTimeout = 60000

function HttpClient.new(client, headers)
    return setmetatable({client = client, headers = headers or {}, authToken = nil}, HttpClient)
end

function HttpClient:get(path, options)
    return self:send('GET', path, options, 'http:get')
end

function HttpClient:post(path, options)
    return self:send('POST', path, options, 'http:post')
end

function HttpClient:put(path, options)
    return self:send('PUT', path, options, 'http:put')
end

function HttpClient:patch(path, options)
    return self:send('PATCH', path, options, 'http:patch')
end

function HttpClient:delete(path, options)
    return self:send('DELETE', path, options, 'http:delete')
end

function HttpClient.checkOptions(options, known, name)
    if options == nil then
        return {}
    end
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), 4)
    end
    for key in pairs(options) do
        if not known[key] then
            error('Unknown option "' .. tostring(key) .. '".', 4)
        end
    end
    return options
end

-- Sends a request to a path of the server. The option `body` is a table that travels as JSON or a string that travels as it is, `headers` adds headers to those of the client, `params` fills the parts of the path that start with `:`, by name or, as a list, in order, and `query` adds the parameters of the query.
function HttpClient:send(method, path, options, name)
    if type(path) ~= 'string' then
        error(string.format('The path of "%s" is a string, not a %s.', name, type(path)), 3)
    end
    options = HttpClient.checkOptions(options, HttpClient.kRequestOptions, name)
    local timeout = Call.timeout(options, HttpClient.kTimeout, name, 4)
    path = HttpClient.withQuery(HttpClient.withParams(path, options.params, name), options.query, name)
    local controller = http.client.controller()
    local call = Call.new(name, function()
        controller:cancel()
    end)

    local headers = {}
    for key, value in pairs(self.headers) do
        headers[string.lower(key)] = value
    end
    for key, value in pairs(options.headers or {}) do
        headers[string.lower(key)] = value
    end
    if self.authToken ~= nil and headers.authorization == nil then
        headers.authorization = 'Bearer ' .. self.authToken
    end
    local body = options.body
    if type(body) == 'table' then
        body = json.encode(next(body) == nil and json.object() or body)
        headers['content-type'] = headers['content-type'] or 'application/json'
    end
    headers.accept = headers.accept or 'application/json'

    local url = self.client:httpEndpoint(path)
    local promise = call:start(timeout, options)
    self.client:track(call)
    if call:isSettled() then
        return promise
    end
    async.spawn(function()
        local response, message = http.client.request({url = url, method = method, headers = headers, body = body, timeoutSeconds = timeout / 1000, controller = controller}):await()
        if response == nil then
            call:reject('network', string.format('The request to "%s" got no answer: %s', url, tostring(message)))
            return
        end
        HttpClient.settle(call, url, response)
    end)
    return promise
end

-- Fills the parts of `path` that start with `:` from `params`, a table by name or a list in the order of the parts.
function HttpClient.withParams(path, params, name)
    if params == nil then
        return path
    end
    if type(params) ~= 'table' then
        error(string.format('The option "params" of "%s" is a table, not a %s.', name, type(params)), 5)
    end
    local index = 0
    return (string.gsub(path, ':([%w_]+)', function(key)
        index = index + 1
        local value = params[key]
        if value == nil then
            value = params[index]
        end
        if value == nil then
            return nil
        end
        return HttpClient.encodeComponent(value)
    end))
end

-- Adds the parameters of `query` to the query of `path`, with their names in order.
function HttpClient.withQuery(path, query, name)
    if query == nil then
        return path
    end
    if type(query) ~= 'table' then
        error(string.format('The option "query" of "%s" is a table, not a %s.', name, type(query)), 5)
    end
    local names = {}
    for key in pairs(query) do
        names[#names + 1] = key
    end
    table.sort(names, function(left, right)
        return tostring(left) < tostring(right)
    end)
    local parts = {}
    for _, key in ipairs(names) do
        parts[#parts + 1] = HttpClient.encodeComponent(key) .. '=' .. HttpClient.encodeComponent(query[key])
    end
    if #parts == 0 then
        return path
    end
    return path .. (string.find(path, '?', 1, true) and '&' or '?') .. table.concat(parts, '&')
end

-- Percent-encodes a value for a part of a path or a query.
function HttpClient.encodeComponent(value)
    return (string.gsub(tostring(value), '[^%w%-%._~]', function(character)
        return string.format('%%%02X', string.byte(character))
    end))
end

function HttpClient.settle(call, url, response)
    local data = response.body
    local contentType = response.headers['content-type'] or ''
    if string.find(contentType, 'json', 1, true) and data ~= '' then
        local ok, decoded = pcall(json.decode, data)
        if not ok then
            call:reject('server', string.format('The server answered "%s" with JSON that does not decode.', url), {status = response.status, body = data})
            return
        end
        data = decoded
    end
    if response.status < 200 or response.status >= 300 then
        local reason = type(data) == 'table' and (data.message or data.error) or nil
        local code = type(data) == 'table' and math.type(data.code) == 'integer' and data.code or response.status
        local message = string.format('The server answered "%s" with the status %d.', url, response.status)
        if type(reason) == 'string' and reason ~= '' then
            message = message .. ' ' .. reason
        end
        call:reject('server', message, {status = response.status, code = code, body = data})
        return
    end
    call:resolve({raw = response, data = data, headers = response.headers, status = response.status})
end

return HttpClient
