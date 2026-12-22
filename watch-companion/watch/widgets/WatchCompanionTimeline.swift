import WidgetKit

// The timeline of the complications, one entry with the summary of the app group, which lasts until the watch app gets a new summary and asks WidgetKit to draw them again.
struct WatchCompanionTimeline: TimelineProvider {
    func placeholder(in context: Context) -> WatchCompanionEntry {
        WatchCompanionEntry(date: .now, summary: WatchCompanionSummary(title: "Summary", text: "--", value: nil, min: nil, max: nil))
    }

    func getSnapshot(in context: Context, completion: @escaping (WatchCompanionEntry) -> Void) {
        completion(WatchCompanionEntry(date: .now, summary: WatchCompanionSummary.load() ?? placeholder(in: context).summary))
    }

    func getTimeline(in context: Context, completion: @escaping (Timeline<WatchCompanionEntry>) -> Void) {
        let entry = WatchCompanionEntry(date: .now, summary: WatchCompanionSummary.load())
        completion(Timeline(entries: [entry], policy: .never))
    }
}
