/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>

#include <spdlog/spdlog.h>

#include <cstddef>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <latch>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/test/unit_test.hpp>

namespace {

/**
 * A Logger registers one name in spdlog's global registry. It logs at debug and above, and
 * flushes at info and above.
 **/
BOOST_AUTO_TEST_CASE(logger_registers_under_one_name_test) {
    const v3d::log::Logger logger;

    BOOST_TEST(static_cast<bool>(logger.get()));
    BOOST_CHECK_EQUAL(logger.get()->name(), std::string("v3d-logger"));
    BOOST_TEST(logger.get()->level() == spdlog::level::debug);
    BOOST_TEST(logger.get()->flush_level() == spdlog::level::info);
    BOOST_TEST(static_cast<bool>(spdlog::get("v3d-logger")));
}

/**
 * A second Logger gets the logger the first one registered. spdlog throws when a name is
 * registered twice, so constructing a second Logger must not register again.
 **/
BOOST_AUTO_TEST_CASE(logger_second_instance_shares_the_first_test) {
    const v3d::log::Logger first;
    const v3d::log::Logger second;

    BOOST_TEST(first.get().get() == second.get().get());
}

/**
 * Threads that make the first Logger at once all get the one log, and none of them throws.
 **/
BOOST_AUTO_TEST_CASE(logger_made_on_threads_at_once_is_one_log_test) {
    constexpr std::size_t kThreads = 8;
    constexpr int kRounds = 50;
    for (int round = 0; round < kRounds; round++) {
        spdlog::drop_all();
        std::latch ready(kThreads);
        std::vector<std::shared_ptr<spdlog::logger>> made(kThreads);
        std::vector<int> threw(kThreads, 0);
        {
            std::vector<std::jthread> threads;
            threads.reserve(kThreads);
            for (std::size_t index = 0; index < kThreads; index++) {
                threads.emplace_back([&ready, &made, &threw, index]() {
                    ready.arrive_and_wait();
                    try {
                        made[index] = v3d::log::Logger().get();
                    } catch (...) {
                        threw[index] = 1;
                    }
                });
            }
        }
        for (std::size_t index = 0; index < kThreads; index++) {
            BOOST_REQUIRE_EQUAL(threw[index], 0);
            BOOST_REQUIRE(made[index] == made.front());
        }
    }
}

/**
 * The logger accepts a formatted line at each level without throwing.
 **/
BOOST_AUTO_TEST_CASE(logger_writes_at_every_level_test) {
    const v3d::log::Logger logger;

    BOOST_CHECK_NO_THROW(logger.get()->debug("debug {}", 1));
    BOOST_CHECK_NO_THROW(logger.get()->info("info {}", "text"));
    BOOST_CHECK_NO_THROW(logger.get()->warn("warn {:.2f}", 1.5F));
    BOOST_CHECK_NO_THROW(logger.get()->error("error {} {}", 1, 2));
    BOOST_CHECK_NO_THROW(logger.get()->flush());
}

/**
 * After open(), a new Logger writes to the file open() named.
 **/
BOOST_AUTO_TEST_CASE(logger_open_moves_the_log_test) {
    const std::string path = "logger_open_test.log";
    std::remove(path.c_str());

    BOOST_TEST(v3d::log::Logger::open(path));
    {
        // a Logger keeps the file open, so it is destroyed before the file is removed below
        const v3d::log::Logger logger;
        logger.get()->info("written to the moved log");
        logger.get()->flush();
    }

    // open() creates the file, so only the line written to it shows that the log moved
    std::string contents;
    {
        std::ifstream file(path);
        contents.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }
    BOOST_TEST(contents.find("written to the moved log") != std::string::npos);

    // restore the default log for the tests that follow. No Logger holds the test's log, so
    // this closes its file and the removal succeeds
    v3d::log::Logger::open("v3d.log");
    BOOST_CHECK_EQUAL(std::remove(path.c_str()), 0);
}

/**
 * Logs that write one file at once each add every line to its end, and none overwrites another's
 * line, as several processes that share a log do. Each Logger made after open() holds its own
 * handle on the file, as a process does.
 **/
BOOST_AUTO_TEST_CASE(logger_logs_sharing_a_file_lose_no_line_test) {
    const std::string path = "logger_shared_test.log";
    std::remove(path.c_str());
    constexpr std::size_t kWriters = 4;
    constexpr std::size_t kLines = 2000;

    {
        std::vector<v3d::log::Logger> loggers;
        loggers.reserve(kWriters);
        for (std::size_t writer = 0; writer < kWriters; writer++) {
            BOOST_REQUIRE(v3d::log::Logger::open(path));
            loggers.emplace_back();
        }
        std::latch start(static_cast<std::ptrdiff_t>(kWriters));
        std::vector<std::thread> threads;
        threads.reserve(kWriters);
        for (std::size_t writer = 0; writer < kWriters; writer++) {
            threads.emplace_back([&loggers, &start, writer] {
                start.arrive_and_wait();
                for (std::size_t line = 0; line < kLines; line++) {
                    loggers[writer].get()->info("writer {} line {}", writer, line);
                }
            });
        }
        for (std::thread& thread : threads) {
            thread.join();
        }
        // restore the default log, so that the test's file is closed once the loggers end
        v3d::log::Logger::open("v3d.log");
    }

    std::size_t lines = 0;
    std::size_t whole = 0;
    {
        std::ifstream file(path);
        for (std::string line; std::getline(file, line);) {
            lines++;
            if (line.find("[info] writer ") != std::string::npos) {
                whole++;
            }
        }
    }
    BOOST_CHECK_EQUAL(lines, kWriters * kLines);
    BOOST_CHECK_EQUAL(whole, kWriters * kLines);
    BOOST_CHECK_EQUAL(std::remove(path.c_str()), 0);
}

/**
 * A path that cannot be opened does not throw. The log goes to stderr instead, so an app in a
 * directory it cannot write to still starts.
 **/
BOOST_AUTO_TEST_CASE(logger_open_falls_back_when_the_file_cannot_be_opened_test) {
    // a directory is not a file the log can be opened as
    const std::string path = "logger_open_test_directory";
    boost::filesystem::create_directory(path);

    bool opened = true;
    BOOST_CHECK_NO_THROW(opened = v3d::log::Logger::open(path));
    BOOST_TEST(!opened);
    const v3d::log::Logger logger;
    BOOST_CHECK_NO_THROW(logger.get()->info("still logging"));

    v3d::log::Logger::open("v3d.log");
    boost::filesystem::remove(path);
}

};  // namespace
