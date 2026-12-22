import WidgetKit

// The summary that a complication shows from its date on, or none while the phone sent none.
struct WatchCompanionEntry: TimelineEntry {
    let date: Date
    let summary: WatchCompanionSummary?
}
