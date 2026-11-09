// Web part of the Firebase Analytics plugin. It logs into the default Firebase app that the web part of the plugin `firebase` initializes, which needs the `measurementId` of the web app in its `webConfig`.
import { getApp } from "https://www.gstatic.com/firebasejs/13.2.0/firebase-app.js";
import { getAnalytics, getGoogleAnalyticsClientId, logEvent, setAnalyticsCollectionEnabled, setConsent, setUserId, setUserProperties } from "https://www.gstatic.com/firebasejs/13.2.0/firebase-analytics.js";

export default class FirebaseAnalyticsPlugin {
    static kConsentNames = { analyticsStorage: "analytics_storage", adStorage: "ad_storage", adUserData: "ad_user_data", adPersonalization: "ad_personalization" };

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    start(context) {
        this.analytics = getAnalytics(getApp());
        setAnalyticsCollectionEnabled(this.analytics, context.parameters.collectionEnabled);

        context.addHandler("logEvent", (params) => this.logEvent(params));
        context.addHandler("setUserId", (params) => this.setUserId(params));
        context.addHandler("setUserProperty", (params) => this.setUserProperty(params));
        context.addHandler("setConsent", (params) => FirebaseAnalyticsPlugin.setConsent(params));
        context.addHandler("setCollectionEnabled", (params) => this.setCollectionEnabled(params));
        context.addHandler("appInstanceId", () => this.appInstanceId());
        context.addHandler("resetAnalyticsData", () => FirebaseAnalyticsPlugin.resetAnalyticsData());
    }

    logEvent(params) {
        if (!params || !params.name) {
            throw FirebaseAnalyticsPlugin.failure('The method "logEvent" needs the name of the event.', "invalidParams");
        }
        logEvent(this.analytics, params.name, params.params || {});
        return null;
    }

    setUserId(params) {
        setUserId(this.analytics, params?.id ?? null);
        return null;
    }

    setUserProperty(params) {
        if (!params || !params.name) {
            throw FirebaseAnalyticsPlugin.failure('The method "setUserProperty" needs the name of the property.', "invalidParams");
        }
        setUserProperties(this.analytics, { [params.name]: params.value ?? null });
        return null;
    }

    static setConsent(params) {
        const consent = {};
        for (const [key, value] of Object.entries(params || {})) {
            if (!FirebaseAnalyticsPlugin.kConsentNames[key] || (value !== "granted" && value !== "denied")) {
                throw FirebaseAnalyticsPlugin.failure(`The consent "${key}" takes "granted" or "denied", for analyticsStorage, adStorage, adUserData and adPersonalization.`, "invalidParams");
            }
            consent[FirebaseAnalyticsPlugin.kConsentNames[key]] = value;
        }
        setConsent(consent);
        return null;
    }

    setCollectionEnabled(params) {
        setAnalyticsCollectionEnabled(this.analytics, params.enabled);
        return { enabled: params.enabled };
    }

    // The web has no app instance, and the client ID of Google Analytics stands in for it.
    async appInstanceId() {
        const id = await getGoogleAnalyticsClientId(this.analytics);
        return { id };
    }

    static resetAnalyticsData() {
        throw FirebaseAnalyticsPlugin.failure("The web keeps the data of Analytics in the cookies of the site, which the page clears itself.", "unsupported");
    }
}
