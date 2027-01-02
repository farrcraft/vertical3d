/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Context.h>
#include <api/event/Event.h>
#include <demos/diorama/src/Diorama.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <boost/algorithm/string/join.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

namespace {

/**
 * Every key the diorama ships bound sends a command it registers. The engine is built and
 * never started, so this needs no window.
 **/
BOOST_AUTO_TEST_CASE(every_binding_sends_a_handled_command) {
    const std::ifstream file("data/mappings.json");
    BOOST_REQUIRE(file.is_open());
    std::stringstream text;
    text << file.rdbuf();

    const diorama::Diorama engine("");
    const std::vector<std::string> unhandled = engine.unhandled(boost::json::parse(text.str()).as_object());
    BOOST_TEST(unhandled.empty(), "nothing handles " << boost::algorithm::join(unhandled, ", "));
}

/**
 * Every "context::command" a menu document's items send, wherever in the document they are.
 **/
void menuCommands(const boost::json::value & value, std::vector<std::string>* commands) {
    if (value.is_array()) {
        for (const boost::json::value & element : value.as_array()) {
            menuCommands(element, commands);
        }
        return;
    }
    if (!value.is_object()) {
        return;
    }
    const boost::json::object & object = value.as_object();
    if (object.contains("command") && object.contains("context")) {
        commands->push_back(std::string(object.at("context").as_string()) + "::" + std::string(object.at("command").as_string()));
    }
    for (const auto & member : object) {
        menuCommands(member.value(), commands);
    }
}

/**
 * Every item the diorama's menu offers sends a command it registers. Escape opens the menu,
 * so the menu is where the game is quit from.
 **/
BOOST_AUTO_TEST_CASE(every_menu_item_sends_a_handled_command) {
    const std::ifstream file("data/vgui.json");
    BOOST_REQUIRE(file.is_open());
    std::stringstream text;
    text << file.rdbuf();
    std::vector<std::string> commands;
    menuCommands(boost::json::parse(text.str()), &commands);
    BOOST_REQUIRE(!commands.empty());

    const diorama::Diorama engine("");
    for (const std::string & command : commands) {
        BOOST_TEST(engine.commands().has(command), "nothing handles " << command);
    }
    BOOST_TEST((std::find(commands.begin(), commands.end(), "ui::quit") != commands.end()));
}

/**
 * The village is drawn into an sRGB scene until the player asks for a float one, and only a float
 * scene's exposure moves, by half a stop a press and no further than 8 stops.
 **/
BOOST_AUTO_TEST_CASE(the_exposure_moves_only_in_a_float_scene) {
    diorama::Diorama engine("");
    const auto send = [&engine](const std::string& command) {
        BOOST_TEST(engine.commands().invoke(v3d::event::Event(command, boost::make_shared<v3d::event::Context>("diorama"))));
    };
    BOOST_TEST(!engine.display().floating);
    BOOST_TEST(engine.display().exposure == 0.0F);
    send("raiseExposure");
    BOOST_TEST(engine.display().exposure == 0.0F);

    send("toggleFloatScene");
    BOOST_TEST(engine.display().floating);
    send("raiseExposure");
    BOOST_TEST(engine.display().exposure == 0.5F);
    for (int press = 0; press < 40; press++) {
        send("lowerExposure");
    }
    BOOST_TEST(engine.display().exposure == -8.0F);

    // the exposure is kept for the next time the scene is a float one
    send("toggleFloatScene");
    BOOST_TEST(!engine.display().floating);
    BOOST_TEST(engine.display().exposure == -8.0F);
}

};  // namespace
