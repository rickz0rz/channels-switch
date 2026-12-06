// Reads a live server with the client and prints a summary.
// Usage: channels_probe http://<server>:8089
//        channels_probe --discover   (finds the servers on the local network)

#include <chrono>
#include <cstdio>
#include <ctime>

#include <cstring>

#include "channels/client.hpp"
#include "channels/discovery.hpp"

template <typename F>
auto timed(const char* name, F call)
{
    auto start = std::chrono::steady_clock::now();
    auto result = call();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    std::printf("%-12s %5lld ms\n", name, static_cast<long long>(ms));
    return result;
}

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "Usage: channels_probe http://<server>:8089 | --discover\n");
        return 2;
    }

    if (std::strcmp(argv[1], "--discover") == 0) {
        auto servers = timed("discover", [] { return channels::discover_servers(); });
        for (const auto& server : servers) {
            std::printf("  %s  %s  %s  %s\n", server.name.c_str(), server.url().c_str(), server.host.c_str(),
                        server.version.c_str());
        }
        return servers.empty() ? 1 : 0;
    }

    try {
        channels::Client client(argv[1]);
        auto status = timed("status", [&] { return client.server_status(); });
        std::printf("  %s %s\n", status.name.c_str(), status.version.c_str());

        auto list = timed("channels", [&] { return client.channels(); });
        std::printf("  %zu channels\n", list.size());

        auto now = timed("guide/now", [&] { return client.guide_now(); });
        auto guide = timed("guide 3h", [&] { return client.guide(std::time(nullptr), 3 * 3600); });
        size_t airings = 0;
        for (const auto& g : guide) {
            airings += g.airings.size();
        }
        std::printf("  %zu channels, %zu airings\n", guide.size(), airings);

        auto episodes = timed("episodes", [&] { return client.episodes(); });
        std::printf("  %zu episodes\n", episodes.size());
        auto jobs = timed("jobs", [&] { return client.recording_jobs(); });
        std::printf("  %zu jobs\n", jobs.size());
    } catch (const std::exception& error) {
        std::fprintf(stderr, "error: %s\n", error.what());
        return 1;
    }
    return 0;
}
