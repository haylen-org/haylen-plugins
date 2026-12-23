# The sources of the engine part that every platform shares, which the tests of the plugin compile too.
set(AUGMENTED_REALITY_SHARED ArFeatures.cpp ArHarmonics.cpp ArLight.cpp ArPose.cpp ArPublisher.cpp ArRuntime.cpp ArSession.cpp ArYuvImage.cpp AugmentedRealityEngine.cpp Contract.cpp HeldCallback.cpp)
list(TRANSFORM AUGMENTED_REALITY_SHARED PREPEND "${CMAKE_CURRENT_LIST_DIR}/")
