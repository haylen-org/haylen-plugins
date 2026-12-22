import SwiftUI

// The first screen of the list that the phone sent, or a sentence that asks for the app of the phone while the watch has no screens yet.
struct WatchCompanionRootView: View {
    let link: WatchCompanionLink

    var body: some View {
        if let first = link.screens.first {
            WatchCompanionScreenView(link: link, screen: first)
        } else {
            Text("Open the app on the phone to fill this watch app.")
                .multilineTextAlignment(.center)
        }
    }
}
