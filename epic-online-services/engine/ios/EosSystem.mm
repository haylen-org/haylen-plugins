#include "EosSystem.hpp"

#include <eos_ios.h>

#import <Foundation/Foundation.h>

#import "HaylenEosPresentation.h"

namespace epic_online_services_plugin {

bool EosSystem::isReady(std::string&) {
    return true;
}

// The sign-in through the account portal shows its page in a web session of the system over the window of the app, which the provider of its presentation names.
void EosSystem::prepare() {
    NSString* caches = NSSearchPathForDirectoriesInDomains(NSCachesDirectory, NSUserDomainMask, YES).firstObject;
    cacheDirectory = std::string([[caches stringByAppendingPathComponent:@"haylen-epic-online-services"] UTF8String]);
    void* provider = (__bridge_retained void*)[[HaylenEosPresentation alloc] init];
    // clang-format off
    auto options = std::shared_ptr<EOS_IOS_Auth_CredentialsOptions>(new EOS_IOS_Auth_CredentialsOptions{}, [provider](EOS_IOS_Auth_CredentialsOptions* value) {
        CFRelease(provider);
        delete value;
    });
    // clang-format on
    options->ApiVersion = EOS_IOS_AUTH_CREDENTIALSOPTIONS_API_LATEST;
    options->PresentationContextProviding = provider;
    authOptions = options;
    mobile = true;
}

} // namespace epic_online_services_plugin
