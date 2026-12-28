/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/engine/CameraProfiles.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/app/ViewCommands.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/AreaViews.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/tests/support/Figures.h>

#include <cstddef>
#include <string>

#include <boost/filesystem/operations.hpp>
#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::view::AreaLayout;
using v3d::editor::view::AreaViews;
using v3d::editor::view::ViewPort;

/**
 * The view commands over one viewport, and a document with no figure in it.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        profiles(boost::make_shared<v3d::engine::CameraProfiles>(boost::make_shared<v3d::log::Logger>())),
        document(boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(),
            boost::filesystem::temp_directory_path() / "v3d_figure_view")),
        views({ .reporter = reporter, .places = places, .profiles = profiles, .document = document, .tools = tools }) {
        BOOST_REQUIRE(profiles->load(boost::json::parse(R"({ "cameras": [
            { "name": "Front", "eye": [0, 0, 10], "center": [0, 0, 0], "up": [0, 1, 0], "orthographic": true },
            { "name": "Perspective", "eye": [5, 5, 5], "center": [0, 0, 0], "up": [0, 1, 0] } ] })").as_object()));
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        places.logger = reporter.logger;
        places.layout = boost::make_shared<AreaLayout>();
        BOOST_REQUIRE(places.layout->load(boost::json::parse(R"({"root": {"editors": [{"kind": "viewport", "camera": "Perspective"}]}})").as_object()));
        places.layout->resize(glm::vec4(0.0F, 0.0F, 400.0F, 300.0F));
        places.views = boost::make_shared<AreaViews>(places.layout, [](const AreaLayout::Editor&) {
            const boost::shared_ptr<ViewPort> made = boost::make_shared<ViewPort>("Perspective", v3d::type::camera::Profile("Perspective"));
            made->resize(glm::vec4(0.0F, 0.0F, 400.0F, 300.0F));
            return made;
        });
        BOOST_REQUIRE(places.views->sync());
        tools.figures = boost::make_shared<v3d::editor::view::figure::Figures>([](const std::string& path) { return path; }, [](const std::string&) {});
        views.registerCommands(&table);
    }

    /**
     * Send the command, and give the reason it was refused for, or nothing.
     **/
    std::string face() {
        const std::size_t before = reporter.journal->entries().size();
        // from the view's own header, whose items carry the area
        v3d::event::Event chosen("view::camera::figure");
        chosen.data(static_cast<int>(places.layout->areas()[0].id));
        commands.invoke(chosen);
        return reporter.journal->entries().size() > before ? reporter.journal->entries().back().text : std::string();
    }

    const v3d::type::camera::Profile& camera() const {
        return places.views->of(0)->camera()->profile();
    }

    /**
     * The fixed view the area's editor is saved with.
     **/
    std::string saved() const {
        return AreaViews::State::of(places.layout->areas()[0].editor().state).camera;
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Places places;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::engine::CameraProfiles> profiles;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::ViewCommands views;
};

BOOST_AUTO_TEST_SUITE(figure_view_test)

/**
 * With nothing of a figure selected, the view faces the only one there is. One that faces along z
 * is seen in the Front view, and a turned one in a free view.
 **/
BOOST_FIXTURE_TEST_CASE(a_view_faces_the_only_figure, Desk) {
    BOOST_CHECK_EQUAL(face(), "face figure: select one figure that the views show, or a joint of it");
    const v3d::editor::test::Puppet puppet(document->scene());
    document->scene()->deselect();
    BOOST_CHECK_EQUAL(face(), "");
    BOOST_CHECK_EQUAL(saved(), "Front");
    BOOST_CHECK(camera().orthographic());
    BOOST_CHECK_GT(glm::dot(glm::normalize(camera().direction()), glm::vec3(0.0F, 0.0F, -1.0F)), 0.9999F);

    puppet.figure->rotation(glm::quat(glm::radians(glm::vec3(0.0F, 90.0F, 0.0F))));
    BOOST_CHECK_EQUAL(face(), "");
    BOOST_CHECK_EQUAL(saved(), "Perspective");
    BOOST_CHECK(camera().orthographic());
    BOOST_CHECK_GT(glm::dot(glm::normalize(camera().direction()), glm::vec3(-1.0F, 0.0F, 0.0F)), 0.9999F);
}

/**
 * Of two figures, it is the one a selected joint is in. A hidden one is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_view_faces_the_selected_figure, Desk) {
    const v3d::editor::test::Puppet first(document->scene());
    const v3d::editor::test::Puppet second(document->scene());
    second.figure->translation(glm::vec3(7.0F, 0.0F, 0.0F));
    document->scene()->deselect();
    BOOST_CHECK(!face().empty());
    second.arm->selected(true);
    BOOST_CHECK_EQUAL(face(), "");
    BOOST_CHECK_GT(camera().eye().x, 5.0F);
    second.figure->shown({ .views = false });
    BOOST_CHECK(!face().empty());
}

/**
 * A view shows skins as a game does after the command, and as the editor does after it again. The
 * document does not change.
 **/
BOOST_FIXTURE_TEST_CASE(a_view_is_told_to_show_game_skins, Desk) {
    const auto before = document->scene()->revision();
    v3d::event::Event chosen("view::show::game_skins");
    chosen.data(static_cast<int>(places.layout->areas()[0].id));
    commands.invoke(chosen);
    BOOST_CHECK(places.views->of(0)->visible().gameSkins);
    commands.invoke(chosen);
    BOOST_CHECK(!places.views->of(0)->visible().gameSkins);
    BOOST_CHECK(before == document->scene()->revision());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
