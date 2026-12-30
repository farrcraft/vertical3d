/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Graph.h>
#include <vertical3d/src/scene/graph/Input.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <latch>
#include <memory>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::scene::graph::Declaration;
using v3d::editor::scene::graph::Graph;
using v3d::editor::scene::graph::Input;
using v3d::editor::scene::graph::Name;
using v3d::editor::scene::graph::Node;
using v3d::editor::scene::graph::Reads;
using v3d::editor::scene::graph::Value;

/**
 * How long a case waits for another thread before it fails.
 **/
constexpr std::chrono::seconds PATIENCE(30);

/**
 * What a node of the cases makes from its inputs.
 **/
using Making = std::function<Value(const Reads&)>;

/**
 * A node that calls a function.
 **/
class Calling final : public Node {
 public:
    Calling(const Declaration& declaration, const Making& making, bool heavy = true) : Node(declaration), making_(making), heavy_(heavy) {
    }

    Value compute(const Reads& reads) const override {
        return making_(reads);
    }

    bool heavy() const noexcept override {
        return heavy_;
    }

 private:
    Making making_;
    bool heavy_;
};

/**
 * A gate that threads wait at until it is opened.
 **/
class Gate final {
 public:
    void open() {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            open_ = true;
        }
        changed_.notify_all();
    }

    /**
     * Count this thread as one that reached the gate, and wait there. A gate that is never opened
     * lets it through in the end, so that a broken case fails and does not hang.
     **/
    void pass() {
        std::unique_lock<std::mutex> lock(mutex_);
        reached_++;
        changed_.notify_all();
        changed_.wait_for(lock, PATIENCE, [this]() { return open_; });
    }

    /**
     * @return whether some thread has reached the gate, waiting for one
     **/
    bool reached() {
        std::unique_lock<std::mutex> lock(mutex_);
        return changed_.wait_for(lock, PATIENCE, [this]() { return reached_ > 0; });
    }

 private:
    std::mutex mutex_;
    std::condition_variable changed_;
    bool open_ = false;
    int reached_ = 0;
};

/**
 * The name of a value that is called by a word.
 **/
Name named(const std::string& value);

boost::shared_ptr<const Node> node(const Declaration& declaration, const Making& making);

/**
 * Collect a graph's frames until none is being computed.
 *
 * @return whether that came to be
 **/
bool settle(Graph* graph);

/**
 * Mix the inputs and the frame in a way that shows their order, and any that is wrong.
 **/
Value mix(std::size_t inputs, const Reads& reads, float own);

/**
 * Counts the threads that have it as a thread_local and have not ended.
 **/
struct Alive final {
    explicit Alive(std::atomic<int>* count) : count_(count) {
        (*count_)++;
    }
    ~Alive() {
        (*count_)--;
    }
    Alive(const Alive&) = delete;
    Alive& operator=(const Alive&) = delete;
    Alive(Alive&&) = delete;
    Alive& operator=(Alive&&) = delete;

 private:
    std::atomic<int>* count_;
};

/**
 * A graph of nodes that read each other at random, some of them at an earlier frame and some
 * heavy. Two made from one seed are the same.
 **/
struct Tangle {
    struct Plan {
        std::uint32_t seed = 0;
        std::size_t threads = 0;
        std::size_t nodes = 60;
    };

    explicit Tangle(const Plan& plan) : graph(plan.threads) {
        std::mt19937 random(plan.seed);
        for (int each = 0; each < 4; ++each) {
            graph.set(named("s" + std::to_string(each)), Value::of(static_cast<float>(each)));
        }
        for (std::size_t each = 0; each < plan.nodes; ++each) {
            Declaration declaration{ .output = named("n" + std::to_string(each)), .frame = true };
            const std::size_t inputs = random() % 4;
            for (std::size_t input = 0; input < inputs; ++input) {
                const std::size_t from = random() % (each + 4);
                declaration.inputs.push_back({ .from = named(from < 4 ? "s" + std::to_string(from) : "n" + std::to_string(from - 4)) });
            }
            if (random() % 16 == 0) {
                declaration.inputs.push_back({ .from = declaration.output, .earlier = Input::Earlier{ .frames = 1.0F, .first = 1.0F } });
            }
            const float own = static_cast<float>(random() % 100);
            const auto making = [own, count = declaration.inputs.size()](const Reads& reads) { return mix(count, reads, own); };
            BOOST_REQUIRE(graph.put({ boost::make_shared<Calling>(declaration, making, random() % 3 == 0) }).has_value());
            wanted.push_back(declaration.output);
        }
    }

    std::vector<float> find(float frame) {
        std::vector<float> found;
        for (const Value& value : graph.evaluate(wanted, frame)) {
            found.push_back(value.as<float>());
        }
        return found;
    }

    Graph graph;
    std::vector<Name> wanted;
};

/**
 **/
Name named(const std::string& value) {
    return { .item = 1, .value = value };
}

/**
 **/
boost::shared_ptr<const Node> node(const Declaration& declaration, const Making& making) {
    return boost::make_shared<Calling>(declaration, making);
}

/**
 **/
bool settle(Graph* graph) {
    const auto until = std::chrono::steady_clock::now() + PATIENCE;
    while (graph->begun() > 0) {
        if (std::chrono::steady_clock::now() > until) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        graph->collect();
    }
    return true;
}

/**
 **/
Value mix(std::size_t inputs, const Reads& reads, float own) {
    float total = own + (reads.frame() * 0.37F);
    for (std::size_t each = 0; each < inputs; ++each) {
        total = std::sin((total * 1.7F) + (reads.has(each) ? reads.get<float>(each) : -3.0F));
    }
    return Value::of(total);
}

BOOST_AUTO_TEST_SUITE(graph_threads_test)

/**
 * Every value is the one a single thread finds, to the bit, however many threads there are, and the
 * graph says the same of what it computed. Some graphs have enough light nodes to share those out.
 **/
BOOST_AUTO_TEST_CASE(any_number_of_threads_finds_the_same) {
    for (std::uint32_t seed = 1; seed <= 40; ++seed) {
        const std::size_t nodes = seed % 10 == 0 ? 3000 : 60;
        Tangle alone({ .seed = seed, .nodes = nodes });
        Tangle few({ .seed = seed, .threads = 2, .nodes = nodes });
        Tangle many({ .seed = seed, .threads = 9, .nodes = nodes });
        for (const float frame : { 3.0F, 1.0F, 6.0F }) {
            const std::vector<float> expected = alone.find(frame);
            BOOST_REQUIRE_MESSAGE(few.find(frame) == expected, "seed " << seed << ", frame " << frame);
            BOOST_REQUIRE_MESSAGE(many.find(frame) == expected, "seed " << seed << ", frame " << frame);
            BOOST_REQUIRE(few.graph.computed() == alone.graph.computed());
            BOOST_REQUIRE(many.graph.computed() == alone.graph.computed());
            BOOST_REQUIRE(many.graph.bytes() == alone.graph.bytes());
        }
    }
}

/**
 * Two nodes that do not read each other run at once: each waits for the other to start.
 **/
BOOST_AUTO_TEST_CASE(nodes_run_at_once) {
    Graph graph(1);
    std::latch both(2);
    std::atomic<int> met = 0;
    const auto meet = [&met](std::latch* both) {
        both->count_down();
        const auto until = std::chrono::steady_clock::now() + PATIENCE;
        while (!both->try_wait() && std::chrono::steady_clock::now() < until) {
            std::this_thread::yield();
        }
        met += both->try_wait() ? 1 : 0;
        return Value::of(1.0F);
    };
    const auto first = [&](const Reads&) { return meet(&both); };
    BOOST_REQUIRE(graph.put({ node({ .output = named("a") }, first), node({ .output = named("b") }, first) }).has_value());
    std::ignore = graph.evaluate({ named("a"), named("b") }, 1.0F);
    BOOST_TEST(met == 2);

    // so do two that each wait for a light node
    Graph behind(1);
    std::latch again(2);
    met = 0;
    for (const char* const which : { "a", "b" }) {
        BOOST_REQUIRE(behind.put({ boost::make_shared<Calling>(Declaration{ .output = named(std::string("before ") + which) }, [](const Reads&) {
            return Value::of(1.0F);
        }, false), node({ .output = named(which), .inputs = { { .from = named(std::string("before ") + which) } } }, [&](const Reads&) {
            return meet(&again);
        }) }).has_value());
    }
    std::ignore = behind.evaluate({ named("a"), named("b") }, 1.0F);
    BOOST_TEST(met == 2);
}

/**
 * Of several nodes that throw, the first in the order is the one reported, the graph keeps nothing,
 * and it goes on working.
 **/
BOOST_AUTO_TEST_CASE(the_first_failure_is_the_one_reported) {
    for (int round = 0; round < 100; ++round) {
        Graph graph(4);
        std::vector<Name> wanted;
        for (int each = 0; each < 12; ++each) {
            wanted.push_back(named(std::to_string(each)));
            BOOST_REQUIRE(graph.put({ node({ .output = wanted.back() }, [each](const Reads&) -> Value {
                if (each >= 5) {
                    throw std::runtime_error(std::to_string(each));
                }
                return Value::of(each);
            }) }).has_value());
        }
        BOOST_CHECK_EXCEPTION(graph.evaluate(wanted, 1.0F), std::runtime_error, [](const std::runtime_error& error) { return std::string(error.what()) == "5"; });
        BOOST_TEST(graph.computed().empty());
        BOOST_TEST(graph.evaluate({ wanted.front() }, 1.0F).front().as<int>() == 0);
        BOOST_TEST(graph.computed().size() == 1U);
    }
}

/**
 * A node that throws does not stop those before it in the order, one of which may throw as well.
 * The last node throws while the first still runs, and the one between them reads the first.
 **/
BOOST_AUTO_TEST_CASE(a_failure_waits_for_those_before_it) {
    Gate gate;
    Graph graph(1);
    BOOST_REQUIRE(graph.put({ node({ .output = named("slow") }, [&gate](const Reads&) {
        gate.pass();
        // the other thread has opened the gate, and is given the time to throw as well
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return Value::of(1.0F);
    }), node({ .output = named("late"), .inputs = { { .from = named("slow") } } }, [](const Reads&) -> Value {
        throw std::runtime_error("late");
    }), node({ .output = named("quick") }, [&gate](const Reads&) -> Value {
        gate.open();
        throw std::runtime_error("quick");
    }) }).has_value());
    BOOST_CHECK_EXCEPTION(graph.evaluate({ named("late"), named("quick") }, 1.0F), std::runtime_error,
        [](const std::runtime_error& error) { return std::string(error.what()) == "late"; });
}

/**
 * The frames ahead are kept as evaluate() would keep them, and are the same to the bit.
 **/
BOOST_AUTO_TEST_CASE(frames_ahead_are_the_same) {
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        Tangle alone({ .seed = seed });
        Tangle many({ .seed = seed, .threads = 4 });
        for (int round = 0; round < 40 && many.graph.frames().size() < 8; ++round) {
            many.graph.ahead(many.wanted, { 1.0F, 2.0F, 3.0F, 4.0F, 5.0F, 6.0F, 7.0F, 8.0F });
            BOOST_REQUIRE(settle(&many.graph));
        }
        BOOST_TEST(many.graph.frames().size() == 8U);
        for (int frame = 1; frame <= 8; ++frame) {
            BOOST_REQUIRE(many.find(static_cast<float>(frame)) == alone.find(static_cast<float>(frame)));
            BOOST_TEST(many.graph.computed().empty());
        }
    }
}

/**
 * A frame that has begun is waited for by an evaluation of it, and not computed again.
 **/
BOOST_AUTO_TEST_CASE(a_frame_that_has_begun_is_computed_once) {
    Gate gate;
    std::atomic<int> runs = 0;
    Graph graph(1);
    BOOST_REQUIRE(graph.put({ node({ .output = named("a"), .frame = true }, [&](const Reads& reads) {
        runs++;
        gate.pass();
        return Value::of(reads.frame());
    }) }).has_value());
    graph.ahead({ named("a") }, { 2.0F, 3.0F });
    BOOST_REQUIRE(gate.reached());
    // it is on its way, so asking again begins nothing
    graph.ahead({ named("a") }, { 2.0F });
    BOOST_TEST(graph.begun() == 1U);

    std::thread opener([&gate]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        gate.open();
    });
    BOOST_TEST(graph.evaluate({ named("a") }, 2.0F).front().as<float>() == 2.0F);
    opener.join();
    BOOST_TEST(runs == 1);
    BOOST_TEST(graph.computed().empty());
}

/**
 * A change made while a frame is computed returns at once. What it reaches is not kept, and what it
 * does not reach is.
 **/
BOOST_AUTO_TEST_CASE(a_change_neither_waits_nor_is_lost) {
    Gate gate;
    Graph graph(2);
    graph.set(named("x"), Value::of(1.0F));
    graph.set(named("y"), Value::of(10.0F));
    const auto add = [&](const std::string& name, const std::string& from) {
        const Declaration declaration{ .output = named(name), .inputs = { { .from = named(from) } }, .frame = true };
        BOOST_REQUIRE(graph.put({ node(declaration, [&gate](const Reads& reads) {
            gate.pass();
            return Value::of(reads.get<float>(0) + reads.frame());
        }) }).has_value());
    };
    add("a", "x");
    add("b", "y");
    graph.ahead({ named("a"), named("b") }, { 5.0F });
    BOOST_REQUIRE(gate.reached());

    // the nodes wait at the gate until this thread opens it, so a change that waited would not end
    graph.set(named("x"), Value::of(2.0F));
    BOOST_TEST(graph.begun() == 1U);
    gate.open();
    BOOST_REQUIRE(settle(&graph));

    const std::vector<Value> found = graph.evaluate({ named("a"), named("b") }, 5.0F);
    BOOST_TEST(found[0].as<float>() == 7.0F);
    BOOST_TEST(found[1].as<float>() == 15.0F);
    BOOST_CHECK(graph.computed() == std::vector<Name>({ named("a") }));
}

/**
 * A frame whose every value has changed is given up, and a value taken out and put back is not
 * mistaken for the one that was computed.
 **/
BOOST_AUTO_TEST_CASE(a_frame_no_longer_wanted_is_given_up) {
    Gate gate;
    Graph graph(1);
    const auto put = [&](float own) {
        BOOST_REQUIRE(graph.put({ node({ .output = named("a"), .frame = true }, [&gate, own](const Reads& reads) {
            gate.pass();
            return Value::of(own + reads.frame());
        }) }).has_value());
    };
    put(1.0F);
    graph.ahead({ named("a") }, { 5.0F });
    BOOST_REQUIRE(gate.reached());
    BOOST_TEST(graph.remove(named("a")));
    put(2.0F);
    graph.collect();
    BOOST_TEST(graph.begun() == 0U);
    gate.open();
    BOOST_TEST(graph.evaluate({ named("a") }, 5.0F).front().as<float>() == 7.0F);
}

/**
 * A value its owner changes in place is copied for a frame ahead, so the change does not race with
 * it. A node that hands the value on is kept as handing on the one its owner has.
 **/
BOOST_AUTO_TEST_CASE(a_value_changed_in_place_is_copied) {
    using Held = std::shared_ptr<const std::vector<float>>;
    const std::shared_ptr<std::vector<float>> points = std::make_shared<std::vector<float>>(1000, 1.0F);
    Gate gate;
    Graph graph(1);
    const auto take = [&]() {
        graph.set(named("points"), Value::live(Held(points), [points]() { return Value::of(Held(std::make_shared<std::vector<float>>(*points))); }));
    };
    take();
    BOOST_REQUIRE(graph.put({ node({ .output = named("sum"), .inputs = { { .from = named("points") } }, .frame = true }, [&gate](const Reads& reads) {
        gate.pass();
        float total = 0.0F;
        for (const float each : *reads.get<Held>(0)) {
            total += each;
        }
        return Value::of(total);
    }), node({ .output = named("same"), .inputs = { { .from = named("points") } }, .frame = true }, [](const Reads& reads) { return reads.value(0); }) }).has_value());

    const std::vector<Name> wanted = { named("sum"), named("same") };
    graph.ahead(wanted, { 1.0F });
    BOOST_REQUIRE(gate.reached());
    gate.open();
    // the sum may be running now
    for (float& each : *points) {
        each = 2.0F;
    }
    BOOST_REQUIRE(settle(&graph));
    BOOST_TEST(graph.evaluate({ named("sum") }, 1.0F).front().as<float>() == 1000.0F);
    BOOST_TEST(graph.computed().empty());
    BOOST_CHECK(graph.evaluate({ named("same") }, 1.0F).front().as<Held>() == points);

    // once the graph is told, both are found again
    take();
    BOOST_TEST(graph.evaluate({ named("sum") }, 1.0F).front().as<float>() == 2000.0F);
}

/**
 * Frames that each read the one before are computed one after another, and none of them twice.
 **/
BOOST_AUTO_TEST_CASE(a_simulation_ahead_runs_each_frame_once) {
    std::atomic<int> runs = 0;
    Graph graph(4);
    const Declaration declaration{ .output = named("a"), .inputs = { { .from = named("a"), .earlier = Input::Earlier{ .frames = 1.0F, .first = 1.0F } } } };
    BOOST_REQUIRE(graph.put({ node(declaration, [&runs](const Reads& reads) {
        runs++;
        return Value::of(reads.has(0) ? reads.get<float>(0) + 1.0F : 1.0F);
    }) }).has_value());
    const std::vector<float> frames = { 1.0F, 2.0F, 3.0F, 4.0F, 5.0F, 6.0F };
    for (int round = 0; round < 20; ++round) {
        graph.ahead({ named("a") }, frames);
        BOOST_TEST(graph.begun() <= 1U);
        BOOST_REQUIRE(settle(&graph));
    }
    BOOST_TEST(graph.evaluate({ named("a") }, 6.0F).front().as<float>() == 6.0F);
    BOOST_TEST(runs == 6);
}

/**
 * The frames ahead take a part of the bound, and never push out the frame evaluated last.
 **/
BOOST_AUTO_TEST_CASE(frames_ahead_keep_to_their_part_of_the_bound) {
    Graph graph(2);
    BOOST_REQUIRE(graph.put({ node({ .output = named("a"), .frame = true }, [](const Reads& reads) { return Value::of(reads.frame(), 100000); }) }).has_value());
    const std::vector<Name> wanted = { named("a") };
    std::ignore = graph.evaluate(wanted, 1.0F);
    const std::size_t frame = graph.bytes();
    std::vector<float> frames;
    for (int each = 2; each < 40; ++each) {
        frames.push_back(static_cast<float>(each));
    }
    const auto play = [&]() {
        for (int round = 0; round < 30; ++round) {
            graph.ahead(wanted, frames);
            BOOST_REQUIRE(settle(&graph));
        }
    };
    graph.bound(frame * 12);
    std::ignore = graph.evaluate(wanted, 1.0F);
    play();
    BOOST_TEST(graph.frames() == std::vector<float>({ 1.0F, 2.0F, 3.0F, 4.0F }), boost::test_tools::per_element());

    // a frame that ends after the bound fell is dropped, and the one in view is not
    graph.ahead(wanted, { 20.0F });
    graph.bound(1);
    std::ignore = graph.evaluate(wanted, 1.0F);
    BOOST_REQUIRE(settle(&graph));
    BOOST_TEST(graph.frames() == std::vector<float>({ 1.0F }), boost::test_tools::per_element());

    // and with no room for one, none is begun
    graph.ahead(wanted, frames);
    BOOST_TEST(graph.begun() == 0U);
}

/**
 * A node that throws in a frame ahead throws for the evaluation of that frame, and is not run over
 * and over before it.
 **/
BOOST_AUTO_TEST_CASE(a_failure_ahead_is_not_repeated) {
    std::atomic<int> runs = 0;
    Graph graph(1);
    BOOST_REQUIRE(graph.put({ node({ .output = named("a"), .frame = true }, [&runs](const Reads&) -> Value {
        runs++;
        throw std::runtime_error("no");
    }) }).has_value());
    for (int round = 0; round < 10; ++round) {
        graph.ahead({ named("a") }, { 1.0F });
        BOOST_REQUIRE(settle(&graph));
    }
    BOOST_TEST(runs == 1);
    BOOST_CHECK_THROW(std::ignore = graph.evaluate({ named("a") }, 1.0F), std::runtime_error);
}

/**
 * Every thread has ended by the time the graph has, with frames still being computed and others
 * waiting. Nothing is left for the program to wait for as it exits.
 **/
BOOST_AUTO_TEST_CASE(the_threads_end_with_the_graph) {
    for (int round = 0; round < 50; ++round) {
        std::atomic<int> alive = 0;
        std::atomic<int> runs = 0;
        {
            Gate gate;
            Graph graph(4);
            std::vector<Name> wanted;
            for (int each = 0; each < 20; ++each) {
                wanted.push_back(named(std::to_string(each)));
                BOOST_REQUIRE(graph.put({ node({ .output = wanted.back(), .frame = true }, [&](const Reads&) {
                    thread_local const Alive here(&alive);
                    runs++;
                    gate.pass();
                    return Value::of(1.0F);
                }) }).has_value());
            }
            graph.ahead(wanted, { 1.0F, 2.0F });
            BOOST_REQUIRE(gate.reached());
            BOOST_TEST(alive > 0);
            // the nodes that wait would otherwise hold the threads the graph joins
            gate.open();
        }
        BOOST_TEST(alive == 0);
        BOOST_TEST(runs <= 40);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
