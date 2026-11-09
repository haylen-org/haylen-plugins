// Web part of the Google Analytics plugin. It loads gtag.js with the measurement ID of the app before the app starts and sends the events of the app to the property of that data stream.
export default class GoogleAnalyticsPlugin {
    static kConsentNames = { analyticsStorage: "analytics_storage", adStorage: "ad_storage", adUserData: "ad_user_data", adPersonalization: "ad_personalization" };

    static kConsentStates = new Set(["granted", "denied"]);

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    // The queue of gtag.js, which keeps the commands that come before the script loads and runs them once it does.
    static gtag() {
        window.dataLayer.push(arguments);
    }

    // Resolves once gtag.js loaded, and rejects when the page cannot load it, such as behind a blocker of trackers, so every call fails with the code `unavailable` instead of keeping events that never leave the page.
    static loadScript(id) {
        return new Promise((resolve, reject) => {
            const script = document.createElement("script");
            script.async = true;
            script.src = "https://www.googletagmanager.com/gtag/js?id=" + encodeURIComponent(id);
            script.onload = resolve;
            script.onerror = () => reject(GoogleAnalyticsPlugin.failure("The page could not load gtag.js of Google Analytics, so it sends no events.", "unavailable"));
            document.head.appendChild(script);
        });
    }

    static consentOf(params) {
        const consent = {};
        for (const [key, value] of Object.entries(params || {})) {
            if (!GoogleAnalyticsPlugin.kConsentNames[key] || !GoogleAnalyticsPlugin.kConsentStates.has(value)) {
                throw GoogleAnalyticsPlugin.failure(`The consent "${key}" takes "granted" or "denied", for analyticsStorage, adStorage, adUserData and adPersonalization.`, "invalidParams");
            }
            consent[GoogleAnalyticsPlugin.kConsentNames[key]] = value;
        }
        return consent;
    }

    static readClientId(id) {
        return new Promise((resolve) => GoogleAnalyticsPlugin.gtag("get", id, "client_id", (value) => resolve({ id: value || null })));
    }

    start(context) {
        const gtag = GoogleAnalyticsPlugin.gtag;
        const id = context.parameters.measurementId;
        const initial = context.parameters.consentDefault;
        if (!GoogleAnalyticsPlugin.kConsentStates.has(initial)) {
            throw new Error(`The parameter "consentDefault" of the plugin "google-analytics" is "granted" or "denied", not "${initial}".`);
        }

        window.dataLayer = window.dataLayer || [];
        gtag("consent", "default", { analytics_storage: initial, ad_storage: initial, ad_user_data: initial, ad_personalization: initial });
        gtag("js", new Date());
        gtag("config", id);
        this.id = id;
        this.loaded = GoogleAnalyticsPlugin.loadScript(id);
        this.loaded.catch((error) => console.warn(error.message));

        context.addHandler("logEvent", (params) => this.logEvent(params));
        context.addHandler("setUserId", (params) => this.setUserId(params));
        context.addHandler("setUserProperties", (params) => this.setUserProperties(params));
        context.addHandler("setConsent", (params) => this.setConsent(params));
        context.addHandler("clientId", () => this.clientId());
    }

    async logEvent(params) {
        if (!params.name) {
            throw GoogleAnalyticsPlugin.failure('The method "logEvent" needs the name of the event.', "invalidParams");
        }
        await this.loaded;
        GoogleAnalyticsPlugin.gtag("event", params.name, params.params || {});
        return null;
    }

    async setUserId(params) {
        await this.loaded;
        GoogleAnalyticsPlugin.gtag("set", { user_id: params.id || null });
        return null;
    }

    async setUserProperties(params) {
        await this.loaded;
        GoogleAnalyticsPlugin.gtag("set", "user_properties", params);
        return null;
    }

    async setConsent(params) {
        const consent = GoogleAnalyticsPlugin.consentOf(params);
        await this.loaded;
        GoogleAnalyticsPlugin.gtag("consent", "update", consent);
        return null;
    }

    async clientId() {
        await this.loaded;
        return GoogleAnalyticsPlugin.readClientId(this.id);
    }
}
