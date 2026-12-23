#import "HaylenArSessionDelegate.h"

@implementation HaylenArSessionDelegate {
    NSMutableDictionary<NSUUID*, ARAnchor*>* changed;
    NSMutableSet<NSUUID*>* removed;
}

- (instancetype)init {
    self = [super init];
    if (self != nil) {
        changed = [NSMutableDictionary dictionary];
        removed = [NSMutableSet set];
    }

    return self;
}

- (NSDictionary<NSUUID*, ARAnchor*>*)takeChanged {
    NSDictionary<NSUUID*, ARAnchor*>* taken = changed;
    changed = [NSMutableDictionary dictionary];
    return taken;
}

- (NSSet<NSUUID*>*)takeRemoved {
    NSSet<NSUUID*>* taken = removed;
    removed = [NSMutableSet set];
    return taken;
}

- (void)keep:(NSArray<ARAnchor*>*)anchors {
    for (ARAnchor* anchor in anchors) {
        changed[anchor.identifier] = anchor;
    }
}

- (void)session:(ARSession*)session didAddAnchors:(NSArray<ARAnchor*>*)anchors {
    [self keep:anchors];
}

- (void)session:(ARSession*)session didUpdateAnchors:(NSArray<ARAnchor*>*)anchors {
    [self keep:anchors];
}

- (void)session:(ARSession*)session didRemoveAnchors:(NSArray<ARAnchor*>*)anchors {
    for (ARAnchor* anchor in anchors) {
        [changed removeObjectForKey:anchor.identifier];
        [removed addObject:anchor.identifier];
    }
}

- (void)session:(ARSession*)session didFailWithError:(NSError*)error {
    _failure = error;
}

// ARKit looks for the room of before once the app is back from the background, so everything that the app placed stays where the person left it.
- (BOOL)sessionShouldAttemptRelocalization:(ARSession*)session {
    return YES;
}

@end
