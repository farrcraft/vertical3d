/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/Image.h>
#include <api/interchange/mesh/Slot.h>

#include <optional>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

BOOST_AUTO_TEST_SUITE(scene_test)

/**
 * An image is named after what its file calls it, with the extension of the format it is in and
 * with every character a file name cannot hold replaced. No two are the same but for their case.
 **/
BOOST_AUTO_TEST_CASE(an_image_has_a_file_name_of_its_own_test) {
    const std::string png = "\x89PNG\r\n";
    const std::string jpeg = "\xFF\xD8\xFF\xE0";
    std::vector<v3d::interchange::Image> images;

    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "bark", png), "bark.png");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "Bark.PNG", png), "Bark_1.PNG");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "a/b:c", png), "a_b_c.png");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "leaf.v2", jpeg), "leaf.v2.jpg");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "moss.jpeg", jpeg), "moss.jpeg");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "", png), "image.png");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "odd.ktx2", "none known"), "odd.ktx2");
    BOOST_REQUIRE_EQUAL(images.size(), 7U);
    BOOST_CHECK_EQUAL(images[3].name, "leaf.v2.jpg");
    BOOST_CHECK(images[3].bytes == jpeg);
}

/**
 * A slot is named after its material, and one whose name is taken is numbered.
 **/
BOOST_AUTO_TEST_CASE(a_slot_has_a_name_of_its_own_test) {
    std::vector<v3d::interchange::mesh::Slot> slots;

    BOOST_CHECK_EQUAL(v3d::interchange::mesh::addSlot(&slots, "Paint", 4), 0U);
    BOOST_CHECK_EQUAL(v3d::interchange::mesh::addSlot(&slots, "Paint", 5), 1U);
    BOOST_CHECK_EQUAL(v3d::interchange::mesh::addSlot(&slots, "", std::nullopt), 2U);
    BOOST_CHECK_EQUAL(slots[1].name, "Paint_1");
    BOOST_CHECK(slots[1].material == 5U);
    BOOST_CHECK_EQUAL(slots[2].name, "material");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
