import SwiftUI

// One item of a screen of the phone, drawn with the control of watchOS of its kind.
struct WatchCompanionItemView: View {
    let link: WatchCompanionLink
    let screen: String
    let item: WatchCompanionScreen.Item

    var body: some View {
        switch item.kind {
        case .text:
            Text(item.text ?? "")
                .font(font)
        case .button:
            Button {
                link.send(screen: screen, item: item.id, kind: .button, on: nil)
            } label: {
                HStack {
                    image
                    labels
                }
            }
        case .toggle:
            Toggle(item.title ?? "", isOn: toggle)
        case .gauge:
            Gauge(value: item.value ?? 0, in: (item.min ?? 0)...(item.max ?? 1)) {
                Text(item.title ?? "")
            } currentValueLabel: {
                Text(item.text ?? "")
            }
            .gaugeStyle(.linearCapacity)
        case .image:
            image
                .accessibilityLabel(item.description ?? "")
        case .link:
            NavigationLink(value: item.screen ?? "") {
                labels
            }
        }
    }

    var font: Font {
        switch item.style ?? .body {
        case .title:
            return .headline
        case .body:
            return .body
        case .caption:
            return .caption
        }
    }

    var labels: some View {
        VStack(alignment: .leading) {
            Text(item.title ?? "")
            if let detail = item.detail {
                Text(detail)
                    .font(.footnote)
                    .foregroundStyle(.secondary)
            }
        }
    }

    @ViewBuilder
    var image: some View {
        if let picture = item.image.flatMap(link.image) {
            Image(uiImage: picture)
                .resizable()
                .scaledToFit()
                .frame(maxHeight: item.kind == .button ? 24 : nil)
        }
    }

    // The state of a toggle, which shows the change of the person at once and sends it to the phone.
    var toggle: Binding<Bool> {
        Binding(
            get: {
                link.isOn(screen: screen, item: item.id) ?? item.on ?? false
            },
            set: { on in
                link.send(screen: screen, item: item.id, kind: .toggle, on: on)
            })
    }
}
