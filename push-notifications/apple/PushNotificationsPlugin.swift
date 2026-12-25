import Foundation
#if os(macOS)
import AppKit
#else
import UIKit
#endif
import UserNotifications

// Native part of the Push Notifications plugin on Apple platforms, built on the Apple Push Notification service. The runtime hands this class the device token and the silent messages through the application delegate, and the plugin `local-notifications`, which owns the delegate of the notification center, hands it the notifications and the taps, which the extension of this file answers. Apple TV shows a notification only as the number on the icon of the app and hands over neither its texts nor a tap, so the app only hears silent messages there.
@objc(PushNotificationsPlugin)
final class PushNotificationsPlugin: NSObject, HaylenPlugin {
    #if os(macOS)
    typealias Application = NSApplication
    #else
    typealias Application = UIApplication
    #endif

    // The subscription outlives the process, so every start asks Apple for the token again, which may have changed.
    private static let subscribedKey = "push-notifications.subscribed"

    private var context: HaylenPluginContext!
    private var waiting: [Int: HaylenReply] = [:]
    private var calls = 0

    #if !os(macOS)
    // The name of the background task of a silent message, and its seconds, a little less than the thirty that the system gives.
    private static let task = "push-notifications.received"
    private static let taskSeconds = 25.0

    private var tasks: [Int: HaylenBackgroundTask] = [:]
    #endif

    private var environment: String {
        context.parameters["apsEnvironment"] as? String ?? context.parameters["macApsEnvironment"] as? String ?? ""
    }

    func start(with context: HaylenPluginContext) {
        self.context = context
        Notifications.addDelegate(self)

        context.addHandler("subscribe") { [unowned self] _, reply in
            self.subscribe(reply)
        }

        context.addHandler("unsubscribe") { _, reply in
            UserDefaults.standard.removeObject(forKey: Self.subscribedKey)
            Application.shared.unregisterForRemoteNotifications()
            reply(true, [:])
            return nil
        }

        if UserDefaults.standard.bool(forKey: Self.subscribedKey) {
            Application.shared.registerForRemoteNotifications()
        }
    }

    // Apple answers every call that waits with one token. Without a connection it answers once the device has one, so a call may wait for long, and the app gives it up with a timeout.
    private func subscribe(_ reply: @escaping HaylenReply) -> HaylenCancel? {
        #if os(macOS) || targetEnvironment(macCatalyst)
        do {
            try context.require(.entitlement("com.apple.developer.aps-environment"))
        } catch let failure as HaylenFailure {
            reply(false, Self.describe(failure))
            return nil
        } catch {
            reply(false, ["message": error.localizedDescription, "code": "failed"])
            return nil
        }
        #endif

        calls += 1
        let call = calls
        waiting[call] = reply
        Application.shared.registerForRemoteNotifications()
        return { [weak self] in
            self?.waiting[call] = nil
        }
    }

    private static func describe(_ failure: HaylenFailure) -> [String: Any] {
        var described: [String: Any] = ["message": failure.message, "code": failure.code ?? "failed"]
        described["data"] = failure.data.flatMap { try? HaylenJson.object($0) }
        return described
    }

    func application(_ application: Application, didRegisterForRemoteNotificationsWithDeviceToken deviceToken: Data) {
        var subscription: [String: Any] = ["service": "apns", "token": deviceToken.map { String(format: "%02x", $0) }.joined(), "environment": environment]
        subscription["topic"] = Bundle.main.bundleIdentifier
        UserDefaults.standard.set(true, forKey: Self.subscribedKey)
        for reply in takeWaiting() {
            reply(true, subscription)
        }
        context.emit("subscribed", payload: subscription, options: .retain)
    }

    func application(_ application: Application, didFailToRegisterForRemoteNotificationsWithError error: Error) {
        let message = "The Apple Push Notification service gave the device no token: \(error.localizedDescription)"
        let replies = takeWaiting()
        if replies.isEmpty {
            NSLog("%@", message)
        }
        for reply in replies {
            reply(false, ["message": message, "code": "unavailable"])
        }
    }

    private func takeWaiting() -> [HaylenReply] {
        defer { waiting = [:] }
        return Array(waiting.values)
    }

    // The keys of the message besides `aps`, which Apple keeps for itself.
    private static func data(of userInfo: [AnyHashable: Any]) -> [String: Any] {
        var data: [String: Any] = [:]
        for (key, value) in userInfo {
            if let name = key as? String, name != "aps" {
                data[name] = value
            }
        }
        return data
    }

    // A message that shows nothing carries no alert, sound or badge.
    private static func isSilent(_ userInfo: [AnyHashable: Any]) -> Bool {
        let aps = userInfo["aps"] as? [String: Any] ?? [:]
        return aps["alert"] == nil && aps["sound"] == nil && aps["badge"] == nil
    }

    #if os(macOS)
    func application(_ application: NSApplication, didReceiveRemoteNotification userInfo: [String: Any]) {
        if Self.isSilent(userInfo) {
            context.emit("received", payload: ["data": Self.data(of: userInfo), "silent": true], options: .retain)
        }
    }
    #else
    // The system calls it for a message with `content-available`, which wakes the app in the background. A message that also shows a notification reaches the app through the notification center.
    func application(_ application: UIApplication, didReceiveRemoteNotification userInfo: [AnyHashable: Any], fetchCompletionHandler completionHandler: @escaping (UIBackgroundFetchResult) -> Void) {
        guard Self.isSilent(userInfo) else {
            completionHandler(.noData)
            return
        }

        context.emit("received", payload: ["data": Self.data(of: userInfo), "silent": true], options: .retain)
        guard application.applicationState == .background, context.parameters["backgroundTask"] as? Bool == true else {
            completionHandler(.newData)
            return
        }
        startTask(completionHandler)
    }

    // The task keeps the app running until it finishes the work of the message, and its end tells the system the result.
    private func startTask(_ completionHandler: @escaping (UIBackgroundFetchResult) -> Void) {
        calls += 1
        let call = calls
        let started = context.startBackgroundTask(Self.task, seconds: Self.taskSeconds) { [weak self] succeeded in
            completionHandler(succeeded ? .newData : .failed)
            Task { @MainActor in
                self?.tasks[call] = nil
            }
        }
        guard let started else {
            completionHandler(.failed)
            return
        }
        tasks[call] = started
    }
    #endif
}

extension PushNotificationsPlugin: NotificationsDelegate {
    private static func isPush(_ notification: UNNotification) -> Bool {
        notification.request.trigger is UNPushNotificationTrigger
    }

    #if os(tvOS)
    // The number of a message of the server reaches the icon while the app is in front as the parameter says.
    func userNotificationCenter(_ center: UNUserNotificationCenter, willPresent notification: UNNotification, withCompletionHandler completionHandler: @escaping (UNNotificationPresentationOptions) -> Void) {
        completionHandler(Self.isPush(notification) && context.parameters["showInForeground"] as? Bool == true ? [.badge] : [])
    }
    #else
    private static func describe(_ notification: UNNotification) -> [String: Any] {
        let content = notification.request.content
        return ["title": content.title, "body": content.body, "data": data(of: content.userInfo), "silent": false]
    }

    // The notifications of the server show in front as the parameter says, and every other notification keeps the options of the plugin that posted it.
    func userNotificationCenter(_ center: UNUserNotificationCenter, willPresent notification: UNNotification, withCompletionHandler completionHandler: @escaping (UNNotificationPresentationOptions) -> Void) {
        guard Self.isPush(notification) else {
            completionHandler([])
            return
        }

        context.emit("received", payload: Self.describe(notification), options: .retain)
        completionHandler(context.parameters["showInForeground"] as? Bool == true ? [.banner, .list, .sound, .badge] : [])
    }

    func userNotificationCenter(_ center: UNUserNotificationCenter, didReceive response: UNNotificationResponse, withCompletionHandler completionHandler: @escaping () -> Void) {
        if Self.isPush(response.notification) && response.actionIdentifier == UNNotificationDefaultActionIdentifier {
            context.emit("opened", payload: Self.describe(response.notification), options: .retain)
        }
        completionHandler()
    }
    #endif
}
