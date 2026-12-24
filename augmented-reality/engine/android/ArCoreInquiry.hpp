#pragma once

#include <memory>
#include <utility>

#include <jni.h>

#include "../ArInquiry.hpp"
#include "ArCoreJava.hpp"

namespace augmented_reality_plugin {

// A question to the Android module, which answers it on the main thread of the system.
class ArCoreInquiry final : public ArInquiry {
  public:
    ArCoreInquiry(std::shared_ptr<ArCoreJava> module, const char* question) : java(std::move(module)), answer(java->ask(question)) {}
    ~ArCoreInquiry() override;

    [[nodiscard]] Answer poll() override;

  private:
    std::shared_ptr<ArCoreJava> java;
    jobject answer;
};

} // namespace augmented_reality_plugin
