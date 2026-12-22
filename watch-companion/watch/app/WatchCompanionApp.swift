import SwiftUI

// The watch app of the plugin, which shows the screens that the Lua of the phone describes, from the first screen of the list.
@main
struct WatchCompanionApp: App {
    @State private var link = WatchCompanionLink()

    var body: some Scene {
        WindowGroup {
            NavigationStack {
                WatchCompanionRootView(link: link)
                    .navigationDestination(for: String.self) { id in
                        WatchCompanionScreenView(link: link, screen: link.screen(id))
                    }
            }
        }
    }
}
