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

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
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
 * The names of the values computed, in the order they were.
 **/
using Runs = std::vector<std::string>;

/**
 * A node that adds up its inputs, the frame when it reads it, and a number of its own. It writes
 * its name down each time it runs.
 **/
class Sum final : public Node {
 public:
    Sum(const Declaration& declaration, float own, const boost::shared_ptr<Runs>& runs) : Node(declaration), own_(own), runs_(runs) {
    }

    Value compute(const Reads& reads) const override {
        runs_->push_back(declaration().output.value);
        float total = own_;
        for (std::size_t i = 0; i < declaration().inputs.size(); ++i) {
            total += reads.has(i) ? reads.get<float>(i) : 0.0F;
        }
        return Value::of(declaration().frame ? total + reads.frame() : total);
    }

 private:
    float own_;
    boost::shared_ptr<Runs> runs_;
};

/**
 * A node that reads something it did not declare.
 **/
class Prying final : public Node {
 public:
    enum class Reading : std::uint8_t { Input, Frame, Type, Absent };

    Prying(const Declaration& declaration, Reading reading) : Node(declaration), reading_(reading) {
    }

    Value compute(const Reads& reads) const override {
        switch (reading_) {
        case Reading::Input:
            return Value::of(reads.get<float>(declaration().inputs.size()));
        case Reading::Frame:
            return Value::of(reads.frame());
        case Reading::Type:
            return Value::of(reads.get<int>(0));
        case Reading::Absent:
            return Value::of(reads.get<float>(0));
        }
        return Value::of(0.0F);
    }

 private:
    Reading reading_;
};

/**
 * A graph of sums, each named by a word.
 **/
struct Bench {
    Graph graph;
    boost::shared_ptr<Runs> runs = boost::make_shared<Runs>();

    /**
     * The name of a value that is called by a word.
     **/
    static Name named(const std::string& value) {
        return { .item = 1, .value = value };
    }

    /**
     * A node that adds 1 to the sum of its inputs.
     **/
    boost::shared_ptr<const Node> sum(const std::string& name, const std::vector<std::string>& inputs) const {
        Declaration declaration{ .output = named(name) };
        for (const std::string& input : inputs) {
            declaration.inputs.push_back({ .from = named(input) });
        }
        return boost::make_shared<Sum>(declaration, 1.0F, runs);
    }

    /**
     * A node that adds 1 to the sum of an input and its own value a frame earlier, from frame 1.
     **/
    boost::shared_ptr<const Node> simulation(const std::string& name, const std::string& input) const {
        const Declaration declaration{ .output = named(name),
            .inputs = { { .from = named(input) }, { .from = named(name), .earlier = Input::Earlier{ .frames = 1.0F, .first = 1.0F } } } };
        return boost::make_shared<Sum>(declaration, 1.0F, runs);
    }

    /**
     * A node that gives the frame.
     **/
    boost::shared_ptr<const Node> clock(const std::string& name) const {
        return boost::make_shared<Sum>(Declaration{ .output = named(name), .frame = true }, 0.0F, runs);
    }

    void put(const Graph::Nodes& nodes) {
        BOOST_REQUIRE(graph.put(nodes).has_value());
    }

    void set(const std::string& name, float value) {
        graph.set(named(name), Value::of(value));
    }

    float value(const std::string& name, float frame = 0.0F) {
        return graph.evaluate({ named(name) }, frame).front().as<float>();
    }

    /**
     * What ran since this was last asked.
     **/
    Runs ran() {
        const Runs since = *runs;
        runs->clear();
        return since;
    }
};

/**
 * A chain: a value, then a top, a middle and an end, put in from the end up.
 **/
struct Chain : Bench {
    Chain() {
        set("start", 10.0F);
        put({ sum("end", { "middle", "last" }) });
        put({ sum("middle", { "top", "between" }) });
        put({ sum("top", { "start" }) });
        set("between", 0.0F);
        set("last", 0.0F);
    }
};

BOOST_AUTO_TEST_CASE(graph_order_test) {
    Chain chain;
    // each node runs after what it reads, though it was put in before it
    BOOST_TEST(chain.value("end") == 13.0F);
    BOOST_TEST(chain.ran() == Runs({ "top", "middle", "end" }), boost::test_tools::per_element());

    // only what is asked for runs
    Chain other;
    BOOST_TEST(other.value("middle") == 12.0F);
    BOOST_TEST(other.ran() == Runs({ "top", "middle" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(graph_unchanged_test) {
    Chain chain;
    chain.value("end");
    chain.ran();
    // nothing changed, and nothing reads the frame, so nothing runs at any frame
    BOOST_TEST(chain.value("end") == 13.0F);
    BOOST_TEST(chain.value("end", 7.0F) == 13.0F);
    BOOST_TEST(chain.ran().empty());
}

BOOST_AUTO_TEST_CASE(graph_change_test) {
    Chain chain;
    chain.value("end");
    chain.ran();

    // a change at the top runs the whole chain
    chain.set("start", 20.0F);
    BOOST_TEST(chain.ran().empty());
    BOOST_TEST(chain.value("end") == 23.0F);
    BOOST_TEST(chain.ran() == Runs({ "top", "middle", "end" }), boost::test_tools::per_element());

    // one in the middle leaves what is above it
    chain.set("between", 1.0F);
    BOOST_TEST(chain.value("end") == 24.0F);
    BOOST_TEST(chain.ran() == Runs({ "middle", "end" }), boost::test_tools::per_element());

    // one at the end runs the end alone
    chain.set("last", 1.0F);
    BOOST_TEST(chain.value("end") == 25.0F);
    BOOST_TEST(chain.ran() == Runs({ "end" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(graph_shared_test) {
    Bench bench;
    bench.set("start", 1.0F);
    bench.put({ bench.sum("shared", { "start" }), bench.sum("left", { "shared" }), bench.sum("right", { "shared" }),
        bench.sum("both", { "left", "right" }) });
    // a value two nodes read is computed once
    BOOST_TEST(bench.value("both") == 7.0F);
    BOOST_TEST(bench.ran() == Runs({ "shared", "left", "right", "both" }), boost::test_tools::per_element());

    // several values asked for at once share it too, and come in the order asked for
    bench.set("start", 2.0F);
    const std::vector<Value> values = bench.graph.evaluate({ Bench::named("right"), Bench::named("start"), Bench::named("left") }, 0.0F);
    BOOST_REQUIRE(values.size() == 3U);
    BOOST_TEST(values[0].as<float>() == 4.0F);
    BOOST_TEST(values[1].as<float>() == 2.0F);
    BOOST_TEST(values[2].as<float>() == 4.0F);
    BOOST_TEST(bench.ran() == Runs({ "shared", "right", "left" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(graph_frame_test) {
    Bench bench;
    bench.set("start", 1.0F);
    bench.put({ bench.sum("moving", { "clock", "still" }), bench.sum("still", { "start" }), bench.clock("clock") });
    BOOST_TEST(bench.value("moving", 5.0F) == 8.0F);
    bench.ran();

    // another frame runs what depends on the frame, and nothing else
    BOOST_TEST(bench.value("moving", 6.0F) == 9.0F);
    BOOST_TEST(bench.ran() == Runs({ "clock", "moving" }), boost::test_tools::per_element());
    BOOST_TEST(bench.value("moving", 6.0F) == 9.0F);
    BOOST_TEST(bench.ran().empty());

    // a node that stops reading the frame stops what reads it from depending on it
    bench.put({ bench.sum("clock", {}) });
    BOOST_TEST(bench.value("moving", 6.0F) == 4.0F);
    bench.ran();
    BOOST_TEST(bench.value("moving", 7.0F) == 4.0F);
    BOOST_TEST(bench.ran().empty());

    // and one that starts to makes it depend on it again
    bench.put({ bench.clock("clock") });
    BOOST_TEST(bench.value("moving", 6.0F) == 9.0F);
    BOOST_TEST(bench.value("moving", 7.0F) == 10.0F);
}

BOOST_AUTO_TEST_CASE(graph_earlier_test) {
    Bench bench;
    bench.set("start", 1.0F);
    // a node that reads its own earlier result is not a cycle
    bench.put({ bench.simulation("smoke", "start"), bench.sum("reader", { "smoke" }) });
    // it runs once for each frame from the first
    BOOST_TEST(bench.value("reader", 4.0F) == 9.0F);
    BOOST_TEST(bench.ran() == Runs({ "smoke", "smoke", "smoke", "smoke", "reader" }), boost::test_tools::per_element());

    // the next frame goes on from the one before
    BOOST_TEST(bench.value("reader", 5.0F) == 11.0F);
    BOOST_TEST(bench.ran() == Runs({ "smoke", "reader" }), boost::test_tools::per_element());

    // a change runs it again from the first
    bench.set("start", 2.0F);
    BOOST_TEST(bench.value("smoke", 3.0F) == 9.0F);
    BOOST_TEST(bench.ran().size() == 3U);

    // before the first frame it has no earlier result
    BOOST_TEST(bench.value("smoke", 0.0F) == 3.0F);
}

BOOST_AUTO_TEST_CASE(graph_earlier_input_test) {
    Bench bench;
    // the frame before the one computed, of a value that is not the node's own
    const Declaration lagging{ .output = Bench::named("lagging"),
        .inputs = { { .from = Bench::named("clock") }, { .from = Bench::named("clock"), .earlier = Input::Earlier{ .frames = 2.0F, .first = 0.0F } } } };
    bench.put({ bench.clock("clock"), boost::make_shared<Sum>(lagging, 0.0F, bench.runs) });
    BOOST_TEST(bench.value("lagging", 5.0F) == 8.0F);
    BOOST_TEST(bench.value("lagging", 1.0F) == 1.0F);
}

BOOST_AUTO_TEST_CASE(graph_kept_frames_test) {
    Bench bench;
    bench.set("start", 1.0F);
    BOOST_TEST(bench.graph.frames().empty());
    bench.put({ bench.clock("clock"), bench.sum("moving", { "clock", "start" }), bench.sum("still", { "start" }) });
    BOOST_TEST(bench.graph.timed(Bench::named("moving")));
    BOOST_TEST(!bench.graph.timed(Bench::named("still")));
    for (const float frame : { 3.0F, 1.0F, 2.0F }) {
        BOOST_TEST(bench.value("moving", frame) == frame + 2.0F);
    }
    BOOST_TEST(bench.graph.frames() == std::vector<float>({ 1.0F, 2.0F, 3.0F }), boost::test_tools::per_element());
    bench.ran();
    BOOST_TEST(bench.value("moving", 1.0F) == 3.0F);
    BOOST_TEST(bench.value("moving", 3.0F) == 5.0F);
    BOOST_TEST(bench.ran().empty());

    // a change drops what is made from it at every frame, and leaves the rest at each
    bench.set("start", 2.0F);
    BOOST_TEST(bench.graph.frames().empty());
    BOOST_TEST(bench.value("moving", 3.0F) == 6.0F);
    BOOST_TEST(bench.value("moving", 1.0F) == 4.0F);
    BOOST_TEST(bench.ran() == Runs({ "moving", "moving" }), boost::test_tools::per_element());

    // a frame is one only while every value that depends on the frame is kept at it
    bench.put({ bench.clock("other") });
    BOOST_TEST(bench.graph.frames().empty());
    bench.value("other", 3.0F);
    BOOST_TEST(bench.graph.frames() == std::vector<float>({ 3.0F }), boost::test_tools::per_element());
    bench.graph.remove(Bench::named("other"));
    BOOST_TEST(bench.graph.frames() == std::vector<float>({ 1.0F, 3.0F }), boost::test_tools::per_element());
    bench.graph.clear();
    BOOST_TEST(bench.graph.frames().empty());
    BOOST_TEST(bench.graph.bytes() == 0U);
}

BOOST_AUTO_TEST_CASE(graph_bound_test) {
    Bench bench;
    bench.put({ bench.clock("clock") });
    bench.value("clock", 1.0F);
    const std::size_t one = bench.graph.bytes();
    BOOST_TEST(one > sizeof(float));
    bench.graph.bound(one * 2);
    bench.value("clock", 2.0F);
    // a result used again is not the one used longest ago
    bench.value("clock", 1.0F);
    bench.value("clock", 3.0F);
    BOOST_TEST(bench.graph.bytes() == one * 2);
    BOOST_TEST(bench.graph.frames() == std::vector<float>({ 1.0F, 3.0F }), boost::test_tools::per_element());

    // what the last evaluation used stays, though it is over the bound alone
    bench.graph.bound(0);
    BOOST_TEST(bench.graph.bytes() == 0U);
    bench.value("clock", 4.0F);
    bench.ran();
    BOOST_TEST(bench.value("clock", 4.0F) == 4.0F);
    BOOST_TEST(bench.ran().empty());

    // a value holds what it is said to hold outside itself
    BOOST_TEST(Value::of(1.0F, 100).bytes() == sizeof(float) + 100U);
}

BOOST_AUTO_TEST_CASE(graph_bound_earlier_test) {
    // a simulation goes on from its earlier results, whatever the bound lets go on the way
    for (const std::size_t bound : { std::size_t{ 0 }, std::size_t{ 1000 }, std::size_t{ 1000000 } }) {
        Bench bench;
        bench.graph.bound(bound);
        bench.set("start", 1.0F);
        const Declaration slow{ .output = Bench::named("slow"),
            .inputs = { { .from = Bench::named("smoke") }, { .from = Bench::named("smoke"), .earlier = Input::Earlier{ .frames = 5.0F, .first = 1.0F } } } };
        bench.put({ bench.simulation("smoke", "start"), boost::make_shared<Sum>(slow, 0.0F, bench.runs) });
        BOOST_TEST(bench.value("slow", 60.0F) == 120.0F + 110.0F);
        BOOST_TEST(bench.ran().size() == 61U);
        // the one it reads is kept only if the bound allows it
        BOOST_TEST(bench.value("slow", 61.0F) == 122.0F + 112.0F);
        BOOST_TEST((bench.ran().size() == 2U) == (bound > 0U));
    }
}

BOOST_AUTO_TEST_CASE(graph_overlay_test) {
    Bench bench;
    bench.set("start", 1.0F);
    bench.set("other", 0.0F);
    bench.put({ bench.clock("clock"), bench.sum("moving", { "clock", "start" }), bench.sum("still", { "start" }), bench.sum("apart", { "clock", "other" }) });
    const auto read = [&bench](const std::string& name, float frame) {
        return bench.graph.evaluate({ Bench::named(name) }, frame, Graph::Overlays::Read).front().as<float>();
    };
    BOOST_TEST(bench.value("moving", 3.0F) == 5.0F);
    BOOST_TEST(bench.value("apart", 3.0F) == 4.0F);
    BOOST_TEST(bench.value("still") == 2.0F);
    bench.ran();

    // only what is made from the overlay is computed for those that read it
    const std::uint64_t changes = bench.graph.changes();
    bench.graph.overlay(Bench::named("start"), Value::of(10.0F));
    BOOST_TEST(bench.graph.changes() == changes);
    BOOST_TEST(read("start", 3.0F) == 10.0F);
    BOOST_TEST(read("moving", 3.0F) == 14.0F);
    BOOST_TEST(read("still", 3.0F) == 11.0F);
    BOOST_TEST(read("apart", 3.0F) == 4.0F);
    BOOST_TEST(bench.ran() == Runs({ "moving", "still" }), boost::test_tools::per_element());
    BOOST_TEST(read("moving", 3.0F) == 14.0F);
    BOOST_TEST(read("still", 9.0F) == 11.0F);
    BOOST_TEST(bench.ran().empty());

    // the others read what they had
    BOOST_TEST(bench.value("start") == 1.0F);
    BOOST_TEST(bench.value("moving", 3.0F) == 5.0F);
    BOOST_TEST(bench.value("still") == 2.0F);
    BOOST_TEST(bench.graph.frames() == std::vector<float>({ 3.0F }), boost::test_tools::per_element());
    BOOST_TEST(bench.ran().empty());

    // another overlay, and a change under it, reach those that read it
    bench.graph.overlay(Bench::named("start"), Value::of(20.0F));
    BOOST_TEST(read("moving", 3.0F) == 24.0F);
    bench.set("start", 2.0F);
    BOOST_TEST(read("moving", 3.0F) == 24.0F);
    BOOST_TEST(bench.value("moving", 3.0F) == 6.0F);
    bench.ran();
    bench.graph.uncover(Bench::named("start"));
    bench.graph.uncover(Bench::named("start"));
    BOOST_TEST(read("moving", 3.0F) == 6.0F);
    BOOST_TEST(bench.ran().empty());

    // an earlier time is read without it
    bench.put({ bench.simulation("smoke", "start") });
    BOOST_TEST(bench.value("smoke", 2.0F) == 6.0F);
    bench.ran();
    bench.graph.overlay(Bench::named("start"), Value::of(10.0F));
    BOOST_TEST(read("smoke", 2.0F) == 14.0F);
    BOOST_TEST(bench.ran() == Runs({ "smoke" }), boost::test_tools::per_element());

    BOOST_CHECK_THROW(bench.graph.overlay(Bench::named("moving"), Value::of(1.0F)), std::invalid_argument);
    BOOST_CHECK_THROW(bench.graph.overlay(Bench::named("nothing"), Value::of(1.0F)), std::invalid_argument);
}

BOOST_AUTO_TEST_CASE(graph_two_steps_test) {
    Bench bench;
    // two nodes that each read the other, one of them a frame earlier, are not a cycle
    const Declaration first{ .output = Bench::named("first"),
        .inputs = { { .from = Bench::named("second"), .earlier = Input::Earlier{ .frames = 1.0F, .first = 1.0F } } } };
    bench.put({ boost::make_shared<Sum>(first, 1.0F, bench.runs), bench.sum("second", { "first" }) });
    BOOST_TEST(bench.value("second", 3.0F) == 6.0F);
}

BOOST_AUTO_TEST_CASE(graph_cycle_test) {
    Chain chain;
    chain.value("end");
    chain.ran();

    const boost::shared_ptr<const Node> closing = chain.sum("top", { "start", "end" });
    const std::vector<Name> loop = chain.graph.cycle({ closing });
    BOOST_REQUIRE(loop.size() == 3U);
    BOOST_TEST(loop[0].value == "top");
    BOOST_TEST(loop[1].value == "end");
    BOOST_TEST(loop[2].value == "middle");

    const auto put = chain.graph.put({ closing });
    BOOST_REQUIRE(!put.has_value());
    BOOST_TEST(put.error().reason ==
        "\"top\" of item 1 depends on \"end\" of item 1, which depends on \"middle\" of item 1, which depends on \"top\" of item 1");
    // the refused node changed nothing
    BOOST_TEST(chain.value("end") == 13.0F);
    BOOST_TEST(chain.ran().empty());

    // the values that lead to a cycle are not part of it
    const std::vector<Name> led = chain.graph.cycle({ chain.sum("led", { "itself" }), chain.sum("itself", { "itself" }) });
    BOOST_REQUIRE(led.size() == 1U);
    BOOST_TEST(led[0].value == "itself");
}

BOOST_AUTO_TEST_CASE(graph_turned_round_test) {
    Bench bench;
    bench.put({ bench.sum("upper", {}), bench.sum("lower", { "upper" }) });
    BOOST_TEST(bench.value("lower") == 2.0F);
    // each node alone would make a cycle with the other's old one, and the two together do not
    BOOST_TEST(!bench.graph.put({ bench.sum("upper", { "lower" }) }).has_value());
    bench.put({ bench.sum("upper", { "lower" }), bench.sum("lower", {}) });
    BOOST_TEST(bench.value("upper") == 2.0F);
    BOOST_TEST(bench.value("lower") == 1.0F);
}

BOOST_AUTO_TEST_CASE(graph_replace_test) {
    Chain chain;
    chain.value("end");
    // the middle no longer reads the top, so a change to the start does not reach it
    chain.put({ chain.sum("middle", { "between" }) });
    BOOST_TEST(chain.value("end") == 2.0F);
    chain.ran();
    chain.set("start", 0.0F);
    BOOST_TEST(chain.value("end") == 2.0F);
    BOOST_TEST(chain.ran().empty());
}

BOOST_AUTO_TEST_CASE(graph_remove_test) {
    Chain chain;
    chain.value("end");
    BOOST_TEST(chain.graph.remove(Bench::named("middle")));
    BOOST_TEST(!chain.graph.remove(Bench::named("middle")));
    // what read it cannot be computed, and what it read still can
    BOOST_CHECK_THROW(chain.value("end"), std::logic_error);
    BOOST_CHECK_THROW(chain.value("middle"), std::logic_error);
    BOOST_TEST(chain.value("top") == 11.0F);

    // the name can be given another value, of either sort
    chain.set("middle", 5.0F);
    BOOST_TEST(chain.value("end") == 6.0F);
}

BOOST_AUTO_TEST_CASE(graph_computed_test) {
    Chain chain;
    chain.value("end");
    BOOST_TEST((chain.graph.computed() == std::vector<Name>({ Bench::named("top"), Bench::named("middle"), Bench::named("end") })));
    chain.value("end");
    BOOST_TEST(chain.graph.computed().empty());
}

BOOST_AUTO_TEST_CASE(graph_clear_test) {
    Chain chain;
    chain.value("end");
    chain.graph.clear();
    BOOST_TEST(chain.graph.computed().empty());
    BOOST_CHECK_THROW(chain.value("start"), std::logic_error);

    // a name a node made can be set, and no old reader of it is left
    chain.set("middle", 5.0F);
    BOOST_TEST(chain.value("middle") == 5.0F);
    BOOST_CHECK_THROW(chain.value("end"), std::logic_error);
}

BOOST_AUTO_TEST_CASE(graph_undeclared_test) {
    Bench bench;
    bench.set("start", 1.0F);
    const Declaration plain{ .output = Bench::named("prying"), .inputs = { { .from = Bench::named("start") } } };
    bench.put({ boost::make_shared<Prying>(plain, Prying::Reading::Input) });
    BOOST_CHECK_THROW(bench.value("prying"), std::out_of_range);
    bench.put({ boost::make_shared<Prying>(plain, Prying::Reading::Frame) });
    BOOST_CHECK_THROW(bench.value("prying"), std::logic_error);
    bench.put({ boost::make_shared<Prying>(plain, Prying::Reading::Type) });
    BOOST_CHECK_THROW(bench.value("prying"), std::logic_error);

    const Declaration earlier{ .output = Bench::named("prying"),
        .inputs = { { .from = Bench::named("start"), .earlier = Input::Earlier{ .frames = 1.0F, .first = 1.0F } } } };
    bench.put({ boost::make_shared<Prying>(earlier, Prying::Reading::Absent) });
    BOOST_CHECK_THROW(bench.value("prying", 1.0F), std::logic_error);
    BOOST_TEST(bench.value("prying", 2.0F) == 1.0F);
}

BOOST_AUTO_TEST_CASE(graph_misuse_test) {
    Bench bench;
    bench.set("start", 1.0F);
    bench.put({ bench.sum("made", { "start" }) });
    BOOST_CHECK_THROW(bench.set("made", 1.0F), std::invalid_argument);
    BOOST_CHECK_THROW(std::ignore = bench.graph.put({ bench.sum("start", {}) }), std::invalid_argument);
    BOOST_CHECK_THROW(std::ignore = bench.graph.put({ bench.sum("twice", {}), bench.sum("twice", {}) }), std::invalid_argument);
    BOOST_CHECK_THROW(std::ignore = bench.graph.put({ boost::shared_ptr<const Node>() }), std::invalid_argument);
    BOOST_CHECK_THROW(bench.value("made", std::numeric_limits<float>::infinity()), std::invalid_argument);

    // an input's other time is always an earlier one
    const Declaration never{ .output = Bench::named("never"),
        .inputs = { { .from = Bench::named("start"), .earlier = Input::Earlier{ .frames = 0.0F, .first = 0.0F } } } };
    BOOST_CHECK_THROW(boost::make_shared<Sum>(never, 0.0F, bench.runs), std::invalid_argument);
    // and a frame so large that a step back rounds to itself is refused
    bench.put({ bench.simulation("smoke", "start") });
    BOOST_CHECK_THROW(bench.value("smoke", 1.0e30F), std::invalid_argument);
}

BOOST_AUTO_TEST_CASE(graph_failure_test) {
    Bench bench;
    bench.set("start", 1.0F);
    const Declaration declaration{ .output = Bench::named("prying"), .inputs = { { .from = Bench::named("clock") } } };
    bench.put({ bench.clock("clock"), boost::make_shared<Prying>(declaration, Prying::Reading::Frame) });
    BOOST_TEST(bench.value("clock", 3.0F) == 3.0F);
    bench.ran();
    // a node that throws leaves what the graph kept
    BOOST_CHECK_THROW(bench.value("prying", 4.0F), std::logic_error);
    bench.ran();
    BOOST_TEST(bench.value("clock", 3.0F) == 3.0F);
    BOOST_TEST(bench.ran().empty());
}

BOOST_AUTO_TEST_CASE(graph_long_chain_test) {
    // a chain far longer than the call stack could follow
    constexpr int LENGTH = 20000;
    Bench bench;
    bench.set("0", 0.0F);
    Graph::Nodes nodes;
    for (int i = 1; i <= LENGTH; ++i) {
        nodes.push_back(bench.sum(std::to_string(i), { std::to_string(i - 1) }));
    }
    bench.put(nodes);
    BOOST_TEST(bench.value(std::to_string(LENGTH)) == static_cast<float>(LENGTH));
    BOOST_TEST(!bench.graph.put({ bench.sum("1", { std::to_string(LENGTH) }) }).has_value());
}

};  // namespace
