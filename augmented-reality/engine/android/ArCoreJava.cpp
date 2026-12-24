#include "ArCoreJava.hpp"

#include <string_view>

#include <haylen/contract/c/HaylenPlatform.h>

#include "../ArFailure.hpp"

namespace augmented_reality_plugin {

ArCoreJava::~ArCoreJava() {
    if (!classes) {
        return;
    }

    release(classes->module);
    release(classes->answer);
}

jobject ArCoreJava::ask(const char* question) {
    jobject activity = getActivity();
    if (activity == nullptr) {
        return nullptr;
    }

    JNIEnv& env = getEnv();
    const Classes& known = load(env, activity);
    const jmethodID method = std::string_view(question) == "askAccess" ? known.askAccess : known.askSupport;
    jobject local = env.CallStaticObjectMethod(known.module, method);
    check(env);
    jobject answer = env.NewGlobalRef(local);
    env.DeleteLocalRef(local);
    return answer;
}

// The classes know the machine of Java by themselves, since the last reference may leave after the engine stopped. A thread that left Java holds nothing that it could release.
void ArCoreJava::release(jobject answer) noexcept {
    JNIEnv* env = nullptr;
    if (classes->vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_OK) {
        env->DeleteGlobalRef(answer);
    }
}

int ArCoreJava::getState(jobject answer) {
    JNIEnv& env = getEnv();
    const jint state = env.CallIntMethod(answer, classes->getState);
    check(env);
    return state;
}

std::string ArCoreJava::getMessage(jobject answer) {
    JNIEnv& env = getEnv();
    auto* text = static_cast<jstring>(env.CallObjectMethod(answer, classes->getMessage));
    check(env);
    const char* characters = env.GetStringUTFChars(text, nullptr);
    if (characters == nullptr) {
        check(env);
        return {};
    }

    std::string message(characters);
    env.ReleaseStringUTFChars(text, characters);
    env.DeleteLocalRef(text);
    return message;
}

// A tracker exists only after an answer, which loaded the classes.
int ArCoreJava::getRotation() {
    JNIEnv& env = getEnv();
    const jint rotation = env.CallStaticIntMethod(classes->module, classes->getRotation);
    check(env);
    return rotation;
}

JNIEnv& ArCoreJava::getEnv() const {
    HaylenPlatformNativeHandlesHandles current{};
    current.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    static_cast<const HaylenPlatformNativeHandlesTable*>(handles.table)->get(handles.self, &current);
    auto* vm = reinterpret_cast<JavaVM*>(current.javaVm);
    JNIEnv* env = nullptr;
    if (vm == nullptr || vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        throw ArFailure(HAYLEN_RESULT_FAILED, "The plugin \"augmented-reality\" does not reach Java from the thread of the frames of the app.");
    }

    return *env;
}

jobject ArCoreJava::getActivity() const {
    HaylenPlatformNativeHandlesHandles current{};
    current.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    static_cast<const HaylenPlatformNativeHandlesTable*>(handles.table)->get(handles.self, &current);
    return reinterpret_cast<jobject>(current.activity);
}

const ArCoreJava::Classes& ArCoreJava::load(JNIEnv& env, jobject activity) {
    if (classes) {
        return *classes;
    }

    jclass type = env.GetObjectClass(activity);
    jobject loader = env.CallObjectMethod(activity, env.GetMethodID(type, "getClassLoader", "()Ljava/lang/ClassLoader;"));
    check(env);

    Classes found;
    env.GetJavaVM(&found.vm);
    found.module = findClass(env, loader, "com.haylen.plugins.augmentedreality.ArCore");
    found.answer = findClass(env, loader, "com.haylen.plugins.augmentedreality.ArCoreAnswer");
    found.askSupport = env.GetStaticMethodID(found.module, "askSupport", "()Lcom/haylen/plugins/augmentedreality/ArCoreAnswer;");
    check(env);
    found.askAccess = env.GetStaticMethodID(found.module, "askAccess", "()Lcom/haylen/plugins/augmentedreality/ArCoreAnswer;");
    check(env);
    found.getRotation = env.GetStaticMethodID(found.module, "getRotation", "()I");
    check(env);
    found.getState = env.GetMethodID(found.answer, "getState", "()I");
    check(env);
    found.getMessage = env.GetMethodID(found.answer, "getMessage", "()Ljava/lang/String;");
    check(env);
    env.DeleteLocalRef(loader);
    env.DeleteLocalRef(type);
    return classes.emplace(found);
}

jclass ArCoreJava::findClass(JNIEnv& env, jobject loader, const char* name) {
    jclass type = env.GetObjectClass(loader);
    const jmethodID load = env.GetMethodID(type, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring text = env.NewStringUTF(name);
    check(env);
    jobject local = env.CallObjectMethod(loader, load, text);
    check(env);
    auto* found = static_cast<jclass>(env.NewGlobalRef(local));
    env.DeleteLocalRef(local);
    env.DeleteLocalRef(text);
    env.DeleteLocalRef(type);
    return found;
}

void ArCoreJava::check(JNIEnv& env) {
    if (env.ExceptionCheck() == JNI_FALSE) {
        return;
    }

    env.ExceptionDescribe();
    env.ExceptionClear();
    throw ArFailure(HAYLEN_RESULT_FAILED, "The Android part of the plugin \"augmented-reality\" failed. The log of the device, which \"adb logcat\" shows, holds its stack.");
}

} // namespace augmented_reality_plugin
