import SwiftUI
import WidgetKit

// A complication of the summary in each family of the watch face, with the gauge of its value where the summary holds one.
struct WatchCompanionSummaryView: View {
    let entry: WatchCompanionEntry
    @Environment(\.widgetFamily) private var family

    var body: some View {
        if let summary = entry.summary {
            switch family {
            case .accessoryCircular:
                circular(summary)
            case .accessoryCorner:
                Text(summary.text)
                    .widgetLabel {
                        if let fraction = summary.fraction {
                            Gauge(value: fraction) {
                                Text(summary.title)
                            }
                        } else {
                            Text(summary.title)
                        }
                    }
            case .accessoryInline:
                Text("\(summary.title) \(summary.text)")
            default:
                rectangular(summary)
            }
        } else {
            Text("--")
        }
    }

    @ViewBuilder
    func circular(_ summary: WatchCompanionSummary) -> some View {
        if let fraction = summary.fraction {
            Gauge(value: fraction) {
                Text(summary.title)
            } currentValueLabel: {
                Text(summary.text)
            }
            .gaugeStyle(.accessoryCircular)
        } else {
            VStack {
                Text(summary.title)
                    .font(.caption2)
                Text(summary.text)
            }
        }
    }

    func rectangular(_ summary: WatchCompanionSummary) -> some View {
        VStack(alignment: .leading) {
            Text(summary.title)
                .font(.headline)
            Text(summary.text)
            if let fraction = summary.fraction {
                Gauge(value: fraction) {
                    EmptyView()
                }
                .gaugeStyle(.accessoryLinearCapacity)
            }
        }
    }
}
