-- Lua API of the AdMob plugin, which an app loads with `require('admob')`. Full-screen ads and the consent forms are screens, so the engine covers the app while they show, and the banner reserves its edge of the safe area, so the interface of the app moves out of its way.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('admob')
local admob = {}

local kEvents = {bannerFailed = true, bannerLoaded = true}

local kPositions = {top = true, bottom = true}

-- Whether the native part runs on this platform. Without it every call fails with the code `noHandler`.
function admob.supported()
    return handle.native
end

-- The ad units of the test ads of Google, which serve test ads without an account.
admob.testUnits = {
    ios = {banner = 'ca-app-pub-3940256099942544/2435281174', interstitial = 'ca-app-pub-3940256099942544/4411468910', rewarded = 'ca-app-pub-3940256099942544/1712485313'},
    android = {banner = 'ca-app-pub-3940256099942544/9214589741', interstitial = 'ca-app-pub-3940256099942544/1033173712', rewarded = 'ca-app-pub-3940256099942544/5224354917'},
}

-- Starts the SDK, which the app does once it may request ads. Returns a promise whose `await` gives `{started = true}`.
function admob.startAsync()
    return handle:callAsync('start')
end

-- Asks the person for consent with the form of the User Messaging Platform when the law asks for it, and returns a promise whose `await` gives `{status, canRequestAds, privacyOptionsRequired}`. The options take `debugGeography`, `'eea'` or `'notEea'`, and `testDeviceIds`, to try the form outside the region where it shows.
function admob.requestConsentAsync(options)
    return handle:openScreenAsync('consent', options or {})
end

-- Returns a promise whose `await` gives the consent that the device holds now, `{status, canRequestAds, privacyOptionsRequired}`, without asking.
function admob.consentStateAsync()
    return handle:callAsync('consentState')
end

-- Shows the privacy options form, which the app offers from its settings when `privacyOptionsRequired` is true. Returns a promise whose `await` gives the consent once the person closes the form.
function admob.showPrivacyOptionsAsync()
    return handle:openScreenAsync('privacyOptions')
end

-- Shows an adaptive banner of the ad unit at the `'bottom'` or `'top'` of the safe area, and moves the safe area out of its way. Returns a promise whose `await` gives `{}` once the banner is placed, while the events `bannerLoaded` and `bannerFailed` tell whether an ad came.
function admob.showBannerAsync(adUnitId, position)
    position = position or 'bottom'
    if not kPositions[position] then
        error(string.format('The position of a banner is "top" or "bottom", not "%s".', tostring(position)), 2)
    end
    return handle:callAsync('showBanner', {adUnitId = adUnitId, position = position})
end

-- Takes the banner away and gives its edge of the safe area back.
function admob.hideBannerAsync()
    return handle:callAsync('hideBanner')
end

-- Loads an interstitial ad, which a later `showInterstitialAsync` presents at once. Returns a promise whose `await` gives `{loaded = true}`, or fails with the code `loadFailed` when no ad came.
function admob.loadInterstitialAsync(adUnitId)
    return handle:callAsync('loadInterstitial', {adUnitId = adUnitId})
end

-- Loads a rewarded ad, which a later `showRewardedAsync` presents at once. Returns a promise whose `await` gives `{loaded = true}`, or fails with the code `loadFailed` when no ad came.
function admob.loadRewardedAsync(adUnitId)
    return handle:callAsync('loadRewarded', {adUnitId = adUnitId})
end

-- Shows the loaded interstitial ad. Returns a promise whose `await` gives `{shown = true, rewarded = false}` once the person closes it, or fails with the code `notLoaded`.
function admob.showInterstitialAsync()
    return handle:openScreenAsync('interstitial')
end

-- Shows the loaded rewarded ad. Returns a promise whose `await` gives `{shown, rewarded, type, amount}` once the person closes it, where `rewarded` tells whether the person earned the reward.
function admob.showRewardedAsync()
    return handle:openScreenAsync('rewarded')
end

-- Calls `listener` with every event named `event` until `options.owner` ends, and returns the connection that stops it. The README lists the events with what each one hands over.
function admob.on(event, listener, options)
    if not kEvents[event] then
        error(string.format('The plugin "admob" has no event "%s". Its events are "bannerFailed" and "bannerLoaded".', tostring(event)), 2)
    end
    return handle:on(event, listener, options)
end

return admob
