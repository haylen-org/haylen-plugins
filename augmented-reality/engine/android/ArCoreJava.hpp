#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <haylen/contract/HaylenContract.h>
#include <jni.h>

namespace augmented_reality_plugin {

// Reaches the object `ArCore` of the Android module of the plugin, which holds what ARCore offers to Java alone: whether the device runs it, the prompt of the camera and the install of Google Play Services for AR. Every function runs on the frame thread of the engine, which Java knows.
class ArCoreJava final {
  public:
    explicit ArCoreJava(HaylenObject windowHandles) noexcept : handles(windowHandles) {}
    ArCoreJava(const ArCoreJava&) = delete;
    ArCoreJava& operator=(const ArCoreJava&) = delete;
    ~ArCoreJava();

    // Runs `askSupport` or `askAccess` of the object and returns a global reference to its `ArCoreAnswer`, or null when no activity shows the app. The caller hands it back to `release`.
    [[nodiscard]] jobject ask(const char* question);
    void release(jobject answer) noexcept;

    // The state and the message of an `ArCoreAnswer`.
    [[nodiscard]] int getState(jobject answer);
    [[nodiscard]] std::string getMessage(jobject answer);

    // How far the display turned from its natural orientation, a constant of `android.view.Surface`.
    [[nodiscard]] int getRotation();

    [[nodiscard]] JNIEnv& getEnv() const;

    // The activity that shows the app now, or null.
    [[nodiscard]] jobject getActivity() const;

  private:
    // The machine of Java and the classes of the module with their methods, which the loader of the activity finds, since a thread of native code knows only the classes of the system.
    struct Classes {
        JavaVM* vm = nullptr;
        jclass module = nullptr;
        jclass answer = nullptr;
        jmethodID askSupport = nullptr;
        jmethodID askAccess = nullptr;
        jmethodID getRotation = nullptr;
        jmethodID getState = nullptr;
        jmethodID getMessage = nullptr;
    };

    [[nodiscard]] const Classes& load(JNIEnv& env, jobject activity);
    [[nodiscard]] static jclass findClass(JNIEnv& env, jobject loader, const char* name);

    // Throws an `ArFailure` when Java threw, whose stack goes to logcat.
    static void check(JNIEnv& env);

    HaylenObject handles;
    std::optional<Classes> classes;
};

} // namespace augmented_reality_plugin
