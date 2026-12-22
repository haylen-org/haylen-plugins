-- The authentication of a client, `client.auth`, through the routes `/auth` of the server. The token of the signed-in user lives in the HTTP client, which sends it with every request and every join, and in the storage of the app, so the next start of the app signs in with it again.
local async = require('async')
local log = require('haylen.log')
local signal = require('haylen.signal')
local storage = require('haylen.storage')

local Auth = {}

Auth.kListenOptions = {owner = true}
Auth.kEvents = {change = true}

function Auth.__index(self, key)
    if key == 'token' then
        return rawget(self, 'http').authToken
    end
    return Auth[key]
end

function Auth.__newindex(self, key, value)
    if key ~= 'token' then
        error(string.format('The authentication of a Colyseus client has no property "%s" to set.', tostring(key)), 2)
    end
    if value ~= nil and type(value) ~= 'string' then
        error(string.format('The token of the authentication is a string or nil, not a %s.', type(value)), 2)
    end
    rawset(self, 'tokenSet', true)
    rawget(self, 'http').authToken = value
end

-- Makes the authentication of the HTTP client `http` and starts to read the token that the storage keeps.
function Auth.new(http)
    local auth = setmetatable({}, Auth)
    rawset(auth, 'http', http)
    rawset(auth, 'settings', {path = '/auth', key = 'colyseus-auth-token'})
    rawset(auth, 'changeSignal', signal.newSignal())
    rawset(auth, 'initialized', false)
    rawset(auth, 'tokenSet', false)
    rawset(auth, 'loaded', async.promise(function()
        local token = storage.readTextAsync(auth.settings.key):await()
        if token ~= nil and token ~= '' and not auth.tokenSet then
            http.authToken = token
        end
    end))
    return auth
end

-- Listens to `change`, which tells `{user, token}` after every sign-in, registration and sign-out, and returns its `Connection`. The first listener also hears the user of the token that the app kept, or `{}` without one.
function Auth:on(event, listener, options)
    if not Auth.kEvents[event] then
        error('The authentication has no event "' .. tostring(event) .. '". Its event is "change".', 2)
    end
    if type(listener) ~= 'function' then
        error('The listener of "auth:on" is a function, not a ' .. type(listener) .. '.', 2)
    end
    options = options or {}
    if type(options) ~= 'table' then
        error(string.format('The options of "auth:on" are a table, not a %s.', type(options)), 2)
    end
    for key in pairs(options) do
        if not Auth.kListenOptions[key] then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    local connection = self.changeSignal:connect(listener, {owner = options.owner})
    if not self.initialized then
        rawset(self, 'initialized', true)
        async.spawn(function()
            local data = self:userDataAsync():await()
            if data ~= nil then
                data.token = self.token
                self:emitChange(data)
            else
                self.changeSignal:emit({token = self.token})
            end
        end)
    end
    return connection
end

-- Resolves with the data of the signed-in user, `{user}`, or fails with the code `unauthenticated` without a token.
function Auth:userDataAsync(options)
    return async.promise(function()
        self.loaded:await()
        if self.token == nil then
            error({code = 'unauthenticated', message = 'No user signed in to the Colyseus server.'}, 0)
        end
        return Auth.answer(self.http:getAsync(self.settings.path .. '/userdata', options):await())
    end)
end

function Auth:registerWithEmailAndPasswordAsync(email, password, extra, options)
    Auth.checkText(email, 'email', 'auth:registerWithEmailAndPasswordAsync')
    Auth.checkText(password, 'password', 'auth:registerWithEmailAndPasswordAsync')
    return self:signInAsync('/register', {email = email, password = password, options = extra}, options)
end

function Auth:signInWithEmailAndPasswordAsync(email, password, options)
    Auth.checkText(email, 'email', 'auth:signInWithEmailAndPasswordAsync')
    Auth.checkText(password, 'password', 'auth:signInWithEmailAndPasswordAsync')
    return self:signInAsync('/login', {email = email, password = password}, options)
end

function Auth:signInAnonymouslyAsync(extra, options)
    return self:signInAsync('/anonymous', {options = extra}, options)
end

-- Asks the server to send the email that resets the password, and resolves with its answer.
function Auth:sendPasswordResetEmailAsync(email, options)
    Auth.checkText(email, 'email', 'auth:sendPasswordResetEmailAsync')
    local request = self.http:postAsync(self.settings.path .. '/forgot-password', Auth.withBody(options, {email = email}, 3))
    return async.promise(function()
        return Auth.answer(request:await())
    end)
end

-- Fails with the code `unsupported`, since a provider signs in through a window of the browser that sends its answer to the page that opened it, which an app of the engine is not.
function Auth:signInWithProviderAsync(providerName)
    if type(providerName) ~= 'string' or providerName == '' then
        error('The provider of "auth:signInWithProviderAsync" is a name, such as "discord".', 2)
    end
    return async.promise(function()
        error({code = 'unsupported', message = string.format('Signing in with "%s" needs the window of a browser that answers the page that opened it, which an app of Haylen is not. Sign in on the server with the provider and hand the app its token through "auth.token".', providerName)}, 0)
    end)
end

-- Signs the user out, forgets the token and tells the listeners of `change`.
function Auth:signOutAsync()
    return async.promise(function()
        self:emitChange({}, true)
    end)
end

function Auth:signInAsync(route, body, options)
    local request = self.http:postAsync(self.settings.path .. route, Auth.withBody(options, body, 4))
    return async.promise(function()
        local data = Auth.answer(request:await())
        if type(data) ~= 'table' or type(data.token) ~= 'string' then
            error({code = 'server', message = 'The Colyseus server answered a sign-in without a token.', data = data}, 0)
        end
        self:emitChange(data)
        return data
    end)
end

function Auth.answer(response, message, failure)
    if response == nil then
        error(failure or {code = 'network', message = message}, 0)
    end
    return response.data
end

-- Adds the body of a call to its options, raising at the caller `level` levels up.
function Auth.withBody(options, body, level)
    if options ~= nil and type(options) ~= 'table' then
        error(string.format('The options of an authentication call are a table, not a %s.', type(options)), level)
    end
    local merged = {body = body}
    for key, value in pairs(options or {}) do
        if key == 'body' then
            error('Unknown option "body".', level)
        end
        merged[key] = value
    end
    return merged
end

function Auth.checkText(value, name, method)
    if type(value) ~= 'string' or value == '' then
        error(string.format('The %s of "%s" is a text, not a %s.', name, method, type(value)), 3)
    end
end

-- Keeps the token of `data`, or forgets it when `signedOut`, and tells the listeners of `change`.
function Auth:emitChange(data, signedOut)
    if signedOut then
        rawset(self, 'tokenSet', true)
        self.http.authToken = nil
        storage.removeAsync(self.settings.key):catch(function(message)
            log.warning('The token of the Colyseus server could not be removed from the storage. ' .. tostring(message))
        end)
    elseif data.token ~= nil then
        rawset(self, 'tokenSet', true)
        self.http.authToken = data.token
        storage.writeTextAsync(self.settings.key, data.token):catch(function(message)
            log.warning('The token of the Colyseus server could not be kept in the storage. ' .. tostring(message))
        end)
    end
    self.changeSignal:emit({user = data.user, token = self.token})
end

return Auth
