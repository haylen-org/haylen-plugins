import SwiftUI
import WidgetKit

// The complications of the watch app and its widget of the Smart Stack, which show the summary that the Lua of the phone sent last.
@main
struct WatchCompanionWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: "WatchCompanionSummary", provider: WatchCompanionTimeline()) { entry in
            WatchCompanionSummaryView(entry: entry)
                .containerBackground(.fill.tertiary, for: .widget)
        }
        .configurationDisplayName("Summary")
        .description("The summary of the app of the phone.")
        .supportedFamilies([.accessoryCircular, .accessoryCorner, .accessoryInline, .accessoryRectangular])
    }
}
