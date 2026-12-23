#import <ARKit/ARKit.h>

NS_ASSUME_NONNULL_BEGIN

// Collects what a session of ARKit tells of its anchors between two frames of the app, which the tracker takes on the same main thread.
@interface HaylenArSessionDelegate : NSObject <ARSessionDelegate>

// The error that stopped the session for good.
@property(nonatomic, readonly, nullable) NSError* failure;

// The newest state of every anchor that ARKit added or changed since the last call, by its identifier.
- (NSDictionary<NSUUID*, ARAnchor*>*)takeChanged;

// The identifiers of the anchors that ARKit removed since the last call.
- (NSSet<NSUUID*>*)takeRemoved;

@end

NS_ASSUME_NONNULL_END
