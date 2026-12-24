// Web part of the Playgama Bridge plugin. It loads the script of the bridge and initializes it before the app starts, so the app finds the platform, the player and the storage at once. Interstitial and rewarded ads are screens, which the engine covers the app for, and they end when the bridge reports that the ad closed.

// The interstitial and rewarded ads that the app shows, one at a time. The bridge reports each ad as states, loading, opened, rewarded for a rewarded ad, and then closed or failed, which end the screen of the ad.
class AdScreens {
    constructor(bridge) {
        this.bridge = bridge;
        this.showing = null;
        bridge.advertisement.on(bridge.EVENT_NAME.INTERSTITIAL_STATE_CHANGED, (state) => this.changed("interstitial", state));
        bridge.advertisement.on(bridge.EVENT_NAME.REWARDED_STATE_CHANGED, (state) => this.changed("rewarded", state));
    }

    // The bridge ignores an ad while another one is in progress, such as one that the platform shows on its own, so the screen fails at once instead of waiting for states that never come.
    open(kind, params, screen) {
        const advertisement = this.bridge.advertisement;
        const busy = [advertisement.interstitialState, advertisement.rewardedState].some((state) => state === "loading" || state === "opened");
        if (busy) {
            screen.reject(PlaygamaPlugin.failure("The platform shows another ad.", "busy"));
            return;
        }

        this.showing = { kind, screen, rewarded: false };
        screen.signal.addEventListener("abort", () => this.abandon(screen));
        if (kind === "interstitial") {
            advertisement.showInterstitial(params.placement);
            return;
        }
        advertisement.showRewarded(params.placement);
    }

    abandon(screen) {
        if (this.showing && this.showing.screen === screen) {
            this.showing = null;
        }
    }

    changed(kind, state) {
        const showing = this.showing;
        if (!showing || showing.kind !== kind) {
            return;
        }

        if (state === "rewarded") {
            showing.rewarded = true;
            return;
        }

        if (state === "closed") {
            this.showing = null;
            showing.screen.resolve({ shown: true, rewarded: showing.rewarded });
            return;
        }

        if (state === "failed") {
            this.showing = null;
            showing.screen.reject(PlaygamaPlugin.failure("The platform showed no ad.", "showFailed"));
        }
    }
}

export default class PlaygamaPlugin {
    static kMessages = {
        gameReady: "game_ready",
        gameplayStarted: "gameplay_started",
        gameplayStopped: "gameplay_stopped",
        levelStarted: "level_started",
        levelCompleted: "level_completed",
        levelFailed: "level_failed",
        levelPaused: "level_paused",
        levelResumed: "level_resumed",
        inGameLoadingStarted: "in_game_loading_started",
        inGameLoadingStopped: "in_game_loading_stopped",
    };

    static kBannerPositions = new Set(["top", "bottom"]);

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    // The bridge rejects some promises without a reason, so the message of a failure names one only when there is one.
    static reasonOf(error) {
        return error && error.message ? " " + error.message : "";
    }

    static loadScript(source) {
        return new Promise((resolve, reject) => {
            const script = document.createElement("script");
            script.src = source;
            script.onload = resolve;
            script.onerror = () => reject(PlaygamaPlugin.failure(`The script of Playgama Bridge did not load from "${source}".`, "unavailable"));
            document.head.appendChild(script);
        });
    }

    static describePlatform(bridge) {
        return {
            id: bridge.platform.id,
            language: bridge.platform.language,
            tld: bridge.platform.tld,
            payload: bridge.platform.payload,
            audioEnabled: bridge.platform.isAudioEnabled,
            paused: bridge.platform.isPaused,
            deviceType: bridge.device.type,
            interstitialSupported: bridge.advertisement.isInterstitialSupported,
            rewardedSupported: bridge.advertisement.isRewardedSupported,
            bannerSupported: bridge.advertisement.isBannerSupported,
        };
    }

    static describePlayer(bridge) {
        return {
            authorizationSupported: bridge.player.isAuthorizationSupported,
            authorized: bridge.player.isAuthorized,
            guest: bridge.player.isGuest,
            id: bridge.player.id,
            name: bridge.player.name,
            photos: bridge.player.photos,
        };
    }

    static async sendMessage(bridge, params) {
        const message = PlaygamaPlugin.kMessages[params.name];
        if (!message) {
            throw PlaygamaPlugin.failure(`The message "${params.name}" is not one of ${Object.keys(PlaygamaPlugin.kMessages).join(", ")}.`, "invalidParams");
        }

        try {
            await bridge.platform.sendMessage(message);
        } catch (error) {
            throw PlaygamaPlugin.failure(`The platform refused the message "${params.name}".${PlaygamaPlugin.reasonOf(error)}`, "refused");
        }
        return null;
    }

    static async authorizePlayer(bridge) {
        try {
            await bridge.player.authorize();
        } catch (error) {
            throw PlaygamaPlugin.failure(`The platform did not sign the player in.${PlaygamaPlugin.reasonOf(error)}`, "authorizationFailed");
        }
        return PlaygamaPlugin.describePlayer(bridge);
    }

    static showBanner(bridge, params) {
        if (!PlaygamaPlugin.kBannerPositions.has(params.position)) {
            throw PlaygamaPlugin.failure(`The position "${params.position}" of a banner is "top" or "bottom".`, "invalidParams");
        }

        bridge.advertisement.showBanner(params.position, params.placement);
        return null;
    }

    static async storageGet(bridge, params) {
        const value = await bridge.storage.get(params.key, false);
        return { value: value ?? null };
    }

    static async storageSet(bridge, params) {
        await bridge.storage.set(params.key, params.value);
        return null;
    }

    static async storageDelete(bridge, params) {
        await bridge.storage.delete(params.key);
        return null;
    }

    async start(context) {
        await PlaygamaPlugin.loadScript(context.parameters.bridgeUrl);
        const bridge = window.bridge;
        await bridge.initialize();

        bridge.platform.on(bridge.EVENT_NAME.PAUSE_STATE_CHANGED, (paused) => context.emit("pauseChanged", { paused }));
        bridge.platform.on(bridge.EVENT_NAME.AUDIO_STATE_CHANGED, (enabled) => context.emit("audioChanged", { enabled }));
        bridge.advertisement.on(bridge.EVENT_NAME.BANNER_STATE_CHANGED, (state) => context.emit("bannerChanged", { state }));

        context.addHandler("platform", () => PlaygamaPlugin.describePlatform(bridge));
        context.addHandler("player", () => PlaygamaPlugin.describePlayer(bridge));
        context.addHandler("authorizePlayer", () => PlaygamaPlugin.authorizePlayer(bridge));
        context.addHandler("sendMessage", (params) => PlaygamaPlugin.sendMessage(bridge, params));
        context.addHandler("showBanner", (params) => {
            PlaygamaPlugin.showBanner(bridge, params);
            banner = true;
            return null;
        });
        // The banner ends with the app that showed it, while the plugin lives as long as the page.
        let banner = false;
        context.on("appStopping", () => {
            if (banner) {
                banner = false;
                bridge.advertisement.hideBanner();
            }
        });
        context.addHandler("hideBanner", () => {
            banner = false;
            bridge.advertisement.hideBanner();
            return null;
        });
        context.addHandler("storageGet", (params) => PlaygamaPlugin.storageGet(bridge, params));
        context.addHandler("storageSet", (params) => PlaygamaPlugin.storageSet(bridge, params));
        context.addHandler("storageDelete", (params) => PlaygamaPlugin.storageDelete(bridge, params));

        const ads = new AdScreens(bridge);
        context.addScreen("interstitial", (params, screen) => ads.open("interstitial", params, screen));
        context.addScreen("rewarded", (params, screen) => ads.open("rewarded", params, screen));
    }
}
