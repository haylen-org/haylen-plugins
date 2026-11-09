#import <AppKit/AppKit.h>

#include "MacTrackpad.hpp"

namespace haptics {

void MacTrackpad::perform(Pattern pattern) {
    const NSHapticFeedbackPattern feedback = pattern == Pattern::Alignment ? NSHapticFeedbackPatternAlignment : NSHapticFeedbackPatternGeneric;
    [NSHapticFeedbackManager.defaultPerformer performFeedbackPattern:feedback performanceTime:NSHapticFeedbackPerformanceTimeNow];
}

} // namespace haptics
