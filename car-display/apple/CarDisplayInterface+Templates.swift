import CarPlay
import MapKit
import UIKit

// The templates of CarPlay that the descriptions of the app build, which the module checked before they cross the bridge, and the delegates of those templates, which send the events of the person to the app.
extension CarDisplayInterface: CPTabBarTemplateDelegate, CPMapTemplateDelegate, CPSearchTemplateDelegate, CPPointOfInterestTemplateDelegate, CPNowPlayingTemplateObserver {
    func image(_ value: Any?) -> UIImage? {
        guard let data = value as? Data else {
            return nil
        }

        return UIImage(data: data, scale: scale)
    }

    func build(_ template: CarDisplayTemplate) -> CPTemplate {
        let description = template.fields
        let id = template.id
        let built: CPTemplate = switch template.kind {
        case .list:
            list(description, id: id)
        case .grid:
            grid(description, id: id)
        case .tabs:
            tabs(template)
        case .information:
            information(description, id: id)
        case .pointsOfInterest:
            pointsOfInterest(description, id: id)
        case .map:
            map(description, id: id)
        case .search:
            search()
        case .voiceControl:
            voiceControl(description, id: id)
        case .alert:
            alert(description, id: id)
        case .actionSheet:
            actionSheet(description, id: id)
        case .nowPlaying:
            nowPlaying(description)
        }
        built.userInfo = ["id": id]
        built.tabTitle = description["tabTitle"] as? String
        built.tabImage = image(description["tabImage"])
        return built
    }

    // Changes a template that the car shows to its new description, in place where CarPlay allows it, or shows a template built again over the others.
    func refresh(_ template: CPTemplate, with update: CarDisplayTemplate) {
        let description = update.fields
        let id = update.id
        switch template {
        case let list as CPListTemplate:
            list.updateSections(sections(description, id: id))
            list.emptyViewTitleVariants = [description["emptyText"] as? String].compactMap { $0 }
            list.trailingNavigationBarButtons = barButtons(description["actions"], template: id)
        case let grid as CPGridTemplate:
            grid.updateGridButtons(gridButtons(description, id: id))
            grid.trailingNavigationBarButtons = barButtons(description["actions"], template: id)
        case let tabs as CPTabBarTemplate:
            tabs.updateTemplates(update.tabs.map(build))
            select(description["selected"] as? String, in: tabs)
        case let information as CPInformationTemplate:
            information.title = description["title"] as? String ?? ""
            information.items = informationItems(description)
            information.actions = textButtons(description["actions"], template: id)
        case let points as CPPointOfInterestTemplate:
            points.setPointsOfInterest(places(description, id: id), selectedIndex: NSNotFound)
        case let map as CPMapTemplate:
            fill(map, with: description, id: id)
        case is CPSearchTemplate:
            searches.removeValue(forKey: id)?(searchItems(description, id: id))
        case let voice as CPVoiceControlTemplate:
            if !refresh(voice, with: description, id: id) {
                show(update)
            }
        case let playing as CPNowPlayingTemplate:
            playing.isUpNextButtonEnabled = description["upNext"] as? Bool ?? false
            playing.isAlbumArtistButtonEnabled = description["albumArtist"] as? Bool ?? false
        default:
            show(update)
        }
    }

    private func list(_ description: [String: Any], id: String) -> CPListTemplate {
        let template = CPListTemplate(title: description["title"] as? String, sections: sections(description, id: id))
        template.emptyViewTitleVariants = [description["emptyText"] as? String].compactMap { $0 }
        template.trailingNavigationBarButtons = barButtons(description["actions"], template: id)
        return template
    }

    private func sections(_ description: [String: Any], id: String) -> [CPListSection] {
        let sections = description["sections"] as? [[String: Any]] ?? []
        return sections.map { section in
            let items = listItems(section["items"], template: id)
            return CPListSection(items: items, header: section["header"] as? String, sectionIndexTitle: nil)
        }
    }

    private func listItems(_ value: Any?, template: String) -> [CPListItem] {
        let items = value as? [[String: Any]] ?? []
        return items.map { item in
            let accessory: CPListItemAccessoryType = item["accessory"] as? String == "disclosure" ? .disclosureIndicator : .none
            let listItem = CPListItem(text: item["text"] as? String, detailText: item["detail"] as? String, image: image(item["image"]), accessoryImage: nil, accessoryType: accessory)
            if let progress = item["progress"] as? Double {
                listItem.playbackProgress = progress
            }
            listItem.isPlaying = item["playing"] as? Bool ?? false
            let id = item["id"] as? String ?? ""
            listItem.handler = { [weak self] _, completion in
                self?.emit("selected", ["template": template, "item": id])
                completion()
            }
            return listItem
        }
    }

    private func grid(_ description: [String: Any], id: String) -> CPGridTemplate {
        let template = CPGridTemplate(title: description["title"] as? String, gridButtons: gridButtons(description, id: id))
        template.trailingNavigationBarButtons = barButtons(description["actions"], template: id)
        return template
    }

    private func gridButtons(_ description: [String: Any], id template: String) -> [CPGridButton] {
        let items = description["items"] as? [[String: Any]] ?? []
        return items.map { item in
            let id = item["id"] as? String ?? ""
            let text = item["text"] as? String ?? ""
            return CPGridButton(titleVariants: [text], image: image(item["image"]) ?? UIImage()) { [weak self] _ in
                self?.emit("selected", ["template": template, "item": id])
            }
        }
    }

    private func tabs(_ tabs: CarDisplayTemplate) -> CPTabBarTemplate {
        let template = CPTabBarTemplate(templates: tabs.tabs.map(build))
        template.delegate = self
        select(tabs.fields["selected"] as? String, in: template)
        return template
    }

    private func select(_ id: String?, in tabs: CPTabBarTemplate) {
        guard let id, let tab = tabs.templates.first(where: { Self.id(of: $0) == id }) else {
            return
        }
        guard #available(iOS 17.0, *) else {
            return
        }

        tabs.select(tab)
    }

    private func information(_ description: [String: Any], id: String) -> CPInformationTemplate {
        let layout: CPInformationTemplateLayout = description["layout"] as? String == "twoColumns" ? .twoColumn : .leading
        return CPInformationTemplate(title: description["title"] as? String ?? "", layout: layout, items: informationItems(description), actions: textButtons(description["actions"], template: id))
    }

    private func informationItems(_ description: [String: Any]) -> [CPInformationItem] {
        let rows = description["rows"] as? [[String: Any]] ?? []
        return rows.map { row in
            CPInformationItem(title: row["title"] as? String, detail: row["detail"] as? String)
        }
    }

    private func pointsOfInterest(_ description: [String: Any], id: String) -> CPPointOfInterestTemplate {
        let template = CPPointOfInterestTemplate(title: description["title"] as? String ?? "", pointsOfInterest: places(description, id: id), selectedIndex: NSNotFound)
        template.pointOfInterestDelegate = self
        return template
    }

    private func places(_ description: [String: Any], id template: String) -> [CPPointOfInterest] {
        let places = description["places"] as? [[String: Any]] ?? []
        return places.map { place in
            let latitude = place["latitude"] as? Double ?? 0
            let longitude = place["longitude"] as? Double ?? 0
            let point = CPPointOfInterest(location: Self.mapItem(latitude: latitude, longitude: longitude), title: place["title"] as? String ?? "", subtitle: place["subtitle"] as? String, summary: place["summary"] as? String, detailTitle: place["title"] as? String, detailSubtitle: place["subtitle"] as? String, detailSummary: place["detail"] as? String, pinImage: image(place["image"]))
            let buttons = textButtons(place["actions"], template: template)
            point.primaryButton = buttons.first
            point.secondaryButton = buttons.dropFirst().first
            point.userInfo = place["id"] as? String
            return point
        }
    }

    private static func mapItem(latitude: Double, longitude: Double) -> MKMapItem {
        if #available(iOS 26.0, *) {
            return MKMapItem(location: CLLocation(latitude: latitude, longitude: longitude), address: nil)
        }
        return MKMapItem(placemark: MKPlacemark(coordinate: CLLocationCoordinate2D(latitude: latitude, longitude: longitude)))
    }

    private func map(_ description: [String: Any], id: String) -> CPMapTemplate {
        let template = CPMapTemplate()
        template.mapDelegate = self
        fill(template, with: description, id: id)
        return template
    }

    // The map shows its first two actions at the leading edge of its bar and the others at the trailing edge.
    private func fill(_ map: CPMapTemplate, with description: [String: Any], id: String) {
        let buttons = barButtons(description["actions"], template: id)
        map.leadingNavigationBarButtons = Array(buttons.prefix(2))
        map.trailingNavigationBarButtons = Array(buttons.dropFirst(2))
        map.mapButtons = mapButtons(description["mapButtons"], template: id)
        map.automaticallyHidesNavigationBar = false
        if description["panning"] as? Bool ?? false {
            map.showPanningInterface(animated: true)
        } else if map.isPanningInterfaceVisible {
            map.dismissPanningInterface(animated: true)
        }
    }

    private func mapButtons(_ value: Any?, template: String) -> [CPMapButton] {
        let buttons = value as? [[String: Any]] ?? []
        return buttons.map { button in
            let id = button["id"] as? String ?? ""
            let mapButton = CPMapButton { [weak self] _ in
                self?.emit("action", ["template": template, "action": id])
            }
            mapButton.image = image(button["image"])
            return mapButton
        }
    }

    private func search() -> CPSearchTemplate {
        let template = CPSearchTemplate()
        template.delegate = self
        return template
    }

    private func searchItems(_ description: [String: Any], id: String) -> [CPListItem] {
        listItems(description["items"], template: id)
    }

    private func voiceControl(_ description: [String: Any], id: String) -> CPVoiceControlTemplate {
        let states = description["states"] as? [[String: Any]] ?? []
        let voiceStates = states.map { state in
            let identifier = state["id"] as? String ?? ""
            let titles = state["titles"] as? [String]
            let repeats = state["repeats"] as? Bool ?? false
            let voiceState = if #available(iOS 27.0, *), let background = image(state["background"]) {
                CPVoiceControlState(identifier: identifier, titleVariants: titles, image: image(state["image"]), backgroundImage: background, repeats: repeats)
            } else {
                CPVoiceControlState(identifier: identifier, titleVariants: titles, image: image(state["image"]), repeats: repeats)
            }
            if #available(iOS 26.4, *) {
                voiceState.actionButtons = buttons(state["actions"], template: id)
            }
            return voiceState
        }
        let template = CPVoiceControlTemplate(voiceControlStates: voiceStates)
        if #available(iOS 26.4, *) {
            fill(template, with: description, id: id)
        }
        template.activateVoiceControlState(withIdentifier: description["state"] as? String ?? "")
        return template
    }

    // The voice control shows its first two actions at the leading edge of its bar and the others at the trailing edge.
    @available(iOS 26.4, *)
    private func fill(_ voice: CPVoiceControlTemplate, with description: [String: Any], id: String) {
        let buttons = barButtons(description["actions"], template: id)
        voice.leadingNavigationBarButtons = Array(buttons.prefix(2))
        voice.trailingNavigationBarButtons = Array(buttons.dropFirst(2))
    }

    // Changes the actions and the state of a voice control template in place, which keeps the states it was made with, and answers false when the description names other states, which a template built again shows.
    private func refresh(_ voice: CPVoiceControlTemplate, with description: [String: Any], id: String) -> Bool {
        let states = description["states"] as? [[String: Any]] ?? []
        guard states.map({ $0["id"] as? String ?? "" }) == voice.voiceControlStates.map(\.identifier) else {
            return false
        }

        if #available(iOS 26.4, *) {
            fill(voice, with: description, id: id)
            for (state, voiceState) in zip(states, voice.voiceControlStates) {
                voiceState.actionButtons = buttons(state["actions"], template: id)
            }
        }
        voice.activateVoiceControlState(withIdentifier: description["state"] as? String ?? "")
        return true
    }

    // The action buttons of a state of the voice control template, each an image with an optional title.
    private func buttons(_ value: Any?, template: String) -> [CPButton] {
        let actions = value as? [[String: Any]] ?? []
        return actions.map { action in
            let id = action["id"] as? String ?? ""
            let button = CPButton(image: image(action["image"]) ?? UIImage()) { [weak self] _ in
                self?.emit("action", ["template": template, "action": id])
            }
            button.title = action["title"] as? String
            button.isEnabled = action["enabled"] as? Bool ?? true
            return button
        }
    }

    private func alert(_ description: [String: Any], id: String) -> CPAlertTemplate {
        CPAlertTemplate(titleVariants: description["titles"] as? [String] ?? [], actions: alertActions(description["actions"], template: id))
    }

    private func actionSheet(_ description: [String: Any], id: String) -> CPActionSheetTemplate {
        CPActionSheetTemplate(title: description["title"] as? String, message: description["message"] as? String, actions: alertActions(description["actions"], template: id))
    }

    private func nowPlaying(_ description: [String: Any]) -> CPNowPlayingTemplate {
        let template = CPNowPlayingTemplate.shared
        template.isUpNextButtonEnabled = description["upNext"] as? Bool ?? false
        template.isAlbumArtistButtonEnabled = description["albumArtist"] as? Bool ?? false
        template.remove(self)
        template.add(self)
        return template
    }

    private func barButtons(_ value: Any?, template: String) -> [CPBarButton] {
        let actions = value as? [[String: Any]] ?? []
        return actions.map { action in
            let id = action["id"] as? String ?? ""
            let handler: (CPBarButton) -> Void = { [weak self] _ in
                self?.emit("action", ["template": template, "action": id])
            }
            if let image = image(action["image"]) {
                return CPBarButton(image: image, handler: handler)
            }
            return CPBarButton(title: action["title"] as? String ?? "", handler: handler)
        }
    }

    private func textButtons(_ value: Any?, template: String) -> [CPTextButton] {
        let actions = value as? [[String: Any]] ?? []
        return actions.map { action in
            let id = action["id"] as? String ?? ""
            let style: CPTextButtonStyle = switch action["style"] as? String {
            case "confirm":
                .confirm
            case "cancel", "destructive":
                .cancel
            default:
                .normal
            }
            return CPTextButton(title: action["title"] as? String ?? "", textStyle: style) { [weak self] _ in
                self?.emit("action", ["template": template, "action": id])
            }
        }
    }

    // An action of an alert or an action sheet also takes the template away, as CarPlay leaves it to the app.
    private func alertActions(_ value: Any?, template: String) -> [CPAlertAction] {
        let actions = value as? [[String: Any]] ?? []
        return actions.map { action in
            let id = action["id"] as? String ?? ""
            let style: CPAlertAction.Style = switch action["style"] as? String {
            case "cancel":
                .cancel
            case "destructive":
                .destructive
            default:
                .default
            }
            return CPAlertAction(title: action["title"] as? String ?? "", style: style) { [weak self] _ in
                self?.emit("action", ["template": template, "action": id])
                self?.takePresentedAway()
            }
        }
    }

    static func id(of template: CPTemplate) -> String {
        (template.userInfo as? [String: Any])?["id"] as? String ?? ""
    }

    func tabBarTemplate(_ tabBarTemplate: CPTabBarTemplate, didSelect selectedTemplate: CPTemplate) {
        emit("tabSelected", ["template": Self.id(of: tabBarTemplate), "tab": Self.id(of: selectedTemplate)])
    }

    func mapTemplateDidBeginPanGesture(_ mapTemplate: CPMapTemplate) {
        beginPan()
    }

    func mapTemplate(_ mapTemplate: CPMapTemplate, didUpdatePanGestureWithTranslation translation: CGPoint, velocity: CGPoint) {
        updatePan(translation)
    }

    func mapTemplate(_ mapTemplate: CPMapTemplate, didEndPanGestureWithVelocity velocity: CGPoint) {
        endPan()
    }

    func mapTemplate(_ mapTemplate: CPMapTemplate, panWith direction: CPMapTemplate.PanDirection) {
        pan(direction)
    }

    // The results of a search wait for the app, which answers with "updateAsync", and a newer text answers the search before it with no results.
    func searchTemplate(_ searchTemplate: CPSearchTemplate, updatedSearchText searchText: String, completionHandler: @escaping ([CPListItem]) -> Void) {
        let id = Self.id(of: searchTemplate)
        searches.removeValue(forKey: id)?([])
        searches[id] = completionHandler
        emit("searchChanged", ["template": id, "text": searchText])
    }

    func searchTemplate(_ searchTemplate: CPSearchTemplate, selectedResult item: CPListItem, completionHandler: @escaping () -> Void) {
        item.handler?(item) {}
        completionHandler()
    }

    func searchTemplateSearchButtonPressed(_ searchTemplate: CPSearchTemplate) {
        emit("searchSubmitted", ["template": Self.id(of: searchTemplate)])
    }

    func pointOfInterestTemplate(_ pointOfInterestTemplate: CPPointOfInterestTemplate, didChangeMapRegion region: MKCoordinateRegion) {
        let center = region.center
        emit("regionChanged", ["template": Self.id(of: pointOfInterestTemplate), "latitude": center.latitude, "longitude": center.longitude, "latitudeSpan": region.span.latitudeDelta, "longitudeSpan": region.span.longitudeDelta])
    }

    func pointOfInterestTemplate(_ pointOfInterestTemplate: CPPointOfInterestTemplate, didSelectPointOfInterest pointOfInterest: CPPointOfInterest) {
        emit("selected", ["template": Self.id(of: pointOfInterestTemplate), "item": pointOfInterest.userInfo as? String ?? ""])
    }

    // CarPlay calls the observers of the now playing template on the main thread, although the protocol names no actor.
    nonisolated func nowPlayingTemplateUpNextButtonTapped(_ nowPlayingTemplate: CPNowPlayingTemplate) {
        MainActor.assumeIsolated {
            emit("action", ["template": Self.id(of: nowPlayingTemplate), "action": "upNext"])
        }
    }

    nonisolated func nowPlayingTemplateAlbumArtistButtonTapped(_ nowPlayingTemplate: CPNowPlayingTemplate) {
        MainActor.assumeIsolated {
            emit("action", ["template": Self.id(of: nowPlayingTemplate), "action": "albumArtist"])
        }
    }
}
