#include "LinkOpener.hpp"

#include <array>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <future>
#include <optional>
#include <system_error>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/eventfd.h>
#include <sys/wait.h>
#include <unistd.h>

namespace external_links_plugin {

struct LinkOpener::System {
    // A file descriptor that closes with its owner.
    class Descriptor final {
      public:
        explicit Descriptor(int opened) : value(opened) {}
        Descriptor(const Descriptor&) = delete;
        Descriptor& operator=(const Descriptor&) = delete;

        ~Descriptor() {
            close();
        }

        void close() {
            if (value >= 0) {
                ::close(std::exchange(value, -1));
            }
        }

        [[nodiscard]] int get() const {
            return value;
        }

      private:
        int value;
    };

    // The shell writes the status of `xdg-open` into its descriptor 3 from the background and ends at once, so the system adopts the command, which lasts as long as an app that it runs itself, and no wait of the app holds it.
    static constexpr const char* kScript = R"((xdg-open "$1" 3>&-; echo $? >&3) &)";
    static constexpr int kStatusDescriptor = 3;
    // The status of the shell for a command that it does not find.
    static constexpr int kMissing = 127;

    // Starts `xdg-open` and waits for its status, or returns nothing once the opener ends.
    [[nodiscard]] std::optional<Answer> run(std::string url) const {
        std::array<int, 2> ends{};
        if (ending.get() < 0 || pipe2(ends.data(), O_CLOEXEC) != 0) {
            return Answer::NoResources;
        }
        const Descriptor reading(ends[0]);
        Descriptor writing(ends[1]);
        if (!spawn(url, writing.get())) {
            return Answer::NoResources;
        }
        writing.close();
        return waitForStatus(reading.get());
    }

    // Runs the script and waits for the shell, which ends as soon as the command runs in the background.
    static bool spawn(std::string& url, int status) {
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, status, kStatusDescriptor);

        std::array<std::string, 4> words{"sh", "-c", kScript, "sh"};
        std::array<char*, 6> arguments{words[0].data(), words[1].data(), words[2].data(), words[3].data(), url.data(), nullptr};
        pid_t shell = 0;
        const int spawned = posix_spawnp(&shell, "sh", &actions, nullptr, arguments.data(), environ);
        posix_spawn_file_actions_destroy(&actions);
        if (spawned != 0) {
            return false;
        }

        int ended = 0;
        while (waitpid(shell, &ended, 0) < 0 && errno == EINTR) {}
        return true;
    }

    [[nodiscard]] std::optional<Answer> waitForStatus(int status) const {
        std::array<pollfd, 2> watched{{{.fd = status, .events = POLLIN, .revents = 0}, {.fd = ending.get(), .events = POLLIN, .revents = 0}}};
        while (poll(watched.data(), watched.size(), -1) < 0 && errno == EINTR) {}
        if (watched[1].revents != 0) {
            return std::nullopt;
        }

        std::array<char, 8> digits{};
        const ssize_t length = read(status, digits.data(), digits.size() - 1);
        if (length <= 0) {
            return Answer::NoApp;
        }
        const int code = std::atoi(digits.data());
        if (code == kMissing) {
            return Answer::MissingCommand;
        }
        return code == 0 ? Answer::Opened : Answer::NoApp;
    }

    // The event that ends every wait, which stays set.
    Descriptor ending{eventfd(0, EFD_CLOEXEC)};
    std::vector<std::future<void>> waits;
};

LinkOpener::LinkOpener() : system(std::make_unique<System>()) {}

// Each future joins its thread as it goes.
LinkOpener::~LinkOpener() {
    eventfd_write(system->ending.get(), 1);
    system->waits.clear();
}

void LinkOpener::open(std::string url, std::function<void(Answer)> reply) {
    std::erase_if(system->waits, [](const std::future<void>& wait) { return wait.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });

    // clang-format off
    auto wait = [running = system.get(), url = std::move(url), reply]() mutable {
        const std::optional<Answer> answer = running->run(std::move(url));
        if (answer) {
            reply(*answer);
        }
    };
    // clang-format on

    try {
        system->waits.push_back(std::async(std::launch::async, std::move(wait)));
    } catch (const std::system_error&) {
        reply(Answer::NoResources);
    }
}

} // namespace external_links_plugin
