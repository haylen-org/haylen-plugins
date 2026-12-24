#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include "MacosDialogs.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

// The sheets of the dialogs, which `system_dialogs_plugin::MacosDialogs` hands each request to on the main thread of AppKit.
@interface MacosDialogSheets : NSObject

- (instancetype)initWithBridge:(const system_dialogs_plugin::SystemDialogsBridge&)value;
- (void)showMessage:(const system_dialogs_plugin::DialogsRequest&)request call:(uint64_t)call over:(NSWindow*)owner;
- (void)showOpenFiles:(const system_dialogs_plugin::DialogsRequest&)request call:(uint64_t)call over:(NSWindow*)owner;
- (void)showSaveFile:(const system_dialogs_plugin::DialogsRequest&)request call:(uint64_t)call over:(NSWindow*)owner;
- (void)showOpenFolder:(const system_dialogs_plugin::DialogsRequest&)request call:(uint64_t)call over:(NSWindow*)owner;
- (void)showOpenPhotos:(const system_dialogs_plugin::DialogsRequest&)request call:(uint64_t)call over:(NSWindow*)owner;
- (void)cancel:(uint64_t)call;
- (void)close;

@end

@implementation MacosDialogSheets {
    std::optional<system_dialogs_plugin::SystemDialogsBridge> bridge;

    // The alerts and panels that show or wait, by the call that asked for them, so a cancel closes them and a call answers once.
    NSMutableDictionary<NSNumber*, id>* sheets;
    NSMutableArray<NSDictionary*>* queued;
    BOOL showing;
    dispatch_group_t writes;
}

- (instancetype)initWithBridge:(const system_dialogs_plugin::SystemDialogsBridge&)value {
    self = [super init];
    bridge = value;
    sheets = [NSMutableDictionary dictionary];
    queued = [NSMutableArray array];
    writes = dispatch_group_create();
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(sheetEnded) name:NSWindowDidEndSheetNotification object:nil];
    return self;
}

// A closed sheet answers through its completion, which finds the call gone, so nothing answers it twice.
- (void)cancel:(uint64_t)call {
    id shown = sheets[@(call)];
    if (shown == nil) {
        return;
    }
    [sheets removeObjectForKey:@(call)];
    if ([shown isKindOfClass:NSAlert.class]) {
        NSWindow* sheet = ((NSAlert*)shown).window;
        [sheet.sheetParent endSheet:sheet returnCode:NSModalResponseCancel];
        return;
    }
    NSSavePanel* panel = shown;
    if (panel.sheetParent != nil) {
        [panel cancel:nil];
    }
}

// The queue empties first, so no sheet begins while another one closes, and a file that the person saved is always whole.
- (void)close {
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [queued removeAllObjects];
    for (NSNumber* call in sheets.allKeys) {
        [self cancel:call.unsignedLongLongValue];
    }
    dispatch_group_wait(writes, DISPATCH_TIME_FOREVER);
}

// A sheet that the app gave up while it waited never begins.
- (void)queue:(uint64_t)call sheet:(id)sheet over:(NSWindow*)owner handler:(void (^)(NSModalResponse))handler {
    sheets[@(call)] = sheet;
    [queued addObject:@{@"call" : @(call), @"sheet" : sheet, @"owner" : owner, @"handler" : [handler copy]}];
    [self showNext];
}

// The window may show a sheet of an app embedded in this one, or of the app around it, whose end is a notification.
- (void)showNext {
    while (!showing && queued.count > 0) {
        NSDictionary* next = queued.firstObject;
        NSWindow* owner = next[@"owner"];
        if (owner.attachedSheet != nil) {
            return;
        }
        [queued removeObjectAtIndex:0];
        if (sheets[next[@"call"]] == nil) {
            continue;
        }

        showing = YES;
        void (^handler)(NSModalResponse) = next[@"handler"];
        // clang-format off
        void (^completion)(NSModalResponse) = ^(NSModalResponse response) {
            [self ended];
            handler(response);
        };
        // clang-format on
        if ([next[@"sheet"] isKindOfClass:NSAlert.class]) {
            [(NSAlert*)next[@"sheet"] beginSheetModalForWindow:owner completionHandler:completion];
        } else {
            [(NSSavePanel*)next[@"sheet"] beginSheetModalForWindow:owner completionHandler:completion];
        }
    }
}

- (void)ended {
    showing = NO;
    [self sheetEnded];
}

// A sheet ends while AppKit still closes it, so the next one begins on a later turn of the main queue.
- (void)sheetEnded {
    // clang-format off
    dispatch_async(dispatch_get_main_queue(), ^{
        [self showNext];
    });
    // clang-format on
}

// The first button answers Return, and a button named Cancel answers Escape, as in every alert of the Mac.
- (void)showMessage:(const system_dialogs_plugin::DialogsRequest&)request call:(uint64_t)call over:(NSWindow*)owner {
    NSString* title = [MacosDialogSheets text:request.title];
    NSString* text = [MacosDialogSheets text:request.text];
    NSAlert* alert = [[NSAlert alloc] init];
    alert.alertStyle = [MacosDialogSheets styleOf:request.kind];
    alert.messageText = title.length == 0 ? text : title;
    alert.informativeText = title.length == 0 ? @"" : text;
    for (const std::string& label : request.buttons) {
        [alert addButtonWithTitle:[MacosDialogSheets text:label]];
    }

    const auto count = static_cast<NSInteger>(request.buttons.size());
    // clang-format off
    [self queue:call sheet:alert over:owner handler:^(NSModalResponse response) {
        if (![self take:call]) {
            return;
        }
        const NSInteger index = response - NSAlertFirstButtonReturn;
        if (index < 0 || index >= count) {
            bridge->dismissed(call);
            return;
        }
        bridge->button(call, static_cast<std::size_t>(index) + 1);
    }];
    // clang-format on
}

- (void)showOpenFiles:(const system_dialogs_plugin::DialogsRequest&)request call:(uint64_t)call over:(NSWindow*)owner {
    NSOpenPanel* panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = YES;
    panel.canChooseDirectories = NO;
    panel.allowsMultipleSelection = request.multiple;
    panel.message = [MacosDialogSheets text:request.title];
    NSArray<UTType*>* types = [MacosDialogSheets contentTypes:request.filters];
    if (types.count > 0) {
        panel.allowedContentTypes = types;
    }
    [self open:panel call:call over:owner];
}

// The file is written on a queue of its own, so a large file never holds the frames back.
- (void)showSaveFile:(const system_dialogs_plugin::DialogsRequest&)request call:(uint64_t)call over:(NSWindow*)owner {
    NSSavePanel* panel = [NSSavePanel savePanel];
    panel.message = [MacosDialogSheets text:request.title];
    panel.nameFieldStringValue = [MacosDialogSheets text:request.name];
    panel.canCreateDirectories = YES;
    NSArray<UTType*>* types = [MacosDialogSheets contentTypes:request.filters];
    if (types.count > 0) {
        panel.allowedContentTypes = types;
    }

    NSData* data = [NSData dataWithBytes:request.bytes.data() length:request.bytes.size()];
    // clang-format off
    [self queue:call sheet:panel over:owner handler:^(NSModalResponse response) {
        if (response == NSModalResponseOK) {
            [self write:data to:panel.URL call:call];
            return;
        }
        if ([self take:call]) {
            bridge->dismissed(call);
        }
    }];
    // clang-format on
}

- (void)showOpenFolder:(const system_dialogs_plugin::DialogsRequest&)request call:(uint64_t)call over:(NSWindow*)owner {
    NSOpenPanel* panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = NO;
    panel.canChooseDirectories = YES;
    panel.canCreateDirectories = YES;
    panel.allowsMultipleSelection = NO;
    panel.message = [MacosDialogSheets text:request.title];
    // clang-format off
    [self queue:call sheet:panel over:owner handler:^(NSModalResponse response) {
        if (![self take:call]) {
            return;
        }
        if (response != NSModalResponseOK) {
            bridge->dismissed(call);
            return;
        }
        bridge->folder(call, panel.URL.path.UTF8String);
    }];
    // clang-format on
}

// The Mac keeps photos as image files, so the panel of images opens in the Pictures folder.
- (void)showOpenPhotos:(const system_dialogs_plugin::DialogsRequest&)request call:(uint64_t)call over:(NSWindow*)owner {
    NSOpenPanel* panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = YES;
    panel.canChooseDirectories = NO;
    panel.allowsMultipleSelection = request.multiple;
    panel.message = [MacosDialogSheets text:request.title];
    panel.allowedContentTypes = @[ UTTypeImage ];
    panel.directoryURL = [NSFileManager.defaultManager URLsForDirectory:NSPicturesDirectory inDomains:NSUserDomainMask].firstObject;
    [self open:panel call:call over:owner];
}

- (void)open:(NSOpenPanel*)panel call:(uint64_t)call over:(NSWindow*)owner {
    // clang-format off
    [self queue:call sheet:panel over:owner handler:^(NSModalResponse response) {
        if (![self take:call]) {
            return;
        }
        if (response != NSModalResponseOK) {
            bridge->dismissed(call);
            return;
        }
        std::vector<system_dialogs_plugin::SystemDialogsBridge::File> files;
        for (NSURL* url in panel.URLs) {
            files.push_back({.name = url.lastPathComponent.UTF8String, .path = url.path.UTF8String});
        }
        bridge->files(call, files);
    }];
    // clang-format on
}

- (void)write:(NSData*)data to:(NSURL*)url call:(uint64_t)call {
    // clang-format off
    dispatch_group_async(writes, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSError* error = nil;
        const BOOL written = [data writeToURL:url options:NSDataWritingAtomic error:&error];
        [self wrote:url call:call error:written ? nil : error];
    });
    // clang-format on
}

// The answer of a save goes back to the main thread, where the dialogs live.
- (void)wrote:(NSURL*)url call:(uint64_t)call error:(NSError*)error {
    // clang-format off
    dispatch_async(dispatch_get_main_queue(), ^{
        [self saved:url call:call error:error];
    });
    // clang-format on
}

- (void)saved:(NSURL*)url call:(uint64_t)call error:(NSError*)error {
    const BOOL waiting = [self take:call];
    if (error != nil) {
        bridge->fail(call, "failed", std::string("The file could not be written. ") + error.localizedDescription.UTF8String);
        return;
    }
    if (waiting) {
        bridge->saved(call, {.name = url.lastPathComponent.UTF8String, .path = url.path.UTF8String});
    }
}

// Forgets the call and tells whether it still waited for its answer, which a cancel of the app takes away.
- (BOOL)take:(uint64_t)call {
    if (sheets[@(call)] == nil) {
        return NO;
    }
    [sheets removeObjectForKey:@(call)];
    return YES;
}

+ (NSAlertStyle)styleOf:(system_dialogs_plugin::DialogsRequest::Kind)kind {
    switch (kind) {
    case system_dialogs_plugin::DialogsRequest::Kind::Info:
        return NSAlertStyleInformational;
    case system_dialogs_plugin::DialogsRequest::Kind::Warning:
        return NSAlertStyleWarning;
    case system_dialogs_plugin::DialogsRequest::Kind::Error:
        return NSAlertStyleCritical;
    }
    return NSAlertStyleInformational;
}

+ (NSString*)text:(const std::string&)value {
    return @(value.c_str());
}

// The content types of the extensions of the filters, none when there are no filters.
+ (NSArray<UTType*>*)contentTypes:(const std::vector<system_dialogs_plugin::DialogsRequest::Filter>&)filters {
    NSMutableArray<UTType*>* types = [NSMutableArray array];
    for (const system_dialogs_plugin::DialogsRequest::Filter& filter : filters) {
        for (const std::string& extension : filter.extensions) {
            UTType* type = [UTType typeWithFilenameExtension:[MacosDialogSheets text:extension]];
            if (type != nil && ![types containsObject:type]) {
                [types addObject:type];
            }
        }
    }
    return types;
}

@end

namespace system_dialogs_plugin {

struct MacosDialogs::State {
    MacosDialogSheets* sheets = nil;
};

MacosDialogs::MacosDialogs(SystemDialogsBridge value) : bridge(std::move(value)), state(std::make_unique<State>()) {
    state->sheets = [[MacosDialogSheets alloc] initWithBridge:bridge];
}

MacosDialogs::~MacosDialogs() {
    [state->sheets close];
}

void MacosDialogs::show(std::uint64_t call, DialogsRequest request) {
    const HaylenPlatformNativeHandlesHandles handles = bridge.getHandles();
    if (handles.window == 0) {
        bridge.fail(call, "failed", "The app has no window to show the dialog on.");
        return;
    }

    NSWindow* owner = (__bridge NSWindow*)reinterpret_cast<void*>(static_cast<std::uintptr_t>(handles.window));
    switch (request.method) {
    case DialogsRequest::Method::Message:
        [state->sheets showMessage:request call:call over:owner];
        return;
    case DialogsRequest::Method::OpenFiles:
        [state->sheets showOpenFiles:request call:call over:owner];
        return;
    case DialogsRequest::Method::SaveFile:
        [state->sheets showSaveFile:request call:call over:owner];
        return;
    case DialogsRequest::Method::OpenFolder:
        [state->sheets showOpenFolder:request call:call over:owner];
        return;
    case DialogsRequest::Method::OpenPhotos:
        [state->sheets showOpenPhotos:request call:call over:owner];
        return;
    }
}

void MacosDialogs::cancel(std::uint64_t call) {
    [state->sheets cancel:call];
}

} // namespace system_dialogs_plugin
