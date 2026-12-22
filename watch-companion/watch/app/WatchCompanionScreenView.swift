import SwiftUI

// A screen of the phone as a list, with the answer of the phone to the last action under its items.
struct WatchCompanionScreenView: View {
    let link: WatchCompanionLink
    let screen: WatchCompanionScreen?

    var body: some View {
        if let screen {
            List {
                ForEach(screen.items) { item in
                    WatchCompanionItemView(link: link, screen: screen.id, item: item)
                }
                if let answer = link.answer {
                    Text(answer)
                        .font(.footnote)
                        .foregroundStyle(.secondary)
                        .accessibilityIdentifier("answer")
                }
            }
            .navigationTitle(screen.title ?? "")
        } else {
            Text("The phone removed this screen.")
                .multilineTextAlignment(.center)
        }
    }
}
