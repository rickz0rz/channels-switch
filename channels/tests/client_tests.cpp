#include <doctest/doctest.h>

#include "channels/client.hpp"
#include "fixtures.hpp"

using namespace channels;

namespace {

struct Fixture {
    std::shared_ptr<FixtureTransport> transport = std::make_shared<FixtureTransport>();
    Client client{"http://dvr.test:8089/", transport};
};

}  // namespace

TEST_CASE_FIXTURE(Fixture, "the base URL loses its trailing slash")
{
    CHECK(client.base_url() == "http://dvr.test:8089");
    client.channels();
    CHECK(transport->requests.at(0) == "http://dvr.test:8089/api/v1/channels");
}

TEST_CASE_FIXTURE(Fixture, "guide sends Unix seconds and the duration")
{
    auto guide = client.guide(1796437292, 3 * 3600);
    CHECK(guide.size() == 3);
    CHECK(transport->requests.at(0) == "http://dvr.test:8089/devices/ANY/guide?time=1796437292&duration=10800");
}

TEST_CASE_FIXTURE(Fixture, "guide rejects an empty window")
{
    CHECK_THROWS_AS(client.guide(0, 0), std::invalid_argument);
}

TEST_CASE_FIXTURE(Fixture, "show episodes escape the identifier")
{
    CHECK_THROWS_AS(client.show_episodes("a/b"), ApiError);
    CHECK(transport->requests.at(0) == "http://dvr.test:8089/api/v1/shows/a%2Fb/episodes");
}

TEST_CASE_FIXTURE(Fixture, "a 404 throws ApiError with the status, path and body")
{
    try {
        client.episode("missing");
        FAIL("expected ApiError");
    } catch (const ApiError& error) {
        CHECK(error.status() == 404);
        CHECK(error.path() == "/api/v1/episodes/missing");
        CHECK(error.body() == "404 not found");
    }
}

TEST_CASE_FIXTURE(Fixture, "stream URLs send no request")
{
    CHECK(client.channel_stream_url("4.1") == "http://dvr.test:8089/devices/ANY/channels/4.1/stream.mpg");
    CHECK(client.channel_stream_url("4.1", StreamFormat::Hls) ==
          "http://dvr.test:8089/devices/ANY/channels/4.1/hls/master.m3u8");
    CHECK(client.recording_stream_url("395") == "http://dvr.test:8089/dvr/files/395/stream.mpg");
    CHECK(client.recording_stream_url("395", StreamFormat::Hls) ==
          "http://dvr.test:8089/dvr/files/395/hls/master.m3u8");
    CHECK(transport->requests.empty());
}

TEST_CASE("escape keeps unreserved characters and encodes the others")
{
    CHECK(Client::escape("4.1") == "4.1");
    CHECK(Client::escape("a b/c") == "a%20b%2Fc");
    CHECK_THROWS_AS(Client::escape(""), std::invalid_argument);
}

TEST_CASE_FIXTURE(Fixture, "requests that change a recording use the paths of the web UI")
{
    client.set_playback_time("395", 1234);
    client.set_watched("395", true);
    client.set_watched("395", false);
    client.delete_recording("395");
    client.set_playback_time("395", -5);
    REQUIRE(transport->requests.size() == 5);
    CHECK(transport->requests[0] == "PUT http://dvr.test:8089/dvr/files/395/playback_time/1234");
    CHECK(transport->requests[1] == "PUT http://dvr.test:8089/dvr/files/395/watch");
    CHECK(transport->requests[2] == "PUT http://dvr.test:8089/dvr/files/395/unwatch");
    CHECK(transport->requests[3] == "DELETE http://dvr.test:8089/dvr/files/395");
    CHECK(transport->requests[4] == "PUT http://dvr.test:8089/dvr/files/395/playback_time/0");
}
