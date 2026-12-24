#import <AppKit/AppKit.h>

#include "MacTrackpad.hpp"

namespace haptic_feedback_plugin {

void MacTrackpad::perform(Pattern pattern) {
    const NSHapticFeedbackPattern feedback = pattern == Pattern::Alignment ? NSHapticFeedbackPatternAlignment : NSHapticFeedbackPatternGeneric;
    [NSHapticFeedbackManager.defaultPerformer performFeedbackPattern:feedback performanceTime:NSHapticFeedbackPerformanceTimeNow];
}

} // namespace haptic_feedback_plugin
