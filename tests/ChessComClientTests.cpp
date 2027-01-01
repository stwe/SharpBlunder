// This file is part of the SharpBlunder project.
//
// Copyright (c) 2026 stwe <https://github.com/stwe/SharpBlunder>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#include <atomic>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>
#include "Check.h"
#include "FakeHttpClient.h"
#include "core/GameImport.h"
#include "core/Log.h"
#include "net/ChessComClient.h"

namespace
{
    const std::string BASE{ "https://api.chess.com/pub/player/steffengo/games/" };
    const std::string ARCHIVES_URL{ BASE + "archives" };
    const std::string NOVEMBER_URL{ BASE + "2026/11" };
    const std::string OCTOBER_URL{ BASE + "2026/10" };

    // 2026-11-26 and 2027-02-15 (UTC), the "current time" of the tests.
    constexpr std::time_t NOVEMBER_26{ 1795651200 };
    constexpr std::time_t FEBRUARY_15{ 1802649600 };

    std::string ReadFileText(const std::filesystem::path& t_path)
    {
        std::ifstream file{ t_path, std::ios::binary };

        return std::string{ std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
    }

    // The recorded answer of chess.com for November (opponents are made anonymous), see tests/data.
    std::string November()
    {
        return ReadFileText(std::filesystem::path{ SHARPBLUNDER_TEST_DATA_DIR } / "chesscom_2026-11.json");
    }

    std::string Archives()
    {
        return "{\"archives\":[\"" + OCTOBER_URL + "\",\"" + NOVEMBER_URL + "\"]}";
    }

    // A new empty folder for the cache of a test.
    std::filesystem::path MakeFolder(const std::string& t_name)
    {
        const std::filesystem::path folder{ std::filesystem::temp_directory_path() / ("sharpblunder-client-"
                                                                                      + t_name) };

        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);

        return folder;
    }

    // The client of a test: no waiting (the waits are recorded), and a clock that the test sets.
    struct Setup
    {
        sg::chess::tests::FakeHttpClient http;
        std::vector<int> waits;
        std::time_t now{ NOVEMBER_26 };
        std::filesystem::path folder;
        sg::chess::net::ClientOptions options;

        explicit Setup(const std::string& t_name)
            : folder(MakeFolder(t_name))
        {
            options.userAgent = "SharpBlunder-test (+https://example.org)";
            options.sleep = [this](const int t_ms, const std::atomic<bool>*) { waits.push_back(t_ms); };
            options.now = [this]() { return now; };
        }

        ~Setup()
        {
            std::filesystem::remove_all(folder);
        }

        // Fetches with a new client, as the program does after a restart. The cache is on disk.
        sg::chess::net::FetchResult Fetch(const std::string& t_user = "SteffenGo", const std::int64_t t_since = 0,
                                          const std::atomic<bool>* t_cancel = nullptr, const bool t_refreshAll = false)
        {
            sg::chess::net::ChessComClient client{ http, folder, options };

            return client.Fetch(t_user, t_since, {}, t_cancel, t_refreshAll);
        }

        void AddNormal()
        {
            http.AddOk(ARCHIVES_URL, Archives(), "\"a1\"");
            http.AddOk(NOVEMBER_URL, November(), "\"n1\"");
            http.AddOk(OCTOBER_URL, "{\"games\":[]}", "\"o1\"");
        }
    };

    void TestNormal()
    {
        Setup setup{ "normal" };
        setup.AddNormal();

        const auto result{ setup.Fetch() };

        CHECK(result.error == sg::chess::net::FetchError::NONE);
        CHECK(result.games.size() == 8);
        CHECK(result.monthsDownloaded == 2);
        CHECK(result.monthsFromCache == 0);

        // The newest game first. The user is White in it.
        CHECK(result.games[0].white == "SteffenGo");
        CHECK(result.games[0].endTime > result.games[7].endTime);
        CHECK(result.games[0].userColor == sg::chess::core::Color::WHITE);

        // Archives first, then the newest month. A User-Agent with contact data is sent every time.
        const auto& requests{ setup.http.Requests() };
        CHECK(requests.size() == 3);
        CHECK(requests[0].url == ARCHIVES_URL);
        CHECK(requests[1].url == NOVEMBER_URL);
        CHECK(requests[2].url == OCTOBER_URL);

        for (const auto& request : requests)
        {
            CHECK(request.Value("User-Agent") == "SharpBlunder-test (+https://example.org)");
            CHECK(request.Value("If-None-Match").empty());
        }

        // The cache folder is named after the user in lower case.
        CHECK(std::filesystem::exists(setup.folder / "steffengo" / "archives.json"));
        CHECK(std::filesystem::exists(setup.folder / "steffengo" / "2026-11.json"));
        CHECK(std::filesystem::exists(setup.folder / "steffengo" / "2026-11.meta.json"));
        CHECK(ReadFileText(setup.folder / "steffengo" / "2026-11.json") == November());
        CHECK(!std::filesystem::exists(setup.folder / "steffengo" / "2026-11.json.tmp"));
    }

    void TestCacheAndEtag()
    {
        Setup setup{ "etag" };
        setup.AddNormal();
        CHECK(setup.Fetch().games.size() == 8);

        // The server says "not modified" to everything that is asked with an ETag.
        setup.http.AddStatus(ARCHIVES_URL, 304);
        setup.http.AddStatus(NOVEMBER_URL, 304);
        setup.http.AddStatus(OCTOBER_URL, 304);

        // Both months are young, so they are asked again, with the ETag of the first answer.
        const auto second{ setup.Fetch() };
        CHECK(second.error == sg::chess::net::FetchError::NONE);
        CHECK(second.games.size() == 8);
        CHECK(second.monthsDownloaded == 0);
        CHECK(second.monthsFromCache == 2);
        CHECK(setup.http.Count(NOVEMBER_URL) == 2);
        CHECK(setup.http.Requests()[3].Value("If-None-Match") == "\"a1\"");
        CHECK(setup.http.Requests()[4].Value("If-None-Match") == "\"n1\"");

        // Three months later, "not modified" makes both months final: they are never asked for again.
        setup.now = FEBRUARY_15;
        CHECK(setup.Fetch().games.size() == 8);
        CHECK(setup.http.Count(NOVEMBER_URL) == 3);
        const int before{ setup.http.Count(NOVEMBER_URL) };

        const auto fourth{ setup.Fetch() };
        CHECK(fourth.games.size() == 8);
        CHECK(fourth.monthsFromCache == 2);
        CHECK(setup.http.Count(NOVEMBER_URL) == before);
        CHECK(setup.http.Count(OCTOBER_URL) == before);
        CHECK(setup.http.Count(ARCHIVES_URL) == 4);

        // "Refresh all" asks for them again, still with the ETag.
        const auto refreshed{ setup.Fetch("SteffenGo", 0, nullptr, true) };
        CHECK(refreshed.games.size() == 8);
        CHECK(setup.http.Count(NOVEMBER_URL) == before + 1);
        CHECK(setup.http.Requests().back().Value("If-None-Match") == "\"o1\"");
    }

    void TestChangedMonth()
    {
        Setup setup{ "changed" };
        setup.AddNormal();
        CHECK(setup.Fetch().games.size() == 8);

        // A month that has changed comes again with a body, and replaces the old one.
        setup.http.AddStatus(ARCHIVES_URL, 304);
        setup.http.AddOk(NOVEMBER_URL, "{\"games\":[]}", "\"n2\"");
        setup.http.AddStatus(OCTOBER_URL, 304);

        const auto result{ setup.Fetch() };
        CHECK(result.games.empty());
        CHECK(result.monthsDownloaded == 1);
        CHECK(ReadFileText(setup.folder / "steffengo" / "2026-11.json") == "{\"games\":[]}");
    }

    void TestSince()
    {
        Setup setup{ "since" };
        setup.AddNormal();

        // A start in November: only the month of November is asked for. October has nothing from this time on.
        const auto result{ setup.Fetch("SteffenGo", 1794744000) };  // 2026-11-15 12:00 UTC
        CHECK(result.error == sg::chess::net::FetchError::NONE);
        CHECK(result.games.size() == 8);
        CHECK(setup.http.Count(OCTOBER_URL) == 0);
        CHECK(setup.http.Count(NOVEMBER_URL) == 1);

        // The month of the start is fetched whole: the first and the last moment of November are inside.
        CHECK(setup.Fetch("SteffenGo", 1793491200).games.size() == 8);  // 2026-11-01 00:00 UTC
        CHECK(setup.http.Count(OCTOBER_URL) == 0);

        // A start in October: both months.
        const auto all{ setup.Fetch("SteffenGo", 1793487600) };  // 2026-10-31 23:00 UTC
        CHECK(setup.http.Count(OCTOBER_URL) == 1);
        CHECK(all.error == sg::chess::net::FetchError::NONE);

        // A start before everything, and 0: everything.
        CHECK(setup.Fetch("SteffenGo", 1).error == sg::chess::net::FetchError::NONE);
        CHECK(setup.http.Count(OCTOBER_URL) == 2);
        CHECK(setup.Fetch("SteffenGo", 0).error == sg::chess::net::FetchError::NONE);
        CHECK(setup.http.Count(OCTOBER_URL) == 3);

        // A start after the newest month: nothing is fetched, and that is no error.
        const int novemberBefore{ setup.http.Count(NOVEMBER_URL) };
        const auto none{ setup.Fetch("SteffenGo", 1830000000) };  // 2027-12
        CHECK(none.error == sg::chess::net::FetchError::NONE);
        CHECK(none.games.empty());
        CHECK(setup.http.Count(NOVEMBER_URL) == novemberBefore);
    }

    void TestUnknownUser()
    {
        Setup setup{ "unknown" };
        setup.http.AddStatus(ARCHIVES_URL, 404);

        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::USER_NOT_FOUND);
        CHECK(result.games.empty());
        CHECK(setup.http.Requests().size() == 1);
        CHECK(!result.message.empty());
    }

    void TestInvalidUsername()
    {
        Setup setup{ "invalid" };

        // Nothing that could change the address is sent to the server.
        for (const char* name : { "", "a/b", "../x", "a b", "a?b" })
        {
            CHECK(setup.Fetch(name).error == sg::chess::net::FetchError::INVALID_USERNAME);
        }

        CHECK(setup.http.Requests().empty());
    }

    void TestRateLimit()
    {
        Setup setup{ "rate" };

        // Two times "too many requests", then it works. The wait of the server is honored.
        sg::chess::net::HttpResponse busy;
        busy.status = 429;
        busy.headers["retry-after"] = "7";
        setup.http.Add(ARCHIVES_URL, busy);
        setup.http.Add(ARCHIVES_URL, busy);
        setup.http.AddOk(ARCHIVES_URL, Archives(), "\"a1\"");
        setup.http.AddOk(NOVEMBER_URL, November());
        setup.http.AddOk(OCTOBER_URL, "{\"games\":[]}");

        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::NONE);
        CHECK(result.games.size() == 8);
        CHECK(setup.waits == (std::vector<int>{ 7000, 7000 }));
        CHECK(setup.http.Count(ARCHIVES_URL) == 3);
    }

    void TestRateLimitStays()
    {
        Setup setup{ "ratestays" };
        setup.http.AddStatus(ARCHIVES_URL, 429);

        // Without Retry-After: the default wait. After the third try, it gives up.
        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::RATE_LIMITED);
        CHECK(result.games.empty());
        CHECK(setup.http.Count(ARCHIVES_URL) == 3);
        CHECK(setup.waits == (std::vector<int>{ 5000, 5000 }));
    }

    void TestNetworkErrorUsesCache()
    {
        Setup setup{ "offline" };
        setup.AddNormal();
        CHECK(setup.Fetch().games.size() == 8);

        // The network is gone: the games come from the cache, and the error is reported.
        setup.http.AddNetworkError(ARCHIVES_URL, "could not resolve host");
        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::NETWORK);
        CHECK(result.games.size() == 8);
        CHECK(result.monthsFromCache == 2);
        CHECK(result.message.find("could not resolve host") != std::string::npos);

        // It does not try the months one by one when the first request has shown that there is no network.
        CHECK(setup.http.Count(NOVEMBER_URL) == 1);
    }

    void TestNetworkErrorWithoutCache()
    {
        Setup setup{ "nocache" };
        setup.http.AddNetworkError(ARCHIVES_URL, "timeout");

        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::NETWORK);
        CHECK(result.games.empty());
    }

    void TestFailureInTheMiddle()
    {
        Setup setup{ "middle" };
        setup.http.AddOk(ARCHIVES_URL, Archives());
        setup.http.AddOk(NOVEMBER_URL, November());
        setup.http.AddStatus(OCTOBER_URL, 500);

        // The month that was fetched is kept. The error is reported.
        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::SERVER);
        CHECK(result.games.size() == 8);
        CHECK(result.monthsDownloaded == 1);
    }

    void TestBrokenAnswers()
    {
        Setup setup{ "broken" };
        setup.http.AddOk(ARCHIVES_URL, Archives());
        setup.http.AddOk(NOVEMBER_URL, "{\"games\": [");
        setup.http.AddOk(OCTOBER_URL, "{\"games\":[]}");

        // A broken month is not put into the cache. The next month is still fetched.
        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::BAD_RESPONSE);
        CHECK(result.games.empty());
        CHECK(!std::filesystem::exists(setup.folder / "steffengo" / "2026-11.json"));
        CHECK(std::filesystem::exists(setup.folder / "steffengo" / "2026-10.json"));

        // A broken list of archives.
        Setup other{ "brokenlist" };
        other.http.AddOk(ARCHIVES_URL, "<html>maintenance</html>");
        CHECK(other.Fetch().error == sg::chess::net::FetchError::BAD_RESPONSE);
        CHECK(!std::filesystem::exists(other.folder / "steffengo" / "archives.json"));
    }

    void TestBrokenCache()
    {
        Setup setup{ "brokencache" };
        setup.AddNormal();
        CHECK(setup.Fetch().games.size() == 8);

        // A damaged cache file is not trusted: the month is downloaded again, without an ETag.
        std::ofstream{ setup.folder / "steffengo" / "2026-11.json", std::ios::trunc } << "{\"games\":[";
        setup.http.AddOk(NOVEMBER_URL, November(), "\"n9\"");
        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::NONE);
        CHECK(result.games.size() == 8);

        // The last request for November was made without an ETag.
        std::string etagSent{ "none" };

        for (const auto& request : setup.http.Requests())
        {
            etagSent = request.url == NOVEMBER_URL ? request.Value("If-None-Match") : etagSent;
        }

        CHECK(etagSent.empty());
        CHECK(ReadFileText(setup.folder / "steffengo" / "2026-11.json") == November());
    }

    void TestForeignAddresses()
    {
        Setup setup{ "foreign" };
        const std::string evil{ "https://evil.example/pub/player/steffengo/games/2026/09" };
        const std::string other{ "https://api.chess.com/pub/player/someoneelse/games/2026/09" };
        const std::string odd{ BASE + "2026/13" };
        const std::string text{ BASE + "latest" };
        setup.http.AddOk(ARCHIVES_URL, "{\"archives\":[\"" + evil + "\",\"" + other + "\",\"" + odd + "\",\"" + text
                                           + "\",\"" + NOVEMBER_URL + "\"]}");
        setup.http.AddOk(NOVEMBER_URL, November());

        // Addresses of other hosts, other users or of a form that is not a month are not asked for.
        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::NONE);
        CHECK(setup.http.Requests().size() == 2);
        CHECK(setup.http.Count(evil) == 0);
        CHECK(setup.http.Count(other) == 0);
    }

    void TestMissingMonth()
    {
        Setup setup{ "missing" };
        setup.http.AddOk(ARCHIVES_URL, Archives());
        setup.http.AddOk(NOVEMBER_URL, November());
        setup.http.AddStatus(OCTOBER_URL, 404);

        // A month that is in the list but gone is no error.
        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::NONE);
        CHECK(result.games.size() == 8);
    }

    void TestVariants()
    {
        Setup setup{ "variants" };
        setup.http.AddOk(ARCHIVES_URL, "{\"archives\":[\"" + NOVEMBER_URL + "\"]}");
        setup.http.AddOk(NOVEMBER_URL,
                         "{\"games\":[{\"rules\":\"chess960\",\"pgn\":\"x\",\"uuid\":\"1\"},{\"x\":1}]}");

        const auto result{ setup.Fetch() };
        CHECK(result.error == sg::chess::net::FetchError::NONE);
        CHECK(result.games.empty());
        CHECK(result.skippedVariants == 1);
        CHECK(result.skippedBroken == 1);
    }

    void TestCancel()
    {
        Setup setup{ "cancel" };
        setup.AddNormal();

        std::atomic<bool> cancel{ true };
        const auto result{ setup.Fetch("SteffenGo", 0, &cancel) };
        CHECK(result.error == sg::chess::net::FetchError::CANCELLED);
        CHECK(result.games.empty());

        // Cancelled between two months: what is there is returned.
        Setup second{ "cancel2" };
        second.AddNormal();
        std::atomic<bool> stop{ false };
        sg::chess::net::ChessComClient client{ second.http, second.folder, second.options };
        const auto partial{ client.Fetch(
            "SteffenGo", 0, [&](const sg::chess::net::FetchProgress& t_progress) { stop = t_progress.done
                                                                                   == 1; }, &stop) };
        CHECK(partial.error == sg::chess::net::FetchError::CANCELLED);
        CHECK(partial.games.size() == 8);
        CHECK(second.http.Count(OCTOBER_URL) == 0);
    }

    // The lines of the log that a function writes, at the level DEBUG. The log lives in a file of its own.
    template <typename Function>
    std::vector<std::string> LoggedBy(const std::string& t_name, const Function& t_function)
    {
        const std::filesystem::path file{ std::filesystem::temp_directory_path() / ("sharpblunder-test-chesscom-"
                                                                                    + t_name + ".log") };
        std::filesystem::remove(file);

        sg::chess::core::Log::Options options;
        options.file = file;
        options.level = sg::chess::core::Log::Level::DEBUG;
        CHECK(!sg::chess::core::Log::Init(options).has_value());

        t_function();

        sg::chess::core::Log::Shutdown();

        std::vector<std::string> lines;
        std::ifstream in{ file };

        for (std::string line; std::getline(in, line);)
        {
            lines.push_back(line);
        }

        std::filesystem::remove(file);

        return lines;
    }

    // True if a line with this level and this text is there. The level stands in brackets after the time.
    bool Logged(const std::vector<std::string>& t_lines, const std::string& t_level, const std::string& t_text)
    {
        for (const std::string& line : t_lines)
        {
            if (line.contains("] [" + t_level + "] ") && line.contains(t_text))
            {
                return true;
            }
        }

        return false;
    }

    void TestLogNormal()
    {
        // A good fetch: the start, every request with its status, the cache, and the result in one line.
        const auto lines{ LoggedBy("normal",
                                   []()
                                   {
                                       Setup setup{ "lognormal" };
                                       setup.AddNormal();
                                       CHECK(setup.Fetch().games.size() == 8);
                                   }) };

        CHECK(Logged(lines, "info", "chess.com: fetching the games of 'SteffenGo' (all months)"));
        CHECK(Logged(lines, "debug", "chess.com: GET " + ARCHIVES_URL + " -> HTTP 200, "));
        CHECK(Logged(lines, "debug", "chess.com: GET " + NOVEMBER_URL + " -> HTTP 200, "));
        CHECK(Logged(lines, "debug", "chess.com: GET " + OCTOBER_URL + " -> HTTP 200, "));
        CHECK(Logged(lines, "debug", "Cache: wrote "));
        CHECK(Logged(lines, "info", "chess.com: 8 games of 'SteffenGo' in "));
        CHECK(Logged(lines, "info", "(2 months downloaded, 0 from the cache, 0 games of other variants and 0 unread"));

        // Nothing is a warning or an error.
        CHECK(!Logged(lines, "warning", ""));
        CHECK(!Logged(lines, "error", ""));

        // The same with a start time: the text says since when.
        const auto since{ LoggedBy("since",
                                   []()
                                   {
                                       Setup setup{ "logsince" };
                                       setup.AddNormal();
                                       CHECK(setup.Fetch("SteffenGo", 1794744000, nullptr, true).error
                                             == sg::chess::net::FetchError::NONE);
                                   }) };
        CHECK(Logged(since, "info", "(since 2026-11-15, asking for every month again)"));
    }

    void TestLogCacheHit()
    {
        const auto lines{ LoggedBy("cache",
                                   []()
                                   {
                                       Setup setup{ "logcache" };
                                       setup.AddNormal();
                                       CHECK(setup.Fetch().games.size() == 8);

                                       // The second time the server is asked if anything has changed: 304.
                                       setup.http.AddStatus(ARCHIVES_URL, 304);
                                       setup.http.AddStatus(NOVEMBER_URL, 304);
                                       setup.http.AddStatus(OCTOBER_URL, 304);
                                       CHECK(setup.Fetch().games.size() == 8);
                                   }) };

        CHECK(Logged(lines, "debug", " (asking if it has changed) -> HTTP 304, 0 bytes"));
        CHECK(Logged(lines, "info", "(0 months downloaded, 2 from the cache"));
    }

    void TestLogRateLimit()
    {
        const auto lines{ LoggedBy("rate",
                                   []()
                                   {
                                       Setup setup{ "lograte" };
                                       sg::chess::net::HttpResponse busy;
                                       busy.status = 429;
                                       busy.headers["retry-after"] = "7";
                                       setup.http.Add(ARCHIVES_URL, busy);
                                       setup.http.AddOk(ARCHIVES_URL, Archives(), "\"a1\"");
                                       setup.http.AddOk(NOVEMBER_URL, November());
                                       setup.http.AddOk(OCTOBER_URL, "{\"games\":[]}");
                                       CHECK(setup.Fetch().error == sg::chess::net::FetchError::NONE);
                                   }) };

        CHECK(Logged(lines, "debug", " -> HTTP 429, "));
        CHECK(Logged(lines, "warning", "HTTP 429 (too many requests), waiting 7 s, then try 2 of 3"));
        CHECK(!Logged(lines, "error", ""));

        // It stays: after the last try the program gives up, and says so as an error, twice (the request, the fetch).
        const auto stays{ LoggedBy("ratestays",
                                   []()
                                   {
                                       Setup setup{ "logratestays" };
                                       setup.http.AddStatus(ARCHIVES_URL, 429);
                                       CHECK(setup.Fetch().error == sg::chess::net::FetchError::RATE_LIMITED);
                                   }) };

        CHECK(Logged(stays, "warning", "waiting 5 s, then try 2 of 3"));
        CHECK(Logged(stays, "warning", "waiting 5 s, then try 3 of 3"));
        CHECK(Logged(stays, "error", "-> HTTP 429 again, giving up after 3 tries"));
        CHECK(Logged(stays, "error", "fetching the games of 'SteffenGo' failed after "));
    }

    void TestLogErrors()
    {
        // No network, with games in the cache: the failed request is a warning, the result an error with the count.
        const auto offline{ LoggedBy("offline",
                                     []()
                                     {
                                         Setup setup{ "logoffline" };
                                         setup.AddNormal();
                                         CHECK(setup.Fetch().games.size() == 8);
                                         setup.http.AddNetworkError(ARCHIVES_URL, "could not resolve host");
                                         CHECK(setup.Fetch().error == sg::chess::net::FetchError::NETWORK);
                                     }) };

        CHECK(Logged(offline, "warning", "chess.com: GET " + ARCHIVES_URL + " failed after "));
        CHECK(Logged(offline, "warning", ": could not resolve host"));
        CHECK(Logged(offline, "error", "failed after "));
        CHECK(Logged(offline, "error", "8 games are shown from the cache"));

        // A user that does not exist is the answer of the server, not a fault of the program: a warning.
        const auto unknown{ LoggedBy("unknown",
                                     []()
                                     {
                                         Setup setup{ "logunknown" };
                                         setup.http.AddStatus(ARCHIVES_URL, 404);
                                         CHECK(setup.Fetch().error == sg::chess::net::FetchError::USER_NOT_FOUND);
                                     }) };

        CHECK(Logged(unknown, "debug", " -> HTTP 404, "));
        CHECK(Logged(unknown, "warning", "chess.com: no games of 'SteffenGo': "));
        CHECK(!Logged(unknown, "error", ""));

        // A name that cannot be one: no request, and a warning.
        const auto invalid{ LoggedBy("invalid",
                                     []()
                                     {
                                         Setup setup{ "loginvalid" };
                                         CHECK(setup.Fetch("bad name!").error
                                               == sg::chess::net::FetchError::INVALID_USERNAME);
                                         CHECK(setup.http.Requests().empty());
                                     }) };

        CHECK(Logged(invalid, "warning", "chess.com: no games of 'bad name!'"));
        CHECK(!Logged(invalid, "debug", "GET"));
    }

    void TestLogForeignAndBroken()
    {
        // Addresses that are not months of the user are ignored, and the log says how many and shows the first.
        const auto foreign{ LoggedBy("foreign",
                                     []()
                                     {
                                         Setup setup{ "logforeign" };
                                         const std::string evil{
                                             "https://evil.example/pub/player/steffengo/games/2026/09"
                                         };
                                         setup.http.AddOk(ARCHIVES_URL, "{\"archives\":[\"" + evil + "\",\"" + BASE
                                                                            + "latest\",\"" + NOVEMBER_URL + "\"]}");
                                         setup.http.AddOk(NOVEMBER_URL, November());
                                         CHECK(setup.Fetch().error == sg::chess::net::FetchError::NONE);
                                     }) };

        CHECK(Logged(foreign, "warning", "chess.com: 2 addresses in the list of archives are not months of "));
        CHECK(Logged(foreign, "warning", "the first is https://evil.example/pub/player/steffengo/games/2026/09"));

        // A file in the cache that is broken is not used, and the log names the file.
        const auto broken{ LoggedBy("broken",
                                    []()
                                    {
                                        Setup setup{ "logbroken" };
                                        setup.AddNormal();
                                        CHECK(setup.Fetch().games.size() == 8);

                                        std::ofstream{ setup.folder / "steffengo" / "2026-11.json" } << "not json";
                                        setup.AddNormal();
                                        CHECK(setup.Fetch().games.size() == 8);
                                    }) };

        CHECK(Logged(broken, "warning", "Cache: the file "));
        CHECK(Logged(broken, "warning", "2026-11.json is broken and is not used"));
    }

    void TestProgress()
    {
        Setup setup{ "progress" };
        setup.AddNormal();

        std::vector<sg::chess::net::FetchProgress> steps;
        sg::chess::net::ChessComClient client{ setup.http, setup.folder, setup.options };
        const auto result{ client.Fetch(
            "SteffenGo", 0,
            [&](const sg::chess::net::FetchProgress& t_progress) { steps.push_back(t_progress); }, nullptr) };

        CHECK(result.error == sg::chess::net::FetchError::NONE);
        CHECK(steps.size() == 3);
        CHECK(steps[0].done == 0 && steps[0].total == 2 && steps[0].month == "2026-11");
        CHECK(steps[1].done == 1 && steps[1].month == "2026-10");
        CHECK(steps[2].done == 2);
    }

    void TestCacheOnlyAsksNobody()
    {
        Setup setup{ "cacheonly" };
        sg::chess::net::ChessComClient client{ setup.http, setup.folder, setup.options };

        // A month that was put into the folder by hand, without a list of archives.
        std::filesystem::create_directories(setup.folder / "steffengo");
        std::ofstream{ setup.folder / "steffengo" / "2026-11.json" } << November();

        // No answer is prepared: a request would give an error.
        const auto result{ client.Fetch("SteffenGo", 0, {}, nullptr, false, true) };

        CHECK(result.error == sg::chess::net::FetchError::NONE);
        CHECK(result.games.size() == 8);
    }

    void TestImportAndForbidden()
    {
        Setup setup{ "import" };
        const std::string pgn{ "[Event \"Live Chess\"]\n[White \"SteffenGo\"]\n[Black \"other\"]\n[Result \"1-0\"]\n"
                               "[UTCDate \"2026.12.30\"]\n[UTCTime \"10:00:00\"]\n[TimeControl \"180+2\"]\n"
                               "[Termination \"SteffenGo won by resignation\"]\n"
                               "[Link \"https://www.chess.com/game/live/1\"]\n\n1. e4 e5 1-0\n" };
        const std::string two{ pgn + "\n[Event \"x\"]\n[White \"a\"]\n[Black \"b\"]\n[Variant \"Chess960\"]\n\n1. e4 1-0\n" };

        const auto parsed{ sg::chess::core::parse_import(two, "steffengo") };
        CHECK(parsed.games.size() == 1);
        CHECK(parsed.skipped == 1);
        CHECK(parsed.games[0].timeClass == "blitz");
        CHECK(parsed.games[0].endReason == "resigned");
        CHECK(parsed.games[0].id == "live-1");
        CHECK(parsed.games[0].outcome == sg::chess::core::Outcome::WIN);
        CHECK(parsed.games[0].endTime == 1798624800);
        CHECK(sg::chess::core::parse_import(November(), "steffengo").games.size() == 8);
        CHECK(sg::chess::core::parse_import("hello", "steffengo").games.empty());

        CHECK(sg::chess::core::store_import(setup.folder / "steffengo", pgn));
        CHECK(sg::chess::core::store_import(setup.folder / "steffengo", pgn));

        // chess.com says 403: the import is shown all the same.
        setup.http.AddStatus(ARCHIVES_URL, 403);
        const auto result{ setup.Fetch() };

        CHECK(result.error == sg::chess::net::FetchError::FORBIDDEN);
        CHECK(result.games.size() == 1);
    }
} // namespace

int main()
{
    TestCacheOnlyAsksNobody();
    TestImportAndForbidden();
    TestNormal();
    TestCacheAndEtag();
    TestChangedMonth();
    TestSince();
    TestUnknownUser();
    TestInvalidUsername();
    TestRateLimit();
    TestRateLimitStays();
    TestNetworkErrorUsesCache();
    TestNetworkErrorWithoutCache();
    TestFailureInTheMiddle();
    TestBrokenAnswers();
    TestBrokenCache();
    TestForeignAddresses();
    TestMissingMonth();
    TestVariants();
    TestCancel();
    TestProgress();
    TestLogNormal();
    TestLogCacheHit();
    TestLogRateLimit();
    TestLogErrors();
    TestLogForeignAndBroken();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
