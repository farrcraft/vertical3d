/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/tests/support/cases/Sessions.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing {
namespace {

typedef v3d::moya::device::CpuDevice CpuDevice;

// the session's cases, run on the CPU

BOOST_AUTO_TEST_SUITE(moya_session)

BOOST_AUTO_TEST_CASE(moya_session_unedited_ends_where_a_render_does_test) {
    CpuDevice device;
    cases::sessions::unedited(device);
}

BOOST_AUTO_TEST_CASE(moya_session_each_kind_of_edit_ends_where_a_fresh_render_does_test) {
    CpuDevice device;
    cases::sessions::eachKindOfEdit(device);
}

/**
 * A session that is guided, walks caustics and disperses light, edited after its first pass,
 * ends on the bytes of a fresh render of the edited scene.
 *
 * Covers the base: fbd7b283 made the guiding field again at each build. Checked by keeping the
 * field across a build in Sampling::build(), which fails this case for every edit.
 **/
BOOST_AUTO_TEST_CASE(moya_session_a_guided_walked_and_dispersed_session_edited_ends_where_a_fresh_render_does_test) {
    CpuDevice device;
    cases::sessions::guidedWalkedDispersedEdited(device);
}

BOOST_AUTO_TEST_CASE(moya_session_makes_a_film_only_for_new_pixels_or_channels_test) {
    CpuDevice device;
    cases::sessions::filmForNewPixelsOrChannels(device);
}

BOOST_AUTO_TEST_CASE(moya_session_takes_every_batch_committed_between_passes_test) {
    CpuDevice device;
    cases::sessions::everyBatch(device);
}

BOOST_AUTO_TEST_CASE(moya_session_a_commit_during_a_pass_waits_for_its_end_test) {
    CpuDevice device;
    cases::sessions::commitDuringAPass(device);
}

BOOST_AUTO_TEST_CASE(moya_session_an_edit_drops_the_pass_in_progress_test) {
    CpuDevice device;
    cases::sessions::editDropsAPass(device);
}

BOOST_AUTO_TEST_CASE(moya_session_a_build_keeps_what_its_edit_did_not_touch_test) {
    CpuDevice device;
    cases::sessions::buildKeepsTheUntouched(device);
}

BOOST_AUTO_TEST_CASE(moya_session_a_stopped_version_resumes_where_it_stopped_test) {
    CpuDevice device;
    cases::sessions::stoppedVersionResumes(device);
}

BOOST_AUTO_TEST_CASE(moya_session_takes_edits_while_it_renders_on_another_thread_test) {
    CpuDevice device;
    cases::sessions::editsFromAnotherThread(device);
}

/**
 * Covers the base: 1f2f7e12 brought the session and the film that clears its stopped pixels for
 * a new version. Checked by keeping the stopped flags when an edit empties a film of the same
 * size, which fails this case alone.
 **/
BOOST_AUTO_TEST_CASE(moya_session_an_adaptive_session_edited_samples_every_pixel_again_test) {
    CpuDevice device;
    cases::sessions::adaptiveEdited(device);
}

BOOST_AUTO_TEST_CASE(moya_session_forgets_the_removals_it_built_past_test) {
    CpuDevice device;
    cases::sessions::forgetsRemovals(device);
}

BOOST_AUTO_TEST_CASE(moya_session_a_checkpoint_it_cannot_read_is_its_failure_test) {
    CpuDevice device;
    cases::sessions::unreadableCheckpoint(device);
}

/**
 * Covers the base: 1f2f7e12 brought the session that render() runs, and its checkpoints. Checked
 * by a pass that never asks its stop, which fails this case and the session's other stop cases.
 **/
BOOST_AUTO_TEST_CASE(moya_session_resumes_from_a_checkpoint_test) {
    CpuDevice device;
    cases::sessions::resumedFromACheckpoint(device);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE(moya_session_pictures)

BOOST_AUTO_TEST_CASE(moya_session_pictures_come_before_the_last_pass_and_each_holds_more_test) {
    CpuDevice device;
    cases::sessions::picturesGrow(device);
}

BOOST_AUTO_TEST_CASE(moya_session_pictures_count_the_whole_passes_held_test) {
    CpuDevice device;
    cases::sessions::picturesCountWholePasses(device);
}

BOOST_AUTO_TEST_CASE(moya_session_pictures_after_an_edit_name_the_new_version_test) {
    CpuDevice device;
    cases::sessions::picturesAfterAnEdit(device);
}

BOOST_AUTO_TEST_CASE(moya_session_pictures_an_edit_drops_a_coarse_pass_test) {
    CpuDevice device;
    cases::sessions::editDropsACoarsePass(device);
}

BOOST_AUTO_TEST_CASE(moya_session_pictures_end_on_a_render_that_made_none_test) {
    CpuDevice device;
    cases::sessions::picturesEndOnARender(device);
}

BOOST_AUTO_TEST_CASE(moya_session_pictures_are_denoised_from_the_samples_set_test) {
    CpuDevice device;
    cases::sessions::denoisedFromTheSamplesSet(device);
}

BOOST_AUTO_TEST_CASE(moya_session_pictures_a_denoised_picture_is_nearer_the_converged_one_test) {
    CpuDevice device;
    cases::sessions::denoisedIsNearer(device);
}

BOOST_AUTO_TEST_CASE(moya_session_pictures_the_last_is_denoised_as_a_render_is_test) {
    CpuDevice device;
    cases::sessions::lastDenoisedAsARender(device);
}

BOOST_AUTO_TEST_CASE(moya_session_pictures_show_the_guides_test) {
    CpuDevice device;
    cases::sessions::picturesShowTheGuides(device);
}

BOOST_AUTO_TEST_CASE(moya_session_pictures_again_shows_the_latest_as_now_asked_test) {
    CpuDevice device;
    cases::sessions::againShowsTheLatest(device);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::moya::tracing
