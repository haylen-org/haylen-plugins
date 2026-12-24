#import <AppKit/AppKit.h>

#include "MacosShare.hpp"

#include <utility>

// The delegate of the picker that shows, which calls `ended` once the person picks a service or closes the picker.
@interface MacosSharePicker : NSObject <NSSharingServicePickerDelegate>

@property(nonatomic, copy) NSString* subject;
@property(nonatomic, copy) void (^ended)(BOOL shared, NSString* target);

@end

struct share_sheet_plugin::MacosShare::Showing {
    std::uint64_t call = 0;
    HaylenObject cover{};
    MacosSharePicker* delegate = nil;
    NSSharingServicePicker* picker = nil;
};

@implementation MacosSharePicker

- (void)sharingServicePicker:(NSSharingServicePicker*)sharingServicePicker didChooseSharingService:(NSSharingService*)service {
    if (service != nil && self.subject != nil) {
        service.subject = self.subject;
    }
    // The share lets this delegate go as it ends, so the block runs from a reference of its own.
    void (^ended)(BOOL, NSString*) = self.ended;
    ended(service != nil, service.title != nil ? service.title : @"");
}

@end

namespace share_sheet_plugin {

MacosShare::MacosShare(ShareSheetBridge value) : bridge(std::move(value)) {}

MacosShare::~MacosShare() {
    if (!showing) {
        return;
    }
    showing->picker.delegate = nil;
    [showing->picker close];
    ShareSheetBridge::release(showing->cover);
}

void MacosShare::show(std::uint64_t call, const HaylenPlatformNativeHandlesHandles& handles, ShareRequest request) {
    if (showing) {
        bridge.fail(call, "busy", "The share sheet already shows.");
        return;
    }

    NSMutableArray* items = [NSMutableArray array];
    if (request.text) {
        [items addObject:@(request.text->c_str())];
    }

    NSFileManager* files = NSFileManager.defaultManager;
    NSURL* folder = [files.temporaryDirectory URLByAppendingPathComponent:@"share-sheet" isDirectory:YES];
    [files removeItemAtURL:folder error:nil];
    for (const ShareRequest::File& file : request.files) {
        NSString* name = @(file.name.c_str());
        NSURL* destination = [folder URLByAppendingPathComponent:name];
        NSData* bytes = [NSData dataWithBytes:file.bytes.data() length:file.bytes.size()];
        NSError* error = nil;
        const BOOL created = [files createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:&error];
        if (!created || ![bytes writeToURL:destination options:NSDataWritingAtomic error:&error]) {
            bridge.fail(call, "failed", "The file \"" + file.name + "\" of the share could not be written: " + error.localizedDescription.UTF8String);
            return;
        }
        [items addObject:destination];
    }

    if (request.url) {
        NSURL* url = [NSURL URLWithString:@(request.url->c_str())];
        if (url == nil) {
            bridge.fail(call, "invalidUrl", "The url \"" + *request.url + "\" of the share is not valid.");
            return;
        }
        [items addObject:url];
    }

    // The anchor counts from the top left corner of the window, and AppKit from the bottom left corner of the view.
    NSWindow* owner = (__bridge NSWindow*)reinterpret_cast<void*>(static_cast<std::uintptr_t>(handles.window));
    NSView* view = owner.contentView;
    const NSRect bounds = view.bounds;
    NSRect rect = NSMakeRect(NSMidX(bounds), NSMidY(bounds), 0, 0);
    if (request.anchor) {
        const ShareRequest::Anchor& anchor = *request.anchor;
        const CGFloat x = bounds.origin.x + anchor.x * bounds.size.width;
        const CGFloat y = NSMaxY(bounds) - (anchor.y + anchor.height) * bounds.size.height;
        rect = NSMakeRect(x, y, anchor.width * bounds.size.width, anchor.height * bounds.size.height);
    }

    MacosSharePicker* delegate = [[MacosSharePicker alloc] init];
    delegate.subject = request.title ? @(request.title->c_str()) : nil;
    // clang-format off
    delegate.ended = ^(BOOL shared, NSString* target) {
        end(shared, target.UTF8String);
    };
    // clang-format on
    NSSharingServicePicker* picker = [[NSSharingServicePicker alloc] initWithItems:items];
    picker.delegate = delegate;
    showing = std::make_unique<Showing>(Showing{.call = call, .cover = bridge.cover(), .delegate = delegate, .picker = picker});
    [picker showRelativeToRect:rect ofView:view preferredEdge:NSRectEdgeMinY];
}

void MacosShare::end(bool shared, const std::string& target) {
    const std::unique_ptr<Showing> ended = std::move(showing);
    ShareSheetBridge::release(ended->cover);
    bridge.finish(ended->call, shared, target);
}

} // namespace share_sheet_plugin
