-- Plugin Lab: one card per plugin of the folder, with a button for each capability, and a log of what every call answered, so the plugins are checked on each platform from one app.
local bridge = require('haylen.bridge')
local haylen = require('haylen')
local json = require('json')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local admob = require('admob')
local analytics = require('firebase-analytics')
local crashlytics = require('firebase-crashlytics')
local firebase = require('firebase')
local googleAnalytics = require('google-analytics')
local messaging = require('firebase-messaging')
local localNotifications = require('local-notifications')
local playgama = require('playgama')
local revenuecat = require('revenuecat')
local tracking = require('app-tracking-transparency')

local Lab = {}
Lab.__index = Lab

local kMaxLines = 60

function Lab.new()
    return setmetatable({lines = {}, titles = {}}, Lab)
end

-- Writes a line at the end of the log, which keeps its last lines.
function Lab:log(text)
    print(text)
    table.insert(self.lines, text)
    if #self.lines > kMaxLines then
        table.remove(self.lines, 1)
    end
    local labels = {}
    for index, line in ipairs(self.lines) do
        labels[index] = ui.label{text = line, font = 'caption', wrap = true}
    end
    self.gui:replaceChildren('lines', {ui.column{gap = 6, children = labels}})
    self.gui:command('log', 'scrollTo', {offset = 1e9, animated = false})
end

-- Awaits the promise that `start` returns and logs its answer, or the message and the code of its failure, under the name of the action.
function Lab:report(name, start)
    local result, message, failure = start():await()
    if message == nil then
        self:log(string.format('%s: %s', name, result == nil and 'nil' or json.encode(result)))
        return
    end

    self:log(string.format('%s failed: %s (%s)', name, message, tostring(failure and failure.code)))
end

function Lab:try(name, start)
    haylen.spawn(function() self:report(name, start) end, {owner = self})
end

function Lab:section(title, available, actions)
    table.insert(self.titles, title)
    local buttons = {}
    for index, action in ipairs(actions) do
        buttons[index] = ui.button{text = action[1], onClick = function() self:try(title .. ' ' .. action[1], action[2]) end}
    end
    return ui.card{ui.column{
        gap = 12,
        ui.label{text = title, font = 'heading'},
        ui.label{text = available and 'The native part runs here.' or 'No native part on "' .. haylen.platform .. '", so the calls fail with "noHandler".', color = 'textMuted', font = 'caption', wrap = true},
        ui.row{gap = 12, wrap = true, children = buttons},
    }}
end

function Lab:enter()
    local units = admob.testUnits[haylen.platform] or admob.testUnits.android
    local sections = {
        self:section('Firebase', firebase.supported(), {
            {'App', firebase.appAsync},
            {'Collect data', function() return firebase.setDataCollectionAsync(true) end},
        }),
        self:section('Analytics', analytics.supported(), {
            {'Log event', function() return analytics.logEventAsync('lab_opened', {screen = 'lab', count = 1}) end},
            {'User', function() return analytics.setUserIdAsync('lab-user') end},
            {'Consent', function() return analytics.setConsentAsync({analyticsStorage = 'granted', adStorage = 'denied'}) end},
            {'Instance ID', analytics.appInstanceIdAsync},
        }),
        self:section('Crashlytics', crashlytics.supported(), {
            {'Log', function() return crashlytics.logAsync('The lab pressed a button.') end},
            {'Keys', function() return crashlytics.setCustomKeysAsync({level = 3, mode = 'lab', sound = true}) end},
            {'Record error', function() return crashlytics.recordErrorAsync('An error that the lab records.', {{source = 'source/main.lua', line = 1, ['function'] = 'lab'}}) end},
            {'Crashed before', crashlytics.didCrashOnPreviousExecutionAsync},
        }),
        self:section('Notifications', localNotifications.supported(), {
            {'Permission', function() return localNotifications.permissionAsync() end},
            {'Request', function() return localNotifications.requestPermissionAsync() end},
            {'Schedule', function() return localNotifications.scheduleAsync({id = 'lab', title = 'Plugin Lab', body = 'A notification of the lab.', seconds = 5}) end},
            {'Pending', localNotifications.pendingAsync},
        }),
        self:section('Messaging', messaging.supported(), {
            {'Add the device', messaging.addDeviceAsync},
            {'Remove the device', messaging.removeDeviceAsync},
            {'Subscribe', function() return messaging.subscribeAsync('lab') end},
        }),
        self:section('AdMob', admob.supported(), {
            {'Consent', function() return admob.requestConsentAsync({debugGeography = 'eea'}) end},
            {'Start', admob.startAsync},
            {'Banner', function() return admob.showBannerAsync(units.banner, 'bottom') end},
            {'Hide banner', admob.hideBannerAsync},
            {'Load interstitial', function() return admob.loadInterstitialAsync(units.interstitial) end},
            {'Interstitial', admob.showInterstitialAsync},
            {'Load rewarded', function() return admob.loadRewardedAsync(units.rewarded) end},
            {'Rewarded', admob.showRewardedAsync},
        }),
        self:section('RevenueCat', revenuecat.supported(), {
            {'Customer', revenuecat.customerInfoAsync},
            {'Offerings', revenuecat.offeringsAsync},
            {'Restore', revenuecat.restorePurchasesAsync},
        }),
        self:section('Tracking', tracking.supported(), {
            {'Permission', function() return tracking.permissionAsync() end},
            {'Request', function() return tracking.requestPermissionAsync() end},
            {'Advertising ID', tracking.advertisingIdAsync},
        }),
        self:section('Playgama', playgama.supported(), {
            {'Platform', playgama.platformAsync},
            {'Game ready', function() return playgama.sendMessageAsync('gameReady') end},
            {'Interstitial', playgama.showInterstitialAsync},
            {'Rewarded', playgama.showRewardedAsync},
            {'Save', function() return playgama.storageSetAsync('lab', 'saved') end},
            {'Load', function() return playgama.storageGetAsync('lab') end},
        }),
        self:section('Google Analytics', googleAnalytics.supported(), {
            {'Log event', function() return googleAnalytics.logEventAsync('lab_opened', {screen = 'lab'}) end},
            {'Client ID', googleAnalytics.clientIdAsync},
        }),
    }

    self.gui = ui.mount(ui.safeArea{ui.column{
        gap = 16,
        padding = 24,
        ui.label{text = 'Plugin Lab on "' .. haylen.platform .. '"', font = 'title'},
        ui.card{ui.scroll{id = 'log', height = 360, ui.column{id = 'lines'}}},
        ui.scroll{height = 1300, ui.column{gap = 20, children = sections}},
    }})

    -- The events of the plugins land in the log too, also the ones that waited for this listener, such as the tap that opened the app.
    messaging.on('messageReceived', function(message) self:log('Message: ' .. json.encode(message)) end, {owner = self})
    messaging.on('messageOpened', function(message) self:log('Opened: ' .. json.encode(message)) end, {owner = self})
    messaging.on('deviceAdded', function(event) self:log('Device added: ' .. event.installationId) end, {owner = self})
    localNotifications.on('opened', function(event) self:log('Notification opened: ' .. json.encode(event)) end, {owner = self})
    admob.on('bannerLoaded', function(event) self:log('Banner loaded: ' .. json.encode(event)) end, {owner = self})
    admob.on('bannerFailed', function(event) self:log('Banner failed: ' .. json.encode(event)) end, {owner = self})
    revenuecat.on('customerInfoChanged', function(info) self:log('Customer info: ' .. json.encode(info)) end, {owner = self})
    playgama.on('pauseChanged', function(event) self:log('Pause: ' .. tostring(event.paused)) end, {owner = self})
    self:log('Sections: ' .. table.concat(self.titles, ', '))
    self:log('Plugins: ' .. json.encode(bridge.plugins()))
    self:runChecks(units)
end

-- Runs, one after another, every call that needs no answer of a person, so one start of the lab checks each plugin on its platform. Prompts, consent forms, full-screen ads and purchases wait for a person, so they stay behind their buttons.
function Lab:runChecks(units)
    local checks = {
        {'Firebase app', firebase.appAsync},
        {'Analytics event', function() return analytics.logEventAsync('lab_checked', {count = 1, ready = true}) end},
        {'Analytics instance', analytics.appInstanceIdAsync},
        {'Crashlytics keys', function() return crashlytics.setCustomKeysAsync({lab = true}) end},
        {'Crashlytics error', function() return crashlytics.recordErrorAsync('The lab records an error.') end},
        {'Crashed before', crashlytics.didCrashOnPreviousExecutionAsync},
        {'Notifications permission', function() return localNotifications.permissionAsync() end},
        {'Notifications pending', localNotifications.pendingAsync},
        {'Messaging device', messaging.addDeviceAsync},
        {'AdMob consent', admob.consentStateAsync},
        {'AdMob start', admob.startAsync},
        {'AdMob banner', function() return admob.showBannerAsync(units.banner, 'bottom') end},
        {'AdMob interstitial', function() return admob.loadInterstitialAsync(units.interstitial) end},
        {'AdMob rewarded', function() return admob.loadRewardedAsync(units.rewarded) end},
        {'RevenueCat customer', revenuecat.customerInfoAsync},
        {'RevenueCat offerings', revenuecat.offeringsAsync},
        {'Tracking permission', function() return tracking.permissionAsync() end},
        {'Playgama platform', playgama.platformAsync},
        {'Playgama save', function() return playgama.storageSetAsync('lab', 'saved') end},
        {'Playgama load', function() return playgama.storageGetAsync('lab') end},
        {'Google Analytics event', function() return googleAnalytics.logEventAsync('lab_checked') end},
        {'Google Analytics client', googleAnalytics.clientIdAsync},
    }
    haylen.spawn(function()
        for _, check in ipairs(checks) do
            self:report(check[1], check[2])
        end
        self:log('The checks ended.')
    end, {owner = self})
end

scene.push(Lab.new())
